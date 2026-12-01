// Türampel-App: steuert die Ampel und beantwortet Anfragen.
// Läuft auf dem iPhone (vom Home-Bildschirm) und im Browser am PC.
// Nachrichten: docs/protocol.md

import * as i18n from "./i18n.js";
import { t, uhrzeit } from "./i18n.js";

const $ = (id) => document.getElementById(id);

const farbName = (farbe) => t(`farbe.${farbe}`);
// Sprachen, die die Firmware am Display kann (firmware/src/texts.cpp)
const DISPLAY_SPRACHEN = ["de", "en"];
const FRIST_MS = 30_000;
const PING_MS = 30_000;
const IST_IOS = /iPad|iPhone|iPod/.test(navigator.userAgent) || (navigator.platform === "MacIntel" && navigator.maxTouchPoints > 1);
// Vom Home-Bildschirm gestartet. Auf dem iPhone gibt es nur dann Push.
const IST_APP = navigator.standalone === true || window.matchMedia?.("(display-mode: standalone)").matches === true;
const PUSH_MOEGLICH = "serviceWorker" in navigator && "PushManager" in window && "Notification" in window;
const TEST_VERZOEGERUNG_S = 5;

// ---------- Gespeicherte Einstellungen ----------

const speicher = {
  lies(name, vorgabe) {
    try {
      const wert = localStorage.getItem(`tuerampel.${name}`);
      return wert === null ? vorgabe : wert;
    } catch {
      return vorgabe;
    }
  },
  schreib(name, wert) {
    try {
      if (wert === null) localStorage.removeItem(`tuerampel.${name}`);
      else localStorage.setItem(`tuerampel.${name}`, String(wert));
    } catch {
      // Privater Modus ohne Speicher: dann gilt es nur bis zum Neuladen.
    }
  },
};

let schluessel = speicher.lies("schluessel", "");
let dauerS = Number(speicher.lies("dauer", "3600"));
let tonAn = speicher.lies("ton", "1") === "1";

// ---------- Zustand ----------

let status = null; // { farbe, seit, bis }
let geraet = null; // { online, ... }
let anfrage = null; // { id, endeLokal }
let verbunden = false;
let nacht = null; // { an, von, bis, zeitzone, aktiv, wechsel }
let displaySprache = null; // Sprache am Display, vom Hub
let party = null; // Party-Modus an oder aus, vom Hub
let logbuch = []; // Eintraege, aelteste zuerst

// ---------- Kurze Meldung ----------

let meldungTimer = 0;
function melde(text) {
  const el = $("meldung");
  el.textContent = text;
  el.hidden = false;
  clearTimeout(meldungTimer);
  meldungTimer = setTimeout(() => (el.hidden = true), 3500);
}

// ---------- Zeiten ----------

function dauerText(ms) {
  const min = Math.round(ms / 60_000);
  if (min < 1) return t("zeit.unter_minute");
  if (min < 60) return t("zeit.min", { min });
  const std = Math.floor(min / 60);
  const rest = min % 60;
  return rest === 0 ? t("zeit.std", { std }) : t("zeit.std_min", { std, min: rest });
}

function statusZeitText() {
  if (!status) return "";
  const jetzt = Date.now();
  const seit = jetzt - status.seit;
  let text =
    seit < 60_000
      ? t("status.gerade")
      : t("status.seit", { zeit: seit < 12 * 3_600_000 ? dauerText(seit) : uhrzeit(status.seit) });
  if (status.bis) {
    text = t("status.frei_um", { text, uhrzeit: uhrzeit(status.bis) });
  }
  return text;
}

// ---------- Anzeige ----------

function zeigeSeite(seite) {
  $("einrichtung").hidden = seite !== "einrichtung";
  $("haupt").hidden = seite !== "haupt";
}

function zeigeStatus() {
  const karte = $("statuskarte");
  karte.classList.remove("gruen", "gelb", "rot");
  if (status) {
    karte.classList.add(status.farbe);
    $("status-titel").textContent = farbName(status.farbe);
    $("status-zeit").textContent = statusZeitText();
  } else {
    $("status-titel").textContent = t("status.unbekannt");
    $("status-zeit").textContent = t("status.warte");
  }
  for (const knopf of document.querySelectorAll(".farbe")) {
    knopf.setAttribute("aria-pressed", String(status?.farbe === knopf.dataset.farbe));
  }
}

