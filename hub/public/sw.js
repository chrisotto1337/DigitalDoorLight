// Service Worker der Türampel-App.
// Hält die App-Dateien für einen schnellen Start bereit, zeigt Push-Mitteilungen
// und öffnet die App beim Tipp auf eine Mitteilung.

const CACHE = "tuerampel-v3";
// Gehört der App (i18n.js), hier steht die gewählte Sprache. Bleibt beim Aufräumen.
const EINSTELLUNGEN = "tuerampel-einstellungen";
const DATEIEN = [
  "/",
  "/app.js",
  "/i18n.js",
  "/app.css",
  "/sprachen/index.json",
  "/sprachen/de.json",
  "/sprachen/en.json",
  "/manifest.webmanifest",
  "/fonts/space-grotesk-700.woff2",
  "/icons/icon-192.png",
];

self.addEventListener("install", (event) => {
  event.waitUntil(caches.open(CACHE).then((cache) => cache.addAll(DATEIEN)));
  self.skipWaiting();
});

self.addEventListener("activate", (event) => {
  event.waitUntil(
    (async () => {
      for (const name of await caches.keys()) {
        if (name !== CACHE && name !== EINSTELLUNGEN) await caches.delete(name);
      }
      await self.clients.claim();
    })(),
  );
});

// Zuerst das Netz, damit nach einem Deploy sofort die neue App läuft.
// Nur ohne Netz kommt die zwischengespeicherte Fassung.
self.addEventListener("fetch", (event) => {
  const url = new URL(event.request.url);
  if (event.request.method !== "GET" || url.origin !== self.location.origin) return;
  if (url.pathname.startsWith("/ws/") || url.pathname.startsWith("/test") || url.pathname === "/health") return;

  event.respondWith(
    (async () => {
      try {
        const antwort = await fetch(event.request);
        if (antwort.ok && DATEIEN.includes(url.pathname)) {
          const cache = await caches.open(CACHE);
          await cache.put(event.request, antwort.clone());
        }
        return antwort;
      } catch (fehler) {
        const gespeichert = await caches.match(event.request);
        if (gespeichert) return gespeichert;
        throw fehler;
      }
    })(),
  );
});

// ---------- Push ----------

// Texte in der Sprache, die in der App gewählt ist. Ohne die Datei gilt Deutsch.
const REFERENZ = {
  "app.name": "Türampel",
  "mitteilung.anfrage_titel": "Anfrage an der Tür",
  "mitteilung.anfrage_text": "Jemand möchte rein. Tippen zum Antworten.",
  "mitteilung.verpasst_titel": "Verpasste Anfrage",
  "mitteilung.verpasst_text": "Um {uhrzeit} wollte jemand rein.",
  "mitteilung.verpasst_text_ohne_zeit": "Jemand wollte rein.",
  "mitteilung.test_text": "Test-Mitteilung. So kommt eine Anfrage an.",
  "mitteilung.sonstiges": "Neues von der Tür",
  "mitteilung.akku_titel": "Akku fast leer",
  "mitteilung.akku_text": "Das Display hat noch {prozent} %. Bitte ans Netzteil hängen.",
};

async function sprachLaden() {
  let code = "de";
  try {
    const gespeichert = await (await caches.open(EINSTELLUNGEN)).match("/__einstellungen/sprache");
    if (gespeichert) code = (await gespeichert.text()).trim();
  } catch {
    // Standard bleibt
  }
  let texte = {};
  if (/^[a-z]{2}$/.test(code) && code !== "de") {
    const pfad = `/sprachen/${code}.json`;
    try {
      const antwort = (await caches.match(pfad)) ?? (await fetch(pfad));
      if (antwort.ok) texte = await antwort.json();
    } catch {
      // dann Deutsch
    }
  }
  const t = (schluessel, werte = {}) =>
    (texte[schluessel] ?? REFERENZ[schluessel] ?? schluessel).replace(/\{(\w+)\}/g, (ganz, name) =>
      name in werte ? String(werte[name]) : ganz,
    );
  const uhrzeit = (ms) => new Date(ms).toLocaleTimeString(code, { hour: "2-digit", minute: "2-digit" });
  return { t, uhrzeit };
}

async function mitteilungZeigen(d) {
  const { t, uhrzeit } = await sprachLaden();
  // Ist die App gerade vorn, klingelt sie selbst. Die Mitteilung kommt trotzdem,
  // Safari entzieht sonst die Erlaubnis.
  const fenster = await self.clients.matchAll({ type: "window", includeUncontrolled: true });
  const imBlick = fenster.some((f) => f.visibilityState === "visible" && f.focused);
  const basis = { icon: "/icons/icon-192.png", lang: "de", data: d, silent: imBlick };

  switch (d.art) {
    case "anfrage":
      try {
        await self.navigator.setAppBadge?.(1);
      } catch {
        // Nicht jeder Browser kennt Zahlen am App-Symbol
      }
      return self.registration.showNotification(t("mitteilung.anfrage_titel"), {
        ...basis,
        body: t("mitteilung.anfrage_text"),
        tag: "anfrage",
        renotify: true,
        requireInteraction: true,
      });

    case "verpasst":
      // Ersetzt die Anfrage still. Kam die gar nicht an, meldet sie sich normal.
      return self.registration.showNotification(t("mitteilung.verpasst_titel"), {
        ...basis,
        body:
          typeof d.start === "number"
            ? t("mitteilung.verpasst_text", { uhrzeit: uhrzeit(d.start) })
            : t("mitteilung.verpasst_text_ohne_zeit"),
        tag: "anfrage",
        renotify: false,
      });

    case "test":
      return self.registration.showNotification(t("app.name"), {
        ...basis,
        silent: false,
        body: t("mitteilung.test_text"),
        tag: "test",
      });

    case "akku":
      return self.registration.showNotification(t("mitteilung.akku_titel"), {
        ...basis,
        silent: false,
        body: t("mitteilung.akku_text", { prozent: d.prozent ?? "?" }),
        tag: "akku",
      });

    default:
      return self.registration.showNotification(t("app.name"), { ...basis, body: t("mitteilung.sonstiges"), tag: "sonstiges" });
  }
}

self.addEventListener("push", (event) => {
  let daten = {};
  try {
    daten = event.data ? event.data.json() : {};
  } catch {
    daten = {};
  }
  event.waitUntil(mitteilungZeigen(daten));
});

// Der Browser hat das Abo erneuert. Der Hub erfährt es, sobald die App das nächste Mal verbindet.
self.addEventListener("pushsubscriptionchange", (event) => {
  const optionen = event.oldSubscription?.options;
  if (!optionen) return;
  event.waitUntil(self.registration.pushManager.subscribe(optionen).catch(() => {}));
});

self.addEventListener("notificationclick", (event) => {
  event.notification.close();
  event.waitUntil(
    (async () => {
      const fenster = await self.clients.matchAll({ type: "window", includeUncontrolled: true });
      for (const f of fenster) {
        if ("focus" in f) return f.focus();
      }
      return self.clients.openWindow("/");
    })(),
  );
});
