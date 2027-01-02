// Tablet der Turnierleitung (app.js) ohne Browser: nachgebautes Nötigste an DOM, fetch und WebSocket.
// Start mit node tests/leitung-tablet.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";
import { setImmediate } from "node:timers/promises";

const code = readFileSync(new URL("../src/server/web/app.js", import.meta.url), "utf8");

class Knoten {
  constructor(tag) { this.tag = tag; this.children = []; this.className = ""; this.text = ""; this.style = {}; this.classList = { add() {}, remove() {}, toggle() {}, contains: () => false }; }
  get textContent() { return this.text + this.children.map((k) => (typeof k === "string" ? k : k.textContent)).join(""); }
  set textContent(t) { this.text = String(t); this.children = []; }
  get firstChild() { return this.children[0] || null; }
  appendChild(k) { this.children.push(k); k.parentNode = this; return k; }
  append(...k) { this.children.push(...k); }
  insertBefore(k, vor) { const i = this.children.indexOf(vor); this.children.splice(i < 0 ? this.children.length : i, 0, k); k.parentNode = this; return k; }
  removeChild(k) { this.children.splice(this.children.indexOf(k), 1); k.parentNode = null; }
  setAttribute() {}
  addEventListener() {}
  querySelector() { return null; }
  querySelectorAll() { return []; }
  focus() {}
  alle() { return [this, ...this.children.filter((k) => k instanceof Knoten).flatMap((k) => k.alle())]; }
}

const wurzel = new Knoten("div"), status = new Knoten("div"), body = new Knoten("body");
body.className = "seite-tablet";
status.hidden = true;
const speicher = new Map([["tz-leitung-sitzung", '"test"']]);
const location = { hash: "#a=turnier&t=1&r=vorstellung", pathname: "/tablet", search: "", hostname: "rechner", href: "http://rechner/tablet" };
const uhr = { jetzt: 1000 };
class Zeit extends Date { static now() { return uhr.jetzt; } }
const takte = [], sockets = [], abrufe = [];
let erreichbar = true;
const antworten = []; // [Muster der Adresse, Antwort], sonst eine leere
const runden = [{ index: 0, name: "Vorrunde", stand: "ausgewertet", laufend: false }, { index: 1, name: "Endrunde", stand: "offen", laufend: true }];

const seite = {
  console, URL, URLSearchParams, AbortSignal, Date: Zeit, location,
  window: { scrollY: 0, scrollTo() {} },
  history: { replaceState: (a, b, u) => { location.hash = u.includes("#") ? u.slice(u.indexOf("#")) : ""; } },
  localStorage: { getItem: (k) => speicher.get(k) ?? null, setItem: (k, v) => speicher.set(k, v), removeItem: (k) => speicher.delete(k) },
  document: {
    body, documentElement: {}, title: "", createElement: (t) => new Knoten(t), addEventListener() {},
    getElementById: (id) => (id === "wurzel" ? wurzel : status), querySelector: () => null, querySelectorAll: () => [],
  },
  setTimeout: () => 0, clearTimeout() {}, setInterval: (f) => takte.push(f), clearInterval() {},
  WebSocket: class { constructor() { sockets.push(this); } close() { this.zu = true; } },
  fetch: async (url, opt) => {
    abrufe.push({ url, opt });
    if (!erreichbar) throw new Error("offline");
    const json = url.startsWith("/api/info") ? { sprache: "de", websocketPort: 1 }
      : /turnier\/1(\?|$)/.test(url) ? { titel: "Turnier", runden, reiter: {} }
        : antworten.find(([muster]) => muster.test(url))?.[1] ?? { runde: Number((url.match(/runde=(\d)/) || [0, 1])[1]), zeilen: [], taenze: [] };
    return { ok: true, status: 200, json: async () => json };
  },
};
runInNewContext(code, seite);
const ruhe = async () => { for (let i = 0; i < 20; i++) await setImmediate(); };
const knopf = (text) => wurzel.alle().find((k) => k.tag === "button" && k.textContent.startsWith(text));
await ruhe();