function zeigeDauer() {
  for (const knopf of document.querySelectorAll(".dauer")) {
    const s = Number(knopf.dataset.dauer);
    if (s > 0) knopf.textContent = dauerText(s * 1000);
    knopf.setAttribute("aria-pressed", String(Number(knopf.dataset.dauer) === dauerS));
  }
}

function zeigeVerbindung() {
  const pille = $("display-pille");
  pille.classList.remove("online", "getrennt");
  if (!verbunden) {
    pille.classList.add("getrennt");
    $("display-text").textContent = t("pille.keine_verbindung");
  } else if (geraet?.online) {
    pille.classList.add("online");
    const text = t(nacht?.aktiv || geraet.strom === "akku" ? "pille.schlaeft" : "pille.online");
    $("display-text").textContent =
      geraet.strom === "akku" && typeof geraet.akku_prozent === "number"
        ? t("pille.mit_akku", { text, prozent: geraet.akku_prozent })
        : text;
  } else {
    $("display-text").textContent = t("pille.offline");
  }
  for (const knopf of document.querySelectorAll(".farbe, .dauer")) {
    knopf.disabled = !verbunden;
  }
  zeigeNacht();
  zeigeSprachen();
  zeigeParty();
}

// ---------- Nachtruhe und Firmware ----------

const GERAETE_ZEITZONE = Intl.DateTimeFormat().resolvedOptions().timeZone;

// erzwingen: auch das Feld zuruecksetzen, in dem gerade jemand waehlt
function zeigeNacht(erzwingen = false) {
  const an = $("nacht-an");
  const von = $("nacht-von");
  const bis = $("nacht-bis");
  const info = $("nacht-info");
  const bereit = verbunden && nacht !== null;
  an.disabled = !bereit;
  von.disabled = !bereit || !nacht?.an;
  bis.disabled = !bereit || !nacht?.an;
  if (!nacht) {
    info.textContent = "";
    return;
  }
  an.checked = nacht.an;
  // Nicht dazwischenfunken, solange jemand die Uhrzeit waehlt
  if (erzwingen || document.activeElement !== von) von.value = nacht.von;
  if (erzwingen || document.activeElement !== bis) bis.value = nacht.bis;

  let text;
  if (!nacht.an) {
    text = t("nacht.aus");
  } else if (nacht.aktiv) {
    text = t("nacht.aktiv", { bis: nacht.bis });
  } else {
    text = t("nacht.wartet", { von: nacht.von });
  }
  // Die Uhrzeiten gelten an der Tür, nicht dort, wo das Handy gerade ist.
  if (nacht.zeitzone !== GERAETE_ZEITZONE) text += ` ${t("nacht.zeitzone", { zeitzone: nacht.zeitzone })}`;
  info.textContent = text;
}

function nachtSenden() {
  if (!nacht) return;
  const an = $("nacht-an").checked;
  const von = $("nacht-von").value;
  const bis = $("nacht-bis").value;
  if (!/^\d\d:\d\d$/.test(von) || !/^\d\d:\d\d$/.test(bis)) {
    melde(t("nacht.waehlen"));
    zeigeNacht(true);
    return;
  }
  if (von === bis) {
    melde(t("nacht.gleich"));
    zeigeNacht(true);
    return;
  }
  // Die Zeitzone der Tür bleibt, auch wenn das Handy woanders ist.
  if (!sende({ typ: "nacht_setzen", an, von, bis, zeitzone: nacht.zeitzone })) zeigeNacht(true);
}

// Grenze wie im Hub (AKKU_WARNUNG)
const AKKU_WARNUNG = 20;

function zeigeStrom() {
  const el = $("strom-text");
  const hinweisAkku = $("akku-hinweis");
  const amAkku = geraet?.online && geraet.strom === "akku";
  const prozent = geraet?.akku_prozent;
  if (!geraet?.strom) el.textContent = "";
  else if (geraet.strom === "usb") el.textContent = t("strom.usb");
  else el.textContent = typeof prozent === "number" ? t("strom.akku", { prozent }) : t("strom.akku_unbekannt");
  const schwach = amAkku && typeof prozent === "number" && prozent <= AKKU_WARNUNG;
  hinweisAkku.hidden = !schwach;
  if (schwach) hinweisAkku.textContent = t("hinweis.akku_schwach", { prozent });
}

