// Gemeinsame Oberfläche für Übersicht, Monitor und Tablet. Alle Daten werden
// ausschließlich per textContent eingesetzt, nie als HTML.
"use strict";

// ---- Sprache ----
// Deutsch steht im Code, hier die englischen Texte ({0}, {1} … = Werte). Gilt
// der Reihe nach: ?sprache= in der Adresse, Wahl am Gerät (Knopf), Sprache der
// Veranstaltung vom Turnierrechner (WDSF englisch). Texte der Daten übersetzt
// der Server (?sprache=en, server/antwortsprache.h).
const EN = {
  "Keine Verbindung. Angezeigt ist der Stand von {0} Uhr.": "No connection. Shown is the state as of {0}.",
  "Nicht die laufende Runde (•).": "Not the current round (•).",
  "Ausgelost am {0} um {1} Uhr": "Drawn on {0} at {1}",
  "Es fehlen die Wertungsrichter: {0}": "Missing adjudicators: {0}",
  "ausgefallen": "withdrawn",
  "Ergebnis steht fest, Turnier noch nicht abgeschlossen – erst nach der Siegerehrung veröffentlichen.": "The result is final, the competition is not yet closed – publish only after the award ceremony.",
  "Ergebnis steht noch nicht fest – nicht verlesen und nicht veröffentlichen.": "The result is not final yet – do not announce or publish it.",
  "Siegerehrung (letzter Platz zuerst)": "Award ceremony (last place first)",
  "Weitere Plätze": "Further places",
  "Es zählen die Kreuze aus {0} Runden zusammen.": "The marks of {0} rounds are added together.",
  "Andere Anwesenheit wählen": "Choose another attendance status",
  "Der Turnierrechner hat nicht bestätigt. Bitte den Stand prüfen und wenn nötig noch einmal tippen.": "The competition computer did not confirm. Please check the status and tap again if needed.",
  "Auch noch offen: {0}": "Also still open: {0}",
  "Abbrechen": "Cancel",
  "anwesend melden": "mark present",
  "anwesend": "present",
  "fehlt": "absent",
  "fehlt entschuldigt": "absent, excused",
  "offen": "open",
  "Tanzturnier – Übersicht": "Tanzturnier – Overview",
  "Tanzturnier – Monitor": "Tanzturnier – Monitor",
  "Tanzturnier – Turnierleitung": "Tanzturnier – Officials",
  "Verbindung unterbrochen – verbinde neu …": "Connection lost – reconnecting …",
  "* geteilter Platz": "* tied place",
  "Alle Flächen": "All floors",
  "Alle Markierungen dieser Runde auf diesem Gerät löschen?": "Delete all ticks of this round on this device?",
  "Alle Markierungen dieser Runde löschen": "Delete all ticks of this round",
  "Antippen = Gruppe aufgerufen.": "Tap = heat called.",
  "Antippen = Paar aufgerufen.": "Tap = couple called.",
  "Anwesenheit": "Attendance",
  "Aufgabe": "Function",
  "Ausgeschieden ({0})": "Eliminated ({0})",
  "Auslosung": "Draw",
  "Ausrichter": "Host",
  "Besetzung": "Officials",
  "Bitte ?turnier=<Nummer> angeben.": "Please add ?turnier=<number>.",
  "Bitte den Kopplungscode eingeben. Er steht am Turnierrechner im Turnierfenster in „Digis einrichten …“ unter „Tablet der Turnierleitung …“.": "Please enter the pairing code. It is shown on the competition computer in the competition window in “Set up Digis …” under “Tablet for officials …”.",
  "Das hat nicht geklappt.": "That did not work.",
  "Den gemeldeten Beginn zurücknehmen?": "Undo the reported start?",
  "Der Code stimmt nicht.": "The code is not correct.",
  "Der Zeitplan ist noch nicht veröffentlicht.": "The schedule has not been published yet.",
  "Die Auslosung passt nicht mehr zum Starterfeld der Runde.": "The draw no longer matches the entrants of the round.",
  "Endergebnis": "Final result",
  "Ergebnis": "Result",
  "Fläche {0}": "Floor {0}",
  "Gemeinsames Ergebnis": "Joint result",
  "getanzt mit {0}": "danced with {0}",
  "Gruppe {0}": "Heat {0}",
  "Jetzt": "Now",
  "Keine Turniere an diesem Tag.": "No competitions on this day.",
  "Keine Verbindung zum Turnierrechner.": "No connection to the competition computer.",
  "Keine Verbindung zum Turnierrechner. Nicht gemeldet.": "No connection to the competition computer. Not reported.",
  "Klasse": "Class",
  "Koppeln": "Pair",
  "Kopplungscode": "Pairing code",
  "Kreuze": "Marks",
  "▶ Start melden": "▶ Report start",
  "Monitor": "Monitor",
  "Monitor (Rotation)": "Monitor (rotation)",
  "Monitor Fläche {0}": "Monitor floor {0}",
  "Name": "Name",
  "Noch niemand eingetragen.": "Nobody entered yet.",
  "Noch keine Turniere.": "No competitions yet.",
  "Nr.": "No.",
  "Ohne Fläche": "No floor",
  "Pl.": "Pl.",
  "Platz": "Place",
  "Punkte": "Points",
  "Qualifiziert für {0} ({1})": "Qualified for {0} ({1})",
  "Reihenfolge: {0}, ausgeloste Startfolge. Antippen = vorgestellt.": "Order: {0}, in the drawn starting order. Tap = introduced.",
  "Reihenfolge: {0}, nach Startnummer. Antippen = vorgestellt.": "Order: {0}, by start number. Tap = introduced.",
  "Saalmonitor": "Hall monitor",
  "Seite {0} von {1}": "Page {0} of {1}",
  "Stand: {0}": "Status: {0}",
  "↶ Start zurücknehmen": "↶ Undo start",
  "Starter": "Entrants",
  "Startliste": "Start list",
  "Summe": "Total",
  "Tänze: {0}": "Dances: {0}",
  "Teil {0} von {1}": "Part {0} of {1}",
  "Turnier nicht gefunden.": "Competition not found.",
  "Turniere am {0}": "Competitions on {0}",
  "Turnierleitung": "Officials",
  "Veranstalter": "Organiser",
  "Verein": "Club",
  "Vorläufiger Stand": "Provisional result",
  "Vorstellung": "Introduction",
  "Weiter in {0} ({1})": "Advanced to {0} ({1})",
  "Wertung": "Marks",
  "Wertungsrichter {0}": "Adjudicator {0}",
  "Zeitplan": "Schedule",
  "Zu viele falsche Eingaben. Bitte {0} s warten.": "Too many wrong entries. Please wait {0} s.",
  "Zwischenstand": "Interim result",
  "geplant um {0} Uhr": "scheduled for {0}",
  "geplant {0}": "scheduled {0}",
  "geschätzt": "estimated",
  "zeigt laufende und nächste Blöcke, Verspätung und Uhr": "shows current and next items, delay and clock",
  "zeigt reihum Auslosung, Qualifizierte und Ergebnisse des Tages": "shows the draw, qualified entrants and results of the day in turn",
  "{0} Starter": "{0} entrants",
  "{0} Starter, {1} anwesend": "{0} entrants, {1} present",
  "{0} Uhr": "{0}",
  "{0} gemeldet, {1} anwesend": "{0} entered, {1} present",
  "▶ Start melden: {0}": "▶ Report start: {0}",
  "{0} und {1}": "{0} and {1}",
  "{0} – absolute Wertung": "{0} – absolute judging",
  "▶ {0} läuft seit {1} Uhr": "▶ {0} running since {1}",
  "✓ {0} von {1} bis {2} Uhr": "✓ {0} from {1} to {2}",
  "‹ Turniere": "‹ Competitions",
};
const SPRACHWAHL = "tz-sprache";
let sprache = "de";

function sprachwahl() {
  const a = new URLSearchParams(location.search).get("sprache");
  if (a === "de" || a === "en") return a;
  try { const w = localStorage.getItem(SPRACHWAHL); return w === "de" || w === "en" ? w : ""; } catch (e) { return ""; }
}
function englisch() { return sprache === "en"; }
function T(deutsch, ...werte) {
  const text = englisch() && EN[deutsch] || deutsch;
  return text.replace(/\{(\d)\}/g, (m, i) => werte[i]);
}
function mitSprache(pfad) {
  return englisch() && !/[?&]sprache=/.test(pfad) ? pfad + (pfad.includes("?") ? "&" : "?") + "sprache=en" : pfad;
}
// Verweise auf andere Anzeigen: nur eine bewusste Wahl weitergeben, sonst folgen sie der Veranstaltung.
function mitWahl(pfad) {
  const w = sprachwahl();
  return w ? pfad + (pfad.includes("?") ? "&" : "?") + "sprache=" + w : pfad;
}
function planAdresse(flaeche, en) {
  const p = new URLSearchParams();
  if (flaeche) p.set("flaeche", flaeche);
  if (en) p.set("sprache", "en");
  return "/zeitplan" + (p.toString() ? "?" + p : "");
}

