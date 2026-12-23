// Ohne Browser und ohne Netzwerk. Start mit node tests/digi-live.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";
import { setImmediate } from "node:timers/promises";
import { webcrypto } from "node:crypto";

const code = readFileSync(new URL("../src/server/web/digi/digi.js", import.meta.url), "utf8");
const daten = new Map(), anfragen = [];
const text = {};
const { Z, geaendert, bogenVon, abgleich } = runInNewContext(
  code.replace(/start\(\);\s*$/, "zeichne = () => {}; ({ Z, geaendert, bogenVon, abgleich });"), {
    crypto: webcrypto, AbortController, setTimeout, clearTimeout,
    localStorage: {
      getItem: k => daten.get(k) ?? null, setItem: (k, v) => daten.set(k, v),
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
assert.deepEqual(anfragen[0].body, { revision: 3, werte: [[0, 1]] });
assert.equal(text.textContent, "noch nicht bestätigt");
anfragen.shift().reject(new Error("offline"));
await setImmediate();
assert.equal(bogenVon(r).gesendet, 1);
const neu = abgleich();
anfragen.shift().antwort(Z.auftrag);
await setImmediate();
assert.equal(anfragen[0].body.revision, 3);
anfragen.shift().antwort({ revision: 3 });
await neu;
assert.equal(text.textContent, "am Rechner gesichert");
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