function zeigeFirmware() {
  const el = $("firmware-text");
  const aktuell = geraet?.firmware ?? null;
  const neu = geraet?.firmware_neu ?? null;
  if (!aktuell) {
    el.textContent = t("firmware.unbekannt");
  } else if (!neu || aktuell === neu) {
    el.textContent = neu ? t("firmware.aktuell", { version: aktuell }) : aktuell;
  } else if (aktuell.endsWith("+lokal")) {
    el.textContent = t("firmware.eigener_build", { version: aktuell });
  } else {
    el.textContent = t("firmware.update_folgt", { version: aktuell, neu });
  }
}

// ---------- Party ----------

function zeigeParty() {
  const schalter = $("party-an");
  schalter.checked = party === true;
  schalter.disabled = !verbunden || party === null;
  $("partykarte").hidden = party !== true;
  $("party-beenden").disabled = !verbunden;
}

function partySetzen(an) {
  if (!sende({ typ: "party_setzen", an })) zeigeParty();
}

// ---------- Protokoll ----------

function logZeit(ms) {
  const d = new Date(ms);
  const heute = new Date().toDateString() === d.toDateString();
  const sprache = i18n.sprache();
  const zeit = d.toLocaleTimeString(sprache, { hour: "2-digit", minute: "2-digit", second: "2-digit" });
  return heute ? zeit : `${d.toLocaleDateString(sprache, { day: "2-digit", month: "2-digit" })} ${zeit}`;
}

function zeigeLogbuch() {
  if (!$("protokoll").open) return;
  const liste = $("protokoll-liste");
  if (logbuch.length === 0) {
    const li = document.createElement("li");
    li.className = "leer";
    li.textContent = t("protokoll.leer");
    liste.replaceChildren(li);
    return;
  }
  // Neueste oben. Nachgereichte Eintraege des Displays koennen aelter sein.
  liste.replaceChildren(
    ...logbuch
      .slice()
      .sort((x, y) => y.zeit - x.zeit)
      .map((e) => {
        const li = document.createElement("li");
        li.className = e.stufe;
        const kopf = document.createElement("div");
        kopf.className = "protokoll-kopf";
        const zeit = document.createElement("span");
        zeit.textContent = logZeit(e.zeit);
        const quelle = document.createElement("span");
        quelle.className = "protokoll-quelle";
        quelle.textContent = t(e.quelle === "display" ? "protokoll.display" : "protokoll.hub");
        kopf.append(zeit, quelle);
        const text = document.createElement("div");
        text.textContent = e.text;
        li.append(kopf, text);
        return li;
      }),
  );
}

function logbuchAbrufen() {
  if ($("protokoll").open) sende({ typ: "log_abrufen" });
}

// ---------- Sprachen ----------

function optionen(select, codes, gewaehlt) {
  const namen = new Map(i18n.sprachen().map((s) => [s.code, s.name]));
  select.replaceChildren(
    ...codes.map((code) => {
      const o = document.createElement("option");
      o.value = code;
      // Jede Sprache in ihrem eigenen Namen, damit man sie immer findet
      o.textContent = namen.get(code) ?? code;
      o.selected = code === gewaehlt;
      return o;
    }),
  );
}

function zeigeSprachen() {
  optionen($("sprache-app"), i18n.sprachen().map((s) => s.code), i18n.sprache());
  const display = $("sprache-display");
  optionen(display, DISPLAY_SPRACHEN, displaySprache ?? "");
  display.disabled = !verbunden || displaySprache === null;
}

// Alles neu beschriften, was nicht über data-t läuft
function allesNeuZeigen() {
  zeigeStatus();
  zeigeDauer();
  zeigeVerbindung();
  zeigePush();
  zeigeFirmware();
  zeigeStrom();
  zeigeSprachen();
  zeigeLogbuch();
  if (anfrage) {
    zeigeRest();
    $("anfrage-info").textContent = status ? t("anfrage.status", { farbe: farbName(status.farbe) }) : "";
  }
}

// ---------- Hinweise bei einer Anfrage ----------