const seitentitel = document.title;
async function holeSprache() {
  let neu = sprachwahl();
  if (!neu) {
    try { neu = (await holeJson("/api/info")).sprache; } catch (e) { neu = sprache; }
  }
  sprache = neu === "en" ? "en" : "de";
  document.documentElement.lang = sprache;
  document.title = T(seitentitel);
  document.getElementById("status").textContent = T("Verbindung unterbrochen – verbinde neu …");
}

// Sprachwahl über Flaggen, für alle, die die Seite nicht lesen können. Jede
// Sprache steht in ihrer eigenen Schreibweise, deshalb ohne T().
const SPRACHEN = { de: { name: "Deutsch", flagge: "GER" }, en: { name: "English", flagge: "GBR" } };
let sprachmenueOffen = false; // übersteht das Neuzeichnen der Seite

function mitFlagge(knoten, s) {
  const bild = el("img", "flagge");
  bild.src = "/flaggen/" + SPRACHEN[s].flagge + ".png";
  bild.alt = "";
  knoten.append(bild, SPRACHEN[s].name);
  knoten.lang = s;
  return knoten;
}

function waehleSprache(w) {
  try { localStorage.setItem(SPRACHWAHL, w); } catch (e) { /* gesperrt */ }
  const u = new URL(location.href);
  if (u.searchParams.has("sprache") || sprachwahl() !== w) u.searchParams.set("sprache", w);
  history.replaceState(null, "", u);
  location.reload();
}

function sprachknopf() {
  const d = el("details", "sprachknopf");
  const kopf = mitFlagge(el("summary", "knopf"), sprache);
  kopf.title = "Sprache / Language";
  d.appendChild(kopf);
  const liste = el("div", "sprachliste");
  for (const s of Object.keys(SPRACHEN)) {
    const k = mitFlagge(el("button", s === sprache ? "aktiv" : ""), s);
    k.type = "button";
    if (s === sprache) k.setAttribute("aria-current", "true");
    k.onclick = () => { if (s === sprache) d.open = false; else waehleSprache(s); };
    liste.appendChild(k);
  }
  d.appendChild(liste);
  d.open = sprachmenueOffen;
  d.addEventListener("toggle", () => { if (d.isConnected) sprachmenueOffen = d.open; });
  return d;
}
// Tippen daneben und Esc schließen das Menü.
function schliesseSprachmenue(e) {
  const d = document.querySelector(".sprachknopf[open]");
  if (d && (e.type === "click" ? !d.contains(e.target) : e.key === "Escape")) d.open = false;
}
document.addEventListener("click", schliesseSprachmenue);
document.addEventListener("keydown", schliesseSprachmenue);

function el(tag, klasse, text) {
  const e = document.createElement(tag);
  if (klasse) e.className = klasse;
  if (text !== undefined && text !== null) e.textContent = String(text);
  return e;
}

function leere(knoten) { while (knoten.firstChild) knoten.removeChild(knoten.firstChild); }

async function holeJson(pfad) {
  const antwort = await fetch(pfad, { cache: "no-store" });
  if (!antwort.ok) throw new Error(pfad + ": " + antwort.status);
  return antwort.json();
}

function name(p) { return ((p.vorname || "") + " " + (p.nachname || "")).trim(); }
function paarName(s) {
  return s.teamname || [name(s.partner), name(s.partnerin)].filter(Boolean).join(" / ");
}
function zahl(x) { return Number.isInteger(x) || englisch() ? String(x) : String(x).replace(".", ","); }

// Verbindet sich mit dem WebSocket und ruft bei "geaendert" `beiAenderung`.
// Bei Verbindungsverlust wird alle 2 s neu verbunden.
async function halteVerbindung(beiAenderung, beiVerlust) {
  const status = document.getElementById("status");
  const zeige = (an) => { status.hidden = !an; if (an && beiVerlust) beiVerlust(); };
  let port = 0;
  // MT3-2: Reißt das WLAN lautlos ab, meldet der Browser nichts. Der Rechner sendet alle 5 s „puls“.
  let aktuell = null, zuletzt = 0;
  setInterval(() => {
    if (!zuletzt || Date.now() - zuletzt < 13000) return;
    zuletzt = 0;
    aktuell.onclose = aktuell.onmessage = null;
    aktuell.close();
    zeige(true);
    verbinde();
  }, 2000);
  const verbinde = async () => {
    try {
      if (!port) port = (await holeJson("/api/info")).websocketPort;
      const ws = new WebSocket("ws://" + location.hostname + ":" + port);
      aktuell = ws;
      ws.onopen = () => { zeige(false); holeSprache().then(beiAenderung); };
      ws.onmessage = (m) => {
        // "leitung": Sitzungen der Turnierleitung geändert (z. B. widerrufen).
        try { const e = JSON.parse(m.data).ereignis; if (e === "puls") zuletzt = Date.now(); if (e === "geaendert" || e === "leitung") holeSprache().then(beiAenderung); } catch (e) { /* ignorieren */ }
      };
      ws.onclose = () => { zuletzt = 0; zeige(true); setTimeout(verbinde, 2000); };
      ws.onerror = () => ws.close();
    } catch (e) {
      zeige(true);
      setTimeout(verbinde, 2000);
    }
  };
  verbinde();
}

function startTabelle(turnier, zeilen) {
  const t = el("table");
  const kopf = el("tr");
  ["Nr.", "Starter", "Verein"].forEach((s, i) => kopf.appendChild(el("th", i === 0 ? "zahl" : "", T(s))));
  t.appendChild(kopf);
  zeilen.forEach((s) => {
    const z = el("tr");
    z.appendChild(el("td", "zahl", s.startnummer || ""));
    z.appendChild(el("td", "", paarName(s)));
    z.appendChild(el("td", "", s.club && s.club.name));
    t.appendChild(z);
  });
  return t;
}

function ergebnisTabelle(erg, zeilen) {
  const ajs = erg.art === "absolut"; // absolute Wertung: Punkte statt Tanzplätze
  if (erg.art === "sichtung") { // TAF-Sichtung: nur Klassen, weder Plätze noch Punkte
    const t = el("table"), kopf = el("tr");
    [["Klasse", ""], ["Nr.", "zahl"], ["Starter", ""], ["Verein", "verein"]].forEach(([x, k]) => kopf.appendChild(el("th", k, T(x))));
    t.appendChild(kopf);
    zeilen.forEach((s) => {
      const z = el("tr");
      [[s.klasse, "platz"], [s.startnummer, "zahl"], [s.namen, ""], [s.verein, "verein"]].forEach(([x, k]) => z.appendChild(el("td", k, x)));
      t.appendChild(z);
    });
    return t;
  }
  // Punkte je Tanz und die Plätze von zehn Tänzen ließen den Namen keinen Platz.
  // Kombiniertes Turnier: Tanzplätze aus dem gemeinsamen Feld passten nicht zum Platz im eigenen Turnier.
  const t = el("table", (ajs || erg.gemeinsam || erg.taenze.length > 5 ? "ohnetaenze" : "") + (erg.gemeinsam ? " ohnesumme" : ""));
  const kopf = el("tr");
  kopf.appendChild(el("th", "zahl", T("Platz")));
  kopf.appendChild(el("th", "zahl", T("Nr.")));
  kopf.appendChild(el("th", "", T("Starter")));
  kopf.appendChild(el("th", "verein", T("Verein")));
  erg.taenzeKurz.forEach((x) => kopf.appendChild(el("th", "zahl tanz", x)));
  kopf.appendChild(el("th", "zahl summe", T(ajs ? "Punkte" : "Summe")));
  t.appendChild(kopf);
  zeilen.forEach((s) => {
    const z = el("tr");
    z.appendChild(el("td", "zahl platz" + (s.geteilt ? " geteilt" : ""), s.platzText));
    z.appendChild(el("td", "zahl", s.startnummer));
    z.appendChild(el("td", "", s.namen));
    z.appendChild(el("td", "verein", s.verein));
    const je = (ajs ? s.tanzpunkte : s.tanzplaetze) || erg.taenzeKurz.map(() => "–"); // Disqualifizierte ohne Punkte
    je.forEach((p) => z.appendChild(el("td", "zahl tanz", ajs ? p : zahl(p))));
    z.appendChild(el("td", "zahl summe", ajs ? s.punkte || "–" : s.summe === undefined ? "–" : zahl(s.summe)));
    t.appendChild(z);
  });
  return t;
}

function turnierBeschreibung(t) {
  return [t.startgruppe, t.startklasse, t.turnierart].filter(Boolean).join(" ");
}

// Kombiniertes Turnier: „getanzt mit Jugend B Latein“, sonst leer.
function kombinationstext(t) {
  return (t.kombiniertMit || []).length ? T("getanzt mit {0}", t.kombiniertMit.map((x) => x.turnier).join(", ")) : "";
}

