// Digitale Wertung im Browser des Wertungsrichter-Geräts (Machbarkeitsnachweis).
// Schnittstelle: /api/digi/v1/… (docs/digitale-wertung.md). Daten werden nur
// per textContent eingesetzt. Jede Eingabe liegt sofort in localStorage und
// wird nachgesendet, sobald der Turnierrechner erreichbar ist.
"use strict";

// --- Texte (weitere Sprache = weiterer Eintrag, gleiche Schlüssel) ----------------------------
const TEXTE = {
  de: {
    titel: "Digitale Wertung",
    verbunden: "verbunden",
    uebertragung: "↻ sendet",
    gesichert: "✓ gesichert",
    getrennt: "keine Verbindung",
    nichtAngemeldet: "nicht angemeldet",
    ungesendet: "offline – {0} ungesendet",
    pinTitel: "Anmeldung",
    pinHinweis: "PIN von der Wertungsrichter-PIN-Liste eingeben",
    loeschen: "⌫",
    leeren: "Leeren",
    anmelden: "Anmelden",
    pruefe: "Prüfe …",
    adresse: "Turnierrechner: {0}",
    pinFalsch: "PIN unbekannt. Bitte prüfen.",
    tokenUngueltig: "Der QR-Code ist nicht mehr gültig. Bitte PIN eingeben.",
    zuViele: "Zu viele falsche Eingaben. Bitte {0} s warten.",
    keinServer: "Turnierrechner nicht erreichbar. Netzwerk prüfen.",
    uebernehmenTitel: "Schon angemeldet",
    uebernehmenText: "{0} ist bereits auf einem anderen Gerät angemeldet. Soll dieses Gerät übernehmen? Das andere Gerät wird abgemeldet.",
    uebernehmenAnderes: "Das andere Gerät ist gerade verbunden.",
    uebernehmen: "Dieses Gerät übernehmen",
    abbrechen: "Abbrechen",
    verdraengt: "Sie wurden auf einem anderen Gerät angemeldet. Nicht gesendete Eingaben bleiben auf diesem Gerät gespeichert.",
    neuAnmelden: "Neu anmelden",
    angemeldetAls: "{0} · {1}",
    warten: "Warte auf Freigabe einer Runde …",
    wartenHinweis: "Der Turnierrechner gibt die nächste Runde frei. Diese Seite aktualisiert sich selbst.",
    rundeWaehlen: "Runde wählen",
    offen: "offen",
    abgesendet: "abgesendet",
    gruppe: "Gruppe {0}",
    kreuze: "{0} von {1} Kreuzen",
    kreuzeOhneVorgabe: "{0} Kreuze",
    kreuzeZuViel: "{0} zu viel",
    kreuzeZuWenig: "noch {0} offen",
    ajsFehlend: "{0} Werte fehlen",
    ajsWert: "Wert",
    ajsWert2: "Wert 2",
    ajsVerfahren: "Absolute Wertung · {0}",
    ajsUnbekannt: "Dieses AJS-Verfahren wird auf dem Gerät nicht unterstützt.",
    plaetzeVoll: "Alle Plätze vergeben",
    plaetzeOffen: "{0} von {1} Plätzen",
    platzDoppelt: "Platz {0} doppelt",
    platzFehlt: "Platz {0} fehlt",
    zurueck: "◀",
    weiter: "Weiter ▶",
    zurUebersicht: "Übersicht",
    uebersicht: "Übersicht vor dem Absenden",
    uebersichtHinweis: "Tanz antippen, um ihn zu ändern.",
    absenden: "Wertung absenden",
    absendenTitel: "Wertung absenden?",
    absendenText: "Nach dem Absenden ist die Wertung gesperrt. Änderungen nur nach Freigabe am Turnierrechner.",
    abweichungTitel: "Kreuzzahl weicht ab",
    abweichungText: "Die Kreuzzahl entspricht nicht der Vorgabe:",
    trotzdem: "Trotzdem absenden",
    zurWertung: "Zurück zur Wertung",
    plaetzeUnvollstaendig: "Jeder Platz muss je Tanz genau einmal vergeben sein:",
    gesendet: "Wertung abgesendet",
    ausstehend: "Wird abgesendet, sobald die Verbindung steht …",
    nichtGespeichert: "Der Turnierrechner kann die Wertung gerade nicht speichern. Bitte die Turnierleitung holen. Dieses Gerät sendet von selbst weiter.",
    nurApp: "Bitte die Digi-App benutzen",
    nurAppText: "Dieser Turnierrechner nimmt Wertungen nur noch aus der Digi-App an. Die PIN bleibt dieselbe.",
    nurAppOffen: "Auf diesem Gerät liegen Eingaben, die der Turnierrechner noch nicht hat. Sie bleiben gespeichert. Bitte die Turnierleitung holen und diese Seite nicht schließen.",
    anderesGeraet: "Auf einem anderen Gerät wurde weitergewertet. Dessen Stand gilt; nicht gesendete Eingaben von diesem Gerät wurden ersetzt. Bitte prüfen.",
    fertig: "Fertig",
    zurueckIn: "Zurück zur Startseite in {0} s",
    scheinUngueltig: "Bitte die PIN noch einmal eingeben.",
    gesendetHinweis: "Gesperrt. Korrekturen nur nach Freigabe am Turnierrechner.",
    naechste: "Zur nächsten Runde",
    korrektur: "Der Turnierrechner hat die Wertung zur Korrektur freigegeben.",
    rundeGeaendert: "Die Runde wurde am Turnierrechner geändert. Bitte warten, bis sie neu freigegeben ist.",
    nichtUebertragen: "Paare oder Tänze dieser Runde haben sich geändert. Ihre bisherigen Eingaben gelten nicht mehr: bitte neu werten.",
    einstellungen: "Anzeige",
    schrift: "Schriftgröße",
    farben: "Farben",
    auto: "Gerät",
    hell: "Hell",
    dunkel: "Dunkel",
    schliessen: "Schließen",
    abmelden: "Abmelden",
    abmeldenFrage: "Vom Gerät abmelden? Zum Weiterwerten ist die PIN erneut nötig.",
    wachHinweis: "Bildschirm-Wachhalten ist ohne https nicht verfügbar. Bitte die automatische Bildschirmsperre am Gerät verlängern.",
    akku: "Akku: {0} %",
    fehlerAllgemein: "Fehler: {0}",
    sprache: "Sprache",
    nr: "Nr. {0}",
    nrPlatz: "Nr. {0}, Platz {1}",
    loeschenHilfe: "Löschen",
    vorigerTanz: "Voriger Tanz",
    vergleich: "Vergleich: {0}",
    ausgefallen: "ausgefallen",
    ajsUngueltig: "Ungültiger AJS-Wert",
    ajsTaste: "AJS-Wert {0}",
    zifferntastatur: "Zifferntastatur",
    ajsZuGross: "Der Wertebereich ist für eine vollständige Tastatur zu groß; Eingabefeld verwenden.",
    komma: ",",
    f_geraet_gebunden: "Dieser Wertungsrichter ist an ein anderes Gerät gebunden.",
  },
  // Fachbegriffe wie im Druck (src/druck/uebersetzung.cpp, src/kern/begriffe.cpp).
  en: {
    titel: "Digital judging",
    verbunden: "connected",
    uebertragung: "↻ sending",
    gesichert: "✓ saved",
    getrennt: "no connection",
    nichtAngemeldet: "not signed in",
    ungesendet: "offline – {0} unsent",
    pinTitel: "Sign in",
    pinHinweis: "Enter the PIN from the adjudicator PIN list",
    loeschen: "⌫",
    leeren: "Clear",
    anmelden: "Sign in",
    pruefe: "Checking …",
    adresse: "Competition computer: {0}",
    pinFalsch: "Unknown PIN. Please check.",
    tokenUngueltig: "The QR code is no longer valid. Please enter your PIN.",
    zuViele: "Too many wrong entries. Please wait {0} s.",
    keinServer: "Competition computer not reachable. Check the network.",
    uebernehmenTitel: "Already signed in",
    uebernehmenText: "{0} is already signed in on another device. Should this device take over? The other device will be signed out.",
    uebernehmenAnderes: "The other device is currently connected.",
    uebernehmen: "Take over on this device",
    abbrechen: "Cancel",
    verdraengt: "You have been signed in on another device. Unsent entries remain stored on this device.",
    neuAnmelden: "Sign in again",
    angemeldetAls: "{0} · {1}",
    warten: "Waiting for a round to be released …",
    wartenHinweis: "The competition computer releases the next round. This page updates itself.",
    rundeWaehlen: "Choose a round",
    offen: "open",
    abgesendet: "submitted",
    gruppe: "Heat {0}",
    kreuze: "{0} of {1} marks",
    kreuzeOhneVorgabe: "Marks: {0}",
    kreuzeZuViel: "{0} too many",
    kreuzeZuWenig: "{0} still to give",
    ajsFehlend: "Missing scores: {0}",
    ajsWert: "Score",
    ajsWert2: "Score 2",
    ajsVerfahren: "Absolute judging · {0}",
    ajsUnbekannt: "This AJS version is not supported on this device.",
    plaetzeVoll: "All places given",
    plaetzeOffen: "{0} of {1} places",
    platzDoppelt: "Place {0} given twice",
    platzFehlt: "Place {0} missing",
    zurueck: "◀",
    weiter: "Next ▶",
    zurUebersicht: "Overview",
    uebersicht: "Overview before submitting",
    uebersichtHinweis: "Tap a dance to change it.",
    absenden: "Submit marks",
    absendenTitel: "Submit marks?",
    absendenText: "Once submitted, your marks are locked. They can only be changed after being released at the competition computer.",
    abweichungTitel: "Number of marks differs",
    abweichungText: "The number of marks does not match the required number:",
    trotzdem: "Submit anyway",
    zurWertung: "Back to judging",
    plaetzeUnvollstaendig: "Every place must be given exactly once in each dance:",
    gesendet: "Marks submitted",
    ausstehend: "Will be submitted as soon as the connection is back …",
    nichtGespeichert: "The competition computer cannot save your marks at the moment. Please call the organisers. This device keeps trying.",
    nurApp: "Please use the Digi app",
    nurAppText: "This competition computer now only accepts marks from the Digi app. Your PIN stays the same.",
    nurAppOffen: "This device holds entries that the competition computer does not have yet. They remain saved. Please call the organisers and do not close this page.",
    anderesGeraet: "Judging continued on another device. Those marks apply; unsent entries from this device have been replaced. Please check.",
    fertig: "Done",
    zurueckIn: "Back to the start screen in {0} s",
    scheinUngueltig: "Please enter the PIN again.",
    gesendetHinweis: "Locked. Corrections only after release at the competition computer.",
    naechste: "To the next round",
    korrektur: "The competition computer has released your marks for correction.",
    rundeGeaendert: "The round was changed at the competition computer. Please wait until it is released again.",
    nichtUebertragen: "The couples or dances of this round have changed. Your previous entries no longer count: please mark again.",
    einstellungen: "Display",
    schrift: "Text size",
    farben: "Colours",
    auto: "Device",
    hell: "Light",
    dunkel: "Dark",
    schliessen: "Close",
    abmelden: "Sign out",
    abmeldenFrage: "Sign out on this device? You will need the PIN again to continue judging.",
    wachHinweis: "Keeping the screen awake is not available without https. Please extend the automatic screen lock on the device.",
    akku: "Battery: {0} %",
    fehlerAllgemein: "Error: {0}",
    sprache: "Language",
    nr: "No. {0}",
    nrPlatz: "No. {0}, place {1}",
    loeschenHilfe: "Delete",
    vorigerTanz: "Previous dance",
    vergleich: "Check code: {0}",
    ausgefallen: "withdrawn",
    ajsUngueltig: "Invalid AJS score",
    ajsTaste: "AJS score {0}",
    zifferntastatur: "Number pad",
    ajsZuGross: "The range of scores is too large for a full number pad; please use the input field.",
    komma: ".",
    // Meldungen des Turnierrechners nach Fehlercode; er schickt den Text nur deutsch.
    f_geraet_gebunden: "This adjudicator is bound to another device.",
    f_abgesendet: "The marks have already been submitted. Changes only after release at the competition computer.",
    f_freigabe_unbekannt: "The round is not (or no longer) released for judging.",
    f_nicht_eingeteilt: "You are not assigned to this round.",
    f_fremde_spalte: "You can only submit your own marks.",
    f_runde_geaendert: "The competition computer did not accept the marks: the round was changed or already entered there. Please contact the scrutineer.",
    f_werte_ungueltig: "The marks do not fit this round. Please contact the scrutineer.",
    f_unvollstaendig: "The marking sheet is not complete yet.",
    f_plaetze: "Every place must be given exactly once in each dance.",
  },
};
const SPRACHNAMEN = { de: "Deutsch", en: "English" };
// Sprache der Seite, gesetzt von bestimmeSprache():
//   vor der Anmeldung  Grundsprache der Veranstaltung (WDSF englisch, sonst deutsch),
//   danach             die beim Wertungsrichter hinterlegte bzw. aus seiner Nation abgeleitete.
// Wer am Gerät umstellt, behält seine Wahl bis zur nächsten An- oder Abmeldung
// oder bis der Turnierrechner für ihn eine andere Sprache schickt.
let sprache = "de";
function t(schluessel, ...werte) {
  const text = TEXTE[sprache][schluessel] || TEXTE.de[schluessel] || schluessel;
  return text.replace(/\{(\d)\}/g, (_, i) => String(werte[Number(i)]));
}