const hinweis = {
  audio: null,
  tonTimer: 0,
  titelTimer: 0,

  // Ein AudioContext darf erst nach einer Berührung starten.
  entsperren() {
    try {
      if (!this.audio || this.audio.state === "closed") {
        const Kontext = window.AudioContext || window.webkitAudioContext;
        if (!Kontext) return;
        this.audio = new Kontext();
      }
      if (this.audio.state === "suspended") this.audio.resume();
    } catch {
      this.audio = null;
    }
    $("ton-hinweis").hidden = true;
  },

  bereit() {
    return this.audio?.state === "running";
  },

  // Nach dem Wechsel in den Hintergrund ist der alte Kontext auf iOS oft stumm.
  verwerfen() {
    try {
      this.audio?.close();
    } catch {
      // egal
    }
    this.audio = null;
  },

  ton() {
    const ctx = this.audio;
    if (!ctx || ctx.state !== "running") return false;
    const start = ctx.currentTime + 0.02;
    [880, 660, 880, 660].forEach((frequenz, i) => {
      const osc = ctx.createOscillator();
      const gain = ctx.createGain();
      osc.type = "sine";
      osc.frequency.value = frequenz;
      const t = start + i * 0.18;
      gain.gain.setValueAtTime(0.0001, t);
      gain.gain.exponentialRampToValueAtTime(0.4, t + 0.02);
      gain.gain.exponentialRampToValueAtTime(0.0001, t + 0.16);
      osc.connect(gain).connect(ctx.destination);
      osc.start(t);
      osc.stop(t + 0.17);
    });
    return true;
  },

  // Nur ohne Push: dann zeigt die offene App selbst eine Benachrichtigung.
  async benachrichtigen() {
    if (push.abo || !document.hidden || !("Notification" in window) || Notification.permission !== "granted") return;
    try {
      const reg = await navigator.serviceWorker?.getRegistration();
      const titel = t("mitteilung.anfrage_titel");
      const optionen = { body: t("anfrage.titel"), tag: "anfrage", requireInteraction: true, icon: "/icons/icon-192.png" };
      if (reg) await reg.showNotification(titel, optionen);
      else new Notification(titel, optionen);
    } catch {
      // Nicht jeder Browser kann das ohne Push.
    }
  },

  async benachrichtigungSchliessen() {
    try {
      const reg = await navigator.serviceWorker?.getRegistration();
      for (const n of (await reg?.getNotifications({ tag: "anfrage" })) ?? []) n.close();
    } catch {
      // egal
    }
  },

  start() {
    if (tonAn) {
      this.ton();
      this.tonTimer = setInterval(() => this.ton(), 6000);
    }
    navigator.vibrate?.([200, 100, 200]);
    navigator.setAppBadge?.(1).catch(() => {});
    const titel = [t("anfrage.pille"), t("app.name")];
    let i = 0;
    document.title = titel[0];
    this.titelTimer = setInterval(() => (document.title = titel[++i % 2]), 1000);
    this.benachrichtigen();
  },

  stop() {
    clearInterval(this.tonTimer);
    clearInterval(this.titelTimer);
    document.title = t("app.name");
    navigator.clearAppBadge?.().catch(() => {});
    this.benachrichtigungSchliessen();
  },
};

// ---------- Push-Mitteilungen ----------

const push = {
  schluessel: null, // öffentlicher Schlüssel des Hubs, kommt mit der Begrüßung
  reg: null, // Service Worker
  abo: null, // PushSubscription dieses Geräts
  beimHub: false, // der Hub hat das Abo bestätigt
  laeuft: false, // Ein- oder Ausschalten in Arbeit
};

function ausBase64url(text) {
  const normal = text.replace(/-/g, "+").replace(/_/g, "/");
  const roh = atob(normal + "=".repeat((4 - (normal.length % 4)) % 4));
  return Uint8Array.from(roh, (z) => z.charCodeAt(0));
}