function statusklasse(text) {
  const s = String(text || "").toLowerCase();
  if (s.includes("abgeschlossen")) return "erledigt";
  if (s.includes("ausgefallen")) return "ausgefallen";
  if (s.includes("block")) return "blockiert";
  if (s.includes("wart") || s.includes("offen")) return "wartet";
  if (s.includes("läuft") || s.includes("laeuft")) return "laeuft";
  return "bereit";
}
// Zeichen zum Zustand (Design-System: Farbe trägt nie allein), wie am Turnierrechner.
const STATUSZEICHEN = { bereit: "○", laeuft: "●", wartet: "◷", blockiert: "⚠", erledigt: "✓", ausgefallen: "⊘" };
function statuszeichen(text) { return STATUSZEICHEN[statusklasse(text)] + " "; }

async function ladeTurnier(id) {
  const [v, erg] = await Promise.all([
    holeJson(mitSprache("/api/veranstaltung")),
    holeJson(mitSprache("/api/turnier/" + encodeURIComponent(id) + "/ergebnis")).catch(() => null),
  ]);
  const turnier = (v.turniere || []).find((t) => String(t.id) === String(id));
  return { v, turnier, erg };
}

// ---- Übersicht ----
function seiteUebersicht() {
  const wurzel = document.getElementById("wurzel");
  const lade = async () => {
    const v = await holeJson(mitSprache("/api/veranstaltung"));
    leere(wurzel);
    const kopf = el("div", "kopfleiste");
    kopf.appendChild(el("h1", "", v.titel || "Tanzturnier"));
    kopf.appendChild(sprachknopf());
    wurzel.appendChild(kopf);
    // Saalmonitor: Rotation über alle Turniere des Tages, je Fläche eine eigene.
    const saal = el("div", "kachel");
    const saalTitel = el("div", "titel", T("Saalmonitor"));
    saalTitel.appendChild(el("div", "hinweis", T("zeigt reihum Auslosung, Qualifizierte und Ergebnisse des Tages")));
    saal.appendChild(saalTitel);
    const rot = el("a", "knopf", T("Monitor (Rotation)")); rot.href = mitWahl("/monitor");
    saal.appendChild(rot);
    (v.flaechen || []).forEach((f) => {
      const k = el("a", "knopf", T("Monitor Fläche {0}", f.kuerzel || f.id)); k.href = mitWahl("/monitor?flaeche=" + encodeURIComponent(f.id));
      saal.appendChild(k);
    });
    wurzel.appendChild(saal);
    // Zeitplan-Displays: alle Flächen oder je Fläche eines, auch englisch.
    const plan = el("div", "kachel");
    const planTitel = el("div", "titel", T("Zeitplan"));
    planTitel.appendChild(el("div", "hinweis", T("zeigt laufende und nächste Blöcke, Verspätung und Uhr")));
    plan.appendChild(planTitel);
    const verweis = (text, adresse) => { const k = el("a", "knopf", text); k.href = adresse; plan.appendChild(k); return k; };
    verweis((v.flaechen || []).length > 1 ? T("Alle Flächen") : T("Zeitplan"), planAdresse("", englisch()));
    if ((v.flaechen || []).length > 1)
      v.flaechen.forEach((f) => verweis(T("Fläche {0}", f.kuerzel || f.id), planAdresse(f.id, englisch())));
    mitFlagge(verweis("", planAdresse("", !englisch())), englisch() ? "de" : "en");
    wurzel.appendChild(plan);
    if (!(v.turniere || []).length) wurzel.appendChild(el("p", "hinweis", T("Noch keine Turniere.")));
    (v.turniere || []).forEach((t) => {
      const k = el("div", "kachel");
      const titel = el("div", "titel", t.titel);
      titel.appendChild(el("div", "hinweis", [turnierBeschreibung(t), kombinationstext(t), T("{0} Starter", (t.starter || []).length)].filter(Boolean).join(" · ")));
      k.appendChild(titel);
      const m = el("a", "knopf", T("Monitor")); m.href = mitWahl("/monitor?turnier=" + encodeURIComponent(t.id));
      const b = el("a", "knopf", T("Turnierleitung")); b.href = "/tablet#a=turnier&t=" + encodeURIComponent(t.fuehrend || t.id);
      k.appendChild(m); k.appendChild(b);
      wurzel.appendChild(k);
    });
  };
  halteVerbindung(() => lade().catch(() => {}));
}

// ---- Saalmonitor (Rotation) ----
// Lädt die fertige Bildschirmfolge von /api/monitor (Parameter der Adresszeile
// werden durchgereicht), blättert selbst nach Anzeigedauer und lädt nur bei
// „geaendert“ neu. Von vorn beginnt sie nur, wenn sich die Version ändert.
function uhrzeit() {
  return new Date().toLocaleTimeString("de-DE", { hour: "2-digit", minute: "2-digit" });
}

function zahlenRaster(nummern, klasse) {
  const r = el("div", "raster" + (klasse ? " " + klasse : ""));
  nummern.forEach((n) => r.appendChild(el("div", "nummer", n)));
  return r;
}

function zeilenTabelle(b) {
  const mitPlatz = b.art === "ergebnis";
  const t = el("table", "liste");
  const kopf = el("tr");
  if (mitPlatz) kopf.appendChild(el("th", "zahl", T("Platz")));
  kopf.appendChild(el("th", "zahl", T("Nr.")));
  kopf.appendChild(el("th", "", T("Starter")));
  kopf.appendChild(el("th", "verein", T("Verein")));
  t.appendChild(kopf);
  (b.zeilen || []).forEach((z) => {
    const r = el("tr");
    if (mitPlatz) r.appendChild(el("td", "zahl platz", z.platz));
    r.appendChild(el("td", "zahl", z.startnummer || "")); // R2-DTV-1: 0 = noch verdeckt
    r.appendChild(el("td", "", z.name));
    r.appendChild(el("td", "verein", z.verein));
    t.appendChild(r);
  });
  return t;
}

function planTabelle(b) {
  const t = el("table", "plan");
  (b.bloecke || []).forEach((x) => {
    const r = el("tr", x.laeuft ? "laeuft" : "");
    r.appendChild(el("td", "zahl", x.laeuft ? "▶ " + T("Jetzt") : x.zeit));
    r.appendChild(el("td", "", x.turnier || x.text));
    r.appendChild(el("td", "", x.turnier ? x.text : ""));
    t.appendChild(r);
  });
  return t;
}

function seiteRotation(wurzel) {
  document.body.classList.add("rotation");
  const anfrage = "/api/monitor" + location.search;
  let folge = [];
  let titel = "";
  let version = null;
  let index = 0;
  let takt = null;

  const tafel = () => {
    // Nichts zu zeigen: ruhige Tafel mit Veranstaltungstitel und Uhrzeit.
    const t = el("div", "tafel");
    t.appendChild(el("div", "tafeltitel", titel || "Tanzturnier"));
    t.appendChild(el("div", "uhr", uhrzeit()));
    return t;
  };

  const bildschirm = (b) => {
    const s = el("div", "bild bild-" + b.art);
    if (b.art === "titel") {
      const t = el("div", "tafel");
      t.appendChild(el("div", "tafeltitel", b.ueberschrift));
      if (b.untertitel) t.appendChild(el("div", "tafelort", b.untertitel));
      t.appendChild(el("div", "uhr", uhrzeit()));
      s.appendChild(t);
      return s;
    }
    const kopf = el("div", "kopf");
    kopf.appendChild(el("h1", "", b.turnier));
    kopf.appendChild(el("div", "art", b.ueberschrift));
    s.appendChild(kopf);
    if (b.untertitel) s.appendChild(el("div", "untertitel", b.untertitel));
    const inhalt = el("div", "inhalt");
    if (b.gruppen) {
      b.gruppen.forEach((g) => {
        const block = el("div", "gruppe");
        block.appendChild(el("div", "gruppenname", g.name));
        block.appendChild(zahlenRaster(g.nummern || []));
        inhalt.appendChild(block);
      });
    } else if (b.nummern) {
      inhalt.appendChild(zahlenRaster(b.nummern, "gross"));
    } else if (b.bloecke) {
      inhalt.appendChild(planTabelle(b));
    } else if (b.zeilen) {
      inhalt.appendChild(zeilenTabelle(b));
    }
    s.appendChild(inhalt);
    return s;
  };

  const zeige = () => {
    leere(wurzel);
    if (!folge.length) {
      wurzel.appendChild(tafel());
      return;
    }
    if (index >= folge.length) index = 0;
    const b = folge[index];
    const seitensprache = sprache; // R2-MOD-3: Beschriftungen in der Sprache des Turniers
    if (b.sprache) sprache = b.sprache;
    wurzel.appendChild(bildschirm(b));
    sprache = seitensprache;
    const fuss = el("div", "fortschritt");
    if (b.teile > 1) fuss.appendChild(el("span", "", T("Teil {0} von {1}", b.teil, b.teile) + " · "));
    fuss.appendChild(el("span", "", (index + 1) + " / " + folge.length));
    wurzel.appendChild(fuss);
    // Lange Listen und umgebrochene Namen: Schrift verkleinern, bis alles
    // sichtbar ist. Sonst fehlten im Saal die letzten Zeilen.
    const inhalt = wurzel.querySelector(".inhalt");
    for (let g = 100; inhalt && g > 45 && inhalt.scrollHeight > inhalt.clientHeight + 1; g -= 3)
      inhalt.style.setProperty("--groesse", g / 100);
  };

  const weiter = () => {
    clearTimeout(takt);
    if (folge.length) {
      const dauer = Math.min(120, Math.max(3, Number(folge[index] && folge[index].dauer) || 10));
      takt = setTimeout(() => { index = (index + 1) % folge.length; zeige(); weiter(); }, dauer * 1000);
    } else {
      // Leere Tafel: nur die Uhr fortschreiben (kein Netzverkehr).
      takt = setTimeout(() => { zeige(); weiter(); }, 15000);
    }
  };

  const lade = async () => {
    const d = await holeJson(mitSprache(anfrage));
    titel = d.titel || "";
    if (d.version === version) { // gleicher Inhalt: weiterblättern wie bisher
      folge = Array.isArray(d.bildschirme) ? d.bildschirme : []; // nur Zeiten im Zeitplan können neu sein
      return;
    }
    version = d.version;
    folge = Array.isArray(d.bildschirme) ? d.bildschirme : [];
    index = 0;
    zeige();
    weiter();
  };

  zeige();
  weiter();
  // Sofort laden, nicht erst nach dem Aufbau der WebSocket-Verbindung; bei
  // Verbindungsverlust bleibt der letzte Stand stehen.
  lade().catch(() => {});
  // Zeiten im Zeitplan rücken auch ohne Meldung weiter.
  setInterval(() => { if (folge.some((b) => b.art === "zeitplan")) lade().catch(() => {}); }, 30000);
  halteVerbindung(() => lade().catch(() => {}));
}