// Namen vom Turnierrechner (Turnier, Runde, Tanz): deutsch in o[feld], englisch in o[feld + "En"].
function bezeichne(o, feld) { return (sprache !== "de" && o[feld + "En"]) || o[feld] || ""; }
// Ablehnung des Turnierrechners: Text in der gewählten Sprache, sonst sein eigener.
function fehlerText(json, status) {
  return TEXTE[sprache]["f_" + json.fehler] || json.text || String(status);
}

// --- Hilfen -------------------------------------------------------------------
function el(tag, klasse, text) {
  const e = document.createElement(tag);
  if (klasse) e.className = klasse;
  if (text !== undefined && text !== null) e.textContent = String(text);
  return e;
}
function knopf(text, klasse, beiKlick) {
  const b = el("button", klasse, text);
  b.type = "button";
  b.addEventListener("click", beiKlick);
  return b;
}
const $ = (id) => document.getElementById(id);
const speicher = {
  lies(k, vorgabe) { try { const v = localStorage.getItem(k); return v === null ? vorgabe : JSON.parse(v); } catch (e) { return vorgabe; } },
  schreib(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) { /* voll oder gesperrt */ } },
  weg(k) { try { localStorage.removeItem(k); } catch (e) { /* egal */ } },
};
function zufallsKennung() {
  const b = new Uint8Array(12);
  crypto.getRandomValues(b); // auch ohne https verfügbar (randomUUID nicht)
  return Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
}

// --- Zustand ------------------------------------------------------------------
const Z = {
  geraet: speicher.lies("tz-digi-geraet", null) || (() => { const g = zufallsKennung(); speicher.schreib("tz-digi-geraet", g); return g; })(),
  sitzung: speicher.lies("tz-digi-sitzung", null),
  wr: speicher.lies("tz-digi-wr", null),
  auftrag: null,          // letzte Antwort von /auftrag
  aktiv: speicher.lies("tz-digi-aktiv", null), // Freigabe-ID der gewählten Runde
  tanz: 0,
  ansicht: "wertung",     // wertung | uebersicht
  pin: "",
  meldung: null,          // {art, text: () => Text} auf der Anmeldeseite
  verdraengt: false,
  anmeldung: false,       // Anmeldung läuft (auch während der Rückfrage „übernehmen?“)
  online: false,
  netzFehler: false, // letzte Anfrage scheiterte am Netz (nicht: Ablehnung durch den Server)
  letzterKontakt: 0,
  akku: null,
  laedt: null,
  grundsprache: speicher.lies("tz-digi-grundsprache", "de"), // vor der Anmeldung, vom Turnierrechner
  sprachwahl: speicher.lies("tz-digi-sprache", null), // {fuer, sprache}: Wahl am Gerät, siehe sprachlage()
  hinweise: {},           // Freigabe-ID → Textschlüssel (korrektur, rundeGeaendert, anderesGeraet)
  serverFehler: false,    // Turnierrechner erreichbar, nimmt die Abgabe aber nicht an (5xx)
  nurApp: false,          // Turnierrechner nimmt über den Browser nichts mehr an
  gesendeteRunde: speicher.lies("tz-digi-gesendet", null), // {turnierId, runde, freigabe}: zuletzt in dieser Sitzung abgesendet
  rueckkehr: 0,           // nur in der App: Zeitpunkt der Rückkehr zur Startseite nach dem Rundenende
  ajsFokus: null,         // zuletzt fokussiertes AJS-Feld für die Gerätezifferntastatur
};

