// Englische Texte von Übersicht, Monitor, Tablet (app.js) und Digi-Verwaltung
// (verwaltung.js): jeder benutzte Text übersetzt, gleiche Platzhalter, kein
// deutscher Text an T() vorbei. Ohne Browser. Start mit node tests/webseiten-sprache.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

const lies = (pfad) => readFileSync(new URL("../src/server/web/" + pfad, import.meta.url), "utf8");
const marken = (x) => (x.match(/\{\d\}/g) || []).sort().join();

function pruefe(pfad, seiten) {
  const code = lies(pfad);
  const tabelle = code.match(/const EN = (\{[\s\S]*?\n\});/)[1];
  const EN = runInNewContext("(" + tabelle + ")");
  const rest = code.replace(tabelle, "");
  for (const [de, en] of Object.entries(EN)) {
    assert.ok(en, de);
    assert.equal(marken(en), marken(de), de);
    // Kein Eintrag für einen Text, den es nicht mehr gibt.
    assert.ok(rest.includes('"' + de + '"') || seiten.some((s) => lies(s).includes(de)), pfad + ": unbenutzt: " + de);
  }
  for (const [, de] of rest.matchAll(/\bT\("([^"]*)"/g)) assert.ok(EN[de], pfad + ": englischer Text fehlt: " + de);
  // Sichtbare Texte stehen in el(…, "…") oder knopf("…").
  for (const [, de] of rest.matchAll(/\b(?:el\("\w+", "[^"]*", |knopf\()"([^"]*[A-Za-zÄÖÜäöü]{3}[^"]*)"/g))
    assert.fail(pfad + ": Text ohne T(): " + de);
  for (const s of seiten)
    for (const [, text] of lies(s).matchAll(/>([^<>]*[A-Za-zÄÖÜäöü]{2}[^<>]*)</g))
      assert.ok(EN[text.trim()], s + ": englischer Text fehlt: " + text);
  // Spaltenköpfe und Reiter laufen als Liste durch T().
  for (const liste of ["Punkte", "Summe", "Anwesenheit", "Vorstellung"].filter((x) => rest.includes('"' + x + '"')))
    assert.ok(EN[liste], pfad + ": " + liste);
}
pruefe("app.js", ["index.html", "monitor.html", "tablet.html"]);
pruefe("digi/verwaltung.js", ["digi/verwaltung.html"]);
console.log("Sprachen der Webseiten vollständig");

// Bedienseite der Videoausgabe: Texte in data-t, data-p und t('…').
{
  const code = readFileSync(new URL("../src/app/web/bedienen.html", import.meta.url), "utf8");
  const tabelle = code.match(/const EN = (\{[\s\S]*?\n\});/)[1];
  const EN = runInNewContext("(" + tabelle + ")");
  const rest = code.replace(tabelle, "");
  for (const [, de] of rest.matchAll(/data-[tp]="([^"]+)"/g)) assert.ok(EN[de], "bedienen.html: englischer Text fehlt: " + de);
  for (const [, de] of rest.matchAll(/\bt\('([^']+)'\)/g)) assert.ok(EN[de], "bedienen.html: englischer Text fehlt: " + de);
  for (const de of Object.keys(EN)) assert.ok(rest.includes('"' + de + '"') || rest.includes("'" + de + "'"), "bedienen.html: unbenutzt: " + de);
}