// ---- Monitor ----
function seiteMonitor() {
  const wurzel = document.getElementById("wurzel");
  const id = new URLSearchParams(location.search).get("turnier");
  if (id === null) { seiteRotation(wurzel); return; } // ohne ?turnier= die Rotation
  let daten = null;
  let seite = 0;

  const zeichne = () => {
    leere(wurzel);
    if (!daten || !daten.turnier) {
      wurzel.appendChild(el("p", "hinweis", id ? T("Turnier nicht gefunden.") : T("Bitte ?turnier=<Nummer> angeben.")));
      return;
    }
    const { turnier, erg } = daten;
    const ergebnis = erg && erg.vollstaendig && erg.starter.length > 0;
    const kopf = el("div", "kopf");
    kopf.appendChild(el("h1", "", [turnier.titel].concat(ergebnis || turnier.fuehrend ? [] : (turnier.kombiniertMit || []).map((x) => x.turnier)).join(" / ")));
    kopf.appendChild(el("div", "art", ergebnis ? T("Endergebnis") : T("Startliste")));
    wurzel.appendChild(kopf);
    const alle = ergebnis ? erg.starter : turnier.starter || [];
    const tabelle = (teil) => (ergebnis ? ergebnisTabelle(erg, teil) : startTabelle(turnier, teil));
    // So viele Zeilen, dass jede Seite ganz auf den Bildschirm passt, auch mit umgebrochenen Namen.
    let proSeite = Math.max(4, Math.floor((window.innerHeight * 0.8) / (Math.min(window.innerHeight * 0.036, window.innerWidth * 0.03) * 1.7)));
    const passt = () => {
      for (let i = 0; i < alle.length; i += proSeite) {
        const probe = wurzel.appendChild(tabelle(alle.slice(i, i + proSeite)));
        const unten = probe.getBoundingClientRect().bottom;
        probe.remove();
        if (unten > window.innerHeight * 0.93) return false;
      }
      return true;
    };
    while (proSeite > 1 && !passt()) proSeite -= 1;
    const seiten = Math.max(1, Math.ceil(alle.length / proSeite));
    if (seite >= seiten) seite = 0;
    const teil = alle.slice(seite * proSeite, (seite + 1) * proSeite);
    wurzel.appendChild(tabelle(teil));
    if (seiten > 1) wurzel.appendChild(el("div", "seite", T("Seite {0} von {1}", seite + 1, seiten)));
  };

  const lade = async () => {
    if (!id) { zeichne(); return; }
    daten = await ladeTurnier(id);
    zeichne();
  };
  setInterval(() => { seite += 1; zeichne(); }, 8000);
  window.addEventListener("resize", zeichne);
  zeichne();
  lade().catch(() => {}); // sofort laden, nicht erst nach dem Verbindungsaufbau
  halteVerbindung(() => lade().catch(() => {}));
}

// ---- Tablet der Turnierleitung ----
// Nur nach Kopplung: einmal den Code aus der App eingeben, danach schickt das
// Gerät die Sitzungskennung im Kopf „Authorization“ (wie die digitale
// Wertung, Ablage ebenso in localStorage). Ansicht, Reiter und Runde stehen im
// Adressanker (#t=…&r=…&n=…), nie eine Kennung. Eingriffe: der Beginn
// eines Blocks im Zeitplan und, wenn eingeschaltet, die Anwesenheit.
const LEITUNG = {
  sitzungSchluessel: "tz-leitung-sitzung",
  geraetSchluessel: "tz-leitung-geraet",
  flaecheSchluessel: "tz-leitung-flaeche",
  markenSchluessel: "tz-leitung-marken",
  reiter: [["starter", "Starter"], ["auslosung", "Auslosung"], ["zwischenstand", "Zwischenstand"],
           ["wertung", "Wertung"], ["ergebnis", "Ergebnis"], ["vorstellung", "Vorstellung"]],
};

function lsLies(k, vorgabe) { try { const v = localStorage.getItem(k); return v === null ? vorgabe : JSON.parse(v); } catch (e) { return vorgabe; } }
function lsSchreib(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) { /* voll oder gesperrt */ } }
function lsWeg(k) { try { localStorage.removeItem(k); } catch (e) { /* egal */ } }

// Abstreichen: Markierungen nur im Gerät, je Turnier/Runde/Reiter, Verfall nach 24 h.
const marken = {
  alle() {
    const m = lsLies(LEITUNG.markenSchluessel, {});
    const grenze = Date.now() - 24 * 3600 * 1000;
    let geaendert = false;
    Object.keys(m).forEach((k) => { if (!m[k] || m[k].zeit < grenze) { delete m[k]; geaendert = true; } });
    if (geaendert) lsSchreib(LEITUNG.markenSchluessel, m);
    return m;
  },
  liste(bereich) { const e = marken.alle()[bereich]; return e ? e.liste : []; },
  umschalten(bereich, id) {
    const m = marken.alle();
    const e = m[bereich] || { zeit: Date.now(), liste: [] };
    const i = e.liste.indexOf(id);
    if (i >= 0) e.liste.splice(i, 1); else e.liste.push(id);
    e.zeit = Date.now();
    m[bereich] = e;
    lsSchreib(LEITUNG.markenSchluessel, m);
    return i < 0;
  },
  loeschen(bereich) { const m = marken.alle(); delete m[bereich]; lsSchreib(LEITUNG.markenSchluessel, m); },
};