function bogenSchluessel(freigabe) { return "tz-digi-bogen:" + (Z.wr ? Z.wr.id : 0) + ":" + freigabe; }
function leererBogen(runde) {
  const leer = runde.art === "ajs" ? -1 : 0;
  return { werte: runde.art === "ajs" ? [runde.startnummern.map(() => leer)] : runde.taenze.map(() => runde.startnummern.map(() => leer)),
           werte2: runde.art === "ajs" && runde.ajs && runde.ajs.solo ? [runde.startnummern.map(() => leer)] : [],
           revision: 0, gesendet: 0, abgesendet: false, ausstehend: false, bestaetigt: false, verworfen: 0 };
}
function bogenVon(runde) {
  const b = speicher.lies(bogenSchluessel(runde.freigabe), null);
  if (b && Array.isArray(b.werte) && (runde.art === "ajs" ? b.werte.length === 1 : b.werte.length === runde.taenze.length)
      && b.werte.every((z) => z.length === runde.startnummern.length)) {
    if (runde.art !== "ajs" || !runde.ajs || !runde.ajs.solo || (Array.isArray(b.werte2) && b.werte2.length === 1)) return b;
  }
  return leererBogen(runde);
}
function abdruck(runde) {
  return JSON.stringify([runde.art, runde.startnummern, runde.taenze.map((x) => x.name)]);
}
// Neu freigegeben, während hier noch etwas zu übertragen war: Der Bogen zieht zur neuen Kennung um.
function uebernimmAlteBoegen() {
  const da = new Set(runden().map((r) => r.freigabe));
  for (const id of alleBoegen()) {
    const schluessel = bogenSchluessel(id);
    const alt = speicher.lies(schluessel, null);
    if (da.has(id) || !alt || !alt.runde || !(alt.ausstehend || alt.abgesendet || alt.revision > 0)) continue;
    const offen = alt.ausstehend || (!alt.abgesendet && alt.revision > alt.gesendet);
    // Vom letzten Turnier auf demselben Tablet: Die Nummern beginnen dort wieder bei 1, mit dieser Runde hat er nichts zu tun.
    if (alt.runde.veranstaltung === undefined ? !offen : alt.runde.veranstaltung !== veranstaltung()) { speicher.weg(schluessel); continue; }
    const neu = runden().find((r) => r.passt && r.turnierId === alt.runde.turnierId && r.runde === alt.runde.runde && (r.tanz === undefined ? null : r.tanz) === alt.runde.tanz);
    if (!neu || speicher.lies(bogenSchluessel(neu.freigabe), null)) continue;
    if (alt.runde.abdruck === abdruck(neu)) { if (!offen) continue; alt.gesendet = 0; speichereBogen(neu, alt); }
    else Z.hinweise[neu.freigabe] = "nichtUebertragen";
    speicher.weg(schluessel);
  }
}
function veranstaltung() { return (Z.auftrag && Z.auftrag.veranstaltungskennung) || ""; }
function speichereBogen(runde, b) {
  b.runde = { veranstaltung: veranstaltung(), turnierId: runde.turnierId, runde: runde.runde, tanz: runde.tanz === undefined ? null : runde.tanz, abdruck: abdruck(runde) };
  speicher.schreib(bogenSchluessel(runde.freigabe), b);
}
function alleBoegen() {
  const liste = [];
  try {
    for (let i = 0; i < localStorage.length; ++i) {
      const k = localStorage.key(i);
      if (k && k.startsWith("tz-digi-bogen:" + (Z.wr ? Z.wr.id : 0) + ":")) liste.push(k.split(":")[2]);
    }
  } catch (e) { /* ohne Speicher */ }
  return liste;
}
function ungesendet() {
  return alleBoegen().filter((id) => {
    const b = speicher.lies("tz-digi-bogen:" + Z.wr.id + ":" + id, null);
    return b && ((b.revision > b.gesendet && !b.abgesendet) || b.ausstehend);
  }).length;
}
// Etwas, das nur diese Seite noch loswird. Freigaben, die es am Turnierrechner
// nicht mehr gibt, halten niemanden fest; ihr Bogen bleibt im Speicher.
function haeltFest() {
  if (!Z.wr) return false;
  if (!Z.auftrag) return alleBoegen().some((id) => (speicher.lies("tz-digi-bogen:" + Z.wr.id + ":" + id, null) || {}).ausstehend);
  return runden().some((r) => {
    if (!r.passt) return false;
    const b = bogenVon(r);
    return b.ausstehend || (!b.abgesendet && b.revision > b.gesendet);
  });
}
function runden() { return (Z.auftrag && Z.auftrag.runden) || []; }
function aktiveRunde() { return runden().find((r) => r.freigabe === Z.aktiv) || null; }

// --- Sprache ------------------------------------------------------------------
function bekannteSprache(k) { return Object.keys(TEXTE).includes(k); }
// Vorgabe des Turnierrechners und wofür eine Wahl am Gerät gilt.
function sprachlage() {
  // Verdrängt: Der Hinweis richtet sich noch an denselben Wertungsrichter.
  const eigene = (Z.sitzung || Z.verdraengt) && Z.wr && bekannteSprache(Z.wr.sprache);
  const vorgabe = eigene ? Z.wr.sprache : Z.grundsprache;
  return { vorgabe, fuer: (eigene ? "wr" + Z.wr.id : "anmeldung") + ":" + vorgabe };
}
function bestimmeSprache() {
  const lage = sprachlage();
  const w = Z.sprachwahl;
  sprache = w && w.fuer === lage.fuer && bekannteSprache(w.sprache) ? w.sprache : lage.vorgabe;
  wendeSpracheAn();
}
function setzeSprachwahl(w) {
  Z.sprachwahl = w;
  if (w) speicher.schreib("tz-digi-sprache", w); else speicher.weg("tz-digi-sprache");
}

// --- Netz ---------------------------------------------------------------------
async function api(methode, pfad, koerper) {
  const kopf = { "Content-Type": "application/json" };
  if (Z.sitzung && !Z.nurApp) kopf.Authorization = "Bearer " + Z.sitzung;
  const abbruch = new AbortController();
  const frist = setTimeout(() => abbruch.abort(), 6000);
  let antwort;
  try {
    antwort = await fetch(pfad, { method: methode, headers: kopf, cache: "no-store", signal: abbruch.signal,
                                  body: koerper === undefined ? undefined : JSON.stringify(koerper) });
  } catch (e) {
    Z.netzFehler = true;
    setzeOnline(false);
    return { netz: true, status: 0, json: {} };
  } finally {
    clearTimeout(frist);
  }
  Z.netzFehler = false;
  setzeOnline(true);
  let json = {};
  try { json = await antwort.json(); } catch (e) { /* leer */ }
  // Browserweg am Turnierrechner ausgeschaltet: keine Ablehnung der Wertung, sondern
  // wie kein Netz. Alles bleibt hier liegen und geht hinaus, sobald er wieder an ist.
  const nurApp = antwort.status === 403 && json.fehler === "nur_app";
  if (nurApp && bekannteSprache(json.sprache)) Z.grundsprache = json.sprache;
  if (nurApp !== Z.nurApp) {
    Z.nurApp = nurApp;
    $("dialog").hidden = true;
    zeichne();
  }
  if (nurApp) return { netz: true, status: 0, json: {} };
  return { status: antwort.status, json };
}

function setzeOnline(an) {
  Z.online = an;
  if (an) Z.letzterKontakt = Date.now();
  zeigeVerbindung();
}
function zeigeVerbindung() {
  const v = $("verbindung");
  const an = Z.online && !Z.nurApp && Date.now() - Z.letzterKontakt < 9000;
  // Vor der Anmeldung neutral: rot nur, wenn eine Anfrage wirklich gescheitert ist.
  const neutral = !Z.sitzung && !Z.netzFehler;
  v.classList.toggle("an", an && !!Z.sitzung);
  v.classList.toggle("neutral", neutral);
  if (!Z.sitzung) {
    v.querySelector(".text").textContent = neutral ? t("nichtAngemeldet") : t("getrennt");
    return;
  }
  const offen = Z.wr ? ungesendet() : 0;
  const r = aktiveRunde();
  const b = r && Z.wr && bogenVon(r);
  const stand = b && b.revision && !b.abgesendet
    ? t(b.gesendet < b.revision ? "uebertragung" : "gesichert") : t("verbunden");
  v.querySelector(".text").textContent = an ? stand : (offen ? t("ungesendet", offen) : t("getrennt"));
}

// Sitzung ungültig: verdrängt → Hinweis, sonst zurück zur Anmeldung.
function sitzungVerloren(antwort) {
  Z.sitzung = null;
  speicher.weg("tz-digi-sitzung");
  Z.verdraengt = antwort.json.fehler === "verdraengt";
  zeichne();
}

// In der App gibt es nur eine Anmeldung: die Startseite der App mit der Turnierliste
// aller Rechner. Fehlt die Brücke (Browser, ältere App), bleibt die Anmeldeseite hier.
function appBruecke() {
  if (typeof window === "undefined") return null;
  if (window.TanzturnierApp) return (text) => window.TanzturnierApp.zurStartseite(text);
  const ios = window.webkit && window.webkit.messageHandlers && window.webkit.messageHandlers.zurStartseite;
  return ios ? (text) => ios.postMessage(text) : null;
}

// Nach jeder Runde gibt der Wertungsrichter das Digi zurück: Die App kehrt nach
// der Quittung zur Startseite zurück. Bei absoluter Wertung erst nach dem letzten
// Tanz (rundeFertig vom Turnierrechner), und nie, solange hier etwas ungesendet liegt.
const RUECKKEHR_MS = 10000;
function merkeGesendet(runde) {
  Z.gesendeteRunde = runde && { turnierId: runde.turnierId, runde: runde.runde, freigabe: runde.freigabe };
  if (runde) speicher.schreib("tz-digi-gesendet", Z.gesendeteRunde); else speicher.weg("tz-digi-gesendet");
}
function fertigeRunde() {
  const g = Z.gesendeteRunde;
  if (!g || !Z.sitzung || !appBruecke() || haeltFest()) return null;
  const dieser = runden().filter((r) => r.turnierId === g.turnierId && r.runde === g.runde && r.rundeFertig);
  return dieser.find((r) => r.freigabe === g.freigabe) || dieser[0] || null;
}
function pruefeRueckkehr() {
  if (!fertigeRunde()) { Z.rueckkehr = 0; return; }
  if (!Z.rueckkehr) Z.rueckkehr = Date.now() + RUECKKEHR_MS;
  else if (Date.now() >= Z.rueckkehr) kehreZurueck();
}
function restSekunden() { return Math.max(0, Math.ceil((Z.rueckkehr - Date.now()) / 1000)); }
async function kehreZurueck() {
  if (!fertigeRunde()) return;
  const abmeldung = api("POST", "/api/digi/v1/abmelden"); // kommt sie nicht an, beendet die Meldung der App die Sitzung
  Z.sitzung = null; speicher.weg("tz-digi-sitzung");
  Z.rueckkehr = 0; Z.auftrag = null; Z.aktiv = null; speicher.weg("tz-digi-aktiv");
  merkeGesendet(null);
  setzeSprachwahl(null);
  Z.anmeldung = true; // bis zur Quittung nichts anderes zeigen
  await abmeldung;
  Z.anmeldung = false;
  zeichne();
}

