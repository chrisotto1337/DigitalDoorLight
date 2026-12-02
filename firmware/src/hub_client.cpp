#include "hub_client.h"

#include <Arduino.h>
#include <WebSocketsClient.h>
#include <WiFi.h>

#include "config.h"
#include "logbook.h"

// Wurzelzertifikate aus dem ESP-IDF (Mozilla-Liste), damit das Display prueft,
// dass es wirklich mit Cloudflare spricht.
extern const uint8_t ROOT_CERTS_START[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t ROOT_CERTS_END[] asm("_binary_x509_crt_bundle_end");

namespace hub {

namespace {

WebSocketsClient socket;
MessageHandler messageHandler = nullptr;
ConnectionHandler connectionHandler = nullptr;

String path;
String ssid;
String password;
bool socketStarted = false;
// Selbst wiederverbinden: seit wann ohne Hub, letzter eigener WLAN-Versuch
uint32_t hubLostSinceMs = 0;
uint32_t lastWifiAttemptMs = 0;
uint32_t wifiAttempts = 0;
bool wifiResetDone = false;
bool isConnected = false;
uint32_t lastReceivedMs = 0;
uint32_t lastPingMs = 0;
// Fuers Logbuch: seit wann ohne Hub, und wie oft die Verbindung abriss
uint32_t disconnectedSinceMs = 0;
uint32_t hubDrops = 0;
bool everConnected = false;

void setConnected(bool value) {
    if (value == isConnected) {
        return;
    }
    isConnected = value;
    Serial.printf("[hub] %s\n", value ? "verbunden" : "getrennt");
    if (value) {
        if (everConnected) {
            char gap[24];
            logbook::formatDuration((millis() - disconnectedSinceMs) / 1000, gap, sizeof(gap));
            logbook::add(logbook::Level::Info, "Hub wieder verbunden nach %s, Abbruch Nr. %lu", gap,
                         static_cast<unsigned long>(hubDrops));
        } else {
            logbook::add(logbook::Level::Info, "Hub verbunden, WLAN %d dBm", WiFi.RSSI());
        }
        everConnected = true;
    } else {
        disconnectedSinceMs = millis();
        hubLostSinceMs = millis();
        wifiResetDone = false;
        hubDrops++;
    }
    if (connectionHandler != nullptr) {
        connectionHandler(value);
    }
}

void handleText(const uint8_t *payload, size_t length) {
    lastReceivedMs = millis();
    if (length == 4 && memcmp(payload, "pong", 4) == 0) {
        return;
    }

    JsonDocument message;
    const DeserializationError error = deserializeJson(message, payload, length);
    if (error) {
        Serial.printf("[hub] ungueltige Nachricht: %s\n", error.c_str());
        return;
    }
    if (messageHandler != nullptr) {
        messageHandler(message);
    }
}

void onSocketEvent(WStype_t type, uint8_t *payload, size_t length) {
    switch (type) {
        case WStype_CONNECTED:
            lastReceivedMs = millis();
            lastPingMs = millis();
            setConnected(true);
            break;
        case WStype_DISCONNECTED:
            setConnected(false);
            break;
        case WStype_TEXT:
            Serial.printf("[hub] <- %.*s\n", static_cast<int>(length),
                          reinterpret_cast<const char *>(payload));
            handleText(payload, length);
            break;
        case WStype_ERROR:
            Serial.printf("[hub] Fehler: %.*s\n", static_cast<int>(length),
                          reinterpret_cast<const char *>(payload));
            break;
        default:
            break;
    }
}

void startSocket() {
    socket.beginSslWithBundle(config::HUB_HOST, config::HUB_PORT, path.c_str(),
                              ROOT_CERTS_START, ROOT_CERTS_END - ROOT_CERTS_START, "");
    socket.onEvent(onSocketEvent);
    socket.setReconnectInterval(config::RECONNECT_INTERVAL_MS);
    socketStarted = true;
    Serial.printf("[hub] verbinde mit %s\n", config::HUB_HOST);
}

}  // namespace

void begin(const credentials::Values &access, MessageHandler onMessage,
           ConnectionHandler onConnection) {
    messageHandler = onMessage;
    connectionHandler = onConnection;

    if (!credentials::complete(access)) {
        Serial.println("[wlan] Zugangsdaten fehlen: einmal per USB mit secrets.h aufspielen");
        return;
    }

    // Der Schluessel besteht nur aus 0-9 und a-f und braucht keine URL-Kodierung.
    path = String("/ws/display?key=") + access.deviceKey;

    WiFi.mode(WIFI_STA);
    WiFi.setHostname("tuerampel");
    // Am USB-Netzteil kein Stromsparen: Statuswechsel kommen sofort an.
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    ssid = access.wifiSsid;
    password = access.wifiPassword;
    WiFi.begin(ssid.c_str(), password.c_str());
    lastWifiAttemptMs = millis();
    hubLostSinceMs = millis();
    Serial.printf("[wlan] verbinde mit %s\n", access.wifiSsid.c_str());
}

// Wenn das eingebaute Wiederverbinden nicht reicht: selbst nachhelfen, zuletzt neu starten.
static void recover() {
    if (isConnected) {
        wifiAttempts = 0;
        return;
    }
    const uint32_t now = millis();
    const uint32_t offline = now - hubLostSinceMs;

    if (offline >= config::RESTART_AFTER_MS) {
        char duration[24];
        logbook::formatDuration(offline / 1000, duration, sizeof(duration));
        logbook::noteRestart("Neustart, weil der Hub %s nicht erreichbar war", duration);
        Serial.println("[hub] zu lange ohne Verbindung, starte neu");
        delay(200);
        ESP.restart();
    }

    const bool wifiUp = WiFi.status() == WL_CONNECTED;
    if (wifiUp && (offline < config::WIFI_RESET_AFTER_MS || wifiResetDone)) {
        return;
    }
    if (now - lastWifiAttemptMs < config::WIFI_RETRY_MS) {
        return;
    }
    lastWifiAttemptMs = now;
    wifiAttempts++;
    if (wifiUp) {
        // WLAN steht, aber der Hub kommt nicht durch: einmal ganz neu aufbauen
        wifiResetDone = true;
        logbook::add(logbook::Level::Warning, "Hub seit 3 min nicht erreichbar, baue WLAN neu auf");
    } else if (wifiAttempts == 1 || wifiAttempts % 10 == 0) {
        logbook::add(logbook::Level::Warning, "WLAN weg, neuer Anmeldeversuch Nr. %lu",
                     static_cast<unsigned long>(wifiAttempts));
    }
    Serial.printf("[wlan] melde neu an, Versuch %lu\n", static_cast<unsigned long>(wifiAttempts));
    if (socketStarted) {
        socket.disconnect();
        socketStarted = false;
    }
    WiFi.disconnect(false, false);
    WiFi.begin(ssid.c_str(), password.c_str());
}

void loop() {
    if (path.length() == 0) {
        return;  // keine Zugangsdaten
    }
    recover();
    if (WiFi.status() != WL_CONNECTED) {
        if (socketStarted) {
            // Ohne WLAN die Verbindung sauber beenden, sie startet danach neu.
            socket.disconnect();
            socketStarted = false;
            Serial.println("[wlan] getrennt");
            logbook::add(logbook::Level::Warning, "WLAN getrennt");
        }
        setConnected(false);
        return;
    }

    if (!socketStarted) {
        Serial.printf("[wlan] verbunden, IP %s, Signal %d dBm\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
        startSocket();
    }

    socket.loop();

    if (!isConnected) {
        return;
    }
    const uint32_t now = millis();
    if (now - lastReceivedMs > config::LINK_TIMEOUT_MS) {
        Serial.println("[hub] keine Antwort mehr, baue Verbindung neu auf");
        logbook::add(logbook::Level::Warning, "Hub antwortet nicht mehr, verbinde neu");
        socket.disconnect();
        setConnected(false);
        return;
    }
    if (now - lastPingMs >= config::PING_INTERVAL_MS) {
        lastPingMs = now;
        socket.sendTXT("ping");
    }
}

bool wifiConnected() {
    return WiFi.status() == WL_CONNECTED;
}

void setPowerSave(bool on) {
    WiFi.setSleep(on);
    Serial.printf("[wlan] Stromsparen %s\n", on ? "an" : "aus");
}

bool connected() {
    return isConnected;
}

bool send(const JsonDocument &message) {
    if (!isConnected) {
        return false;
    }
    String text;
    serializeJson(message, text);
    Serial.printf("[hub] -> %s\n", text.c_str());
    return socket.sendTXT(text);
}

}  // namespace hub