// MT3-6: Wer die Vorrunde antippt, bleibt nicht über den Reiterwechsel auf ihr stehen.
knopf("Vorrunde").onclick();
await ruhe();
assert.match(location.hash, /n=0/);
assert.match(wurzel.textContent, /Nicht die laufende Runde/, "MT3-6: Hinweis auf frühere Runde");
knopf("Auslosung").onclick();
await ruhe();
assert.doesNotMatch(location.hash, /n=/, "MT3-6: Reiterwechsel vergisst die Runde");
knopf("Vorrunde").onclick();
await ruhe();
knopf("Endrunde").onclick();
await ruhe();
assert.doesNotMatch(location.hash, /n=/, "MT3-6: die laufende Runde wird nicht festgehalten");

// R2-MT-13: Abfragen haben eine Zeitgrenze; ohne Verbindung steht dabei, von wann der Stand ist.
assert.ok(abrufe.filter((a) => a.url.startsWith("/api/leitung/")).every((a) => a.opt.signal), "R2-MT-13: Abfrage ohne Zeitgrenze");
erreichbar = false;
knopf("Wertung").onclick();
await ruhe();
assert.match(wurzel.textContent, /Angezeigt ist der Stand von \d\d:\d\d Uhr/, "R2-MT-13: Alter des Stands fehlt");
erreichbar = true;

// R4-MT-2: Das Land steht überall beim Verein. R4-MT-5: Die Tänze kommen einzeln, damit sie übersetzt sind.
{
  const paar = (nr, mehr) => ({ startnummer: nr, name: "Paar " + nr, verein: "TC Beispiel", land: "HATV", ...mehr });
  const stichrunden = [{ rundenname: "Stichrunde", taenze: ["Tango"], zeilen: [paar(5)] }];
  antworten.push([/vorstellung/, { runde: 1, tanzfolge: ["Langsamer Walzer", "Quickstep"], zeilen: [paar(1)] }],
    [/auslosung/, { runde: 1, tanzfolge: ["Langsamer Walzer", "Quickstep"], taenze: [] }],
    [/starter/, { zeilen: [paar(1, { anwesenheit: "offen" })] }],
    [/zwischenstand/, { runde: 0, entschieden: true, stichrunden, qualifiziert: [], ausgeschieden: [paar(1, { platz: "7." })] }],
    [/ergebnis/, { abgeschlossen: true, zeilen: [paar(1, { platz: "1." }), paar(2, { platz: "2." })], siegerehrung: [1] }]);
  const land = () => (wurzel.textContent.match(/TC Beispiel · HATV/g) || []).length;
  for (const [reiter, mindestens] of [["Starter", 1], ["Zwischenstand", 2], ["Ergebnis", 2]]) {
    knopf(reiter).onclick();
    await ruhe();
    assert.ok(land() >= mindestens, "R4-MT-2: Land fehlt bei " + reiter);
    assert.equal((wurzel.textContent.match(/TC Beispiel(?! · HATV)/g) || []).length, 0, "R4-MT-2: Verein ohne Land bei " + reiter);
  }
  for (const reiter of ["Vorstellung", "Auslosung"]) {
    knopf(reiter).onclick();
    await ruhe();
    assert.match(wurzel.textContent, /Tänze: Langsamer Walzer, Quickstep/, "R4-MT-5: " + reiter);
  }
  antworten.length = 0;
}

// MT3-2: Bleibt das Lebenszeichen aus, meldet sich die Seite und verbindet neu.
const ws = sockets[0];
ws.onopen();
ws.onmessage({ data: '{"ereignis":"puls"}' });
await ruhe();
assert.equal(status.hidden, true);
uhr.jetzt += 60000;
for (const f of takte) f();
await ruhe();
assert.equal(status.hidden, false, "MT3-2: kein Hinweis trotz ausbleibendem Lebenszeichen");
assert.equal(sockets.length, 2, "MT3-2: nicht neu verbunden");
// R4-DTV-2: Vor dem Start einer Meisterschaft schickt der Server 0; die Seite zeigt dann keine Nummer.
const nummern = seite.startTabelle({}, [0, 7].map((startnummer) => ({ startnummer, partner: {}, partnerin: {} }))).children.slice(1).map((z) => z.children[0].textContent);
assert.deepEqual(nummern, ["", "7"], "R4-DTV-2: Startliste zeigt eine verdeckte Nummer");
console.log("Tablet der Turnierleitung: in Ordnung");