async function anmelden(daten, ersetzen) {
  Z.anmeldung = true;
  Z.meldung = { art: "", text: () => t("pruefe") };
  zeichne();
  const a = await api("POST", "/api/digi/v1/anmelden", Object.assign({ geraet: Z.geraet, ersetzen: !!ersetzen }, daten));
  if (a.netz && Z.nurApp) { Z.anmeldung = false; Z.meldung = null; Z.pin = ""; zeichne(); return; }
  if (a.netz) { Z.anmeldung = false; Z.meldung = { art: "fehler", text: () => t("keinServer") }; zeichne(); return; }
  if (a.status === 200) {
    Z.anmeldung = false;
    // Anderer Wertungsrichter als zuvor auf diesem Gerät: Auswahl zurücksetzen.
    if (!Z.wr || Z.wr.id !== a.json.wertungsrichter.id) { Z.aktiv = null; speicher.weg("tz-digi-aktiv"); }
    Z.auftrag = null; // erst den Stand des Turnierrechners holen, dann weiterwerten
    Z.sitzung = a.json.sitzung;
    Z.wr = a.json.wertungsrichter;
    speicher.schreib("tz-digi-sitzung", Z.sitzung);
    speicher.schreib("tz-digi-wr", Z.wr);
    Z.pin = ""; Z.meldung = null; Z.verdraengt = false;
    merkeGesendet(null);
    setzeSprachwahl(null); // jetzt gilt die Sprache des Wertungsrichters
    zeichne();
    abgleich();
    return;
  }
  if (a.status === 409 && a.json.fehler === "bereits_angemeldet") {
    const w = a.json.wertungsrichter || {};
    const inhalt = [el("p", "", t("uebernehmenText", (w.kennung || "") + " – " + (w.name || "")))];
    if (a.json.andererVerbunden) inhalt.push(el("p", "hinweis", t("uebernehmenAnderes")));
    Z.meldung = null;
    zeigeDialog(t("uebernehmenTitel"), inhalt, [
      [t("uebernehmen"), "knopf haupt breit", () => anmelden(daten, true)],
      [t("abbrechen"), "knopf breit", () => { Z.anmeldung = false; zeichne(); }],
    ]);
    zeichne();
    return;
  }
  Z.anmeldung = false;
  const texte = { pin_falsch: () => t("pinFalsch"), token_ungueltig: () => t("tokenUngueltig"),
                  schein_ungueltig: () => t("scheinUngueltig"),
                  zu_viele_versuche: () => t("zuViele", a.json.sekunden || 30),
                  geraet_gebunden: () => t("f_geraet_gebunden") };
  Z.pin = "";
  Z.meldung = { art: "fehler", text: texte[a.json.fehler] || (() => t("fehlerAllgemein", a.status)) };
  zeichne();
}

// Vor der Anmeldung: Grundsprache holen und die Erreichbarkeit des
// Turnierrechners prüfen, damit „keine Verbindung“ nur bei echtem Netzfehler erscheint.
let pruefungLaeuft = false;
async function pruefeErreichbar() {
  if (pruefungLaeuft) return;
  pruefungLaeuft = true;
  try {
    const a = await api("GET", "/api/digi/v1/start");
    if (a.status === 200 && bekannteSprache(a.json.sprache) && a.json.sprache !== Z.grundsprache) {
      Z.grundsprache = a.json.sprache;
      speicher.schreib("tz-digi-grundsprache", Z.grundsprache);
      if (!Z.sitzung) zeichne();
    }
  } finally { pruefungLaeuft = false; }
}

let abgleichLaeuft = false;
let abgleichNochmal = false;
// Holt den Auftrag und sendet ungesendete Entwürfe und Absendungen nach.
// Wiederholt wird nur bei Netzfehlern; Ablehnungen (4xx) beenden den Versuch.
async function abgleich() {
  if (!Z.sitzung) { pruefeErreichbar(); return; }
  // Ohne Browserweg nur nachfragen, ohne die Sitzungskennung zu verschicken.
  if (Z.nurApp) { await pruefeErreichbar(); if (Z.nurApp) return; }
  if (abgleichLaeuft) { abgleichNochmal = true; return; }
  abgleichLaeuft = true;
  try {
    let pfad = "/api/digi/v1/auftrag";
    if (Z.akku !== null) pfad += "?akku=" + Math.round(Z.akku * 100) + "&laedt=" + (Z.laedt ? 1 : 0);
    const sitzung = Z.sitzung;
    const a = await api("GET", pfad);
    if (sitzung !== Z.sitzung) return;
    if (a.netz) return;
    if (a.status === 401) { sitzungVerloren(a); return; }
    if (a.status !== 200) return;
    Z.auftrag = a.json;
    if (a.json.wertungsrichter) { Z.wr = a.json.wertungsrichter; speicher.schreib("tz-digi-wr", Z.wr); }
    uebernimmAlteBoegen();
    for (const runde of runden()) {
      if (!runde.passt) { Z.hinweise[runde.freigabe] = "rundeGeaendert"; continue; }
      if (Z.hinweise[runde.freigabe] === "rundeGeaendert") delete Z.hinweise[runde.freigabe];
      const b = bogenVon(runde);
      const s = runde.bogen;
      // Server kennt weniger, als er quittiert hat (Turnierrechner neu gestartet,
      // bevor der Stand auf Platte lag): diesen Entwurf erneut senden.
      if (!b.abgesendet && !b.ausstehend && b.gesendet > (s ? s.revision : 0)) b.gesendet = s ? s.revision : 0;
      // Seit der letzten Quittung hat ein anderes Gerät weitergewertet (Tausch):
      // Sein Stand gilt, auch wenn hier noch Älteres ungesendet liegt.
      if (s && s.eigen === false && s.revision > b.gesendet) {
        if (b.ausstehend || b.revision > b.gesendet) Z.hinweise[runde.freigabe] = "anderesGeraet";
        b.ausstehend = false;
        b.revision = b.gesendet;
      }
      // Server weiß mehr (anderes Gerät, Neuinstallation): übernehmen.
      if (s && (s.revision >= b.revision || s.abgesendet) && !b.ausstehend) {
        b.werte = s.werte; b.revision = s.revision; b.gesendet = s.revision;
        if (s.werte2) b.werte2 = s.werte2;
      }
      if (s && Number(s.verworfen || 0) > Number(b.verworfen || 0) && !b.ausstehend) {
        b.werte = s.werte; b.werte2 = s.werte2 || [];
        b.revision = s.revision; b.gesendet = s.revision; b.verworfen = s.verworfen;
      }
      if (s && s.abgesendet && !b.abgesendet) { b.abgesendet = true; b.ausstehend = false; }
      if (s && !s.abgesendet && b.abgesendet && !b.ausstehend) {
        b.abgesendet = false; // zur Korrektur freigegeben
        Z.hinweise[runde.freigabe] = "korrektur";
      }
      speichereBogen(runde, b);
      if (b.ausstehend) {
        if (!(await sendeAb(runde, b))) return;
      } else if (!b.abgesendet && b.revision > b.gesendet) {
        await sendeEntwurf(runde);
        if (sitzung !== Z.sitzung) return;
      }
    }
    if (!aktiveRunde()) {
      const offen = runden().filter((r) => r.passt && !bogenVon(r).abgesendet);
      if (runden().length === 1 || offen.length === 1) waehleRunde((offen[0] || runden()[0]).freigabe, false);
    }
    pruefeRueckkehr();
    zeichne();
  } finally {
    abgleichLaeuft = false;
    zeigeVerbindung();
    if (abgleichNochmal) { abgleichNochmal = false; setTimeout(abgleich, 50); }
  }
}

