// Ohne Browser und ohne Netzwerk. Start mit node tests/digi-live.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";
import { setImmediate } from "node:timers/promises";
import { webcrypto } from "node:crypto";

const code = readFileSync(new URL("../src/server/web/digi/digi.js", import.meta.url), "utf8");
const daten = new Map(), anfragen = [];
const text = {};
const { Z, geaendert, bogenVon, abgleich, TEXTE, uebernimmAlteBoegen, speichereBogen, pruefeRueckkehr, haeltFest, window } = runInNewContext(
  code.replace(/start\(\);\s*$/, "zeichne = () => {}; ({ Z, geaendert, bogenVon, abgleich, TEXTE, uebernimmAlteBoegen, speichereBogen, pruefeRueckkehr, haeltFest, window });"), {
    window: {}, crypto: webcrypto, AbortController, setTimeout, clearTimeout,
    localStorage: {
      getItem: k => daten.get(k) ?? null, setItem: (k, v) => daten.set(k, v), removeItem: k => daten.delete(k),
      get length() { return daten.size; }, key: i => [...daten.keys()][i],
    },
    document: { getElementById: () => ({ classList: { toggle() {} }, querySelector: () => text }) },
    fetch: (url, opts) => new Promise((resolve, reject) => anfragen.push({
      url, body: opts.body && JSON.parse(opts.body), reject,
      antwort: json => resolve({ status: 200, json: async () => json }),
    })),
  });
const r = { freigabe: "abc", passt: true, taenze: [{}], startnummern: [1, 2] };
Object.assign(Z, { wr: { id: 1 }, sitzung: "test", aktiv: r.freigabe, auftrag: { runden: [r] } });
function tippe(i) {
  const b = bogenVon(r);
  b.werte[0][i] ^= 1;
  geaendert(r, b);
}
tippe(0);
assert.equal(anfragen[0].url, "/api/digi/v1/runde/abc/entwurf");
tippe(1);
tippe(0);
assert.equal(anfragen.length, 1);
anfragen.shift().antwort({ revision: 1 });
await setImmediate();
assert.deepEqual(anfragen[0].body, { revision: 3, werte: [[0, 1]], werte2: [], verworfen: 0 });
assert.equal(text.textContent, "↻ sendet");
anfragen.shift().reject(new Error("offline"));
await setImmediate();
assert.equal(bogenVon(r).gesendet, 1);
const neu = abgleich();
anfragen.shift().antwort(Z.auftrag);
await setImmediate();
assert.equal(anfragen[0].body.revision, 3);
anfragen.shift().antwort({ revision: 3 });
await neu;
assert.equal(text.textContent, "✓ gesichert");
assert.equal(bogenVon(r).gesendet, 3);
// Turnierrechner neu gestartet, die letzte Quittung (Rev. 3) lag noch nicht
// auf Platte: der Server kennt nur Rev. 2, das Gerät sendet Rev. 3 erneut.
const nachNeustart = abgleich();
anfragen.shift().antwort({ ...Z.auftrag, runden: [{ ...r, bogen: { revision: 2, werte: [[1, 0]], abgesendet: false } }] });
await setImmediate();
assert.equal(anfragen[0].body.revision, 3);
assert.deepEqual(anfragen[0].body.werte, [[0, 1]]);
anfragen.shift().antwort({ revision: 3 });
await nachNeustart;
assert.equal(bogenVon(r).gesendet, 3);
console.log("Digi-Liveübertragung bestanden");

// Neu freigegeben mit anderen Paaren: Hinweis. Liegt der Bogen von einem früheren Turnier da, bleibt es still.
for (const [tag, hinweis] of [["heute", "nichtUebertragen"], ["frueher", undefined]]) {
  const runde = nr => ({ passt: true, turnierId: 1, runde: 0, taenze: ["SW"], startnummern: nr });
  daten.clear(); Z.hinweise = {};
  Z.auftrag = { veranstaltungskennung: tag, runden: [] };
  speichereBogen({ ...runde([1, 2]), freigabe: "alt" }, { werte: [[1, 0]], revision: 2, gesendet: 2, abgesendet: true });
  Z.auftrag = { veranstaltungskennung: "heute", runden: [{ ...runde([3, 4]), freigabe: "neu" }] };
  uebernimmAlteBoegen();
  assert.equal(Z.hinweise.neu, hinweis, tag);
  assert.equal(daten.size, 0, tag);
}

