// Ohne Browser und ohne Netzwerk. Start mit node tests/digi-live.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";
import { setImmediate } from "node:timers/promises";
import { webcrypto } from "node:crypto";

const code = readFileSync(new URL("../src/server/web/digi/digi.js", import.meta.url), "utf8");
const daten = new Map(), anfragen = [];
const text = {};
const { Z, geaendert, bogenVon, abgleich, TEXTE, uebernimmAlteBoegen, speichereBogen, pruefeRueckkehr, haeltFest, waehleRunde, folgeVorgabe, naechsteRunde, anmelden, window } = runInNewContext(
  code.replace(/start\(\);\s*$/, "zeichne = () => {}; ({ Z, geaendert, bogenVon, abgleich, TEXTE, uebernimmAlteBoegen, speichereBogen, pruefeRueckkehr, haeltFest, waehleRunde, folgeVorgabe, naechsteRunde, anmelden, window });"), {
    window: {}, crypto: webcrypto, AbortController, setTimeout, clearTimeout, performance,
    localStorage: {
      getItem: k => daten.get(k) ?? null, setItem: (k, v) => daten.set(k, v), removeItem: k => daten.delete(k),
      get length() { return daten.size; }, key: i => [...daten.keys()][i],
    },
    document: { getElementById: () => ({ classList: { toggle() {} }, querySelector: () => text }) },
    fetch: (url, opts) => new Promise((resolve, reject) => anfragen.push({
      url, kopf: opts.headers, body: opts.body && JSON.parse(opts.body), reject,
      antwort: (json, status = 200) => resolve({ status, json: async () => json }),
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
assert.deepEqual(anfragen[0].body, { revision: 3, werte: [[0, 1]], werte2: [], verworfen: 0, fest: [] });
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

// Runde am Turnierrechner geändert, noch nicht neu freigegeben: ohne Tänze. Das Gerät fragt weiter ab und nimmt die neue Freigabe an.
for (const runden of [[{ freigabe: "abc", passt: false, turnierId: 1, runde: 0, startnummern: [1, 2] }], [{ ...r, freigabe: "def" }]]) {
  const lauf = abgleich();
  anfragen.shift().antwort({ ...Z.auftrag, runden });
  await lauf;
  assert.equal(Z.auftrag.runden[0].freigabe, runden[0].freigabe);
}
Z.auftrag = { runden: [r] };
Z.aktiv = r.freigabe;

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

// Ein Tanz fällt weg, während das Gerät getrennt war: Die Eingaben der übrigen bleiben und gehen hinaus, zu bestätigen ist neu.
{
  const runde = (freigabe, ...namen) => ({ freigabe, passt: true, turnierId: 1, runde: 0, art: "kreuze", startnummern: [1, 2], taenze: namen.map((name) => ({ name })) });
  const alt = { werte: [[1, 0], [0, 1], [1, 1]], revision: 7, gesendet: 3, ausstehend: true, abgesendet: false, fest: [4, 4, 4], unterschrift: [[1, 2]], merk: { "0:1": 2, "2:2": 3 } };
  const lege = (mehr) => {
    daten.clear(); Z.hinweise = {};
    Z.auftrag = { veranstaltungskennung: "heute", runden: [] };
    speichereBogen(runde("alt", "SB", "CC", "RB"), structuredClone({ ...alt, ...mehr }));
  };
  for (const bogen of [null, { revision: 4, werte: [[0, 0], [1, 0]], abgesendet: false }]) {
    lege();
    const neu = { ...runde("neu", "SB", "RB"), bogen };
    Z.auftrag.runden = [neu];
    uebernimmAlteBoegen();
    const b = JSON.parse(JSON.stringify(bogenVon(neu)));
    assert.deepEqual(b.werte, [[1, 0], [1, 1]]);
    assert.deepEqual([b.fest, b.unterschrift, b.ausstehend, b.abgesendet], [[], [], false, false]);
    assert.ok(b.revision > b.gesendet && b.revision > (bogen ? bogen.revision : 0));
    assert.deepEqual(b.merk, { "0:1": 2, "1:2": 3 });
    assert.equal(Z.hinweise.neu, "taenzeGeaendert");
    assert.equal(daten.size, 1);
  }
  // Ein anderes Gerät hat weitergewertet, oder die Paare sind andere: wie bisher neu werten.
  for (const mehr of [{ bogen: { revision: 9, werte: [[0, 0], [1, 0]], eigen: false } }, { startnummern: [1, 3], bogen: null }]) {
    lege();
    Z.auftrag.runden = [{ ...runde("neu", "SB", "RB"), ...mehr }];
    uebernimmAlteBoegen();
    assert.equal(Z.hinweise.neu, "nichtUebertragen");
  }
  daten.clear(); Z.hinweise = {};
}

// Regeln der Wertung: dieselben Fälle wie in den Apps (mobil/).
{
  const f = runInNewContext(code.replace(/start\(\);\s*$/,
    "sprache = \"de\"; ({ Z, maengel, abweichungen, kreuzhinweise, absendefrage, punktsummen, punkteOffen, punktvorschlag, punktmaengel, uebernimmPunkte, merkpunkte, merkeWeiter, uebernimmMerk, auffuellbar, kreuzStand, platzStand, platzAussage, istFest, offenerTanz, ajsHeat, ajsOffen, ajsBekannt, ajsTeile, ajsUnklar, ajsWaehle, ajsBelegt, ajsAusreisser, wechsleLift, wechsleKreuz, heats, unterschriftGueltig, wdsfSumme, wdsfText, wdsfPruefsumme })"), {
    crypto: webcrypto, document: {}, localStorage: { getItem: () => null, setItem() {}, removeItem() {}, length: 0, key: () => null },
  });
  const pruefe = {
    pruefsumme: (x) => f.wdsfSumme(x.runde, x.bogen),
    pruefsummeAjs: (x) => f.wdsfPruefsumme(x.runden.map((r, i) => [r.taenze[0].nameEn, f.wdsfText(r, x.boegen[i], 0)])),
    kreuzStand: (x) => { const { n, v, ok } = f.kreuzStand(x.runde, x.bogen.werte[x.tanz]); return { n, v, ok }; },
    platzStand: (x) => { const { letzte, letzter, lifts, ...stand } = f.platzStand(x.runde, x.bogen.werte[x.tanz], x.tanz, x.bogen); return stand; },
    platzAussage: (x) => f.platzAussage(f.platzStand(x.runde, x.bogen.werte[x.tanz], x.tanz, x.bogen)),
    fest: (x) => x.runde.taenze.map((_, i) => f.istFest(x.runde, x.bogen, i)),
    offenerTanz: (x) => f.offenerTanz(x.runde, x.bogen, x.ab),
    ajsHeat: (x) => f.ajsHeat(x.runde, x.bogen),
    ajsOffen: (x) => f.ajsOffen(x.runde, x.bogen, f.heats(x.runde, 0)[x.heat]).map((o) => [o.nr, o.k + 1]),
    kreuz: (x) => { const b = f.wechsleKreuz(x.runde, x.bogen, 0, x.nr); return [b.werte[0], b.lifts || []]; },
    lift: (x) => { const b = f.wechsleLift(x.runde, x.bogen, 0, x.nr); return [b.werte[0], b.lifts || []]; },
    ajsBekannt: (x) => f.ajsBekannt(x.runde),
    ajsTeile: (x) => f.ajsTeile(x.runde.ajs),
    ajsUnklar: (x) => f.ajsUnklar(x.runde, x.bogen).map((u) => [u.k + 1, u.wert, u.nummern, u.waehlen]),
    ajsWaehle: (x) => { const b = f.ajsWaehle(x.runde, x.bogen, f.ajsUnklar(x.runde, x.bogen)[0], x.nummern); return [b.werte, b.werte2]; },
    ajsBelegt: (x) => f.ajsBelegt(x.runde, x.bogen, { nr: x.nr, k: x.spalte - 1 }, x.wert),
    ajsAusreisser: (x) => f.ajsAusreisser(x.runde, x.bogen).map((o) => [o.nr, o.k + 1]),
    unterschrift: (x) => f.unterschriftGueltig(x.striche),
    punktsummen: (x) => f.punktsummen(x.runde, x.bogen),
    punkteOffen: (x) => f.punkteOffen(x.runde, x.bogen).map((o) => [o.nr, o.gebiet]),
    punktvorschlag: (x) => f.punktvorschlag(x.runde, x.bogen),
    punktmaengel: (x) => f.punktmaengel(x.runde, x.bogen),
    abweichungen: (x) => f.abweichungen(x.runde, x.bogen),
    maengel: (x) => f.maengel(x.runde, x.bogen),
    kreuzhinweise: (x) => f.kreuzhinweise(x.runde, x.bogen, x.tanz),
    absendefrage: (x) => f.absendefrage(x.runde, x.bogen, x.warnungen),
    uebernimmPunkte: (x) => f.uebernimmPunkte(x.runde, x.bogen).werte,
    uebernimmMerk: (x) => f.uebernimmMerk(x.runde, x.bogen, x.tanz, x.punkte).werte[x.tanz],
    // Der Abgleich mit dem Turnierrechner; was danach gesendet wird, bleibt ohne Antwort.
    gleicheAb: async (x) => {
      daten.clear(); anfragen.length = 0;
      Object.assign(Z, { wr: { id: 1 }, sitzung: "regeln", aktiv: null, auftrag: { runden: [x.runde] }, hinweise: {} });
      speichereBogen(x.runde, structuredClone(x.bogen));
      const lauf = abgleich();
      anfragen.shift().antwort({ runden: [x.runde] });
      await setImmediate();
      for (const a of anfragen.splice(0)) a.reject(new Error("offline"));
      await lauf;
      const { werte, revision, abgesendet, ausstehend, fest, unterschrift } = bogenVon(x.runde);
      return { hinweis: Z.hinweise[x.runde.freigabe] || "", werte, revision, abgesendet, ausstehend, fest, unterschrift };
    },
    auffuellbar: (x) => f.auffuellbar(x.runde, x.bogen, x.tanz),
    merken: ({ bogen: b, tanz, nr, mal }) => {
      const folge = [f.merkpunkte(b, tanz, nr)];
      for (let i = 0; i < mal; ++i) { f.merkeWeiter(b, tanz, nr); folge.push(f.merkpunkte(b, tanz, nr)); }
      return { folge, merk: b.merk, werte: b.werte, revision: b.revision };
    },
  };
  const { faelle } = JSON.parse(readFileSync(new URL("digi-regeln.json", import.meta.url), "utf8"));
  for (const x of faelle) assert.deepEqual(JSON.parse(JSON.stringify(await pruefe[x.op](x))), x.erwartet, x.op + ": " + x.name);
  console.log("Digi-Regeln bestanden: " + faelle.length);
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

// Der Turnierrechner gibt genau eine Runde vor, das Gerät folgt ihm.
{
  const runde = freigabe => ({ freigabe, passt: true, turnierId: 5, runde: 0, art: "kreuze", kreuzvorgabe: 1, taenze: [{ name: "LW" }], startnummern: [1, 2] });
  const bogen = mehr => ({ werte: [[0, 0]], werte2: [], revision: 0, gesendet: 0, abgesendet: false, ausstehend: false, ...mehr });
  const [a, b] = [runde("a"), runde("b")];
  const folge = vorgabe => { Z.auftrag = { vorgabe, runden: [a, b] }; folgeVorgabe(); return Z.aktiv; };
  daten.clear();
  Object.assign(Z, { wr: { id: 1 }, sitzung: "s", aktiv: null, gesendeteRunde: null, quittungBis: 0, rueckkehr: 0 });
  assert.equal(folge("b"), "b");
  assert.equal(Z.ansicht, "start", "eine neue Runde beginnt mit ihrer Startseite");
  assert.equal(folge("a"), "a", "noch nichts eingetragen: der Vorgabe folgen");
  speichereBogen(a, bogen({ revision: 1 }));
  assert.equal(folge("b"), "a", "begonnen: bleibt bis zum Absenden");
  speichereBogen(a, bogen({ revision: 1, ausstehend: true }));
  assert.equal(folge("b"), "a", "Quittung fehlt noch");
  speichereBogen(a, bogen({ revision: 1, gesendet: 1, abgesendet: true }));
  Z.quittungBis = Date.now() + 10000;
  assert.equal(folge("b"), "a", "Quittung lesbar lassen");
  assert.equal(naechsteRunde(a).freigabe, "b");
  Z.quittungBis = 0;
  assert.equal(folge("b"), "b");
  speichereBogen(b, bogen({ revision: 1, gesendet: 1, abgesendet: true }));
  assert.equal(folge("b"), "b");
  assert.equal(naechsteRunde(b), null, "alles abgesendet");
  assert.equal(folge(undefined), "b", "älterer Turnierrechner ohne Vorgabe");
}
console.log("Vorgegebene Runde bestanden");

// Teilergebnisse gehen nicht verloren: Tausch, Rückkehr des alten Digis, Ablage am Rechner gestört.
{
  const runde = { freigabe: "x", passt: true, art: "kreuze", kreuzvorgabe: 1, taenze: [{ name: "LW" }, { name: "TG" }], startnummern: [1, 2] };
  const auftrag = bogen => ({ veranstaltungskennung: "v", runden: [{ ...runde, bogen }] });
  const neuesDigi = () => { daten.clear(); anfragen.length = 0; Object.assign(Z, { wr: { id: 1 }, sitzung: "s", auftrag: null, aktiv: null, tanz: 0, hinweise: {}, gesendeteRunde: null }); };
  const hole = async bogen => { const a = abgleich(); anfragen.shift().antwort(auftrag(bogen)); await setImmediate(); return a; };
  const stand = werte => ({ revision: 6, werte, fest: [1, 0], abgesendet: false, eigen: false }); // erster Tanz bestätigt

  const gleich = (a, b, text) => assert.equal(JSON.stringify(a), JSON.stringify(b), text);

  neuesDigi();
  await hole(stand([[0, 1], [0, 0]]));
  gleich(bogenVon(runde).werte, [[0, 1], [0, 0]], "letzter Stand vom Turnierrechner");
  assert.equal(Z.tanz, 1, "weiter beim ersten offenen Tanz");
  const b = bogenVon(runde); b.werte[1][0] = 1; geaendert(runde, b);
  assert.equal(anfragen[0].body.revision, 7);
  anfragen.shift().antwort({ revision: 7 });
  await setImmediate();

  // Das alte Digi kommt mit mehr, aber älteren Eingaben zurück.
  for (const ausstehend of [false, true]) {
    neuesDigi();
    Z.auftrag = auftrag(null);
    speichereBogen(runde, { werte: [[1, 0], [1, 0]], werte2: [], revision: 9, gesendet: 4, abgesendet: false, ausstehend });
    await hole(stand([[0, 1], [0, 0]]));
    gleich(bogenVon(runde).werte, [[0, 1], [0, 0]], "der neuere Stand gilt");
    assert.equal(Z.hinweise.x, "anderesGeraet");
    assert.equal(anfragen.length, 0, "Altes wird nicht gesendet");
  }

  // Nur die Quittung ging verloren (derselbe Absender): Die eigenen Eingaben gelten.
  neuesDigi();
  Z.auftrag = auftrag(null);
  speichereBogen(runde, { werte: [[1, 0], [1, 0]], werte2: [], revision: 9, gesendet: 4, abgesendet: false, ausstehend: false });
  let lauf = hole({ ...stand([[1, 0], [0, 0]]), eigen: true });
  await setImmediate();
  assert.equal(anfragen[0].body.revision, 9, "nach dem WLAN-Ausfall nachgesendet");
  anfragen.shift().antwort({ revision: 9 });
  await lauf;

  // Der Rechner kann nicht speichern: Die Abgabe bleibt ausstehend und kommt wieder.
  const c = bogenVon(runde); c.ausstehend = true; speichereBogen(runde, c);
  for (const status of [503, 200]) {
    lauf = hole({ ...stand([[1, 0], [1, 0]]), revision: 9, eigen: true });
    await setImmediate();
    assert.ok(anfragen[0].url.endsWith("/absenden"));
    anfragen.shift().antwort(status === 503 ? { fehler: "nicht_gespeichert" } : { abgesendet: true, revision: 9 }, status);
    await lauf;
    assert.equal(bogenVon(runde).ausstehend, status === 503);
    assert.equal(Z.serverFehler, status === 503);
  }
  assert.equal(bogenVon(runde).abgesendet, true);

  // Nach der Anmeldung zählt erst der frische Stand, nicht die alte Anzeige.
  const an = anmelden({ pin: "1" }, true);
  anfragen.shift().antwort({ sitzung: "neu", wertungsrichter: { id: 1 } });
  await an;
  assert.equal(Z.auftrag, null);
  anfragen.shift().reject(new Error("offline"));
  await setImmediate();
}

// Browserweg am Turnierrechner ausgeschaltet: keine Ablehnung. Abgabe und Entwurf
// bleiben liegen, und die Kennung geht nicht mehr offen durchs Netz.
{
  const r2 = { freigabe: "nurapp", passt: true, taenze: [{}], startnummern: [1, 2] };
  const daten2 = { runden: [r2] };
  Object.assign(Z, { wr: { id: 1 }, sitzung: "alt", aktiv: r2.freigabe, auftrag: daten2, hinweise: {} });
  speichereBogen(r2, { werte: [[1, 0]], werte2: [], revision: 4, gesendet: 3, abgesendet: false, ausstehend: true });
  let lauf = abgleich();
  anfragen.shift().antwort(daten2);
  await setImmediate();
  assert.ok(anfragen[0].url.endsWith("/absenden"));
  anfragen.shift().antwort({ fehler: "nur_app" }, 403);
  await lauf;
  assert.equal(Z.nurApp, true);
  assert.equal(bogenVon(r2).ausstehend, true, "Abgabe bleibt ausstehend");
  assert.equal(bogenVon(r2).revision, 4);

  lauf = abgleich();
  assert.ok(anfragen[0].url.endsWith("/start"));
  assert.equal(anfragen[0].kopf.Authorization, undefined);
  anfragen.shift().antwort({ fehler: "nur_app", sprache: "de" }, 403);
  await lauf;
  assert.equal(anfragen.length, 0);

  // Wieder erlaubt: neu anmelden, dann geht die Abgabe hinaus.
  lauf = abgleich();
  anfragen.shift().antwort({ version: 1, sprache: "de" });
  await setImmediate();
  assert.equal(anfragen[0].kopf.Authorization, "Bearer alt");
  anfragen.shift().antwort({ fehler: "sitzung" }, 401);
  await lauf;
  assert.equal(Z.sitzung, null);
  const an = anmelden({ pin: "1" });
  anfragen.shift().antwort({ sitzung: "neu", wertungsrichter: { id: 1 } });
  await an;
  anfragen.shift().antwort(daten2);
  await setImmediate();
  assert.ok(anfragen[0].url.endsWith("/absenden"));
  assert.deepEqual(anfragen[0].body.werte, [[1, 0]]);
  anfragen.shift().antwort({ abgesendet: true, revision: 4 });
  await setImmediate();
  assert.equal(bogenVon(r2).abgesendet, true);
}
console.log("Tausch und Nachsenden bestanden");

// Punkte je Wertungsgebiet (Formation, DTV-Zertifizierung 1.9.2; Regeln wie src/kern/punktzettel.cpp).
{
  const { punktsummen, punktvorschlag, punktmaengel, punkteOffen, uebernimmPunkte } = runInNewContext(
    code.replace(/start\(\);\s*$/, "sprache = \"de\"; ({ punktsummen, punktvorschlag, punktmaengel, punkteOffen, uebernimmPunkte });"),
    { window: {}, crypto: webcrypto, document: {}, localStorage: { getItem: () => null, setItem() {}, removeItem() {}, length: 0, key: () => null } });
  const gleich = (a, b) => assert.deepEqual(JSON.parse(JSON.stringify(a)), b);
  const f = { art: "kreuze", kreuzvorgabe: 2, startnummern: [11, 12, 13, 14], folge: [13, 11, 14, 12], taenze: [{ name: "Vortrag", ausgefallen: [] }],
              gebiete: [{ kuerzel: "TQ", null: true }, { kuerzel: "MM" }] };
  const bogen = (werte, punkte, gebiete = ["TQ", "MM"]) => ({ werte: [werte], punkte, gebiete });
  const gut = [[8, 6, 9, 5], [7, 6, 8, 6]];
  gleich(punktsummen(f, bogen([0, 0, 0, 0], gut)), [15, 12, 17, 11]);
  gleich(punktvorschlag(f, bogen([0, 0, 0, 0], gut)), { werte: [1, 0, 1, 0], gleich: [] });
  gleich(punktmaengel(f, bogen([1, 0, 1, 0], gut)), []);
  gleich(punktmaengel(f, bogen([1, 1, 0, 0], gut)), ["Nr. 11 hat 15 Punkte und ein Kreuz, Nr. 13 hat 17 Punkte und keines.",
    "Nr. 12 hat 12 Punkte und ein Kreuz, Nr. 13 hat 17 Punkte und keines."]);
  // Gleiche Summe an der Grenze: kein Kreuz von selbst, der Wertungsrichter entscheidet.
  const patt = [[8, 7, 9, 5], [7, 8, 8, 6]];
  gleich(punktvorschlag(f, bogen([0, 0, 0, 0], patt)), { werte: [0, 0, 1, 0], gleich: [11, 12] });
  gleich(uebernimmPunkte(f, bogen([0, 1, 1, 0], patt)).werte, [[0, 1, 1, 0]]); // eigene Entscheidung bleibt
  gleich(uebernimmPunkte(f, bogen([1, 1, 0, 0], gut)).werte, [[1, 0, 1, 0]]);
  // Ausgefallene zählen nicht, offene Felder in Startfolge
  const aus = { ...f, taenze: [{ name: "Vortrag", ausgefallen: [13] }] };
  gleich(punktvorschlag(aus, bogen([0, 0, 0, 0], gut)).werte, [1, 1, 0, 0]);
  gleich(punkteOffen(f, bogen([0, 0, 0, 0], [[8, -1, 9, 5], [7, 6, -1, 6]])), [{ nr: 13, gebiet: 1 }, { nr: 12, gebiet: 0 }]);
  gleich(punkteOffen(f, bogen([0, 0, 0, 0], gut, ["TS", "CP"])).length, 8); // nach neuer Losung gelten alte Punkte nicht
  const e = { ...f, art: "plaetze", kreuzvorgabe: 0 };
  gleich(punktvorschlag(e, bogen([0, 0, 0, 0], gut)).werte, [2, 3, 1, 4]);
  gleich(punktvorschlag(e, bogen([0, 0, 0, 0], patt)), { werte: [0, 0, 1, 4], gleich: [11, 12] });
  gleich(punktmaengel(e, bogen([1, 3, 2, 4], gut)), ["Nr. 11 hat 15 Punkte und Platz 1, Nr. 13 hat 17 Punkte und Platz 2."]);
}
console.log("Punkte je Wertungsgebiet bestanden");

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
// Ansichten mit einem kleinen Ersatz für das DOM: Heats, ein Tipp je Kreuz, Merkpunkte, fehlendes Paar.
{
  class Knoten {
    constructor(tag) { this.tag = tag; this.kinder = []; this.text = ""; this.className = ""; this.style = { setProperty() {} }; this.hoerer = {}; this.attribute = {};
      this.classList = { add: (k) => { this.className += " " + k; }, remove() {}, toggle() {} }; }
    set textContent(t) { this.text = t; this.kinder = []; }
    get textContent() { return this.text + this.kinder.map((k) => k.textContent).join(""); }
    appendChild(k) { this.kinder.push(k); return k; }
    replaceChildren(...k) { this.kinder = k; this.text = ""; }
    setAttribute(n, w) { this.attribute[n] = w; }
    removeAttribute(n) { delete this.attribute[n]; }
    addEventListener(n, f) { (this.hoerer[n] ||= []).push(f); }
    loese(n, e = {}) { for (const f of this.hoerer[n] || []) f({ preventDefault() {}, ...e }); }
    alle(klasse) { return [...((" " + this.className + " ").includes(" " + klasse + " ") ? [this] : []), ...this.kinder.flatMap((k) => k.alle ? k.alle(klasse) : [])]; }
    querySelector(q) { return this.alle(q.slice(1))[0] || (this.fest ? new Knoten(q) : null); }
    append(...k) { this.kinder.push(...k); }
    focus() {}
  }
  const teile = {}, lager = new Map(), gesendet = [];
  let antwort = [200, { gemeldet: true }];
  const hole = (id) => (teile[id] ||= Object.assign(new Knoten(id), { fest: true }));
  const s = runInNewContext(code.replace(/start\(\);\s*$/, "zeichne = () => {}; ({ Z, bogenVon, speichereBogen, ansichtKreuze, ansichtPlaetze, frageAbsenden, sendeAb, tanzangaben, anmelden, bezeichne, uebernimmAlteBoegen, sprachwahlFest: (x) => { sprache = x; }, fuss: () => document.getElementById('fuss') });"), {
    window: { scrollTo() {} }, crypto: webcrypto, AbortController, setTimeout, clearTimeout, performance,
    localStorage: { getItem: (k) => lager.get(k) ?? null, setItem: (k, v) => lager.set(k, v), removeItem: (k) => lager.delete(k), get length() { return lager.size; }, key: (i) => [...lager.keys()][i] },
    document: { getElementById: hole, createElement: (t) => new Knoten(t) },
    fetch: async (url, o) => { gesendet.push([url, o.body && JSON.parse(o.body)]); return { status: antwort[0], json: async () => antwort[1] }; },
  });
  const runde = { freigabe: "m1", passt: true, turnierId: 1, runde: 0, art: "kreuze", kreuzvorgabe: 3, merkpunkte: true, paarMelden: true, kreuzzahlFest: true, startnummern: [11, 12, 13, 14, 15],
                  taenze: [{ name: "Tango", nameEn: "Tango", gruppen: [[11, 13, 15], [12, 14]], ausgefallen: [] }] };
  Object.assign(s.Z, { wr: { id: 1 }, sitzung: null, aktiv: "m1", tanz: 0, heat: 0, auftrag: { runden: [runde] } });
  const ansicht = () => s.ansichtKreuze(runde, s.bogenVon(runde));
  let a = ansicht();
  const nummern = () => a.alle("nummer").map((k) => parseInt(k.text, 10));
  assert.deepEqual(nummern(), [11, 13, 15], "erst der erste Heat, aufsteigend"); // WDSF 7.8, 7.15
  // Links zurück, rechts weiter; bestätigen lässt sich erst im letzten Heat.
  const fuss = (n) => s.fuss().alle("fuss-innen")[0].kinder[n];
  assert.deepEqual([fuss(0).textContent, fuss(1).textContent], ["‹ Start", "Gruppe 2 ›"]);
  fuss(1).loese("click"); a = ansicht();
  assert.deepEqual(nummern(), [12, 14], "vor zum zweiten Heat");
  assert.deepEqual([fuss(0).textContent, fuss(1).textContent], ["‹ Gruppe 1", "Tanz bestätigenAbschluss ›"]);
  fuss(0).loese("click"); a = ansicht();
  assert.deepEqual(nummern(), [11, 13, 15], "zurück zum ersten Heat");
  // Ab drei Gruppen führt eine Leiste direkt zu jeder.
  assert.equal(a.alle("gruppenleiste").length, 0);
  const viele = { ...runde, freigabe: "m5", taenze: [{ ...runde.taenze[0], gruppen: [[11], [12, 14], [13], [15]] }] };
  const leiste = () => { a = s.ansichtKreuze(viele, s.bogenVon(viele)); return a.alle("gruppenleiste")[0].kinder; };
  assert.deepEqual(leiste().map((k) => k.text), ["1", "2", "3", "4"]);
  leiste()[3].loese("click"); leiste();
  assert.deepEqual(nummern(), [15]);
  assert.deepEqual(leiste().map((k) => /\ban\b/.test(k.className)), [false, false, false, true]);
  leiste()[0].loese("click"); a = ansicht();
  a.alle("nummer")[1].loese("click"); // WDSF 7.9: ein Tipp genügt
  assert.deepEqual([...s.bogenVon(runde).werte[0]], [0, 0, 1, 0, 0]);
  s.sprachwahlFest("en");
  assert.match(s.tanzangaben(runde, 0).textContent, /5.*3/); // WDSF 7.16: Paare, Weiterkommende (der Tanz steht im Kopf)
  // WDSF 7.17 und 7.7: Merkpunkte zählen 0 bis 3, werden nicht gesendet und nie von selbst zu Kreuzen.
  a = ansicht();
  const revision = s.bogenVon(runde).revision;
  for (const erwartet of [1, 2, 3, 0, 1]) {
    a.alle("merk")[0].loese("click");
    a = ansicht();
    assert.equal(a.alle("merk")[0].alle("voll").length, erwartet);
  }
  // Zählleiste: verlangt, vorgemerkt mit 1, 2, 3 Punkten, gesetzt, was fehlt
  assert.deepEqual(s.fuss().alle("zaehlleiste")[0].kinder.map((k) => parseInt(k.textContent, 10)), [3, 1, 0, 0, 1, 2]);
  assert.equal(s.bogenVon(runde).revision, revision);
  assert.deepEqual([...s.bogenVon(runde).werte[0]], [0, 0, 1, 0, 0]);
  assert.ok(!gesendet.some(([, k]) => k && JSON.stringify(k).includes("merk")));
  // Kommt ein Paar dazu, ziehen die Merkpunkte mit um.
  const neu = { ...runde, freigabe: "m2", startnummern: [11, 12, 13, 14, 15, 16], bogen: { revision: 9, werte: [[0, 0, 1, 0, 0, 0]] } };
  const alt = s.bogenVon(runde); alt.gesendet = alt.revision; s.speichereBogen(runde, alt);
  s.Z.auftrag.runden = [neu]; s.uebernimmAlteBoegen();
  assert.deepEqual({ ...s.bogenVon(neu).merk }, { "0:11": 1 });
  assert.equal(s.Z.hinweise.m2, undefined);
  // Schon angekreuzt, dann ausgefallen: Der Hinweis nennt das Paar. Battle mit zwei Kreuzen: Der Grund steht dabei.
  const hinweise = (r, werte) => { const b = s.bogenVon(r); b.werte = [werte]; s.speichereBogen(r, b); return s.ansichtKreuze(r, b).alle("meldung").map((k) => k.text); };
  const weg = { ...runde, freigabe: "m7", kreuzzahlFest: false, taenze: [{ ...runde.taenze[0], ausgefallen: [13] }] };
  assert.match(hinweise(weg, [0, 0, 1, 0, 0]).join(), /13/);
  assert.deepEqual(hinweise(weg, [1, 0, 0, 0, 0]), []);
  const battle = { ...weg, freigabe: "m8", begegnungen: true, taenze: [{ ...runde.taenze[0], gruppen: [[11, 13], [12, 14], [15]] }] };
  assert.match(hinweise(battle, [1, 0, 1, 1, 0]).join(), /11.*13/);
  assert.equal(hinweise(battle, [1, 0, 0, 1, 0]).length, 0);
  // Kreuz für ein ausgefallenes Paar neben einer eigenen Abweichung: ohne „bestaetigt“ senden, dann nennt die Rückfrage beides.
  const frage = { ...weg, freigabe: "m9", kreuzvorgabe: 2 };
  const vorher = s.Z.auftrag;
  s.Z.auftrag = { runden: [frage] };
  for (const [werte, bestaetigt] of [[[0, 0, 1, 0, 0], false], [[1, 0, 0, 0, 0], true]]) {
    s.speichereBogen(frage, { ...s.bogenVon(frage), werte: [werte], ausstehend: false });
    s.frageAbsenden(frage);
    await new Promise((f) => setTimeout(f, 700)); // Sperre gegen Doppeltipp
    hole("dialogKnoepfe").kinder[0].loese("click");
    assert.deepEqual([s.bogenVon(frage).ausstehend, s.bogenVon(frage).bestaetigt], [true, bestaetigt]);
  }
  for (const [werte, titel, texte] of [[[0, 0, 1, 0, 0], "wertungPruefen", [/1 of 2 marks/, /No\. 13 does not dance.*The mark for it/]], [[1, 0, 0, 0, 0], "abweichungTitel", [/1 of 2 marks/]]]) {
    s.speichereBogen(frage, { ...s.bogenVon(frage), werte: [werte], ausstehend: false });
    antwort = [409, { fehler: "warnung", warnungen: ["vom Rechner"] }];
    await s.sendeAb(frage, s.bogenVon(frage));
    antwort = [200, { gemeldet: true }];
    assert.equal(hole("dialogTitel").textContent, TEXTE.en[titel]);
    for (const x of texte) assert.match(hole("dialogInhalt").textContent, x);
  }
  s.Z.auftrag = vorher;
  // WDSF 7.21: fehlendes Paar melden.
  a = s.ansichtKreuze(neu, s.bogenVon(neu));
  a.alle("paar-fehlt")[0].loese("click");
  hole("dialogInhalt").kinder[1].value = "17";
  await new Promise((f) => setTimeout(f, 700)); // Sperre gegen Doppeltipp
  hole("dialogKnoepfe").kinder[0].loese("click");
  await new Promise((f) => setTimeout(f, 20));
  assert.deepEqual(JSON.parse(JSON.stringify(gesendet.at(-1))), ["/api/digi/v1/runde/m2/paar", { startnummer: 17 }]);
  assert.match(hole("dialogInhalt").textContent, /17/);

  // Ohne feste Kreuzzahl stehen alle Gruppen untereinander auf einer Seite.
  const national = { ...runde, freigabe: "n1", kreuzzahlFest: false, paarMelden: false };
  s.Z.heat = 1;
  a = s.ansichtKreuze(national, s.bogenVon(national));
  assert.deepEqual(nummern(), [11, 13, 15, 12, 14]);
  assert.equal(a.alle("band").length, 2);
  assert.equal(s.Z.heat, 0);

  // Rückmeldung 2027-01-01: Merkpunkte dienen dem Auffüllen. Ein Tipp auf die Zahl unten kreuzt die Vorgemerkten an,
  // und bei zu wenigen Kreuzen bietet die Rückfrage das Auffüllen an, ohne den Tanz gleich zu bestätigen.
  {
    const r = { ...national, freigabe: "n2", merkKreuze: true };
    const bogen = (mehr) => s.speichereBogen(r, { ...s.bogenVon(r), merk: { "0:11": 3, "0:12": 2, "0:14": 2, "0:15": 1 }, ...mehr });
    const unten = () => s.fuss().alle("zaehlleiste")[0].alle("vorgemerkt");
    const zeige = () => { a = s.ansichtKreuze(r, s.bogenVon(r)); };
    bogen({ werte: [[0, 0, 0, 0, 0]] }); zeige();
    assert.match(a.alle("hinweis").at(-1).text, /Tap below/);
    assert.deepEqual(unten().map((k) => [k.tag, parseInt(k.textContent, 10), !!k.disabled]), [["button", 1, false], ["button", 2, false], ["button", 1, false]]);
    const rev = s.bogenVon(r).revision;
    unten()[1].loese("click"); zeige();
    assert.deepEqual([...s.bogenVon(r).werte[0]], [0, 1, 0, 1, 0]);
    assert.equal(s.bogenVon(r).revision, rev + 1, "Kreuze werden gesendet");
    assert.deepEqual(unten().map((k) => !!k.disabled), [false, true, false]);
    for (const [werte, knoepfe, danach] of [
      [[0, 0, 0, 0, 0], ["Confirm anyway", "Back to judging", "Fill up from remember points"], [1, 1, 0, 1, 0]],
      [[0, 0, 1, 1, 0], ["Confirm anyway", "Back to judging", "Fill up from remember points"], [1, 0, 1, 1, 0]],
      [[1, 1, 1, 1, 0], ["Confirm anyway", "Back to judging"], null],
    ]) {
      bogen({ werte: [werte], fest: [] }); zeige();
      await new Promise((f) => setTimeout(f, 700)); // Sperre gegen Doppeltipp
      fuss(1).loese("click");
      const k = hole("dialogKnoepfe").kinder;
      assert.deepEqual(k.map((x) => x.textContent), knoepfe);
      assert.equal(hole("dialogKnoepfe").alle("haupt")[0], k.at(-1));
      if (!danach) continue;
      await new Promise((f) => setTimeout(f, 700));
      k.at(-1).loese("click");
      assert.deepEqual([...s.bogenVon(r).werte[0]], danach);
      assert.ok(!(s.bogenVon(r).fest || [])[0], "bestätigt wird danach eigens");
    }
    // Ohne die Freigabe (Battle) bleiben es reine Anzeigen.
    s.ansichtKreuze(national, s.bogenVon(national));
    assert.deepEqual(unten().map((k) => k.tag), ["div", "div", "div"]);
  }

  // Endrunde: Vergebene Plätze sind bei den anderen leer und gesperrt, den eigenen gibt ein Tipp wieder frei.
  const ende = { ...national, freigabe: "e1", art: "plaetze", kreuzvorgabe: 0, startnummern: [11, 12, 13], taenze: [{ name: "Tango", ausgefallen: [] }] };
  const plaetze = (r = ende) => { a = s.ansichtPlaetze(r, s.bogenVon(r)); return a.alle("platzzeile").map((z) => z.alle("platz").map((k) => (k.disabled ? "" : k.text))); };
  assert.deepEqual(plaetze(), Array(3).fill([1, 2, 3].map(String)));
  a.alle("platz")[1].loese("click");
  assert.deepEqual(plaetze(), [["", "2", ""], ["1", "", "3"], ["1", "", "3"]]);
  assert.equal(fuss(1).disabled, true, "bestätigen erst mit allen Plätzen");
  a.alle("platz")[1].loese("click");
  assert.deepEqual(plaetze()[1], ["1", "2", "3"]);
  // WDSF 7.20: Den letzten Platz können sich mehrere teilen.
  a.alle("platz")[2].loese("click");
  assert.deepEqual(plaetze()[1], ["1", "2", ""]);
  const geteilt = { ...ende, mehrereLetzte: true };
  assert.deepEqual(plaetze(geteilt)[1], ["1", "2", "3"]);
  // Ist es ein Vertipper, sagt es schon die Leiste: Warnung statt grün „Alle Plätze vergeben“.
  const platzleiste = () => s.fuss().alle("zaehlleiste")[0].kinder[0];
  for (const [werte, klasse, text] of [[[1, 3, 3], "warn", "Place 3 for 2 couples"], [[1, 2, 3], "gut", "All places given"]]) {
    s.speichereBogen(geteilt, { ...s.bogenVon(geteilt), werte: [werte] });
    plaetze(geteilt);
    assert.deepEqual([platzleiste().className, platzleiste().textContent], [klasse, text]);
  }
  // Rückmeldung 2027-01-01: Neben einem Lift bleibt der letzte Platz der Runde wählbar, auch mehrfach.
  {
    const r = { ...ende, freigabe: "e2", mehrereLetzte: true, lift: true, startnummern: [11, 12, 13, 14] };
    s.speichereBogen(r, { ...s.bogenVon(r), werte: [[1, 0, 0, 0]], lifts: [[14]] });
    assert.deepEqual(plaetze(r), [["1", "", "", ""], ["", "2", "3", "4"], ["", "2", "3", "4"], []]);
    s.speichereBogen(r, { ...s.bogenVon(r), werte: [[1, 4, 0, 0]] });
    assert.deepEqual(plaetze(r).slice(0, 3), [["1", "", "", ""], ["", "", "", "4"], ["", "2", "3", "4"]]);
    for (const [werte, klasse, text, gesperrt] of [[[1, 4, 4, 0], "warn", "Place 4 for 3 couples", false], [[1, 2, 4, 0], "warn", "Place 4 for 2 couples", false],
                                                   [[1, 2, 3, 0], "gut", "All places given", false], [[1, 3, 4, 0], "", "3 of 3 placesPlace 2 missing", true]]) {
      s.speichereBogen(r, { ...s.bogenVon(r), werte: [werte] });
      plaetze(r);
      assert.deepEqual([platzleiste().className, platzleiste().textContent, !!s.fuss().alle("haupt")[0].disabled], [klasse, text, gesperrt]);
    }
  }
  // PIN schon auf einem anderen Gerät: Wertet dort gerade jemand, ist sie eher vertippt und „Abbrechen“ die Haupttaste.
  for (const [andererVerbunden, haupt] of [[true, "Cancel"], [false, "Take over on this device"]]) {
    antwort = [409, { fehler: "bereits_angemeldet", andererVerbunden, wertungsrichter: { kennung: "B" } }];
    await s.anmelden({ pin: "1" });
    assert.deepEqual(hole("dialogKnoepfe").alle("haupt").map((k) => k.textContent), [haupt]);
  }
}
console.log("Ansichten: Heats, ein Tipp, Merkpunkte und Paarmeldung bestanden");

// WR-1: Die Fälle zum Platzstand aus digi-regeln.json gelten für die Web-Fassung wie für die beiden Apps.
{
  const web = runInNewContext(code.replace(/start\(\);\s*$/, "({ Z, platzStand, platzAussage });"),
    { window: {}, crypto: webcrypto, performance, localStorage: { getItem: () => null, setItem() {}, removeItem() {} }, document: { documentElement: {}, getElementById: () => ({}) } });
  const { faelle } = JSON.parse(readFileSync(new URL("digi-regeln.json", import.meta.url), "utf8"));
  const platzfaelle = faelle.filter((f) => f.op === "platzStand" || f.op === "platzAussage");
  assert.ok(platzfaelle.length > 5);
  for (const f of platzfaelle) {
    const st = web.platzStand(f.runde, f.bogen.werte[f.tanz || 0], f.tanz || 0, f.bogen);
    const ist = f.op === "platzAussage" ? web.platzAussage(st)
      : { n: st.n, vergeben: st.vergeben, doppelt: st.doppelt, fehlt: st.fehlt, ok: st.ok };
    assert.deepEqual(JSON.parse(JSON.stringify(ist)), f.erwartet, f.name);
  }
  console.log("Platzstand: gemeinsame Fälle bestanden");
}