// Liefert false, wenn wegen eines Netzfehlers später erneut versucht werden muss.
async function sendeAb(runde, b) {
  const vorher = Z.sitzung;
  const a = await api("POST", "/api/digi/v1/runde/" + encodeURIComponent(runde.freigabe) + "/absenden",
                      { revision: b.revision, werte: b.werte, werte2: b.werte2, verworfen: b.verworfen,
                        bestaetigt: !!b.bestaetigt });
  if (a.netz) return false;
  if (a.status === 401) { sitzungVerloren(a); return false; }
  // Nicht angenommen, aber auch nicht abgelehnt: Die Abgabe bleibt ausstehend.
  const fehler = a.status >= 500;
  if (fehler !== Z.serverFehler) { Z.serverFehler = fehler; if (fehler) zeichne(); }
  if (fehler) return false;
  const neu = bogenVon(runde);
  neu.ausstehend = false;
  if (a.status === 200) {
    neu.abgesendet = true;
    neu.gesendet = neu.revision;
    neu.pruefsumme = a.json.pruefsumme || "";
    neu.kurz = a.json.kurz || "";
    if (Z.sitzung === vorher) merkeGesendet(runde);
    if (appBruecke()) abgleichNochmal = true; // ist damit die Runde fertig?
  } else if (a.status === 409 && a.json.fehler === "entwurf_verworfen") {
    neu.abgesendet = false; neu.ausstehend = false; neu.werte = runde.art === "ajs" ? [runde.startnummern.map(() => -1)] : runde.taenze.map(() => runde.startnummern.map(() => 0));
    neu.werte2 = runde.art === "ajs" && runde.ajs && runde.ajs.solo ? [runde.startnummern.map(() => -1)] : [];
    neu.verworfen = Number(neu.verworfen || 0) + 1;
  } else if (a.status === 409 && a.json.fehler === "warnung") {
    const eigene = abweichungen(runde, neu);
    zeigeAbweichung(runde, eigene.length ? eigene : a.json.warnungen || []);
  } else if (a.status === 409 && a.json.fehler === "abgesendet") {
    neu.abgesendet = true;
    if (Z.sitzung === vorher) merkeGesendet(runde);
  } else {
    const eigene = maengel(runde, neu);
    const ul = el("ul");
    (eigene.length ? eigene : a.json.meldungen || []).forEach((m) => ul.appendChild(el("li", "", m)));
    zeigeDialog(t("fehlerAllgemein", fehlerText(a.json, a.status)), [ul], [[t("zurWertung"), "knopf haupt breit", () => {}]]);
  }
  speichereBogen(runde, neu);
  return true;
}

// Pro Sitzung und Runde nur eine Übertragung gleichzeitig. Bei schnellen
// Eingaben folgt nach der Quittung sofort der jüngste vollständige Bogen.
const laufend = new Set();
async function sendeEntwurf(runde) {
  const sitzung = Z.sitzung;
  const key = sitzung + ":" + runde.freigabe;
  if (!sitzung || laufend.has(key)) return;
  laufend.add(key);
  try {
    while (Z.sitzung === sitzung) {
      const b = bogenVon(runde);
      if (b.abgesendet || b.ausstehend || b.revision <= b.gesendet) break;
      const e = await api("PUT", "/api/digi/v1/runde/" + encodeURIComponent(runde.freigabe) + "/entwurf",
                          { revision: b.revision, werte: b.werte, werte2: b.werte2, verworfen: b.verworfen });
      if (Z.sitzung !== sitzung) return;
      if (e.status === 401) { sitzungVerloren(e); return; }
      // Nur eine echte Quittung als gesichert anzeigen. Bei verlorener
      // Antwort bestätigt der nächste Auftrag den identischen Stand.
      if (e.status !== 200 || e.json.veraltet || e.json.revision !== b.revision) break;
      const neu = bogenVon(runde);
      neu.gesendet = Math.max(neu.gesendet, b.revision);
      speichereBogen(runde, neu);
    }
  } finally {
    laufend.delete(key);
    zeigeVerbindung();
  }
}

function geaendert(runde, b) {
  b.revision += 1;
  speichereBogen(runde, b);
  sendeEntwurf(runde);
  zeigeVerbindung();
}

// --- Fachliche Prüfungen (wie am Server) ---------------------------------------
function kreuzStand(runde, werte) {
  const n = werte.filter((x) => x === 1).length;
  const v = runde.kreuzvorgabe || 0;
  return { n, v, ok: v ? n === v : n > 0, abweichend: v ? n !== v : false };
}
function platzStand(runde, alle, i) {
  // Ausgefallene bekommen keinen Platz; die übrigen teilen sich 1 bis n (wie am Server).
  const aus = new Set(runde.taenze[i].ausgefallen || []);
  const werte = alle.filter((p, s) => !aus.has(runde.startnummern[s]));
  const n = werte.length;
  const zaehl = new Array(runde.startnummern.length + 1).fill(0);
  werte.forEach((p) => { if (p > 0) zaehl[p] += 1; });
  const doppelt = [], fehlt = [];
  for (let p = 1; p < zaehl.length; ++p) { if (zaehl[p] > 1) doppelt.push(p); if (p <= n && zaehl[p] === 0) fehlt.push(p); }
  return { n, vergeben: werte.filter((p) => p > 0).length, doppelt, fehlt, ok: !doppelt.length && !fehlt.length };
}
function tanzOk(runde, b, i) {
  if (runde.art === "ajs") return ajsStand(runde, b).fehlend === 0;
  return runde.art === "plaetze" ? platzStand(runde, b.werte[i], i).ok : kreuzStand(runde, b.werte[i]).ok;
}

// Was dem Absenden entgegensteht, als Texte (Plätze doppelt/fehlend, AJS-Werte offen).
function maengel(runde, b) {
  const liste = [];
  if (runde.art === "ajs") {
    const n = ajsStand(runde, b).fehlend;
    if (n) liste.push(t("ajsFehlend", n));
  } else if (runde.art === "plaetze") {
    runde.taenze.forEach((tz, i) => {
      const st = platzStand(runde, b.werte[i], i);
      st.doppelt.forEach((p) => liste.push(bezeichne(tz, "name") + ": " + t("platzDoppelt", p)));
      st.fehlt.forEach((p) => liste.push(bezeichne(tz, "name") + ": " + t("platzFehlt", p)));
    });
  }
  return liste;
}
// Tänze, deren Kreuzzahl von der Vorgabe abweicht (Warnung, kein Hindernis).
function abweichungen(runde, b) {
  const liste = [];
  if (runde.art !== "kreuze") return liste;
  runde.taenze.forEach((tz, i) => {
    const st = kreuzStand(runde, b.werte[i]);
    if (st.abweichend || !st.ok) liste.push(bezeichne(tz, "name") + ": " + t("kreuze", st.n, st.v || "–"));
  });
  return liste;
}

function ajsStand(runde, b) {
  const aus = new Set((runde.taenze[0] && runde.taenze[0].ausgefallen) || []);
  const erste = b.werte[0] || [];
  const zweite = b.werte2 && b.werte2[0] ? b.werte2[0] : [];
  let fehlend = 0;
  erste.forEach((v, i) => { if (!aus.has(runde.startnummern[i]) && (v < 0 || (runde.ajs.solo && zweite[i] < 0))) ++fehlend; });
  return { fehlend, fertig: fehlend === 0 };
}

// --- Darstellung --------------------------------------------------------------
// zeile1: Text oder { turnier, runde }. Bei Turnier und Runde wird nur der
// Turniername mit „…“ gekürzt; die Runde bleibt auch auf schmalen Geräten sichtbar.
function kopf(zeile1, zeile2) {
  const z1 = $("kopfZeile1");
  if (zeile1 && typeof zeile1 === "object") {
    const teile = [];
    if (zeile1.turnier) teile.push(el("span", "kopf-turnier", zeile1.turnier));
    if (zeile1.turnier && zeile1.runde) teile.push(el("span", "kopf-trenner", " · "));
    if (zeile1.runde) teile.push(el("span", "kopf-runde", zeile1.runde));
    if (!teile.length) teile.push(el("span", "kopf-turnier", t("titel")));
    z1.replaceChildren(...teile);
    z1.classList.add("geteilt");
    z1.title = (zeile1.turnier || "") + (zeile1.turnier && zeile1.runde ? " · " : "") + (zeile1.runde || "");
  } else {
    z1.classList.remove("geteilt");
    z1.textContent = zeile1 || t("titel");
    z1.removeAttribute("title");
  }
  $("kopfZeile2").textContent = zeile2 || "";
}
function fuss(inhalt) {
  const f = $("fuss");
  f.replaceChildren();
  if (!inhalt) { f.hidden = true; return; }
  const innen = el("div", "fuss-innen");
  inhalt.forEach((x) => innen.appendChild(x));
  f.appendChild(innen);
  f.hidden = false;
}

function zeichne() {
  bestimmeSprache();
  const zurApp = !Z.sitzung && !Z.verdraengt && !Z.anmeldung && !haeltFest() && appBruecke();
  if (zurApp) {
    const text = Z.meldung ? Z.meldung.text() : "";
    Z.meldung = null;
    zurApp(text);
    return;
  }
  const w = $("wurzel");
  const teile = [];
  if (Z.nurApp) {
    kopf(t("titel"), Z.sitzung && Z.wr ? t("angemeldetAls", Z.wr.kennung, Z.wr.name) : "");
    fuss(null);
    teile.push(ansichtNurApp());
  } else if (!Z.sitzung) {
    kopf(t("titel"), "");
    fuss(null);
    teile.push(Z.verdraengt ? ansichtVerdraengt() : ansichtAnmeldung());
  } else {
    const wrText = Z.wr ? t("angemeldetAls", Z.wr.kennung, Z.wr.name) : "";
    const runde = (Z.rueckkehr && fertigeRunde()) || aktiveRunde();
    if (!runde) {
      kopf(wrText, Z.auftrag ? Z.auftrag.veranstaltung : "");
      fuss(null);
      teile.push(ansichtWarten());
    } else {
      kopf({ turnier: bezeichne(runde, "turnier"), runde: bezeichne(runde, "rundenName") }, wrText);
      teile.push(ansichtRunde(runde));
    }
  }
  w.replaceChildren(...teile);
  zeigeVerbindung();
}