// Rundenende in der App: erst wenn der Turnierrechner die Runde fertig meldet,
// nichts mehr ungesendet ist und in dieser Sitzung abgesendet wurde.
{
  const zuApp = [];
  window.TanzturnierApp = { zurStartseite: x => zuApp.push(x) };
  const tanz = (freigabe, nr, rundeFertig) => ({ freigabe, passt: true, turnierId: 5, runde: 0, tanz: nr, rundeFertig, art: "ajs",
    ajs: {}, taenze: [{ name: "T" + nr }], startnummern: [1] });
  const stelle = (...runden) => { Z.auftrag = { runden }; pruefeRueckkehr(); return Z.rueckkehr > 0; };
  daten.clear();
  Object.assign(Z, { wr: { id: 1 }, sitzung: "s1", gesendeteRunde: null, rueckkehr: 0, aktiv: null });
  assert.equal(stelle(tanz("a", 0, true)), false, "früher abgesendet, nicht in dieser Sitzung");
  Z.gesendeteRunde = { turnierId: 5, runde: 0, freigabe: "a" };
  assert.equal(stelle(tanz("a", 0, false)), false, "erster Tanz einer AJS-Runde");
  const letzter = tanz("b", 1, true);
  speichereBogen(letzter, { werte: [[500]], werte2: [], revision: 2, gesendet: 1, abgesendet: false, ausstehend: true });
  assert.equal(stelle(tanz("a", 0, true), letzter), false, "Quittung fehlt noch");
  assert.equal(haeltFest(), true);
  speichereBogen(letzter, { werte: [[500]], werte2: [], revision: 2, gesendet: 2, abgesendet: true });
  assert.equal(stelle(tanz("a", 0, true), letzter), true);
  assert.equal(stelle(tanz("a", 0, false), tanz("b", 1, false)), false, "zur Korrektur geöffnet");
  // Eine Freigabe, die es nicht mehr gibt, hält niemanden fest.
  speichereBogen(tanz("weg", 0, false), { werte: [[1]], revision: 3, gesendet: 1, ausstehend: true });
  assert.equal(stelle(letzter), true);
  Z.rueckkehr = 1; // abgelaufen
  pruefeRueckkehr();
  const ab = anfragen.pop();
  assert.equal(ab.url, "/api/digi/v1/abmelden");
  ab.reject(new Error("offline"));
  await setImmediate();
  assert.equal(Z.sitzung, null);
  assert.equal(daten.has("tz-digi-bogen:1:weg"), true, "nichts gelöscht");
  delete window.TanzturnierApp;
  Object.assign(Z, { sitzung: "s2", gesendeteRunde: { turnierId: 5, runde: 0, freigabe: "b" } });
  assert.equal(stelle(letzter), false, "im Browser bleibt die Seite stehen");
}
console.log("Rundenende bestanden");

// Sprachen: gleiche Schlüssel (f_… = Meldungen des Turnierrechners, die er
// deutsch selbst schickt), gleiche Platzhalter, jeder benutzte Schlüssel da.
const marken = x => (x.match(/\{\d\}/g) || []).sort().join();
for (const [k, x] of Object.entries(TEXTE.de)) {
  assert.ok(TEXTE.en[k], "englischer Text fehlt: " + k);
  assert.equal(marken(TEXTE.en[k]), marken(x), k);
}
for (const k of Object.keys(TEXTE.en)) assert.ok(TEXTE.de[k] || k.startsWith("f_"), "deutscher Text fehlt: " + k);
for (const [, k] of code.matchAll(/\bt\("(\w+)"/g)) assert.ok(TEXTE.de[k], "unbekannter Schlüssel: " + k);

// Vor der Anmeldung gilt die Grundsprache der Veranstaltung, danach die des
// Wertungsrichters. Eine Wahl am Gerät hält, bis sich ihre Grundlage ändert.
function seite(ablage = {}) {
  const lager = new Map(Object.entries(ablage).map(([k, v]) => [k, JSON.stringify(v)]));
  return runInNewContext(code.replace(/start\(\);\s*$/,
    "wendeSpracheAn = () => {}; ({ Z, setzeSprachwahl, sprachlage, sprache: () => { bestimmeSprache(); return sprache; } });"), {
    crypto: webcrypto, document: {},
    localStorage: { getItem: k => lager.get(k) ?? null, setItem: (k, v) => lager.set(k, v), removeItem: k => lager.delete(k) },
  });
}
{
  const s = seite();
  assert.equal(s.sprache(), "de");
  s.Z.grundsprache = "en"; // WDSF-Turnier
  assert.equal(s.sprache(), "en");
  s.Z.sitzung = "x"; s.Z.wr = { id: 4, sprache: "de" };
  assert.equal(s.sprache(), "de");
  s.setzeSprachwahl({ fuer: s.sprachlage().fuer, sprache: "en" });
  assert.equal(s.sprache(), "en", "Wahl am Gerät gilt");
  s.Z.wr = { id: 5, sprache: "de" };
  assert.equal(s.sprache(), "de", "Wahl gilt nicht für den nächsten Wertungsrichter");
  s.Z.sitzung = null; // abgemeldet
  assert.equal(s.sprache(), "en");
  s.Z.verdraengt = true;
  assert.equal(s.sprache(), "de", "Hinweis in der Sprache des Wertungsrichters");
  const neu = seite({ "tz-digi-grundsprache": "en" });
  assert.equal(neu.sprache(), "en", "zuletzt bekannte Grundsprache ohne Verbindung");
}
