// Texte der Digi-App (mobil/gemeinsam/wertung.json) gegen die Seite /digi:
// deutsch und englisch vollständig, gleiche Platzhalter, gemeinsame Texte gleich.
// Start mit node tests/app-texte.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

const lies = (pfad) => readFileSync(new URL("../" + pfad, import.meta.url), "utf8");
const marken = (x) => (x.match(/\{\d\}/g) || []).sort().join();

const seite = runInNewContext("(" + lies("src/server/web/digi/digi.js").match(/const TEXTE = (\{[\s\S]*?\n\});/)[1] + ")");
const app = JSON.parse(lies("mobil/gemeinsam/wertung.json"));

// Den deutschen Wortlaut einer Ablehnung (f_…) schickt der Rechner, die Seite hält es ebenso.
const nurEnglisch = Object.keys(app.en).filter((k) => !(k in app.de));
for (const k of nurEnglisch) assert.ok(k.startsWith("f_") && !(k in seite.de), "deutsch fehlt: " + k);
for (const k of Object.keys(seite.en)) if (k.startsWith("f_")) assert.ok(k in app.en, "Ablehnung fehlt: " + k);
const eigener = ["wartenHinweis", "nochNichtUebertragenHinweis"]; // „Seite“ statt „Anzeige“ und „nicht schließen“: Die App ist keine
const abweichend = [];
let gemeinsam = 0;
for (const [k, en] of Object.entries(app.en)) {
  assert.ok(en, k);
  if (k in app.de) assert.ok(app.de[k] && marken(en) === marken(app.de[k]), k);
  if (!(k in seite.en)) continue;
  gemeinsam++;
  if (eigener.includes(k)) continue;
  for (const s of ["de", "en"]) if (app[s][k] !== seite[s][k]) abweichend.push(`${s}.${k}: App „${app[s][k]}“, Seite „${seite[s][k]}“`);
}
assert.ok(gemeinsam > 50, "Schlüssel passen nicht zusammen");
assert.deepEqual(abweichend, []);
console.log(gemeinsam + " gemeinsame Texte gleich, " + (Object.keys(app.en).length - gemeinsam) + " nur in der App");