function ansichtNurApp() {
  const box = el("section", "anmeldung");
  box.appendChild(el("h1", "", t("nurApp")));
  box.appendChild(el("p", "", t("nurAppText")));
  if (Z.wr && ungesendet()) box.appendChild(el("div", "meldung warn", t("nurAppOffen")));
  return box;
}

function ansichtAnmeldung() {
  const box = el("section", "anmeldung");
  box.appendChild(el("h1", "", t("pinTitel")));
  box.appendChild(el("p", "hinweis", t("pinHinweis")));
  const anzeige = el("div", "pin-anzeige");
  anzeige.setAttribute("aria-label", "PIN");
  for (let i = 0; i < 6; ++i) anzeige.appendChild(el("div", "pin-stelle" + (i < Z.pin.length ? " voll" : ""), i < Z.pin.length ? "•" : ""));
  box.appendChild(anzeige);
  if (Z.meldung) box.appendChild(el("div", "meldung " + Z.meldung.art, Z.meldung.text()));
  const tasten = el("div", "tastatur");
  const tippe = (z) => { if (Z.pin.length < 6) { Z.pin += z; Z.meldung = null; } if (Z.pin.length === 6) anmelden({ pin: Z.pin }); else zeichne(); };
  for (const z of ["1", "2", "3", "4", "5", "6", "7", "8", "9"]) tasten.appendChild(knopf(z, "taste", () => tippe(z)));
  tasten.appendChild(knopf(t("leeren"), "taste leise", () => { Z.pin = ""; zeichne(); }));
  tasten.appendChild(knopf("0", "taste", () => tippe("0")));
  const l = knopf(t("loeschen"), "taste", () => { Z.pin = Z.pin.slice(0, -1); zeichne(); });
  l.setAttribute("aria-label", t("loeschenHilfe"));
  tasten.appendChild(l);
  box.appendChild(tasten);
  box.appendChild(el("p", "adresse", t("adresse", location.host)));
  box.appendChild(sprachwahl(zeichne));
  return box;
}

function ansichtVerdraengt() {
  const box = el("section", "anmeldung");
  box.appendChild(el("div", "meldung warn", t("verdraengt")));
  box.appendChild(knopf(t("neuAnmelden"), "knopf haupt breit", () => { Z.verdraengt = false; zeichne(); }));
  return box;
}

function ansichtWarten() {
  const box = el("section");
  const liste = runden();
  if (liste.length > 1 || (liste.length === 1 && !liste[0].passt)) {
    box.appendChild(el("h1", "", t("rundeWaehlen")));
    const wahl = el("div", "rundenwahl");
    for (const r of liste) {
      const b = bogenVon(r);
      const k = knopf("", "knopf breit", () => waehleRunde(r.freigabe, true));
      k.disabled = !r.passt;
      k.appendChild(el("span", "", r.passt ? bezeichne(r, "turnier") + " · " + bezeichne(r, "rundenName") : t("rundeGeaendert")));
      k.appendChild(el("span", "hinweis", b.abgesendet ? t("abgesendet") : t("offen")));
      wahl.appendChild(k);
    }
    box.appendChild(wahl);
    return box;
  }
  const e = el("div", "erledigt");
  e.appendChild(el("h1", "", t("warten")));
  e.appendChild(el("p", "hinweis", t("wartenHinweis")));
  box.appendChild(e);
  return box;
}

function waehleRunde(freigabe, neuZeichnen) {
  Z.aktiv = freigabe;
  speicher.schreib("tz-digi-aktiv", freigabe);
  // Weiter beim ersten Tanz, der noch nicht fertig ist (Ersatzgerät, neu geladen).
  const runde = aktiveRunde();
  const b = runde && runde.passt && bogenVon(runde);
  Z.tanz = b ? Math.max(0, runde.taenze.findIndex((_, i) => !tanzOk(runde, b, i))) : 0;
  Z.ansicht = "wertung";
  if (neuZeichnen) zeichne();
}

function ansichtRunde(runde) {
  const box = el("section");
  if (Z.hinweise[runde.freigabe]) box.appendChild(el("div", "meldung warn", t(Z.hinweise[runde.freigabe])));
  if (!runde.passt) { fuss(null); return box; }
  const b = bogenVon(runde);
  if (b.abgesendet || b.ausstehend) { box.appendChild(ansichtAbgesendet(runde, b)); return box; }
  if (Z.ansicht === "uebersicht") { box.appendChild(ansichtUebersicht(runde, b)); return box; }

  Z.tanz = Math.min(Z.tanz, runde.taenze.length - 1);
  const reiter = el("nav", "reiter");
  runde.taenze.forEach((tz, i) => {
    let klasse = i === Z.tanz ? "aktiv" : "";
    if (tanzOk(runde, b, i)) klasse += " fertig";
    else if (runde.art === "kreuze" && kreuzStand(runde, b.werte[i]).v && kreuzStand(runde, b.werte[i]).n > kreuzStand(runde, b.werte[i]).v) klasse += " abweichend"; // nur „zu viele“ markieren
    reiter.appendChild(knopf(bezeichne(tz, "name"), klasse, () => { Z.tanz = i; zeichne(); window.scrollTo(0, 0); }));
  });
  // Nach dem Einhängen: Der gewählte Tanz muss auch auf schmalen Geräten zu sehen sein.
  requestAnimationFrame(() => {
    const aktiv = reiter.querySelector(".aktiv");
    if (aktiv) reiter.scrollLeft = aktiv.offsetLeft - reiter.offsetLeft - (reiter.clientWidth - aktiv.offsetWidth) / 2;
  });
  box.appendChild(reiter);
  const tanz = runde.taenze[Z.tanz];
  const kopfzeile = el("div", "tanzkopf");
  kopfzeile.appendChild(el("h1", "", bezeichne(tanz, "name")));
  box.appendChild(kopfzeile);
  if (runde.art === "ajs") box.appendChild(ansichtAjs(runde, b));
  else box.appendChild(runde.art === "plaetze" ? ansichtPlaetze(runde, b) : ansichtKreuze(runde, b));
  return box;
}

function ajsZahl(v) { return v < 0 ? "–" : (v / 100).toFixed(2).replace(".", t("komma")); }
function ajsWert(runde, b, index, zweiter) {
  const werte = zweiter ? b.werte2[0] : b.werte[0];
  const aktueller = werte[index];
  const input = document.createElement("input");
  input.className = "ajs-wert";
  input.type = "number"; input.inputMode = "decimal";
  input.min = String(runde.ajs.min / 100); input.max = String(runde.ajs.max / 100); input.step = String(runde.ajs.schritt / 100);
  input.value = aktueller < 0 ? "" : String(aktueller / 100);
  input.placeholder = "–";
  input.setAttribute("aria-label", (zweiter ? t("ajsWert2") : t("ajsWert")) + " " + t("nr", runde.startnummern[index]));
  const uebernehme = () => {
    const wert = input.value === "" ? -1 : Math.round(Number(input.value) * 100);
    const gueltig = wert === -1 || (Number.isFinite(wert) && wert >= runde.ajs.min && wert <= runde.ajs.max && (wert - runde.ajs.min) % runde.ajs.schritt === 0);
    if (!gueltig) { input.setCustomValidity(t("ajsUngueltig")); return; }
    input.setCustomValidity("");
    const neu = bogenVon(runde); (zweiter ? neu.werte2[0] : neu.werte[0])[index] = wert; geaendert(runde, neu);
    input.value = wert < 0 ? "" : String(wert / 100); zeichne();
  };
  input.addEventListener("change", uebernehme); input.addEventListener("blur", uebernehme);
  input.addEventListener("focus", () => { Z.ajsFokus = input; });
  return input;
}
function ajsTastatur(runde) {
  const box = el("div", "ajs-tastatur");
  box.appendChild(el("span", "hinweis", t("zifferntastatur")));
  const raster = el("div", "tastatur");
  const schritt = Math.max(1, runde.ajs.schritt || 1);
  const anzahl = Math.floor((runde.ajs.max - runde.ajs.min) / schritt) + 1;
  // Bei ungewöhnlich großen Regelbereichen bleibt die Tastatur kompakt;
  // das normale Eingabefeld ist dann weiterhin vollständig nutzbar.
  if (anzahl <= 120) {
    for (let wert = runde.ajs.min; wert <= runde.ajs.max; wert += schritt) {
      const taste = knopf(ajsZahl(wert), "taste", () => {
        if (!Z.ajsFokus) return;
        Z.ajsFokus.value = String(wert / 100);
        Z.ajsFokus.dispatchEvent(new Event("change", { bubbles: true }));
        Z.ajsFokus.focus();
      });
      taste.setAttribute("aria-label", t("ajsTaste", ajsZahl(wert)));
      raster.appendChild(taste);
    }
  } else {
    box.appendChild(el("p", "hinweis", t("ajsZuGross")));
  }
  box.appendChild(raster);
  return box;
}
function ansichtAjs(runde, b) {
  const box = el("div", "ajs");
  if (runde.ajs.verfahren !== "ajs-3") { box.appendChild(el("div", "meldung fehler", t("ajsUnbekannt"))); fuss(null); return box; }
  box.appendChild(el("p", "hinweis", t("ajsVerfahren", runde.ajs.verfahren) + " · " + runde.ajs.min / 100 + "–" + runde.ajs.max / 100));
  const tabelle = el("div", "ajs-liste");
  const aus = new Set((runde.taenze[0] && runde.taenze[0].ausgefallen) || []);
  // Reihenfolge der Zeilen: Auftrittsfolge bei Formationen, sonst Startnummern.
  const folge = ((runde.taenze[0] && runde.taenze[0].gruppen && runde.taenze[0].gruppen[0]) || []).filter((nr) => runde.startnummern.includes(nr));
  (folge.length === runde.startnummern.length ? folge : runde.startnummern).forEach((nr) => {
    const i = runde.startnummern.indexOf(nr);
    const zeile = el("div", "ajs-zeile" + (aus.has(nr) ? " aus" : ""));
    zeile.appendChild(el("span", "ajs-nr", nr));
    if (aus.has(nr)) zeile.appendChild(el("span", "hinweis", t("ausgefallen")));
    else { zeile.appendChild(ajsWert(runde, b, i, false)); if (runde.ajs.solo) zeile.appendChild(ajsWert(runde, b, i, true)); }
    tabelle.appendChild(zeile);
  });
  box.appendChild(tabelle);
  const st = ajsStand(runde, b);
  const zaehler = el("div", "zaehler " + (st.fertig ? "gut" : "warn"), st.fertig ? "✓" : t("ajsFehlend", st.fehlend));
  box.appendChild(ajsTastatur(runde));
  fussNavigation(runde, zaehler);
  return box;
}