function seiteTablet() {
  const wurzel = document.getElementById("wurzel");
  let sitzung = lsLies(LEITUNG.sitzungSchluessel, null);
  let geraet = lsLies(LEITUNG.geraetSchluessel, null);
  if (!geraet) { geraet = "Tablet " + Math.floor(Math.random() * 9000 + 1000); lsSchreib(LEITUNG.geraetSchluessel, geraet); }

  const anker = () => {
    const p = new URLSearchParams(location.hash.slice(1));
    return { ansicht: p.get("a") || "start", turnier: p.get("t"), reiter: p.get("r") || "starter", runde: p.get("n") };
  };
  const setzeAnker = (z) => {
    const p = new URLSearchParams();
    if (z.ansicht && z.ansicht !== "start") p.set("a", z.ansicht);
    if (z.turnier) p.set("t", z.turnier);
    if (z.reiter && z.ansicht === "turnier") p.set("r", z.reiter);
    if (z.runde !== null && z.runde !== undefined && z.runde !== "" && z.ansicht === "turnier") p.set("n", z.runde);
    history.replaceState(null, "", location.pathname + (p.toString() ? "#" + p.toString() : ""));
  };

  const ohneSitzung = () => {
    sitzung = null;
    lsWeg(LEITUNG.sitzungSchluessel);
    zeigeKopplung();
  };

  const api = async (pfad) => {
    // R2-MT-13: Mit Zeitgrenze, sonst hält eine hängende Abfrage alle folgenden auf.
    const antwort = await fetch(mitSprache(pfad), { cache: "no-store", headers: { Authorization: "Bearer " + sitzung }, signal: AbortSignal.timeout(8000) });
    if (antwort.status === 401) { ohneSitzung(); throw new Error("ohne Sitzung"); }
    if (!antwort.ok) throw new Error(pfad + ": " + antwort.status);
    return antwort.json();
  };

  // ---- Code-Eingabe ----
  function zeigeKopplung(meldung) {
    leere(wurzel);
    const k = el("form", "kopplung");
    k.appendChild(sprachknopf());
    k.appendChild(el("h1", "", T("Turnierleitung")));
    k.appendChild(el("p", "", T("Bitte den Kopplungscode eingeben. Er steht am Turnierrechner im Turnierfenster in „Digis einrichten …“ unter „Tablet der Turnierleitung …“.")));
    const feld = el("input", "codefeld");
    feld.type = "text"; feld.autocomplete = "off"; feld.autocapitalize = "characters"; feld.spellcheck = false;
    feld.maxLength = 16; feld.setAttribute("aria-label", T("Kopplungscode")); feld.placeholder = "Code";
    k.appendChild(feld);
    const knopf = el("button", "knopf haupt", T("Koppeln")); knopf.type = "submit";
    k.appendChild(knopf);
    const hinweis = el("p", "fehlerhinweis", meldung || "");
    k.appendChild(hinweis);
    k.onsubmit = async (e) => {
      e.preventDefault();
      knopf.disabled = true;
      try {
        const a = await fetch("/api/kopplung/leitung", {
          method: "POST", cache: "no-store", headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ code: feld.value, geraet }),
        });
        const d = await a.json().catch(() => ({}));
        if (a.ok && d.sitzung) {
          sitzung = d.sitzung;
          lsSchreib(LEITUNG.sitzungSchluessel, sitzung);
          feld.value = "";
          lade();
          return;
        }
        hinweis.textContent = a.status === 429 ? T("Zu viele falsche Eingaben. Bitte {0} s warten.", d.sekunden || 30)
                                               : T("Der Code stimmt nicht.");
      } catch (err) {
        hinweis.textContent = T("Keine Verbindung zum Turnierrechner.");
      }
      knopf.disabled = false;
    };
    wurzel.appendChild(k);
    feld.focus();
  }

  // ---- Bausteine ----
  const leiste = (zurueck) => {
    const l = el("div", "kopfleiste");
    if (zurueck) {
      const z = el("button", "knopf", T("‹ Turniere")); z.type = "button";
      z.onclick = () => { setzeAnker({ ansicht: "start" }); lade(); };
      l.appendChild(z);
    }
    const b = el("button", "knopf" + (anker().ansicht === "besetzung" ? " aktiv" : ""), T("Besetzung")); b.type = "button";
    b.onclick = () => { setzeAnker({ ansicht: "besetzung" }); lade(); };
    l.appendChild(b);
    const p = el("button", "knopf" + (anker().ansicht === "zeitplan" ? " aktiv" : ""), T("Zeitplan")); p.type = "button";
    p.onclick = () => { setzeAnker({ ansicht: "zeitplan" }); lade(); };
    l.appendChild(p);
    l.appendChild(sprachknopf());
    return l;
  };
  const tabelle = (koepfe, zeilen, klasse) => {
    const t = el("table", klasse || "");
    const k = el("tr");
    koepfe.forEach((h) => k.appendChild(el("th", h[1] || "", T(h[0]))));
    t.appendChild(k);
    zeilen.forEach((z) => t.appendChild(z));
    return t;
  };
  const zeile = (zellen) => {
    const r = el("tr");
    zellen.forEach((c) => {
      const f = r.appendChild(el("td", c[1] || "", c[0]));
      if (c[2]) f.appendChild(el("div", "vereinklein", c[2])); // nur am Handy sichtbar
    });
    return r;
  };

  // ---- Zeitplan ----
  // Beginn eines Blocks melden oder zurücknehmen, danach neu laden. Während der
  // Anfrage sind alle Meldeknöpfe gesperrt (Doppeltippen).
  const melde = async (position, zurueck) => {
    document.querySelectorAll(".meldeknopf").forEach((k) => { k.disabled = true; });
    let grund = "";
    try {
      const a = await fetch(mitSprache("/api/leitung/zeitplan/" + (zurueck ? "zurueck" : "start")), {
        method: "POST", cache: "no-store",
        headers: { "Content-Type": "application/json", Authorization: "Bearer " + sitzung },
        body: JSON.stringify({ position }),
      });
      if (a.status === 401) { ohneSitzung(); return; }
      if (!a.ok) grund = (await a.json().catch(() => ({}))).grund || T("Das hat nicht geklappt.");
    } catch (e) {
      grund = T("Keine Verbindung zum Turnierrechner. Nicht gemeldet.");
    }
    await lade();
    if (grund) alert(grund);
  };
  const meldeknopf = (text, position, zurueck) => {
    const k = el("button", "knopf meldeknopf" + (zurueck ? "" : " aktiv"), text); k.type = "button";
    k.onclick = () => {
      if (zurueck && !confirm(T("Den gemeldeten Beginn zurücknehmen?"))) return;
      melde(position, zurueck);
    };
    return k;
  };
  const zeigeZeitplan = (d) => {
    leere(wurzel);
    wurzel.appendChild(el("h1", "", T("Zeitplan")));
    wurzel.appendChild(leiste(true));
    if (!(d.flaechen || []).length) { wurzel.appendChild(el("p", "hinweis gross", T("Der Zeitplan ist noch nicht veröffentlicht."))); return; }
    wurzel.appendChild(el("p", "hinweis", d.tag));
    const gewaehlt = String(lsLies(LEITUNG.flaecheSchluessel, ""));
    const zeigen = d.flaechen.filter((f) => !gewaehlt || String(f.id) === gewaehlt);
    (zeigen.length ? zeigen : d.flaechen).forEach((f) => {
      const h = el("h2", "", f.name ? T("Fläche {0}", f.name) : T("Ohne Fläche"));
      if (f.verspaetung) h.appendChild(el("span", f.spaet ? "verspaetet" : "", " · " + f.verspaetung));
      wurzel.appendChild(h);
      f.punkte.forEach((b) => {
        const z = el("div", "planblock " + b.stand);
        const zeit = el("div", "zeit");
        zeit.appendChild(el("strong", "", (b.stand === "laeuft" ? "▶ " : b.stand === "beendet" ? "✓ " : "") + (b.zeit || "")));
        if (b.geplant && b.geplant !== b.zeit) zeit.appendChild(el("div", "", T("geplant {0}", b.geplant)));
        if (b.geschaetzt) zeit.appendChild(el("div", "", T("geschätzt")));
        z.appendChild(zeit);
        const was = el("div", "was");
        was.appendChild(el("strong", "", b.turnier || b.text));
        if (b.turnier) was.appendChild(el("div", "", b.text));
        z.appendChild(was);
        if (b.startbar) z.appendChild(meldeknopf(T("▶ Start melden"), b.position, false));
        if (b.ruecknehmbar) z.appendChild(meldeknopf(T("↶ Start zurücknehmen"), b.position, true));
        wurzel.appendChild(z);
      });
    });
  };

  // ---- Startseite ----
  const zeigeStart = (u) => {
    leere(wurzel);
    wurzel.appendChild(el("h1", "", u.titel || T("Turnierleitung")));
    wurzel.appendChild(leiste(false));
    if ((u.flaechen || []).length > 1) {
      const wahl = el("div", "leiste");
      const gewaehlt = String(lsLies(LEITUNG.flaecheSchluessel, ""));
      [{ id: "", kuerzel: T("Alle Flächen") }].concat(u.flaechen).forEach((f) => {
        const k = el("button", "knopf" + (String(f.id) === gewaehlt ? " aktiv" : ""), f.id === "" ? f.kuerzel : T("Fläche {0}", f.kuerzel || f.id));
        k.type = "button";
        k.onclick = () => { lsSchreib(LEITUNG.flaecheSchluessel, String(f.id)); lade(); };
        wahl.appendChild(k);
      });
      wurzel.appendChild(wahl);
    }
    wurzel.appendChild(el("p", "hinweis", T("Turniere am {0}", u.tagText || u.tag || "")));
    if (!(u.turniere || []).length) wurzel.appendChild(el("p", "hinweis", T("Keine Turniere an diesem Tag.")));
    const raster = el("div", "kacheln");
    (u.turniere || []).forEach((t) => {
      const k = el("button", "turnierkachel"); k.type = "button";
      k.appendChild(el("div", "titel", t.titel));
      k.appendChild(el("div", "zeit", [t.uhrzeit ? T("{0} Uhr", t.uhrzeit) : "", t.flaeche ? T("Fläche {0}", t.flaeche) : ""].filter(Boolean).join(" · ")));
      k.appendChild(el("div", "zustand status-" + statusklasse(t.zustandDe || t.zustand),
                       statuszeichen(t.zustandDe || t.zustand) + t.zustand + (t.runde ? " · " + t.runde : "")));
      k.appendChild(el("div", "hinweis", T("{0} Starter, {1} anwesend", t.starter, t.anwesend)));
      if (kombinationstext(t)) k.appendChild(el("div", "hinweis", kombinationstext(t)));
      k.onclick = () => { setzeAnker({ ansicht: "turnier", turnier: String(t.fuehrend || t.id), reiter: "starter" }); lade(); };
      raster.appendChild(k);
    });
    wurzel.appendChild(raster);
  };

  // ---- Besetzung ----
  const zeigeBesetzung = (b) => {
    leere(wurzel);
    wurzel.appendChild(el("h1", "", T("Besetzung")));
    wurzel.appendChild(leiste(true));
    const liste = [];
    if (b.veranstalter) liste.push(zeile([[T("Veranstalter")], [b.veranstalter]]));
    if (b.ausrichter) liste.push(zeile([[T("Ausrichter")], [b.ausrichter]]));
    (b.funktionen || []).forEach((f) => f.personen.forEach((p) => liste.push(zeile([[f.aufgabe], [p.name + (p.verein ? " (" + p.verein + ")" : "")]]))));
    if (liste.length) wurzel.appendChild(tabelle([["Aufgabe"], ["Name"]], liste));
    if (!liste.length && !(b.turniere || []).length) wurzel.appendChild(el("p", "hinweis gross", T("Noch niemand eingetragen.")));
    (b.turniere || []).forEach((t) => {
      wurzel.appendChild(el("h2", "", t.titel));
      const z = (t.rollen || []).map((r) => zeile([[r.aufgabe], [r.name]]));
      (t.wertungsgericht || []).forEach((w) => z.push(zeile([[T("Wertungsrichter {0}", w.kennung)], [w.name + (w.ausgefallen ? " – " + T("ausgefallen") : "") + (w.verein || w.land ? " (" + [w.verein, w.land].filter(Boolean).join(" · ") + ")" : "")]])));
      wurzel.appendChild(tabelle([["Aufgabe"], ["Name"]], z));
    });
  };

  // ---- Turnier ----
  const abstreichbar = (knoten, bereich, id) => {
    knoten.classList.add("abstreichbar");
    if (marken.liste(bereich).indexOf(id) >= 0) knoten.classList.add("erledigt");
    knoten.onclick = () => knoten.classList.toggle("erledigt", marken.umschalten(bereich, id));
  };
  const loeschKnopf = (bereich) => {
    const k = el("button", "knopf leise", T("Alle Markierungen dieser Runde löschen")); k.type = "button";
    k.onclick = () => {
      if (!confirm(T("Alle Markierungen dieser Runde auf diesem Gerät löschen?"))) return;
      marken.loeschen(bereich);
      document.querySelectorAll(".erledigt").forEach((n) => n.classList.remove("erledigt"));
    };
    return k;
  };
  const grund = (d) => { if (d.grund) { wurzel.appendChild(el("p", "hinweis gross", d.grund)); return true; } return false; };

  // Anwesenheit setzen (nur wenn am Turnierrechner eingeschaltet). „offen“ geht
  // mit einem Tippen auf „anwesend“; alles andere erst nach dem Aufklappen, damit
  // ein Fehlgriff nichts zurücknimmt.
  const VERMERKE = [["anwesend", "anwesend"], ["offen", "offen"], ["entschuldigt", "fehlt entschuldigt"], ["fehlt", "fehlt"]];
  let aufgeklappt = ""; // Turnier|Starter mit sichtbarer Auswahl, übersteht das Neuladen
  // Nach einem Tippen verschieben sich Zeilen; ein Doppeltipp träfe sonst das nächste Paar.
  let tippsperre = 0;
  const ladeRuhig = async () => {
    if (laedt) await new Promise((fertig) => { const w = setInterval(() => { if (!laedt) { clearInterval(w); fertig(); } }, 50); });
    await lade();
    tippsperre = Date.now() + 500;
  };
  const setzeAnwesenheit = async (s, neu) => {
    document.querySelectorAll(".anwknopf").forEach((k) => { k.disabled = true; });
    aufgeklappt = "";
    let grund = "";
    try {
      const a = await fetch(mitSprache("/api/leitung/anwesenheit"), {
        method: "POST", cache: "no-store",
        headers: { "Content-Type": "application/json", Authorization: "Bearer " + sitzung },
        body: JSON.stringify({ turnier: Number(anker().turnier), starter: s.id, vorher: s.vermerk, neu }),
        signal: AbortSignal.timeout(10000),
      });
      if (a.status === 401) { ohneSitzung(); return; }
      if (!a.ok) grund = (await a.json().catch(() => ({}))).grund || T("Das hat nicht geklappt.");
    } catch (e) {
      grund = T("Der Turnierrechner hat nicht bestätigt. Bitte den Stand prüfen und wenn nötig noch einmal tippen.");
    }
    await ladeRuhig();
    document.querySelectorAll(".anwknopf").forEach((k) => { k.disabled = false; }); // falls das Laden scheiterte
    if (grund) alert(s.startnummer + " " + s.name + ": " + grund);
  };
  const anwknopf = (text, klasse, tun) => {
    const k = el("button", "knopf anwknopf" + klasse, text); k.type = "button";
    k.onclick = () => { if (Date.now() >= tippsperre) tun(); };
    return k;
  };
  const anwesenheitszelle = (s) => {
    const f = el("td", "anw");
    const schluessel = anker().turnier + "|" + s.id;
    const klappe = () => { aufgeklappt = aufgeklappt === schluessel ? "" : schluessel; ladeRuhig(); };
    const block = el("div", "anwknoepfe");
    if (aufgeklappt === schluessel) {
      VERMERKE.forEach(([v, text]) => block.appendChild(anwknopf(T(text), v === s.vermerk ? " aktiv" : "",
        () => { if (v === s.vermerk) klappe(); else setzeAnwesenheit(s, v); })));
      block.appendChild(anwknopf(T("Abbrechen"), " leise", klappe));
    } else if (s.vermerk === "offen") {
      f.appendChild(el("div", "anwoffen", s.anwesenheit));
      block.appendChild(anwknopf(T("anwesend melden"), "", () => setzeAnwesenheit(s, "anwesend")));
      const mehr = anwknopf("…", " schmal", klappe); mehr.setAttribute("aria-label", T("Andere Anwesenheit wählen"));
      block.appendChild(mehr);
    } else {
      block.appendChild(anwknopf((s.vermerk === "anwesend" ? "✓ " : "✗ ") + s.anwesenheit, " gesetzt " + s.vermerk, klappe));
    }
    f.appendChild(block);
    return f;
  };
  const vereinLand = (s) => [s.verein, s.land].filter(Boolean).join(" · ");
  const zeigeStichrunden = (d) => (d.stichrunden || []).forEach((r) => {
    wurzel.appendChild(el("h2", "", r.rundenname));
    wurzel.appendChild(el("p", "hinweis gross", T("Tänze: {0}", r.taenze.join(", "))));
    wurzel.appendChild(tabelle([["Nr.", "zahl"], ["Starter"], ["Verein", "verein"]],
      r.zeilen.map((s) => zeile([[s.startnummer, "zahl"], [s.name, "", vereinLand(s)], [vereinLand(s), "verein"]]))));
  });
  const teilStarter = (d) => {
    wurzel.appendChild(el("p", "hinweis", T("{0} gemeldet, {1} anwesend", d.gemeldet, d.anwesend)));
    if (d.hinweis) wurzel.appendChild(el("p", "hinweis", d.hinweis));
    wurzel.appendChild(tabelle([["Nr.", "zahl"], ["Starter"], ["Verein", "verein"], ["Anwesenheit"]],
      (d.zeilen || []).map((s) => {
        const r = zeile([[s.startnummer, "zahl"], [s.name, "", vereinLand(s)], [vereinLand(s), "verein"]]);
        if (s.weitere) r.children[1].appendChild(el("div", "weitere", T("Auch noch offen: {0}", s.weitere.map((w) => w.turnier).join(", "))));
        r.appendChild(s.vermerk ? anwesenheitszelle(s) : el("td", "anw " + (s.anwesenheitDe || s.anwesenheit).replace(/ /g, "-"), s.anwesenheit));
        return r;
      })));
  };
  const teilVorstellung = (d, z) => {
    const bereich = z.turnier + (d.runde >= 0 ? "|" + d.runde : "") + "|vorstellung"; // je Runde eigene Häkchen
    wurzel.appendChild(el("p", "hinweis", d.ausgelost ? T("Reihenfolge: {0}, ausgeloste Startfolge. Antippen = vorgestellt.", d.grundlage)
      : T("Reihenfolge: {0}, nach Startnummer. Antippen = vorgestellt.", d.grundlage)));
    zeigeStichrunden(d);
    if (d.tanzfolge) wurzel.appendChild(el("p", "hinweis gross", T("Tänze: {0}", d.tanzfolge.join(", "))));
    const liste = el("div", "vorstellung");
    (d.zeilen || []).forEach((s) => {
      const k = el("div", "vorstellungszeile");
      k.appendChild(el("div", "nummer", s.startnummer));
      const text = el("div", "namen");
      if (s.teamname) text.appendChild(el("div", "name", s.teamname));
      if (s.partner) text.appendChild(el("div", s.teamname ? "unter" : "name", s.partnerin ? T("{0} und {1}", s.partner, s.partnerin) : s.partner));
      text.appendChild(el("div", "unter", vereinLand(s)));
      k.appendChild(text);
      abstreichbar(k, bereich, String(s.startnummer));
      liste.appendChild(k);
    });
    wurzel.appendChild(liste);
    wurzel.appendChild(loeschKnopf(bereich));
  };
  const teilAuslosung = (d, z) => {
    if (d.tanzfolge) wurzel.appendChild(el("p", "hinweis gross", T("Tänze: {0}", d.tanzfolge.join(", "))));
    if (grund(d)) return;
    const zp = d.zeitpunkt || "";
    if (zp) wurzel.appendChild(el("p", "hinweis", T("Ausgelost am {0} um {1} Uhr", zp.slice(8, 10) + "." + zp.slice(5, 7) + ".", zp.slice(11, 16))));
    if (d.passt === false) wurzel.appendChild(el("p", "fehlerhinweis", T("Die Auslosung passt nicht mehr zum Starterfeld der Runde.")));
    const bereich = z.turnier + "|" + d.runde + "|auslosung";
    wurzel.appendChild(el("p", "hinweis", (d.taenze || []).some((x) => x.solo) ? T("Antippen = Paar aufgerufen.") : T("Antippen = Gruppe aufgerufen.")));
    (d.taenze || []).forEach((tanz, ti) => {
      wurzel.appendChild(el("h2", "", tanz.tanz));
      const reihe = el("div", "gruppen");
      tanz.gruppen.forEach((g, gi) => {
        const k = el("div", "gruppe");
        k.appendChild(el("div", "gruppenname", tanz.solo ? String(gi + 1) + "." : T("Gruppe {0}", gi + 1)));
        const n = el("div", "nummern");
        g.forEach((nr) => {
          const weg = (tanz.ausgefallen || []).indexOf(nr) >= 0;
          n.appendChild(el("span", weg ? "ausgefallen" : "", weg ? nr + " ✕ " + T("ausgefallen") : nr));
        });
        k.appendChild(n);
        abstreichbar(k, bereich, ti + "-" + gi);
        reihe.appendChild(k);
      });
      wurzel.appendChild(reihe);
    });
    wurzel.appendChild(loeschKnopf(bereich));
  };
  const teilZwischenstand = (d) => {
    const einheit = d.absolut ? "Punkte" : "Kreuze";
    if (d.rundenname) wurzel.appendChild(el("h2", "", d.rundenname));
    zeigeStichrunden(d);
    if (grund(d)) return;
    if (d.warnung) wurzel.appendChild(el("p", "fehlerhinweis", d.warnung));
    if (d.hinweis) wurzel.appendChild(el("p", "hinweis gross", d.hinweis));
    if (d.kreuzeAusRunden) wurzel.appendChild(el("p", "hinweis", T("Es zählen die Kreuze aus {0} Runden zusammen.", d.kreuzeAusRunden)));
    if (d.kreuzsummen) {
      wurzel.appendChild(tabelle([["Nr.", "zahl"], ["Starter"], [einheit, "zahl"]],
        d.kreuzsummen.map((s) => zeile([[s.startnummer, "zahl"], [s.name], [s.kreuze, "zahl"]]))));
      return;
    }
    // Deutsch mit gebeugtem Artikel vom Server („das Große Finale“), Englisch mit dem Namen.
    const ziel = (name, deutsch) => (sprache === "en" ? "the " + name : deutsch);
    wurzel.appendChild(el("h2", "", T("Qualifiziert für {0} ({1})", ziel(d.naechste, d.ziel), d.qualifiziert.length)));
    wurzel.appendChild(tabelle([["Nr.", "zahl"], ["Starter"], [einheit, "zahl"]],
      d.qualifiziert.map((s) => zeile([[s.startnummer, "zahl"], [s.name], [s.kreuze === undefined ? "" : s.kreuze, "zahl"]]))));
    (d.zweiteRunden || []).forEach((r) => {
      wurzel.appendChild(el("h2", "", T("Weiter in {0} ({1})", ziel(r.rundenname, r.ziel), r.zeilen.length)));
      wurzel.appendChild(tabelle([["Nr.", "zahl"], ["Starter"], [einheit, "zahl"]],
        r.zeilen.map((s) => zeile([[s.startnummer, "zahl"], [s.name], [s.kreuze === undefined ? "" : s.kreuze, "zahl"]]))));
    });
    if ((d.zweiteRunden || []).length && !d.ausgeschieden.length) return; // alle tanzen weiter
    wurzel.appendChild(el("h2", "", T("Ausgeschieden ({0})", d.ausgeschieden.length)));
    wurzel.appendChild(tabelle([["Platz", "zahl"], ["Nr.", "zahl"], ["Starter"], ["Verein", "verein"], [einheit, "zahl"]],
      d.ausgeschieden.map((s) => zeile([[s.platz, "zahl"], [s.startnummer, "zahl"], [s.name, "", vereinLand(s)], [vereinLand(s), "verein"], [s.kreuze === undefined ? "–" : s.kreuze, "zahl"]]))));
    if (d.aufstieg) wurzel.appendChild(el("p", "hinweis", d.aufstieg));
  };
  const teilWertung = (d) => {
    if (d.rundenname) wurzel.appendChild(el("h2", "", d.art === "absolut" ? T("{0} – absolute Wertung", d.rundenname) : d.rundenname));
    if (grund(d)) return;
    const huelle = el("div", "breit");
    const t = el("table", "wertung");
    const k1 = el("tr"), k2 = el("tr");
    const fest = (tag, text, klasse) => el(tag, "fest " + (klasse || ""), text);
    k1.appendChild(fest("th", "", "zahl")); k2.appendChild(fest("th", T("Nr."), "zahl"));
    const wr = d.wertungsrichter || [];
    if (d.art === "absolut") {
      d.taenze.forEach((tanz) => { k1.appendChild(el("th", "zahl", "")); k2.appendChild(el("th", "zahl", tanz)); });
      [d.einheit === "kreuze" ? "Kreuze" : d.einheit === "plaetze" ? "Summe" : "Punkte", (d.zeilen || []).some((z) => z.klasse) ? "Klasse" : "Platz"].forEach((h) => { k1.appendChild(el("th", "", "")); k2.appendChild(el("th", "zahl", T(h))); });
    } else {
      d.taenze.forEach((tanz) => {
        const spalten = (d.nurSumme ? 0 : wr.length) + (d.art === "endrunde" ? 1 : 0);
        if (!spalten) return;
        const h = el("th", "tanz", tanz); h.colSpan = spalten; k1.appendChild(h);
        if (!d.nurSumme) wr.forEach((w) => k2.appendChild(el("th", "zahl", w)));
        if (d.art === "endrunde") k2.appendChild(el("th", "zahl tp", T("Pl.")));
      });
      const schluss = d.art === "endrunde" ? ["Summe", "Platz"] : ["Σ"];
      schluss.forEach((h) => { k1.appendChild(el("th", "", "")); k2.appendChild(el("th", "zahl", T(h))); });
    }
    t.appendChild(k1); t.appendChild(k2);
    (d.zeilen || []).forEach((z) => {
      const r = el("tr");
      r.appendChild(fest("td", z.startnummer, "zahl"));
      if (d.art === "absolut") {
        (z.tanzpunkte || []).forEach((p) => r.appendChild(el("td", "zahl", p)));
        r.appendChild(el("td", "zahl", z.punkte)); r.appendChild(el("td", "zahl", z.klasse || z.platz));
      } else {
        (z.werte || []).forEach((tanz, ti) => {
          tanz.forEach((x) => r.appendChild(el("td", "zahl" + (d.art === "kreuze" && x ? " kreuz" : ""), d.art === "kreuze" ? (x ? "×" : "") : x)));
          if (d.art === "endrunde") r.appendChild(el("td", "zahl tp", z.tanzplaetze[ti]));
        });
        r.appendChild(el("td", "zahl", z.summe));
        if (d.art === "endrunde") r.appendChild(el("td", "zahl platz", z.platz + (z.regel ? " (R" + z.regel + ")" : "")));
      }
      t.appendChild(r);
    });
    huelle.appendChild(t);
    wurzel.appendChild(huelle);
    if (d.skating) wurzel.appendChild(el("p", "hinweis", d.skating));
    (d.hinweise || []).forEach((h) => wurzel.appendChild(el("p", "hinweis", h)));
    if ((d.zeilen || []).some((z) => z.geteilt)) wurzel.appendChild(el("p", "hinweis", T("* geteilter Platz")));
  };
  const teilErgebnis = (d) => {
    if (grund(d)) return;
    if (!d.abgeschlossen) wurzel.appendChild(el("p", "fehlerhinweis", d.steht
      ? T("Ergebnis steht fest, Turnier noch nicht abgeschlossen – erst nach der Siegerehrung veröffentlichen.")
      : T("Ergebnis steht noch nicht fest – nicht verlesen und nicht veröffentlichen.")));
    if (d.warnung) wurzel.appendChild(el("p", "fehlerhinweis", d.warnung));
    zeigeStichrunden(d);
    if (d.warnung) wurzel.appendChild(el("h2", "", T("Vorläufiger Stand")));
    const platzliste = (zeilen) => wurzel.appendChild(tabelle([[d.sichtung ? "Klasse" : "Platz", "zahl"], ["Nr.", "zahl"], ["Starter"], ["Verein", "verein"]],
      zeilen.map((s) => zeile([[d.sichtung ? s.klasse : s.platz, "zahl platz" + (s.geteilt ? " geteilt" : "")], [s.startnummer, "zahl"], [s.name, "", vereinLand(s)], [vereinLand(s), "verein"]]))));
    // Steht das Ergebnis, zuerst die Siegerehrung in Aufruffolge, darunter die übrigen Plätze.
    const liste = (zeilen, folge) => {
      const alle = zeilen || [];
      if (!folge) { platzliste(alle); return; }
      wurzel.appendChild(el("h3", "", T("Siegerehrung (letzter Platz zuerst)")));
      platzliste(folge.map((nr) => alle.find((s) => s.startnummer === nr)).filter(Boolean));
      const uebrige = alle.filter((s) => folge.indexOf(s.startnummer) < 0);
      if (!uebrige.length) return;
      wurzel.appendChild(el("h3", "", T("Weitere Plätze")));
      platzliste(uebrige);
    };
    (d.teilergebnisse || []).forEach((t) => { wurzel.appendChild(el("h2", "", t.turnier)); liste(t.zeilen, t.siegerehrung); });
    if (d.teilergebnisse) wurzel.appendChild(el("h2", "", T("Gemeinsames Ergebnis")));
    liste(d.zeilen, d.teilergebnisse ? null : d.siegerehrung);
  };

  const zeigeTurnier = (kopf, teil, z) => {
    leere(wurzel);
    wurzel.appendChild(el("h1", "", kopf.titel));
    wurzel.appendChild(el("p", "statusband status-" + statusklasse(kopf.zustandDe || kopf.zustand),
                          [kopf.uhrzeit ? T("{0} Uhr", kopf.uhrzeit) : "", kopf.flaeche ? T("Fläche {0}", kopf.flaeche) : "",
                           kopf.zustand && statuszeichen(kopf.zustandDe || kopf.zustand) + kopf.zustand, kombinationstext(kopf)].filter(Boolean).join(" · ")));
    wurzel.appendChild(leiste(true));
    if (kopf.block) {
      const b = kopf.block;
      const band = el("div", "blockband");
      if (b.startbar) {
        band.appendChild(meldeknopf(T("▶ Start melden: {0}", b.was), b.position, false));
        if (b.geplant) band.appendChild(el("span", "", T("geplant um {0} Uhr", b.geplant)));
      } else {
        band.appendChild(el("span", "", b.bis ? T("✓ {0} von {1} bis {2} Uhr", b.was, b.seit, b.bis) : T("▶ {0} läuft seit {1} Uhr", b.was, b.seit)));
        if (!b.bis) band.appendChild(meldeknopf(T("↶ Start zurücknehmen"), b.position, true));
      }
      wurzel.appendChild(band);
    }
    const reiter = el("div", "reiter");
    LEITUNG.reiter.forEach(([id, text]) => {
      const info = (kopf.reiter || {})[id] || { daten: false };
      const k = el("button", "reiterknopf" + (id === z.reiter ? " aktiv" : "") + (info.daten ? "" : " leer"));
      k.type = "button";
      k.appendChild(el("span", "", T(text)));
      if (!info.daten && info.grund) k.appendChild(el("small", "", info.grund));
      // MT3-6: Der neue Reiter zeigt wieder die laufende Runde.
      k.onclick = () => { setzeAnker(Object.assign({}, z, { reiter: id, runde: null })); window.scrollTo(0, 0); lade(); };
      reiter.appendChild(k);
    });
    wurzel.appendChild(reiter);
    // Schmale Bildschirme: den gewählten Reiter in Sicht rücken, ohne die Seite zu scrollen.
    const aktiv = reiter.querySelector(".aktiv");
    if (aktiv) reiter.scrollLeft = aktiv.offsetLeft - reiter.offsetLeft - (reiter.clientWidth - aktiv.offsetWidth) / 2;
    if (["vorstellung", "auslosung", "zwischenstand", "wertung"].indexOf(z.reiter) >= 0 && (kopf.runden || []).length) {
      const wahl = el("div", "leiste rundenwahl");
      kopf.runden.forEach((r) => {
        const k = el("button", "knopf" + (String(r.index) === String(teil.runde) ? " aktiv" : ""), r.name + (r.laufend ? " •" : ""));
        k.type = "button";
        k.onclick = () => { setzeAnker(Object.assign({}, z, { runde: r.laufend ? null : String(r.index) })); lade(); };
        wahl.appendChild(k);
      });
      wurzel.appendChild(wahl);
      if (z.runde !== null && kopf.runden.some((r) => r.laufend && String(r.index) !== String(teil.runde)))
        wurzel.appendChild(el("p", "fehlerhinweis", T("Nicht die laufende Runde (•).")));
      const aktuell = kopf.runden.find((r) => String(r.index) === String(teil.runde));
      if (aktuell && z.reiter !== "zwischenstand") wurzel.appendChild(el("p", "hinweis", T("Stand: {0}", aktuell.stand)));
      if (aktuell && aktuell.fehlen) wurzel.appendChild(el("p", "hinweis", T("Es fehlen die Wertungsrichter: {0}", aktuell.fehlen)));
    }
    // Map statt Objekt: der Reiter steht in der Adresse, „#r=constructor“ träfe sonst geerbte Eigenschaften.
    const zeichner = new Map([["starter", teilStarter], ["vorstellung", teilVorstellung], ["auslosung", teilAuslosung],
                              ["zwischenstand", teilZwischenstand], ["wertung", teilWertung], ["ergebnis", teilErgebnis]]).get(z.reiter);
    if (typeof zeichner === "function") zeichner(teil, z); else teilStarter(teil, z);
  };

  // Lädt die aktuelle Ansicht; Reiter, Runde und Scrollposition bleiben erhalten.
  let laedt = false, nochmal = false, standZeit = 0, alter = null;
  const zeigeAlter = () => {
    if (!sitzung || !standZeit) return;
    if (alter && alter.parentNode === wurzel) return;
    const d = new Date(standZeit), zwei = (x) => String(x).padStart(2, "0");
    alter = el("p", "fehlerhinweis", T("Keine Verbindung. Angezeigt ist der Stand von {0} Uhr.", zwei(d.getHours()) + ":" + zwei(d.getMinutes())));
    wurzel.insertBefore(alter, wurzel.firstChild);
  };
  async function lade() {
    if (!sitzung) { zeigeKopplung(); return; }
    if (laedt) { nochmal = true; return; }
    laedt = true;
    const y = window.scrollY;
    const breit = document.querySelector(".breit");
    const x = breit ? breit.scrollLeft : 0;
    try {
      const z = anker();
      if (z.ansicht === "turnier" && z.turnier) {
        const id = encodeURIComponent(z.turnier);
        const runde = z.runde !== null ? "?runde=" + encodeURIComponent(z.runde) : "";
        const [kopf, teil] = await Promise.all([api("/api/leitung/turnier/" + id),
          api("/api/leitung/turnier/" + id + "/" + encodeURIComponent(z.reiter) + runde)]);
        zeigeTurnier(kopf, teil, z);
      } else if (z.ansicht === "besetzung") {
        zeigeBesetzung(await api("/api/leitung/besetzung"));
      } else if (z.ansicht === "zeitplan") {
        zeigeZeitplan(await api("/api/leitung/zeitplan"));
      } else {
        const f = lsLies(LEITUNG.flaecheSchluessel, "");
        zeigeStart(await api("/api/leitung/uebersicht" + (f ? "?flaeche=" + encodeURIComponent(f) : "")));
      }
      standZeit = Date.now();
      window.scrollTo(0, y);
      const neu = document.querySelector(".breit");
      if (neu) neu.scrollLeft = x;
    } catch (e) {
      // Verbindungsverlust: Der letzte Stand bleibt stehen, mit seiner Uhrzeit.
      zeigeAlter();
    } finally {
      laedt = false;
      if (nochmal) { nochmal = false; lade(); }
    }
  }

  lade();
  setInterval(() => { if (sitzung && anker().ansicht === "zeitplan") lade(); }, 30000); // Prognose rückt weiter
  halteVerbindung(() => { if (sitzung) lade(); }, zeigeAlter);
}

const seitenart = document.body.className;
holeSprache().then(() => {
  if (seitenart === "seite-monitor") seiteMonitor();
  else if (seitenart === "seite-tablet") seiteTablet();
  else seiteUebersicht();
});
