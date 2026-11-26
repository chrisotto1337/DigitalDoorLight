// Prueft die Sprachdateien der App: jede Sprache hat alle Texte der Referenz,
// jeder Text, den App und Service Worker benutzen, existiert.
// Aufruf: node test/sprachen.mjs

import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";

const ordner = new URL("../public/", import.meta.url);
const lies = (pfad) => readFileSync(new URL(pfad, ordner), "utf8");
const json = (pfad) => JSON.parse(lies(pfad));

const ergebnisse = [];
function test(name, ablauf) {
  try {
    ablauf();
    ergebnisse.push(true);
    console.log(`  ok    ${name}`);
  } catch (e) {
    ergebnisse.push(false);
    console.log(`  FEHLER ${name}\n         ${e.message}`);
  }
}

console.log("Sprachen:");
const index = json("sprachen/index.json");
const referenz = json(`sprachen/${index.referenz}.json`);
const platzhalter = (text) => [...text.matchAll(/\{(\w+)\}/g)].map((m) => m[1]).sort();

test("Liste ist gueltig", () => {
  assert.ok(index.sprachen.some((s) => s.code === index.referenz));
  for (const s of index.sprachen) {
    assert.match(s.code, /^[a-z]{2}$/);
    assert.ok(s.name);
    assert.ok(existsSync(new URL(`sprachen/${s.code}.json`, ordner)), `${s.code}.json fehlt`);
  }
});

for (const { code } of index.sprachen) {
  test(`${code}: alle Texte da, gleiche Platzhalter`, () => {
    const texte = json(`sprachen/${code}.json`);
    const fehlt = Object.keys(referenz).filter((k) => !(k in texte));
    const zuviel = Object.keys(texte).filter((k) => !(k in referenz));
    assert.deepEqual(fehlt, [], `fehlt: ${fehlt.join(", ")}`);
    assert.deepEqual(zuviel, [], `unbekannt: ${zuviel.join(", ")}`);
    for (const [k, v] of Object.entries(texte)) {
      assert.ok(typeof v === "string" && v.length > 0, `${k} ist leer`);
      assert.deepEqual(platzhalter(v), platzhalter(referenz[k]), `${k}: Platzhalter weichen ab`);
    }
  });
}

test("jeder benutzte Text existiert", () => {
  const html = lies("index.html");
  // Ohne Kommentarzeilen, dort stehen Beispiele
  const js = (lies("app.js") + lies("i18n.js") + lies("sw.js")).replace(/^\s*\/\/.*$/gm, "");
  const benutzt = new Set([
    ...[...html.matchAll(/data-t(?:-aria-label)?="([^"]+)"/g)].map((m) => m[1]),
    ...[...js.matchAll(/\bt\(\s*"([a-z_.]+)"/g)].map((m) => m[1]),
    ...[...js.matchAll(/\? "([a-z]+\.[a-z_.]+)" : "([a-z]+\.[a-z_.]+)"/g)].flatMap((m) => [m[1], m[2]]),
  ]);
  for (const farbe of ["gruen", "gelb", "rot"]) benutzt.add(`farbe.${farbe}`);
  const fehlt = [...benutzt].filter((k) => !(k in referenz) && !(`${k}_other` in referenz));
  assert.deepEqual(fehlt, [], `fehlt in ${index.referenz}.json: ${fehlt.join(", ")}`);
  assert.ok(benutzt.size > 60, `nur ${benutzt.size} Texte gefunden, Muster pruefen`);
});

test("Service Worker hat die Sprachdateien im Cache", () => {
  const sw = lies("sw.js");
  for (const { code } of index.sprachen) assert.ok(sw.includes(`"/sprachen/${code}.json"`), code);
});

const fehler = ergebnisse.filter((ok) => !ok).length;
console.log(`\n${ergebnisse.length - fehler} von ${ergebnisse.length} Tests bestanden.`);
process.exit(fehler === 0 ? 0 : 1);
