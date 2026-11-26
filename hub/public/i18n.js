// Sprachen der App. Texte stehen in /sprachen/<kuerzel>.json, die Liste in
// /sprachen/index.json. Fehlt ein Text, gilt der aus der Referenzsprache (Deutsch).
//
// Im HTML:
//   data-t="schluessel"             setzt den Text des Elements
//   data-t-aria-label="schluessel"  setzt aria-label
// Im JavaScript: t("schluessel", { name: wert }) ersetzt {name}.
// Mehrzahl: t("anfrage.rest", { n: 5 }) nimmt "anfrage.rest_one" oder "anfrage.rest_other".

const SPEICHER = "tuerampel.sprache";
// Der Service Worker liest die Sprache hier, er kommt an localStorage nicht heran.
export const EINSTELLUNGS_CACHE = "tuerampel-einstellungen";
export const SPRACHE_ADRESSE = "/__einstellungen/sprache";

let liste = [];
let referenz = "de";
let aktuell = "de";
let texte = {};
let reserve = {};
let mehrzahl = new Intl.PluralRules("de");

async function ladeJson(pfad) {
  const r = await fetch(pfad);
  if (!r.ok) throw new Error(`${pfad}: ${r.status}`);
  return r.json();
}

function gespeichert() {
  try {
    return localStorage.getItem(SPEICHER);
  } catch {
    return null;
  }
}

// Erste passende Sprache des Geräts, sonst Englisch, sonst die Referenz.
function geraeteSprache() {
  const vorhanden = new Set(liste.map((s) => s.code));
  for (const tag of navigator.languages ?? [navigator.language]) {
    const code = String(tag).slice(0, 2).toLowerCase();
    if (vorhanden.has(code)) return code;
  }
  return vorhanden.has("en") ? "en" : referenz;
}

export function sprachen() {
  return liste;
}

export function sprache() {
  return aktuell;
}

export async function laden() {
  const index = await ladeJson("/sprachen/index.json");
  liste = index.sprachen;
  referenz = index.referenz;
  reserve = await ladeJson(`/sprachen/${referenz}.json`);
  const wunsch = gespeichert();
  await waehlen(liste.some((s) => s.code === wunsch) ? wunsch : geraeteSprache(), false);
}

// merken: false beim Start, damit eine neue Gerätesprache später noch greift
export async function waehlen(code, merken = true) {
  texte = code === referenz ? reserve : await ladeJson(`/sprachen/${code}.json`);
  aktuell = code;
  mehrzahl = new Intl.PluralRules(code);
  document.documentElement.lang = code;
  if (merken) {
    try {
      localStorage.setItem(SPEICHER, code);
    } catch {
      // privater Modus
    }
  }
  try {
    const cache = await caches.open(EINSTELLUNGS_CACHE);
    await cache.put(SPRACHE_ADRESSE, new Response(code));
  } catch {
    // ohne Cache-Speicher kommen Mitteilungen in der Referenzsprache
  }
  anwenden();
}

export function t(schluessel, werte = {}) {
  let text;
  if (typeof werte.n === "number") {
    const form = `${schluessel}_${mehrzahl.select(werte.n)}`;
    text = texte[form] ?? reserve[form] ?? texte[`${schluessel}_other`] ?? reserve[`${schluessel}_other`];
  }
  text ??= texte[schluessel] ?? reserve[schluessel] ?? schluessel;
  return text.replace(/\{(\w+)\}/g, (ganz, name) => (name in werte ? String(werte[name]) : ganz));
}

export function anwenden(wurzel = document) {
  for (const el of wurzel.querySelectorAll("[data-t]")) {
    el.textContent = t(el.dataset.t);
  }
  for (const el of wurzel.querySelectorAll("[data-t-aria-label]")) {
    el.setAttribute("aria-label", t(el.dataset.tAriaLabel));
  }
  document.title = t("app.name");
  document.querySelector('meta[name="description"]')?.setAttribute("content", t("app.beschreibung"));
}

// Uhrzeit im Format der gewählten Sprache
export function uhrzeit(ms) {
  return new Date(ms).toLocaleTimeString(aktuell, { hour: "2-digit", minute: "2-digit" });
}