function ansichtKreuze(runde, b) {
  const box = el("div");
  const i = Z.tanz;
  const tanz = runde.taenze[i];
  const ausgefallen = new Set(tanz.ausgefallen || []);
  tanz.gruppen.forEach((gruppe, g) => {
    if (tanz.gruppen.length > 1) box.appendChild(el("div", "gruppe-titel", t("gruppe", g + 1)));
    const raster = el("div", "nummern");
    for (const nr of gruppe) {
      const s = runde.startnummern.indexOf(nr);
      if (s < 0) continue;
      const aus = ausgefallen.has(nr);
      const k = knopf(nr, "nummer" + (b.werte[i][s] === 1 ? " an" : "") + (aus ? " aus" : ""), () => {
        const neu = bogenVon(runde);
        neu.werte[i][s] = neu.werte[i][s] === 1 ? 0 : 1;
        geaendert(runde, neu);
        zeichne();
      });
      k.setAttribute("aria-pressed", b.werte[i][s] === 1 ? "true" : "false");
      if (aus && b.werte[i][s] !== 1) k.disabled = true; // ein schon gesetztes Kreuz darf weg und neu vergeben werden
      raster.appendChild(k);
    }
    box.appendChild(raster);
  });
  const st = kreuzStand(runde, b.werte[i]);
  const zaehler = el("div", "zaehler " + (st.ok ? "gut" : st.n > st.v && st.v ? "warn" : ""),
                     st.v ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n));
  if (st.v && st.n !== st.v) zaehler.appendChild(el("small", "", st.n > st.v ? t("kreuzeZuViel", st.n - st.v) : t("kreuzeZuWenig", st.v - st.n)));
  fussNavigation(runde, zaehler);
  return box;
}

function ansichtPlaetze(runde, b) {
  const box = el("div", "platzliste");
  const i = Z.tanz;
  const st = platzStand(runde, b.werte[i], i);
  const n = st.n;
  const aus = new Set(runde.taenze[i].ausgefallen || []);
  const sortiert = runde.startnummern.slice().sort((x, y) => x - y);
  for (const nr of sortiert) {
    const s = runde.startnummern.indexOf(nr);
    const eigener = b.werte[i][s];
    const zeile = el("div", "platzzeile" + (eigener && !aus.has(nr) && st.doppelt.includes(eigener) ? " doppelt" : ""));
    zeile.appendChild(el("div", "nr", nr));
    if (aus.has(nr)) { zeile.classList.add("aus"); zeile.appendChild(el("span", "hinweis", t("ausgefallen"))); box.appendChild(zeile); continue; }
    const knoepfe = el("div", "platzknoepfe");
    // Bis 7 Plätze in einer Zeile, sonst zwei gleich lange Zeilen (per CSSOM, CSP-verträglich).
    knoepfe.style.gridTemplateColumns = "repeat(" + (n <= 7 ? n : Math.ceil(n / 2)) + ", minmax(0, 1fr))";
    for (let p = 1; p <= n; ++p) {
      const k = knopf(p, "platz" + (eigener === p ? " an" : ""), () => {
        const neu = bogenVon(runde);
        neu.werte[i][s] = neu.werte[i][s] === p ? 0 : p;
        geaendert(runde, neu);
        zeichne();
      });
      k.setAttribute("aria-label", t("nrPlatz", nr, p));
      k.setAttribute("aria-pressed", eigener === p ? "true" : "false");
      knoepfe.appendChild(k);
    }
    zeile.appendChild(knoepfe);
    box.appendChild(zeile);
  }
  let text = st.ok ? t("plaetzeVoll") : t("plaetzeOffen", st.vergeben, st.n);
  const zaehler = el("div", "zaehler " + (st.ok ? "gut" : st.doppelt.length ? "fehler" : ""), text);
  const details = st.doppelt.map((p) => t("platzDoppelt", p)).concat(st.vergeben ? st.fehlt.map((p) => t("platzFehlt", p)) : []);
  if (details.length && !st.ok) zaehler.appendChild(el("small", "", details.join(" · ")));
  fussNavigation(runde, zaehler);
  return box;
}

function fussNavigation(runde, zaehler) {
  const teile = [];
  if (Z.tanz > 0) {
    const z = knopf(t("zurueck"), "knopf", () => { Z.tanz -= 1; zeichne(); window.scrollTo(0, 0); });
    z.setAttribute("aria-label", t("vorigerTanz"));
    teile.push(z);
  }
  teile.push(zaehler);
  const letzter = Z.tanz >= runde.taenze.length - 1;
  teile.push(knopf(letzter ? t("zurUebersicht") : t("weiter"), "knopf haupt", () => {
    if (letzter) Z.ansicht = "uebersicht"; else Z.tanz += 1;
    zeichne();
    window.scrollTo(0, 0);
  }));
  fuss(teile);
}

function ansichtUebersicht(runde, b) {
  const box = el("div");
  box.appendChild(el("h1", "", t("uebersicht")));
  box.appendChild(el("p", "hinweis", t("uebersichtHinweis")));
  const tabelle = el("table", "uebersicht");
  const koerper = el("tbody");
  runde.taenze.forEach((tz, i) => {
    let klasse, stand;
    if (runde.art === "ajs") {
      const st = ajsStand(runde, b); klasse = st.fertig ? "gut" : "fehler"; stand = st.fertig ? "✓" : t("ajsFehlend", st.fehlend);
    } else if (runde.art === "plaetze") {
      const st = platzStand(runde, b.werte[i], i);
      klasse = st.ok ? "gut" : "fehler";
      stand = st.ok ? "✓" : st.doppelt.map((p) => t("platzDoppelt", p)).concat(st.fehlt.map((p) => t("platzFehlt", p))).join(", ");
    } else {
      const st = kreuzStand(runde, b.werte[i]);
      klasse = st.ok ? "gut" : "warn";
      stand = (st.v ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n)) + (st.ok ? " ✓" : "");
    }
    const zeile = el("tr", klasse);
    zeile.appendChild(el("td", "", bezeichne(tz, "name")));
    zeile.appendChild(el("td", "stand", stand));
    zeile.appendChild(el("td", "pfeil", "›"));
    zeile.addEventListener("click", () => { Z.tanz = i; Z.ansicht = "wertung"; zeichne(); });
    koerper.appendChild(zeile);
  });
  tabelle.appendChild(koerper);
  box.appendChild(tabelle);
  fuss([
    knopf(t("zurueck"), "knopf", () => { Z.ansicht = "wertung"; Z.tanz = runde.taenze.length - 1; zeichne(); }),
    knopf(t("absenden"), "knopf haupt breit", () => frageAbsenden(runde)),
  ]);
  return box;
}

function frageAbsenden(runde) {
  const b = bogenVon(runde);
  const fehler = maengel(runde, b);
  if (fehler.length) {
    const ul = el("ul"); fehler.forEach((f) => ul.appendChild(el("li", "", f)));
    const inhalt = runde.art === "ajs" ? [el("p", "meldung fehler", fehler[0])] : [el("p", "", t("plaetzeUnvollstaendig")), ul];
    zeigeDialog(t("absendenTitel"), inhalt, [[t("zurWertung"), "knopf haupt breit", () => {}]]);
    return;
  }
  const abweichend = abweichungen(runde, b);
  if (abweichend.length) { zeigeAbweichung(runde, abweichend); return; }
  zeigeDialog(t("absendenTitel"), [el("p", "", t("absendenText"))], [
    [t("absenden"), "knopf haupt breit", () => starteAbsenden(runde, false)],
    [t("abbrechen"), "knopf breit", () => {}],
  ]);
}