function zuBase64url(puffer) {
  let text = "";
  for (const b of new Uint8Array(puffer)) text += String.fromCharCode(b);
  return btoa(text).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

async function pushLaden() {
  zeigePush();
  if (!PUSH_MOEGLICH) return;
  try {
    push.reg = await navigator.serviceWorker.ready;
    push.abo = await push.reg.pushManager.getSubscription();
  } catch {
    push.abo = null;
  }
  zeigePush();
  pushAbgleichen();
}

// Meldet das Abo beim Hub an. Läuft bei jedem Verbindungsaufbau,
// so erfährt der Hub auch von einem erneuerten Abo.
async function pushAbgleichen() {
  if (!push.abo || !push.schluessel || ws?.readyState !== WebSocket.OPEN) return;
  const aboSchluessel = push.abo.options?.applicationServerKey;
  if (aboSchluessel && zuBase64url(aboSchluessel) !== push.schluessel) {
    // Der Hub hat einen neuen Schlüssel, das alte Abo taugt nicht mehr.
    try {
      await push.abo.unsubscribe();
    } catch {
      // egal
    }
    push.abo = null;
    push.beimHub = false;
    zeigePush();
    melde(t("push.neu_einschalten"));
    return;
  }
  sende({ typ: "push_anmelden", abo: push.abo.toJSON() });
}

// Muss direkt aus dem Tipp heraus laufen, sonst fragt Safari nicht nach.
async function pushEinschalten() {
  if (push.laeuft) return;
  if (!push.reg || !push.schluessel) {
    melde(t("push.erst_verbinden"));
    return;
  }
  push.laeuft = true;
  zeigePush();
  try {
    push.abo = await push.reg.pushManager.subscribe({
      userVisibleOnly: true,
      applicationServerKey: ausBase64url(push.schluessel),
    });
    push.beimHub = false;
    pushAbgleichen();
  } catch {
    melde(t(Notification.permission === "denied" ? "push.blockiert_meldung" : "push.fehlgeschlagen"));
  } finally {
    push.laeuft = false;
    zeigePush();
  }
}

async function pushAusschalten() {
  if (push.laeuft || !push.abo) return;
  push.laeuft = true;
  zeigePush();
  const endpoint = push.abo.endpoint;
  try {
    await push.abo.unsubscribe();
  } catch {
    // Dann bleibt es beim Push-Dienst, der Hub vergisst es trotzdem.
  }
  push.abo = null;
  push.beimHub = false;
  // Ohne Verbindung merkt der Hub es beim nächsten Push selbst.
  if (ws?.readyState === WebSocket.OPEN) sende({ typ: "push_abmelden", endpoint });
  push.laeuft = false;
  zeigePush();
}

function pushTesten() {
  if (!push.abo) return;
  if (sende({ typ: "push_test", endpoint: push.abo.endpoint, verzoegerung_s: TEST_VERZOEGERUNG_S })) {
    melde(t(IST_IOS ? "push.test_kommt_ios" : "push.test_kommt", { s: TEST_VERZOEGERUNG_S }));
  }
}

function zeigePush() {
  const schalter = $("push-schalter");
  const info = $("push-info");
  const karte = $("pushkarte");
  const kartenKnopf = $("pushkarte-knopf");
  const karteWeg = speicher.lies("pushkarte", "") === "weg";

  $("push-test-zeile").hidden = !push.abo;
  schalter.hidden = false;
  schalter.disabled = push.laeuft;
  kartenKnopf.hidden = false;
  kartenKnopf.disabled = push.laeuft || !push.schluessel || !push.reg;
  karte.hidden = true;

  if (!PUSH_MOEGLICH) {
    schalter.hidden = true;
    if (IST_IOS && !IST_APP) {
      info.textContent = t("push.info_ios_safari");
      $("pushkarte-text").textContent = t("push.karte_safari");
      kartenKnopf.hidden = true;
      karte.hidden = karteWeg;
    } else {
      info.textContent = t("push.info_nicht_verfuegbar");
    }
    return;
  }

  if (Notification.permission === "denied") {
    schalter.textContent = t("push.blockiert");
    schalter.disabled = true;
    info.textContent = t(IST_IOS ? "push.info_blockiert_ios" : "push.info_blockiert");
    return;
  }

  if (push.abo) {
    schalter.textContent = t("push.ausschalten");
    info.textContent = t(push.beimHub ? "push.info_an" : "push.info_anmelden");
    return;
  }

  schalter.textContent = t("push.einschalten");
  schalter.disabled = push.laeuft || !push.schluessel || !push.reg;
  info.textContent = t("push.info_aus");
  $("pushkarte-text").textContent = t("push.karte");
  karte.hidden = karteWeg;
}

// ---------- Anfrage-Ansicht ----------

let restTimer = 0;

function zeigeRest() {
  if (!anfrage) return;
  const rest = Math.max(0, anfrage.endeLokal - Date.now());
  $("anfrage-balken").style.width = `${(rest / FRIST_MS) * 100}%`;
  const s = Math.ceil(rest / 1000);
  $("anfrage-rest").textContent = t("anfrage.rest", { n: s });
}

function anfrageOeffnen(n) {
  const neu = !anfrage || anfrage.id !== n.id;
  anfrage = { id: n.id, endeLokal: Date.now() + n.rest_ms };
  $("anfrage-info").textContent = status ? t("anfrage.status", { farbe: farbName(status.farbe) }) : "";
  $("anfrage").hidden = false;
  zeigeRest();
  clearInterval(restTimer);
  restTimer = setInterval(zeigeRest, 250);
  if (neu) {
    hinweis.start();
    $("antwort-ja").focus();
  }
}

function anfrageSchliessen(meldung) {
  if (!anfrage) return;
  anfrage = null;
  clearInterval(restTimer);
  hinweis.stop();
  $("anfrage").hidden = true;
  if (meldung) melde(meldung);
}

function antworten(ja) {
  if (!anfrage) return;
  if (sende({ typ: "antwort", id: anfrage.id, ja })) {
    anfrageSchliessen(t(ja ? "anfrage.ja_gesendet" : "anfrage.nein_gesendet"));
  }
}

// ---------- Verbindung zum Hub ----------

let ws = null;
let pingTimer = 0;
let neuTimer = 0;
let fehlversuche = 0;
let letzteNachricht = 0;

function sende(nachricht) {
  if (ws?.readyState !== WebSocket.OPEN) {
    melde(t("fehler.keine_verbindung"));
    return false;
  }
  ws.send(JSON.stringify(nachricht));
  return true;
}

function empfange(text) {
  letzteNachricht = Date.now();
  if (text === "pong") return;
  let n;
  try {
    n = JSON.parse(text);
  } catch {
    return;
  }
  switch (n.typ) {
    case "status":
      status = { farbe: n.farbe, seit: n.seit, bis: n.bis };
      zeigeStatus();
      break;
    case "geraet":
      geraet = n;
      zeigeVerbindung();
      zeigeFirmware();
      zeigeStrom();
      break;
    case "nacht":
      nacht = n;
      zeigeVerbindung();
      break;
    case "sprache":
      displaySprache = n.sprache;
      zeigeSprachen();
      break;
    case "party":
      party = n.an;
      zeigeParty();
      break;
    case "log":
      logbuch = n.alle ? n.eintraege : logbuch.concat(n.eintraege).slice(-300);
      zeigeLogbuch();
      break;
    case "anfrage":
      anfrageOeffnen(n);
      break;
    case "antwort":
      if (anfrage?.id === n.id) anfrageSchliessen(n.ja ? "Beantwortet: Herein" : "Beantwortet: Jetzt nicht");
      break;
    case "frist_abgelaufen":
      if (anfrage?.id === n.id) anfrageSchliessen(t("anfrage.abgelaufen"));
      break;
    case "abbruch":
      if (anfrage?.id === n.id) anfrageSchliessen(t("anfrage.abgebrochen"));
      break;
    case "push_schluessel":
      push.schluessel = n.schluessel;
      zeigePush();
      pushAbgleichen();
      break;
    case "push_status":
      if (push.abo?.endpoint === n.endpoint) {
        push.beimHub = n.aktiv;
        zeigePush();
      }
      break;
    case "push_ergebnis":
      melde(n.ok ? t("push.test_raus") : t("push.test_fehler", { grund: n.grund }));
      break;
    case "fehler":
      melde(t("fehler.hub", { grund: n.grund }));
      break;
  }
}

// Fragt den Hub ohne WebSocket, ob der Schlüssel stimmt: 426 ja, 401 nein.
async function pruefeSchluessel(kandidat) {
  try {
    const r = await fetch(`/ws/app?key=${encodeURIComponent(kandidat)}`, { cache: "no-store" });
    if (r.status === 426) return "ok";
    if (r.status === 401) return "falsch";
    return "fehler";
  } catch {
    return "fehler";
  }
}

function setzeVerbunden(wert) {
  verbunden = wert;
  $("verbindung-hinweis").hidden = wert;
  zeigeVerbindung();
}

function verbinden() {
  clearTimeout(neuTimer);
  if (!schluessel || ws) return;
  const adresse = `${location.protocol === "https:" ? "wss" : "ws"}://${location.host}/ws/app?key=${encodeURIComponent(schluessel)}`;
  const socket = new WebSocket(adresse);
  ws = socket;

  socket.onopen = () => {
    fehlversuche = 0;
    letzteNachricht = Date.now();
    setzeVerbunden(true);
    // Nach einem Abbruch fehlen live verpasste Eintraege
    logbuchAbrufen();
    clearInterval(pingTimer);
    pingTimer = setInterval(() => {
      if (Date.now() - letzteNachricht > PING_MS * 2.5) {
        socket.close();
        return;
      }
      if (socket.readyState === WebSocket.OPEN) socket.send("ping");
    }, PING_MS);
  };
  socket.onmessage = (e) => empfange(String(e.data));
  socket.onclose = async () => {
    if (ws !== socket) return;
    ws = null;
    clearInterval(pingTimer);
    setzeVerbunden(false);
    if (anfrage) anfrageSchliessen();
    fehlversuche++;
    // Mehrmals hintereinander gescheitert: vielleicht stimmt der Schlüssel nicht mehr.
    if (fehlversuche === 3 && (await pruefeSchluessel(schluessel)) === "falsch") {
      abmelden(t("einrichtung.veraltet"));
      return;
    }
    const warte = Math.min(10_000, 1000 * 2 ** Math.min(fehlversuche - 1, 4));
    neuTimer = setTimeout(verbinden, warte);
  };
}

function trennen() {
  clearTimeout(neuTimer);
  clearInterval(pingTimer);
  const socket = ws;
  ws = null;
  socket?.close();
  setzeVerbunden(false);
}

// Holt die Verbindung zurück, wenn die App wieder sichtbar wird.
function aufwachen() {
  if (!schluessel) return;
  if (!ws) {
    fehlversuche = 0;
    verbinden();
  } else if (ws.readyState === WebSocket.OPEN) {
    // Auf dem iPhone kann die Verbindung im Hintergrund still gestorben sein.
    const vorher = letzteNachricht;
    ws.send("ping");
    setTimeout(() => {
      if (ws && letzteNachricht === vorher) ws.close();
    }, 4000);
  }
}

// ---------- Anmelden ----------

function abmelden(fehlertext) {
  trennen();
  anfrageSchliessen();
  schluessel = "";
  speicher.schreib("schluessel", null);
  status = null;
  geraet = null;
  nacht = null;
  displaySprache = null;
  party = null;
  zeigeSeite("einrichtung");
  const fehler = $("schluessel-fehler");
  fehler.textContent = fehlertext ?? "";
  fehler.hidden = !fehlertext;
  $("schluessel").value = "";
  $("schluessel").focus();
}

async function anmelden(e) {
  e.preventDefault();
  const kandidat = $("schluessel").value.trim();
  const fehler = $("schluessel-fehler");
  if (!kandidat) {
    fehler.textContent = t("einrichtung.leer");
    fehler.hidden = false;
    return;
  }
  const ergebnis = await pruefeSchluessel(kandidat);
  if (ergebnis !== "ok") {
    fehler.textContent = t(ergebnis === "falsch" ? "einrichtung.falsch" : "einrichtung.offline");
    fehler.hidden = false;
    return;
  }
  fehler.hidden = true;
  schluessel = kandidat;
  speicher.schreib("schluessel", kandidat);
  starteHaupt();
}

function starteHaupt() {
  zeigeSeite("haupt");
  $("ton-hinweis").hidden = !tonAn || hinweis.bereit();
  zeigeStatus();
  zeigeDauer();
  zeigeVerbindung();
  verbinden();
}

// ---------- Start ----------

async function einrichten() {
  try {
    await i18n.laden();
  } catch {
    // Ohne Sprachdateien bleibt der deutsche Text aus dem HTML stehen.
  }
  zeigeSprachen();
  $("sprache-app").addEventListener("change", async (e) => {
    try {
      await i18n.waehlen(e.target.value);
    } catch {
      melde(t("fehler.keine_verbindung"));
    }
    allesNeuZeigen();
  });
  $("party-an").addEventListener("change", (e) => partySetzen(e.target.checked));
  $("protokoll").addEventListener("toggle", () => {
    logbuchAbrufen();
    zeigeLogbuch();
  });
  $("protokoll-aktualisieren").addEventListener("click", logbuchAbrufen);
  $("protokoll-leeren").addEventListener("click", () => sende({ typ: "log_leeren" }));
  $("party-beenden").addEventListener("click", () => partySetzen(false));
  $("sprache-display").addEventListener("change", (e) => {
    if (!sende({ typ: "sprache_setzen", sprache: e.target.value })) zeigeSprachen();
  });

  $("schluessel-form").addEventListener("submit", anmelden);

  for (const knopf of document.querySelectorAll(".farbe")) {
    knopf.addEventListener("click", () => {
      const farbe = knopf.dataset.farbe;
      sende({ typ: "status_setzen", farbe, dauer_s: farbe === "gruen" || dauerS === 0 ? null : dauerS });
    });
  }

  for (const knopf of document.querySelectorAll(".dauer")) {
    knopf.addEventListener("click", () => {
      dauerS = Number(knopf.dataset.dauer);
      speicher.schreib("dauer", dauerS);
      zeigeDauer();
      // Gilt sofort, wenn gerade Gelb oder Rot gesetzt ist.
      if (status && status.farbe !== "gruen") {
        sende({ typ: "status_setzen", farbe: status.farbe, dauer_s: dauerS === 0 ? null : dauerS });
      }
    });
  }

  $("antwort-ja").addEventListener("click", () => antworten(true));
  $("antwort-nein").addEventListener("click", () => antworten(false));

  $("ton-an").checked = tonAn;
  $("ton-an").addEventListener("change", (e) => {
    tonAn = e.target.checked;
    speicher.schreib("ton", tonAn ? "1" : "0");
    $("ton-hinweis").hidden = !tonAn || hinweis.bereit();
  });
  $("ton-test").addEventListener("click", () => {
    hinweis.entsperren();
    // Der Kontext startet asynchron, kurz warten.
    setTimeout(() => {
      if (!hinweis.ton()) melde(t("einstellungen.ton_stumm"));
    }, 120);
  });

  $("push-schalter").addEventListener("click", () => (push.abo ? pushAusschalten() : pushEinschalten()));
  $("pushkarte-knopf").addEventListener("click", () => pushEinschalten());
  $("pushkarte-weg").addEventListener("click", () => {
    speicher.schreib("pushkarte", "weg");
    zeigePush();
  });
  $("push-test").addEventListener("click", pushTesten);
  for (const id of ["nacht-an", "nacht-von", "nacht-bis"]) {
    $(id).addEventListener("change", nachtSenden);
  }

  $("abmelden").addEventListener("click", () => abmelden());

  // Jede Berührung entsperrt den Ton für spätere Anfragen.
  document.addEventListener("pointerdown", () => hinweis.entsperren(), { passive: true });
  document.addEventListener("keydown", () => hinweis.entsperren());

  document.addEventListener("visibilitychange", () => {
    if (document.visibilityState === "visible") {
      aufwachen();
      if (tonAn && !hinweis.bereit()) $("ton-hinweis").hidden = false;
      // Ein Push hat die Zahl am App-Symbol gesetzt, jetzt ist sie gesehen.
      if (!anfrage) navigator.clearAppBadge?.().catch(() => {});
      // In den Einstellungen des Geräts kann sich etwas geändert haben.
      pushLaden();
    } else if (IST_IOS) {
      // Am PC spielt der Ton auch im Hintergrund-Tab, auf dem iPhone nicht.
      hinweis.verwerfen();
    }
  });
  window.addEventListener("online", aufwachen);

  // Zeiten in der Statuskarte aktuell halten
  setInterval(() => status && ($("status-zeit").textContent = statusZeitText()), 30_000);

  if ("serviceWorker" in navigator) {
    navigator.serviceWorker.register("/sw.js").catch(() => {});
  }
  pushLaden();

  if (schluessel) starteHaupt();
  else zeigeSeite("einrichtung");
}

einrichten();