function zeigeAbweichung(runde, liste) {
  const ul = el("ul"); liste.forEach((f) => ul.appendChild(el("li", "", f)));
  zeigeDialog(t("abweichungTitel"), [el("p", "", t("abweichungText")), ul, el("p", "hinweis", t("absendenText"))], [
    // „Zurück“ unten: dort lag eben „Wertung absenden“, ein zweiter Tipp darf nicht senden.
    [t("trotzdem"), "knopf gefahr breit", () => starteAbsenden(runde, true)],
    [t("zurWertung"), "knopf haupt breit", () => {}],
  ]);
}

function starteAbsenden(runde, bestaetigt) {
  const b = bogenVon(runde);
  b.ausstehend = true;
  b.bestaetigt = bestaetigt;
  speichereBogen(runde, b);
  zeichne();
  abgleich();
}

function ansichtAbgesendet(runde, b) {
  const box = el("div", "erledigt");
  fuss(null);
  box.appendChild(el("div", "zeichen", b.abgesendet ? "✓" : "…"));
  box.appendChild(el("h1", "", b.abgesendet ? t("gesendet") : t(Z.serverFehler ? "nichtGespeichert" : "ausstehend")));
  if (b.abgesendet && b.kurz) box.appendChild(el("p", "pruefsumme", t("vergleich", b.kurz)));
  if (b.abgesendet) box.appendChild(el("p", "hinweis", t("gesendetHinweis")));
  if (Z.rueckkehr) {
    const stapel = el("div", "stapel");
    stapel.appendChild(knopf(t("fertig"), "knopf haupt breit", kehreZurueck));
    box.appendChild(stapel);
    const rest = el("p", "hinweis", t("zurueckIn", restSekunden()));
    rest.id = "rueckkehr";
    box.appendChild(rest);
    return box;
  }
  const andere = runden().filter((r) => r.freigabe !== runde.freigabe && r.passt);
  if (andere.length) {
    const stapel = el("div", "stapel");
    stapel.appendChild(knopf(t("naechste"), "knopf haupt breit", () => { Z.aktiv = null; speicher.weg("tz-digi-aktiv"); zeichne(); }));
    box.appendChild(stapel);
  } else {
    box.appendChild(el("p", "hinweis", t("wartenHinweis")));
  }
  return box;
}

// --- Dialoge und Einstellungen -------------------------------------------------
// Ein Doppeltipp auf den Knopf, der den Dialog öffnet, darf dort nichts auslösen:
// Die Dialogknöpfe wirken erst nach einer kurzen Pause.
const DIALOG_SPERRE_MS = 500;
function zeigeDialog(titel, inhalt, knoepfe) {
  const frei = performance.now() + DIALOG_SPERRE_MS;
  $("dialogTitel").textContent = titel;
  $("dialogInhalt").replaceChildren(...inhalt);
  const leiste = $("dialogKnoepfe");
  leiste.replaceChildren();
  for (const [text, klasse, aktion] of knoepfe)
    leiste.appendChild(knopf(text, klasse, () => {
      if (performance.now() < frei) return;
      $("dialog").hidden = true;
      aktion();
    }));
  $("dialog").hidden = false;
  const erster = leiste.querySelector(".haupt") || leiste.querySelector("button");
  if (erster) erster.focus();
}

function wendeAnzeigeAn() {
  const schema = speicher.lies("tz-digi-schema", "auto");
  if (schema === "auto") delete document.documentElement.dataset.schema; else document.documentElement.dataset.schema = schema;
  document.documentElement.dataset.schrift = String(speicher.lies("tz-digi-schrift", 1));
}

// Alles in der gewählten Sprache: Seitentitel, lang-Attribut, Knopf in der Kopfzeile.
function wendeSpracheAn() {
  document.documentElement.lang = sprache;
  document.title = t("titel");
  $("knopfEinstellungen").setAttribute("aria-label", t("einstellungen"));
}
function sprachwahl(danach) {
  const zeile = el("div", "wahl sprachwahl");
  zeile.setAttribute("role", "group");
  zeile.setAttribute("aria-label", t("sprache"));
  for (const k of Object.keys(TEXTE)) {
    const b = knopf(SPRACHNAMEN[k], k === sprache ? "aktiv" : "", () => {
      setzeSprachwahl({ fuer: sprachlage().fuer, sprache: k });
      danach();
    });
    b.lang = k;
    b.setAttribute("aria-pressed", k === sprache ? "true" : "false");
    zeile.appendChild(b);
  }
  return zeile;
}

function zeigeEinstellungen() {
  const inhalt = [el("div", "hinweis", t("sprache")), sprachwahl(() => { zeichne(); zeigeEinstellungen(); })];
  const wahl = (titel, schluessel, vorgabe, optionen) => {
    inhalt.push(el("div", "hinweis", titel));
    const zeile = el("div", "wahl");
    const aktuell = speicher.lies(schluessel, vorgabe);
    for (const [wert, text] of optionen)
      zeile.appendChild(knopf(text, wert === aktuell ? "aktiv" : "", () => { speicher.schreib(schluessel, wert); wendeAnzeigeAn(); zeigeEinstellungen(); }));
    inhalt.push(zeile);
  };
  wahl(t("schrift"), "tz-digi-schrift", 1, [[1, "A"], [2, "A+"], [3, "A++"]]);
  wahl(t("farben"), "tz-digi-schema", "auto", [["auto", t("auto")], ["hell", t("hell")], ["dunkel", t("dunkel")]]);
  if (!("wakeLock" in navigator) && !IN_APP) inhalt.push(el("p", "hinweis", t("wachHinweis")));
  if (Z.akku !== null) inhalt.push(el("p", "hinweis", t("akku", Math.round(Z.akku * 100))));
  const knoepfe = [[t("schliessen"), "knopf haupt breit", () => {}]];
  if (Z.sitzung) knoepfe.push([t("abmelden"), "knopf gefahr breit", () => zeigeDialog(t("abmelden"), [el("p", "", t("abmeldenFrage"))], [
    [t("abmelden"), "knopf gefahr breit", async () => {
      await api("POST", "/api/digi/v1/abmelden");
      Z.sitzung = null; speicher.weg("tz-digi-sitzung"); Z.auftrag = null; setzeSprachwahl(null); zeichne();
    }],
    [t("abbrechen"), "knopf haupt breit", () => {}],
  ])]);
  zeigeDialog(t("einstellungen"), inhalt, knoepfe);
}

// --- Gerät: Bildschirm wach halten, Akku, Schutz vor Verlust ---------------------
let wachSperre = null;
async function halteWach() {
  if (!("wakeLock" in navigator) || document.visibilityState !== "visible" || wachSperre) return;
  try {
    wachSperre = await navigator.wakeLock.request("screen");
    wachSperre.addEventListener("release", () => { wachSperre = null; });
  } catch (e) { /* abgelehnt, z. B. Energiesparmodus */ }
}
// Die Digi-App (mobil/) hält den Bildschirm selbst wach und meldet den Akku über setzeAkku().
const IN_APP = /\bTanzturnierDigi\//.test(typeof navigator === "undefined" ? "" : navigator.userAgent);
function setzeAkku(stand, laedt) { Z.akku = stand; Z.laedt = laedt; }
async function beobachteAkku() {
  if (IN_APP || !navigator.getBattery) return; // ohne https meist nicht vorhanden
  try {
    const akku = await navigator.getBattery();
    const merke = () => setzeAkku(akku.level, akku.charging);
    merke();
    akku.addEventListener("levelchange", merke);
    akku.addEventListener("chargingchange", merke);
  } catch (e) { /* nicht verfügbar */ }
}

function start() {
  wendeAnzeigeAn();
  $("knopfEinstellungen").addEventListener("click", zeigeEinstellungen);
  document.addEventListener("gesturestart", (e) => e.preventDefault()); // iOS: kein Zoom per Geste
  document.addEventListener("dblclick", (e) => e.preventDefault());
  window.addEventListener("wheel", (e) => { if (e.ctrlKey) e.preventDefault(); }, { passive: false });
  document.addEventListener("contextmenu", (e) => e.preventDefault());
  window.addEventListener("beforeunload", (e) => { if (Z.wr && ungesendet()) { e.preventDefault(); e.returnValue = ""; } });
  document.addEventListener("visibilitychange", () => { if (document.visibilityState === "visible") { halteWach(); abgleich(); } });
  document.addEventListener("pointerdown", halteWach, { once: true });
  window.addEventListener("online", abgleich);
  beobachteAkku();

  // Anmeldung per QR-Code: #t=<Einmal-Token>. Danach aus der Adresse entfernen,
  // damit Neuladen das verbrauchte Token nicht erneut schickt.
  // Die App übergibt so den Schein, den es für die PIN gab: #s=<Schein>.
  const treffer = /[#&]([ts])=([A-Za-z0-9]+)/.exec(location.hash);
  if (treffer) {
    history.replaceState(null, "", location.pathname + location.search);
    if (treffer[1] === "s") { Z.sitzung = null; speicher.weg("tz-digi-sitzung"); } // von einem früheren Wertungsrichter
    anmelden(treffer[1] === "s" ? { schein: treffer[2] } : { token: treffer[2] });
  } else {
    zeichne();
  }
  abgleich();
  setInterval(abgleich, 3000);
  setInterval(() => {
    zeigeVerbindung();
    if (!Z.rueckkehr) return;
    pruefeRueckkehr();
    const rest = $("rueckkehr");
    if (rest) rest.textContent = t("zurueckIn", restSekunden());
  }, 1000);
}

start();
