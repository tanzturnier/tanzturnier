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
    heatVon: "Gruppe {0} von {1}",
    heatBestaetigen: "Gruppe bestätigen",
    bestaetigenAbsenden: "Bestätigen und absenden",
    nurPraesentation: "Nur Presentation werten, nicht die Choreographie.",
    jetztBestaetigen: "Jetzt bestätigen",
    restzeit: "Restzeit",
    paare: "{0} Paare",
    starter: "{0} {1}",
    weiterkommen: "{0} weiter",
    tanzBestaetigen: "Tanz bestätigen",
    trotzdemBestaetigen: "Trotzdem bestätigen",
    bestaetigenText: "Danach ist der Tanz fest. Änderungen nur nach Freigabe am Turnierrechner.",
    bestaetigt: "bestätigt",
    unterschrift: "Unterschrift",
    unterschriftHinweis: "Bitte mit dem Finger unterschreiben. Die Unterschrift gilt für die ganze Runde.",
    unterschriftNeu: "Neu",
    unterschriftFehlt: "Unterschrift fehlt",
    pruefsumme: "WDSF-Prüfsumme",
    pruefsummen: "Prüfsummen dieser Veranstaltung",
    pruefsummeAnders: "Der Turnierrechner meldet {0}. Bitte die Turnierleitung holen.",
    ajsUnbekannt: "Dieses AJS-Verfahren wird auf dem Gerät nicht unterstützt.",
    plaetzeVoll: "Alle Plätze vergeben",
    plaetzeOffen: "{0} von {1} Plätzen",
    platzDoppelt: "Platz {0} doppelt",
    soloTanz: "erst solo, dann in der Gruppe: eine Wertung",
    mehrereLetzte: "Platz {0} für {1} Paare: nur, wenn sie aufgehört haben zu tanzen.",
    platzFehlt: "Platz {0} fehlt",
    zurueck: "◀",
    weiter: "Weiter ▶",
    uebersicht: "Übersicht vor dem Absenden",
    uebersichtHinweis: "Bestätigte Tänze sind fest. Offene Tänze antippen, um sie zu werten.",
    absenden: "Wertung absenden",
    absendenTitel: "Wertung absenden?",
    absendenText: "Nach dem Absenden ist die Wertung gesperrt. Änderungen nur nach Freigabe am Turnierrechner.",
    abweichungTitel: "Kreuzzahl weicht ab",
    abweichungText: "Die Kreuzzahl entspricht nicht der Vorgabe:",
    merkpunkte: "Lange auf eine Nummer drücken: Merkpunkt (nur für Sie, zählt nicht)", merkpunkteNr: "Auf die Nummer tippen: Merkpunkt (nur für Sie, zählt nicht)",
    paarFehlt: "Paar fehlt", paarFehltText: "Tanzt ein Paar, das hier fehlt? Startnummer eingeben. Der Turnierrechner nimmt es auf, danach erscheint es bei allen Wertungsrichtern.",
    paarMelden: "Melden", paarGemeldet: "Nr. {0} ist gemeldet. Bitte weiterwerten, das Paar erscheint, sobald der Turnierrechner es aufgenommen hat.",
    paarNichtGemeldet: "Nr. {0} konnte nicht gemeldet werden. Bitte der Turnierleitung Bescheid geben.",
    kreuzzahlFest: "Bei diesem Turnier muss die Kreuzzahl genau stimmen. Erst dann lässt sich der Tanz bestätigen.",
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
    vorigeGruppe: "Vorige Gruppe",
    nr: "Nr. {0}",
    nrPlatz: "Nr. {0}, Platz {1}",
    loeschenHilfe: "Löschen",
    vergleich: "Vergleich: {0}",
    ausgefallen: "ausgefallen",
    ajsTaste: "AJS-Wert {0}",
    zifferntastatur: "Zifferntastatur",
    komma: ",",
    f_geraet_gebunden: "Dieser Wertungsrichter ist an ein anderes Gerät gebunden.",
    punkteFehlend: "{0} Punkte fehlen",
    punkteTaste: "{0} Punkte",
    punkteSumme: "Summe {0}",
    punkteWeiterKreuze: "Weiter zu den Kreuzen",
    punkteWeiterPlaetze: "Weiter zu den Plätzen",
    punkteAendern: "Punkte ändern",
    punkteGleich: "Gleiche Summe, bitte selbst entscheiden: Nr. {0}",
    punkteLift: "0 = Lift",
    punkteFehlenBei: "Punkte je Wertungsgebiet fehlen bei Nr. {0}.",
    punkteKreuz: "Nr. {0} hat {1} Punkte und ein Kreuz, Nr. {2} hat {3} Punkte und keines.",
    punktePlatz: "Nr. {0} hat {1} Punkte und Platz {2}, Nr. {3} hat {4} Punkte und Platz {5}.",
    wertungPruefen: "Wertung bitte prüfen",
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
    heatVon: "Heat {0} of {1}",
    heatBestaetigen: "Confirm heat",
    bestaetigenAbsenden: "Confirm and submit",
    nurPraesentation: "Judge presentation only, not choreography.",
    jetztBestaetigen: "Confirm now",
    restzeit: "Time left",
    paare: "{0} couples",
    starter: "{0} {1}",
    weiterkommen: "{0} to qualify",
    tanzBestaetigen: "Confirm dance",
    trotzdemBestaetigen: "Confirm anyway",
    bestaetigenText: "The dance is final after that. It can only be changed after being released at the competition computer.",
    bestaetigt: "confirmed",
    unterschrift: "Signature",
    unterschriftHinweis: "Please sign with your finger. The signature covers the whole round.",
    unterschriftNeu: "Clear",
    unterschriftFehlt: "Signature missing",
    pruefsumme: "WDSF check sum",
    pruefsummen: "Check sums of this event",
    pruefsummeAnders: "The competition computer reports {0}. Please call the chairperson.",
    ajsUnbekannt: "This AJS version is not supported on this device.",
    plaetzeVoll: "All places given",
    plaetzeOffen: "{0} of {1} places",
    platzDoppelt: "Place {0} given twice",
    soloTanz: "solo first, then as a group: one mark",
    mehrereLetzte: "Place {0} for {1} couples: only if they have stopped dancing.",
    platzFehlt: "Place {0} missing",
    zurueck: "◀",
    weiter: "Next ▶",
    uebersicht: "Overview before submitting",
    uebersichtHinweis: "Confirmed dances are final. Tap an open dance to judge it.",
    absenden: "Submit marks",
    absendenTitel: "Submit marks?",
    absendenText: "Once submitted, your marks are locked. They can only be changed after being released at the competition computer.",
    abweichungTitel: "Number of marks differs",
    abweichungText: "The number of marks does not match the required number:",
    merkpunkte: "Press and hold a number: remember point (for you only, does not count)", merkpunkteNr: "Tap the number: remember point (for you only, does not count)",
    paarFehlt: "Couple missing", paarFehltText: "Is a couple dancing that is missing here? Enter its number. The scrutineer adds it, then it appears for all adjudicators.",
    paarMelden: "Report", paarGemeldet: "No. {0} has been reported. Please keep judging; the couple appears as soon as the scrutineer has added it.",
    paarNichtGemeldet: "No. {0} could not be reported. Please tell the chairperson.",
    kreuzzahlFest: "This competition requires the exact number of marks. Only then can the dance be confirmed.",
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
    vorigeGruppe: "Previous heat",
    nr: "No. {0}",
    nrPlatz: "No. {0}, place {1}",
    loeschenHilfe: "Delete",
    vergleich: "Check code: {0}",
    ausgefallen: "withdrawn",
    ajsTaste: "AJS score {0}",
    zifferntastatur: "Number pad",
    komma: ".",
    // Meldungen des Turnierrechners nach Fehlercode; er schickt den Text nur deutsch.
    f_geraet_gebunden: "This adjudicator is bound to another device.",
    punkteFehlend: "{0} points missing",
    punkteTaste: "{0} points",
    punkteSumme: "Total {0}",
    punkteWeiterKreuze: "Continue to marks",
    punkteWeiterPlaetze: "Continue to places",
    punkteAendern: "Change points",
    punkteGleich: "Same total, please decide yourself: No. {0}",
    punkteLift: "0 = lift",
    punkteFehlenBei: "Points per judging area are missing for No. {0}.",
    punkteKreuz: "No. {0} has {1} points and a mark, No. {2} has {3} points and none.",
    punktePlatz: "No. {0} has {1} points and place {2}, No. {3} has {4} points and place {5}.",
    wertungPruefen: "Please check your judging",
    f_abgesendet: "The marks have already been submitted. Changes only after release at the competition computer.",
    f_freigabe_unbekannt: "The round is not (or no longer) released for judging.",
    f_startnummer: "This number is not entered in this competition or is already in the round.",
    f_nicht_eingeteilt: "You are not assigned to this round.",
    f_fremde_spalte: "You can only submit your own marks.",
    f_runde_geaendert: "The competition computer did not accept the marks: the round was changed or already entered there. Please contact the scrutineer.",
    f_tanz_bestaetigt: "Confirmed marks are final. Changes only after release at the competition computer.",
    f_entwurf_verworfen: "The draft was discarded at the competition computer. Please judge again.",
    f_werte_ungueltig: "The marks do not fit this round. Please contact the scrutineer.",
    f_unvollstaendig: "The marking sheet is not complete yet.",
    f_plaetze: "Every place must be given exactly once in each dance.",
  },
};
const SPRACHNAMEN = { de: "Deutsch", en: "English" };
const SPRACHFLAGGEN = { de: "GER", en: "GBR" };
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
  heat: 0,                // Kreuzrunde: angezeigte Gruppe des Tanzes
  ajsWahl: null,          // {freigabe, nr, zweiter}: Feld, in das die AJS-Tastatur schreibt
  punkte: null,           // Formation: Freigabe-ID, deren Punkteingabe offen ist
  punktwahl: null,        // {freigabe, nr, gebiet}: Feld, in das die Punkttastatur schreibt
  uhren: {},              // Freigabe-ID → Ende des Countdowns (performance.now)
  unterschrift: null,     // {freigabe, striche}: angefangene Unterschrift
  zeichnet: false,        // Finger auf dem Unterschriftsfeld: nicht neu aufbauen
  serverFehler: false,    // Turnierrechner erreichbar, nimmt die Abgabe aber nicht an (5xx)
  nurApp: false,          // Turnierrechner nimmt über den Browser nichts mehr an
  gesendeteRunde: speicher.lies("tz-digi-gesendet", null), // {turnierId, runde, freigabe}: zuletzt in dieser Sitzung abgesendet
  rueckkehr: 0,           // nur in der App: Zeitpunkt der Rückkehr zur Startseite nach dem Rundenende
};

function bogenSchluessel(freigabe) { return "tz-digi-bogen:" + (Z.wr ? Z.wr.id : 0) + ":" + freigabe; }
function leererBogen(runde) {
  const leer = runde.art === "ajs" ? -1 : 0;
  return { werte: runde.art === "ajs" ? [runde.startnummern.map(() => leer)] : runde.taenze.map(() => runde.startnummern.map(() => leer)),
           werte2: runde.art === "ajs" && runde.ajs && runde.ajs.solo ? [runde.startnummern.map(() => leer)] : [],
           revision: 0, gesendet: 0, abgesendet: false, ausstehend: false, bestaetigt: false, verworfen: 0, fest: [], unterschrift: [] };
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
    else {
      // Kam nur ein Paar dazu, hat der Turnierrechner den Bogen schon angepasst; die Merkpunkte kennt nur dieses Gerät.
      if (offen || !neu.bogen) Z.hinweise[neu.freigabe] = "nichtUebertragen";
      const taenze = (a) => JSON.stringify(JSON.parse(a)[2]); // andere Tänze: Die Punkte gehörten zum falschen Tanz
      if (alt.merk && taenze(alt.runde.abdruck) === taenze(abdruck(neu))) speichereBogen(neu, Object.assign(leererBogen(neu), { merk: alt.merk }));
    }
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

// Ältere Digi-Apps zeigen diese Seite in einer WebView (heute eigene Maske, ADR-32).
// Dort gibt es nur eine Anmeldung: die Startseite der App mit der Turnierliste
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
      merkeUhr(runde);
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
        if (runde.gebiete) { b.gebiete = s.punkte ? gebietsliste(runde) : []; b.punkte = s.punkte || []; }
        if (s.fest) b.fest = s.fest;
      }
      if (s && Number(s.verworfen || 0) > Number(b.verworfen || 0) && !b.ausstehend) {
        b.werte = s.werte; b.werte2 = s.werte2 || []; b.fest = [];
        if (runde.gebiete) { b.gebiete = []; b.punkte = []; }
        b.revision = s.revision; b.gesendet = s.revision; b.verworfen = s.verworfen;
      }
      if (s && s.abgesendet && !b.abgesendet) { b.abgesendet = true; b.ausstehend = false; }
      if (s && !s.abgesendet && b.abgesendet && !b.ausstehend) {
        b.abgesendet = false; // zur Korrektur freigegeben: alles wieder offen, danach neu unterschreiben
        b.fest = []; b.unterschrift = []; Z.unterschrift = null; Z.tanz = 0; Z.heat = 0; Z.ansicht = "wertung";
        Z.hinweise[runde.freigabe] = "korrektur";
      }
      speichereBogen(runde, b);
      if (b.abgesendet) merkePruefsumme(runde, b);
      if (b.ausstehend) {
        if (!(await sendeAb(runde, b))) return;
      } else if (!b.abgesendet && b.revision > b.gesendet) {
        await sendeEntwurf(runde);
        if (sitzung !== Z.sitzung) return;
      }
    }
    // AJS: Ist der nächste Tanz freigegeben, geht es nach dem Absenden von selbst weiter.
    const jetzige = aktiveRunde();
    if (jetzige && jetzige.art === "ajs" && bogenVon(jetzige).abgesendet) {
      const folge = runden().find((r) => r.passt && r.art === "ajs" && r.turnierId === jetzige.turnierId && r.runde === jetzige.runde && r.tanz > jetzige.tanz && !bogenVon(r).abgesendet);
      if (folge) waehleRunde(folge.freigabe, false);
    }
    if (!aktiveRunde()) {
      const offen = runden().filter((r) => r.passt && !bogenVon(r).abgesendet);
      if (runden().length === 1 || offen.length === 1) waehleRunde((offen[0] || runden()[0]).freigabe, false);
    }
    pruefeRueckkehr();
    if (!Z.zeichnet) zeichne();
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
                        bestaetigt: !!b.bestaetigt, fest: b.fest || [], unterschrift: b.unterschrift || [],
                        gebiete: runde.gebiete ? b.gebiete : undefined, punkte: runde.gebiete ? b.punkte : undefined });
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
    neu.wdsf = a.json.wdsf;
    if (Z.sitzung === vorher) merkeGesendet(runde);
    if (appBruecke()) abgleichNochmal = true; // ist damit die Runde fertig?
  } else if (a.status === 409 && a.json.fehler === "entwurf_verworfen") {
    neu.abgesendet = false; neu.ausstehend = false; neu.werte = runde.art === "ajs" ? [runde.startnummern.map(() => -1)] : runde.taenze.map(() => runde.startnummern.map(() => 0));
    neu.werte2 = runde.art === "ajs" && runde.ajs && runde.ajs.solo ? [runde.startnummern.map(() => -1)] : [];
    neu.verworfen = Number(neu.verworfen || 0) + 1; neu.fest = [];
    if (runde.gebiete) { neu.gebiete = []; neu.punkte = []; }
  } else if (a.status === 409 && a.json.fehler === "warnung") {
    const eigene = abweichungen(runde, neu);
    zeigeAbweichung(runde, eigene.length ? eigene : a.json.warnungen || []);
  } else if (a.status === 409 && a.json.fehler === "abgesendet") {
    neu.abgesendet = true;
    if (Z.sitzung === vorher) merkeGesendet(runde);
  } else if (a.status === 409 && a.json.fehler === "tanz_bestaetigt") {
    neu.revision = 0; neu.gesendet = 0; // der bestätigte Stand am Turnierrechner gilt, der nächste Abgleich holt ihn
    zeigeDialog(t("fehlerAllgemein", fehlerText(a.json, a.status)), [], [[t("zurWertung"), "knopf haupt breit", () => {}]]);
  } else {
    const eigene = maengel(runde, neu);
    const ul = el("ul");
    (eigene.length ? eigene : a.json.meldungen || []).forEach((m) => ul.appendChild(el("li", "", m)));
    zeigeDialog(t("fehlerAllgemein", fehlerText(a.json, a.status)), [ul], [[t("zurWertung"), "knopf haupt breit", () => {}]]);
  }
  speichereBogen(runde, neu);
  if (neu.abgesendet) { merkePruefsumme(runde, neu); Z.unterschrift = null; }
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
                          { revision: b.revision, werte: b.werte, werte2: b.werte2, verworfen: b.verworfen, fest: b.fest || [],
                            gebiete: runde.gebiete ? b.gebiete : undefined, punkte: runde.gebiete ? b.punkte : undefined });
      if (Z.sitzung !== sitzung) return;
      if (e.status === 401) { sitzungVerloren(e); return; }
      if (e.status === 409 && e.json.fehler === "tanz_bestaetigt") { // Stand des Turnierrechners gilt
        const alt = bogenVon(runde); alt.revision = 0; alt.gesendet = 0; speichereBogen(runde, alt); break;
      }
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

// --- Punkte je Wertungsgebiet (Formation, wie src/kern/punktzettel.cpp) ------------
// b.punkte[Gebiet][Starter], -1 = offen. Die Summe bestimmt Kreuz oder Platz,
// bei gleicher Summe entscheidet der Wertungsrichter selbst.
function gebietsliste(runde) { return (runde.gebiete || []).map((g) => g.kuerzel); }
function punkteVon(runde, b) {
  const da = JSON.stringify(b.gebiete || []) === JSON.stringify(gebietsliste(runde)) && Array.isArray(b.punkte)
    && b.punkte.length === gebietsliste(runde).length && b.punkte.every((z) => z.length === runde.startnummern.length);
  return da ? b.punkte : gebietsliste(runde).map(() => runde.startnummern.map(() => -1));
}
function punktsummen(runde, b) {
  const p = punkteVon(runde, b);
  return runde.startnummern.map((nr, s) => (p.some((z) => z[s] < 0) ? -1 : p.reduce((a, z) => a + z[s], 0)));
}
function punktzeilen(runde, b) {
  const aus = new Set(runde.taenze[0].ausgefallen || []), summen = punktsummen(runde, b);
  return runde.startnummern.map((nr, s) => ({ nr, s, summe: summen[s], wert: b.werte[0][s] })).filter((z) => !aus.has(z.nr));
}
function punkteOffen(runde, b) {
  const aus = new Set(runde.taenze[0].ausgefallen || []), p = punkteVon(runde, b), liste = [];
  for (const nr of runde.folge || runde.startnummern) if (!aus.has(nr)) p.forEach((z, g) => { if (z[runde.startnummern.indexOf(nr)] < 0) liste.push({ nr, gebiet: g }); });
  return liste;
}
function punktmaengel(runde, b) {
  if (!runde.gebiete) return [];
  const alle = punktzeilen(runde, b), offen = alle.filter((z) => z.summe < 0), l = alle.filter((z) => z.summe >= 0);
  const liste = offen.length ? [t("punkteFehlenBei", offen.map((z) => z.nr).join(", "))] : [];
  if (runde.art === "plaetze") {
    const p = l.filter((z) => z.wert > 0).sort((x, y) => x.wert - y.wert);
    for (let i = 1; i < p.length; ++i)
      if (p[i].summe > p[i - 1].summe && p[i].wert > p[i - 1].wert) liste.push(t("punktePlatz", p[i - 1].nr, p[i - 1].summe, p[i - 1].wert, p[i].nr, p[i].summe, p[i].wert));
    return liste;
  }
  const ohne = l.filter((z) => !z.wert).reduce((x, z) => (!x || z.summe > x.summe ? z : x), null);
  if (ohne) l.filter((z) => z.wert && z.summe < ohne.summe).forEach((z) => liste.push(t("punkteKreuz", z.nr, z.summe, ohne.nr, ohne.summe)));
  return liste;
}
// Kreuze bzw. Plätze aus den Summen. `gleich`: Startnummern, zwischen denen die Summe nicht entscheidet.
function punktvorschlag(runde, b) {
  const werte = runde.startnummern.map(() => 0), gleich = [];
  const l = punktzeilen(runde, b).filter((z) => z.summe >= 0).sort((x, y) => y.summe - x.summe);
  if (runde.art === "plaetze") {
    l.forEach((z, i) => { if (l.filter((x) => x.summe === z.summe).length === 1) werte[z.s] = i + 1; else gleich.push(z.nr); });
  } else {
    const v = runde.kreuzvorgabe || 0;
    if (!v) return { werte, gleich };
    const grenze = l.length > v && l[v - 1].summe === l[v].summe ? l[v].summe : -1;
    l.forEach((z, i) => { if (z.summe === grenze) gleich.push(z.nr); else if (i < v) werte[z.s] = 1; });
  }
  return { werte, gleich };
}
// Nach der Punkteingabe: Was schon vollständig ist und zu den Summen passt, bleibt.
function uebernimmPunkte(runde, b) {
  const fertig = runde.art === "plaetze" ? platzStand(runde, b.werte[0], 0).ok : kreuzStand(runde, b.werte[0]).ok;
  if (fertig && !punktmaengel(runde, b).length) return b;
  b.werte[0] = punktvorschlag(runde, b).werte;
  return b;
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
  // WDSF 7.20: Wer aufgehört hat zu tanzen, teilt sich den letzten Platz; die übrigen haben 1 bis zu ihrer Zahl.
  const k = zaehl[n];
  const letzte = runde.mehrereLetzte && k > 1 && k < n && doppelt.length === 1 && fehlt.length === k - 1 && fehlt.every((p) => p > n - k) ? k : 0;
  return { n, vergeben: werte.filter((p) => p > 0).length, doppelt: letzte ? [] : doppelt, fehlt: letzte ? [] : fehlt, letzte,
           ok: !!letzte || (!doppelt.length && !fehlt.length) };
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
  } else if (runde.kreuzzahlFest) { // WDSF: Die Kreuzzahl muss stimmen
    return kreuzabweichungen(runde, b);
  }
  return liste;
}
// Tänze, deren Kreuzzahl von der Vorgabe abweicht (Warnung, nur mit `kreuzzahlFest` ein Hindernis).
function kreuzabweichungen(runde, b) {
  const liste = [];
  runde.taenze.forEach((tz, i) => {
    const st = kreuzStand(runde, b.werte[i]);
    if (st.abweichend || !st.ok) liste.push(bezeichne(tz, "name") + ": " + t("kreuze", st.n, st.v || "–"));
  });
  return liste;
}
// Tänze mit mehreren Paaren auf dem letzten Platz (nur WDSF): zulässig, aber nur mit Rückfrage.
function geteilteLetzte(runde, b) {
  return runde.taenze.map((tz, i) => [tz, platzStand(runde, b.werte[i], i)]).filter(([, st]) => st.letzte)
    .map(([tz, st]) => bezeichne(tz, "name") + ": " + t("mehrereLetzte", st.n, st.letzte));
}
function abweichungen(runde, b) {
  return (runde.art === "kreuze" ? kreuzabweichungen(runde, b) : runde.art === "plaetze" ? geteilteLetzte(runde, b) : []).concat(punktmaengel(runde, b));
}

function ajsStand(runde, b) {
  const aus = new Set((runde.taenze[0] && runde.taenze[0].ausgefallen) || []);
  const erste = b.werte[0] || [];
  const zweite = b.werte2 && b.werte2[0] ? b.werte2[0] : [];
  let fehlend = 0;
  erste.forEach((v, i) => { if (!aus.has(runde.startnummern[i]) && (v < 0 || (runde.ajs.solo && zweite[i] < 0))) ++fehlend; });
  return { fehlend, fertig: fehlend === 0 };
}

// Bestätigte Tänze (Kreuze, Plätze) sind fest. Der Turnierrechner nennt je Tanz
// einen Stand; ändert er sich (Ausfall, andere Kreuzzahl), ist der Tanz wieder offen.
function istFest(runde, b, i) {
  const f = (b.fest || [])[i];
  return !!f && (runde.taenze[i].stand === undefined || f === runde.taenze[i].stand);
}
function offenerTanz(runde, b, ab) {
  const n = runde.taenze.length;
  for (let k = 0; k < n; ++k) if (!istFest(runde, b, (ab + k) % n)) return (ab + k) % n;
  return -1;
}
// Gruppen (Heats) des Tanzes; bei AJS sind bestätigte Paare fest.
function heats(runde, i) {
  const alle = ((runde.taenze[i] && runde.taenze[i].gruppen) || []).map((g) => g.filter((nr) => runde.startnummern.includes(nr))).filter((g) => g.length);
  return alle.length ? alle : [runde.startnummern];
}
function ajsAusgefallen(runde) { return new Set((runde.taenze[0] && runde.taenze[0].ausgefallen) || []); }
// Laufender AJS-Heat: der erste, in dem noch ein Paar unbestätigt ist; -1 = alle bestätigt.
function ajsHeat(runde, b) {
  const aus = ajsAusgefallen(runde);
  return heats(runde, 0).findIndex((g) => g.some((nr) => !aus.has(nr) && !(b.fest || [])[runde.startnummern.indexOf(nr)]));
}
// Offene Felder eines Heats in Zeilenreihenfolge.
function ajsOffen(runde, b, heat) {
  const aus = ajsAusgefallen(runde), liste = [];
  for (const nr of heat) {
    if (aus.has(nr)) continue;
    const i = runde.startnummern.indexOf(nr);
    if (b.werte[0][i] < 0) liste.push({ nr, zweiter: false });
    if (runde.ajs.solo && b.werte2[0][i] < 0) liste.push({ nr, zweiter: true });
  }
  return liste;
}
// Bruchteile der AJS-Tastatur (0, 25, 50, 75), leer = Raster passt nicht zu zwei Tippern.
function ajsTeile(ajs) {
  const s = ajs.schritt;
  if (!(s > 0) || 100 % s || ajs.min % s || 100 / s > 10) return [];
  return Array.from({ length: 100 / s }, (_, i) => i * s);
}

// --- WDSF-Prüfsumme -------------------------------------------------------------
// „Scoring checksum“ der WDSF: je Tanz SHA-1 über den Text der Wertung, dann SHA-1
// über die Einzelwerte in der Reihenfolge der englischen Tanznamen, letzte zwei
// Byte modulo 10000. Von Hand, weil crypto.subtle ohne https fehlt.
function sha1(bytes) {
  const n = bytes.length, w = new Uint32Array(80);
  const m = new Uint8Array(((n + 8 >> 6) + 1) << 6);
  m.set(bytes); m[n] = 0x80;
  const sicht = new DataView(m.buffer);
  sicht.setUint32(m.length - 4, n * 8);
  const h = [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0];
  const rot = (x, k) => (x << k) | (x >>> (32 - k));
  for (let o = 0; o < m.length; o += 64) {
    for (let i = 0; i < 80; ++i) w[i] = i < 16 ? sicht.getUint32(o + i * 4) : rot(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    let [a, b, c, d, e] = h;
    for (let i = 0; i < 80; ++i) {
      const [f, k] = i < 20 ? [(b & c) | (~b & d), 0x5A827999] : i < 40 ? [b ^ c ^ d, 0x6ED9EBA1]
        : i < 60 ? [(b & c) | (b & d) | (c & d), 0x8F1BBCDC] : [b ^ c ^ d, 0xCA62C1D6];
      const x = (rot(a, 5) + f + e + k + w[i]) | 0;
      e = d; d = c; c = rot(b, 30); b = a; a = x;
    }
    [a, b, c, d, e].forEach((x, i) => { h[i] = (h[i] + x) | 0; });
  }
  const aus = new Uint8Array(20), ziel = new DataView(aus.buffer);
  h.forEach((x, i) => ziel.setInt32(i * 4, x));
  return aus;
}
// taenze: [[englischer Name, Text], …]; Texte bestehen nur aus Ziffern und Punkten.
function wdsfPruefsumme(taenze) {
  const alle = [];
  taenze.slice().sort((x, y) => (x[0] < y[0] ? -1 : x[0] > y[0] ? 1 : 0))
    .forEach(([, text]) => alle.push(...sha1(Uint8Array.from(text, (z) => z.charCodeAt(0)))));
  const h = sha1(Uint8Array.from(alle));
  return (h[18] * 256 + h[19]) % 10000;
}
function wdsfText(runde, b, i) {
  const paare = runde.startnummern.map((nr, s) => ({ nr, w: b.werte[i][s], z: b.werte2 && b.werte2[i] ? b.werte2[i][s] : -1 }));
  if (runde.art === "plaetze") return paare.filter((p) => p.w > 0).sort((x, y) => x.w - y.w || x.nr - y.nr).map((p) => p.nr).join("");
  paare.sort((x, y) => x.nr - y.nr);
  if (runde.art === "kreuze") return paare.filter((p) => p.w === 1).map((p) => p.nr).join("");
  const aus = ajsAusgefallen(runde);
  return paare.filter((p) => p.w >= 0 && !aus.has(p.nr)).map((p) => p.nr + String(p.w / 100) + (p.z >= 0 ? String(p.z / 100) : "")).join("");
}
// Prüfsumme der Runde; -1, solange nicht alles abgesendet ist (AJS: jeder Tanz einzeln).
function wdsfSumme(runde, b) {
  const name = (tz) => tz.nameEn || tz.name;
  if (runde.art !== "ajs") return b.abgesendet ? wdsfPruefsumme(runde.taenze.map((tz, i) => [name(tz), wdsfText(runde, b, i)])) : -1;
  const alle = runden().filter((r) => r.passt && r.art === "ajs" && r.turnierId === runde.turnierId && r.runde === runde.runde)
    .map((r) => [r, r.freigabe === runde.freigabe ? b : bogenVon(r)]);
  if (alle.length !== runde.taenzeGesamt || alle.some(([, x]) => !x.abgesendet)) return -1;
  return wdsfPruefsumme(alle.map(([r, x]) => [name(r.taenze[0]), wdsfText(r, x, 0)]));
}
// Bleiben bis zum Ende der Veranstaltung auf dem Gerät (zum Abgleich mit dem Ausdruck).
function pruefsummen() {
  return speicher.lies("tz-digi-pruefsummen:" + (Z.wr ? Z.wr.id : 0), []).filter((x) => x.veranstaltung === veranstaltung());
}
// Dazu, was dieses Gerät nicht kennt (WDSF 7.23): Runden, die auf einem anderen Gerät abgegeben wurden.
// Eigene Zahlen gehen vor: Sie sind hier gerechnet und nicht vom Turnierrechner übernommen.
function alleSummen() {
  const eigene = pruefsummen();
  const fremde = ((Z.auftrag && Z.auftrag.pruefsummen) || []).filter((x) => !eigene.some((y) => y.turnierId === x.turnierId && y.runde === x.runde));
  return eigene.concat(fremde);
}
function merkePruefsumme(runde, b) {
  const zahl = wdsfSumme(runde, b);
  if (zahl < 0) return;
  const liste = pruefsummen();
  const neu = { veranstaltung: veranstaltung(), turnierId: runde.turnierId, runde: runde.runde, zahl,
                turnier: runde.turnier, turnierEn: runde.turnierEn, rundenName: runde.rundenName, rundenNameEn: runde.rundenNameEn };
  const i = liste.findIndex((x) => x.turnierId === runde.turnierId && x.runde === runde.runde);
  if (i >= 0 && JSON.stringify(liste[i]) === JSON.stringify(neu)) return;
  if (i >= 0) liste[i] = neu; else liste.push(neu);
  speicher.schreib("tz-digi-pruefsummen:" + Z.wr.id, liste);
}

// --- Countdown der Musik (AJS) ----------------------------------------------------
// Der Turnierrechner schickt die Restzeit; das Gerät zählt selbst weiter, auch ohne Verbindung.
function merkeUhr(runde) {
  if (!runde.uhr) { delete Z.uhren[runde.freigabe]; return; }
  const ende = performance.now() + runde.uhr.restMs;
  const alt = Z.uhren[runde.freigabe];
  if (alt === undefined || Math.abs(alt - ende) > 400) Z.uhren[runde.freigabe] = ende; // sonst springt die Anzeige
}
function uhrStand(freigabe) {
  const ende = Z.uhren[freigabe];
  if (ende === undefined) return null;
  const rest = ende - performance.now();
  if (rest < -20000) return null;
  const s = Math.max(0, Math.ceil(rest / 1000));
  return { text: Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0"), rot: s <= 15, bestaetigen: s <= 10 };
}
function zeigeUhr() {
  const e = $("countdown");
  if (!e || !Z.aktiv) return;
  const u = uhrStand(Z.aktiv);
  e.hidden = !u;
  if (!u) return;
  e.classList.toggle("rot", u.rot);
  e.querySelector(".zeit").textContent = u.text;
  e.querySelector(".text").textContent = u.bestaetigen ? t("jetztBestaetigen") : t("restzeit");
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
function fuss(inhalt, darueber) {
  const f = $("fuss");
  f.replaceChildren();
  if (!inhalt) { f.hidden = true; return; }
  const innen = el("div", "fuss-innen");
  inhalt.forEach((x) => innen.appendChild(x));
  if (darueber) f.appendChild(darueber);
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
  // Platz für die Fußleiste, die mit der AJS-Tastatur höher ist.
  const hoehe = $("fuss").hidden ? 0 : $("fuss").offsetHeight;
  w.style.paddingBottom = hoehe ? hoehe + 24 + "px" : "";
  document.documentElement.style.scrollPaddingBottom = hoehe + 8 + "px";
  zeigeUhr();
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
  // Weiter beim ersten Tanz, der noch nicht bestätigt ist (Ersatzgerät, neu geladen).
  const runde = aktiveRunde();
  const b = runde && runde.passt && runde.art !== "ajs" && bogenVon(runde);
  Z.tanz = b ? Math.max(0, offenerTanz(runde, b, 0)) : 0;
  Z.heat = 0;
  Z.ansicht = "wertung";
  if (neuZeichnen) zeichne();
}

function ansichtRunde(runde) {
  const box = el("section");
  if (Z.hinweise[runde.freigabe]) box.appendChild(el("div", "meldung warn", t(Z.hinweise[runde.freigabe])));
  if (!runde.passt) { fuss(null); return box; }
  const b = bogenVon(runde);
  if (b.abgesendet || b.ausstehend) { box.appendChild(ansichtAbgesendet(runde, b)); return box; }
  // Alles bestätigt: nur noch unterschreiben und absenden.
  const offen = runde.art === "ajs" ? ajsHeat(runde, b) : offenerTanz(runde, b, Z.tanz);
  if (Z.ansicht === "uebersicht" || offen < 0) { box.appendChild(ansichtUebersicht(runde, b)); return box; }
  if (runde.art === "ajs") { box.appendChild(ansichtAjs(runde, b, offen)); return box; }

  Z.tanz = Math.min(Z.tanz, runde.taenze.length - 1);
  if (istFest(runde, b, Z.tanz)) { Z.tanz = offen; Z.heat = 0; }
  // Formation: erst die Punkte je Wertungsgebiet, dann Kreuze oder Plätze.
  if (runde.gebiete && (punkteOffen(runde, b).length || Z.punkte === runde.freigabe)) {
    Z.punkte = runde.freigabe;
    box.appendChild(ansichtPunkte(runde, b));
    return box;
  }
  const reiter = el("nav", "reiter");
  runde.taenze.forEach((tz, i) => {
    let klasse = i === Z.tanz ? "aktiv" : "";
    const fest = istFest(runde, b, i);
    if (fest) klasse += " fertig";
    else if (runde.art === "kreuze" && kreuzStand(runde, b.werte[i]).v && kreuzStand(runde, b.werte[i]).n > kreuzStand(runde, b.werte[i]).v) klasse += " abweichend"; // nur „zu viele“ markieren
    const k = knopf(bezeichne(tz, "name"), klasse, () => { Z.tanz = i; Z.heat = 0; zeichne(); window.scrollTo(0, 0); });
    k.disabled = fest;
    if (fest) k.setAttribute("aria-label", bezeichne(tz, "name") + ", " + t("bestaetigt"));
    reiter.appendChild(k);
  });
  // Nach dem Einhängen: Der gewählte Tanz muss auch auf schmalen Geräten zu sehen sein.
  requestAnimationFrame(() => {
    const aktiv = reiter.querySelector(".aktiv");
    if (aktiv) reiter.scrollLeft = aktiv.offsetLeft - reiter.offsetLeft - (reiter.clientWidth - aktiv.offsetWidth) / 2;
  });
  box.appendChild(reiter);
  box.appendChild(tanzkopf(runde, Z.tanz));
  if (runde.gebiete) {
    const offenBleibt = punktvorschlag(runde, b).gleich;
    if (offenBleibt.length && !tanzOk(runde, b, Z.tanz)) box.appendChild(el("div", "meldung warn", t("punkteGleich", offenBleibt.join(", "))));
    box.appendChild(knopf(t("punkteAendern"), "knopf klein punkte-aendern", () => { Z.punkte = runde.freigabe; zeichne(); window.scrollTo(0, 0); }));
  }
  box.appendChild(runde.art === "plaetze" ? ansichtPlaetze(runde, b) : ansichtKreuze(runde, b));
  return box;
}

// Tanz, daneben die Zahl der Paare und wie viele weiterkommen.
function tanzkopf(runde, i) {
  const kopfzeile = el("div", "tanzkopf");
  kopfzeile.appendChild(el("h1", "", bezeichne(runde.taenze[i], "name")));
  const n = runde.startnummern.length - new Set(runde.taenze[i].ausgefallen || []).size;
  const teile = [runde.starter ? t("starter", n, bezeichne(runde, "starter")) : t("paare", n)];
  if (runde.taenze[i].solo) teile.push(t("soloTanz"));
  if (runde.kreuzvorgabe) teile.push(t("weiterkommen", runde.kreuzvorgabe));
  kopfzeile.appendChild(el("span", "hinweis", teile.join(" · ")));
  return kopfzeile;
}

function ajsZahl(v) { return v < 0 ? "–" : (v / 100).toFixed(2).replace(".", t("komma")); }
function komponentenText(runde, i) { return ((runde.ajs.komponentenNamen || [])[i] || []).map((k) => k.kuerzel).join(" + ") || (runde.ajs.komponenten || [])[i] || t("ajsWert"); }
function setzeAjs(runde, feld, wert) {
  const neu = bogenVon(runde);
  (feld.zweiter ? neu.werte2 : neu.werte)[0][runde.startnummern.indexOf(feld.nr)] = wert;
  geaendert(runde, neu);
  return neu;
}
// Zwei Tipper je Wert: ganze Zahl, dann der Bruchteil; der springt zum nächsten offenen Feld.
function ajsTastatur(runde, b, heat, feld) {
  const box = el("div", "ajs-tastatur");
  box.setAttribute("role", "group");
  box.setAttribute("aria-label", t("zifferntastatur"));
  const a = runde.ajs, teile = ajsTeile(a);
  const wert = (feld.zweiter ? b.werte2 : b.werte)[0][runde.startnummern.indexOf(feld.nr)];
  const weiter = (neu) => {
    const offen = ajsOffen(runde, neu, heat);
    const hier = heat.indexOf(feld.nr) * 2 + (feld.zweiter ? 1 : 0);
    const naechstes = offen.find((f) => heat.indexOf(f.nr) * 2 + (f.zweiter ? 1 : 0) > hier) || offen[0];
    if (naechstes) Z.ajsWahl = Object.assign({ freigabe: runde.freigabe }, naechstes);
    zeichne();
  };
  const taste = (text, ziel, an, danach) => {
    const k = knopf(text, "taste" + (an ? " an" : ""), () => danach(setzeAjs(runde, feld, ziel)));
    k.disabled = ziel < a.min || ziel > a.max;
    k.setAttribute("aria-label", t("ajsTaste", ajsZahl(ziel)));
    k.setAttribute("aria-pressed", an ? "true" : "false");
    return k;
  };
  if (teile.length) {
    const ganze = el("div", "ajs-ganze"), rest = el("div", "ajs-teile");
    const g = wert < 0 ? -1 : Math.floor(wert / 100);
    for (let z = Math.ceil(a.min / 100); z <= Math.floor(a.max / 100); ++z)
      ganze.appendChild(taste(z, z * 100, z === g, () => zeichne()));
    for (const teil of teile) {
      const k = taste(t("komma") + String(teil).padStart(2, "0"), (g < 0 ? 0 : g * 100) + teil, g >= 0 && wert % 100 === teil, weiter);
      if (g < 0) k.disabled = true;
      rest.appendChild(k);
    }
    box.append(ganze, rest);
  } else { // ungewöhnliches Raster: jeden Wert einzeln
    const alle = el("div", "ajs-alle");
    for (let w = a.min; w <= a.max; w += Math.max(1, a.schritt || 1)) alle.appendChild(taste(ajsZahl(w), w, w === wert, weiter));
    box.appendChild(alle);
  }
  return box;
}
function ansichtAjs(runde, b, h) {
  const box = el("div", "ajs");
  if (runde.ajs.verfahren !== "ajs-3") { box.appendChild(el("div", "meldung fehler", t("ajsUnbekannt"))); fuss(null); return box; }
  const alle = heats(runde, 0), heat = alle[h], aus = ajsAusgefallen(runde);
  const kopfzeile = tanzkopf(runde, 0);
  if (alle.length > 1) kopfzeile.querySelector(".hinweis").replaceWith(el("strong", "heat", t("heatVon", h + 1, alle.length)));
  box.appendChild(kopfzeile);
  const uhr = el("div", "countdown");
  uhr.id = "countdown"; uhr.hidden = true;
  uhr.setAttribute("role", "timer");
  uhr.append(el("span", "text"), el("span", "zeit"));
  box.appendChild(uhr);
  // Was zu werten ist: Kürzel und voller Name, im Solotanz je Wert.
  const anzahl = runde.ajs.solo ? 2 : 1;
  const komponenten = el("div", "komponenten");
  for (let i = 0; i < anzahl; ++i) {
    const k = el("div", "komponente");
    k.appendChild(el("strong", "", komponentenText(runde, i)));
    const namen = ((runde.ajs.komponentenNamen || [])[i] || []).map((x) => x.name).join(" + ");
    if (namen) k.appendChild(el("span", "", namen));
    komponenten.appendChild(k);
  }
  if (runde.ajs.nurPraesentation) komponenten.lastChild.appendChild(el("em", "", t("nurPraesentation")));
  box.appendChild(komponenten);

  const offen = ajsOffen(runde, b, heat);
  const passt = Z.ajsWahl && Z.ajsWahl.freigabe === runde.freigabe && heat.includes(Z.ajsWahl.nr) && !aus.has(Z.ajsWahl.nr) && (!Z.ajsWahl.zweiter || runde.ajs.solo);
  const erstes = offen[0] || { nr: heat.find((nr) => !aus.has(nr)), zweiter: false };
  if (!passt) Z.ajsWahl = Object.assign({ freigabe: runde.freigabe }, erstes);
  const liste = el("div", "ajs-liste" + (runde.ajs.solo ? "" : " zweispaltig"));
  for (const nr of heat) {
    const i = runde.startnummern.indexOf(nr);
    const zeile = el("div", "ajs-zeile" + (aus.has(nr) ? " aus" : ""));
    zeile.appendChild(el("span", "ajs-nr", nr));
    if (aus.has(nr)) zeile.appendChild(el("span", "hinweis", t("ausgefallen")));
    else for (let w = 0; w < anzahl; ++w) {
      const v = (w ? b.werte2 : b.werte)[0][i];
      const an = Z.ajsWahl.nr === nr && !!Z.ajsWahl.zweiter === (w === 1);
      const k = knopf(ajsZahl(v), "ajs-wert" + (an ? " an" : "") + (v < 0 ? " leer" : ""), () => { Z.ajsWahl = { freigabe: runde.freigabe, nr, zweiter: w === 1 }; zeichne(); });
      k.setAttribute("aria-label", t("nr", nr) + ", " + komponentenText(runde, w) + ": " + ajsZahl(v));
      k.setAttribute("aria-pressed", an ? "true" : "false");
      zeile.appendChild(k);
    }
    liste.appendChild(zeile);
  }
  box.appendChild(liste);

  const letzter = h === alle.length - 1 || alle.slice(h + 1).every((g) => g.every((nr) => aus.has(nr) || (b.fest || [])[runde.startnummern.indexOf(nr)]));
  const zaehler = el("div", "zaehler " + (offen.length ? "" : "gut"), offen.length ? t("ajsFehlend", offen.length) : "✓");
  // Bestätigen geht erst, wenn alle Paare des Heats gewertet sind; danach kein Zurück.
  const ok = knopf(t(letzter && !runde.unterschrift ? "bestaetigenAbsenden" : "heatBestaetigen"), "knopf haupt", () => {
    if (!tippFrei()) return;
    const neu = bogenVon(runde);
    neu.fest = runde.startnummern.map((nr, i) => ((neu.fest || [])[i] || heat.includes(nr) ? 1 : 0));
    geaendert(runde, neu);
    Z.ajsWahl = null;
    if (letzter && !runde.unterschrift) { starteAbsenden(runde, false); return; }
    zeichne();
    window.scrollTo(0, 0);
  });
  ok.disabled = offen.length > 0;
  fuss([zaehler, ok], ajsTastatur(runde, b, heat, Z.ajsWahl));
  // Das gewählte Feld darf nicht hinter der Tastatur liegen.
  requestAnimationFrame(() => { const an = liste.querySelector(".an"); if (an) an.scrollIntoView({ block: "nearest" }); });
  return box;
}

function ansichtPunkte(runde, b) {
  const box = el("div", "ajs punkte");
  const aus = new Set(runde.taenze[0].ausgefallen || []);
  const folge = (runde.folge || runde.startnummern).filter((nr) => runde.startnummern.includes(nr));
  const kopfzeile = tanzkopf(runde, 0);
  box.appendChild(kopfzeile);
  const namen = el("div", "komponenten");
  runde.gebiete.forEach((g) => {
    const k = el("div", "komponente");
    k.append(el("strong", "", g.kuerzel), el("span", "", g.name));
    if (g.null) k.appendChild(el("em", "", t("punkteLift")));
    namen.appendChild(k);
  });
  box.appendChild(namen);
  const p = punkteVon(runde, b), offen = punkteOffen(runde, b), summen = punktsummen(runde, b);
  const w = Z.punktwahl;
  if (!w || w.freigabe !== runde.freigabe || !folge.includes(w.nr) || aus.has(w.nr) || w.gebiet >= runde.gebiete.length)
    Z.punktwahl = Object.assign({ freigabe: runde.freigabe }, offen[0] || { nr: folge.find((nr) => !aus.has(nr)), gebiet: 0 });
  const wahl = Z.punktwahl;
  const liste = el("div", "ajs-liste");
  for (const nr of folge) {
    const s = runde.startnummern.indexOf(nr);
    const zeile = el("div", "ajs-zeile" + (aus.has(nr) ? " aus" : ""));
    zeile.appendChild(el("span", "ajs-nr", nr));
    if (aus.has(nr)) { zeile.appendChild(el("span", "hinweis", t("ausgefallen"))); liste.appendChild(zeile); continue; }
    runde.gebiete.forEach((g, i) => {
      const v = p[i][s], an = wahl.nr === nr && wahl.gebiet === i;
      const k = knopf(v < 0 ? "–" : v, "ajs-wert" + (an ? " an" : "") + (v < 0 ? " leer" : ""), () => { Z.punktwahl = { freigabe: runde.freigabe, nr, gebiet: i }; zeichne(); });
      k.setAttribute("aria-label", t("nr", nr) + ", " + g.kuerzel + ": " + (v < 0 ? "–" : v));
      k.setAttribute("aria-pressed", an ? "true" : "false");
      zeile.appendChild(k);
    });
    const summe = el("span", "punktsumme", summen[s] < 0 ? "–" : summen[s]);
    summe.setAttribute("aria-label", t("punkteSumme", summen[s] < 0 ? "–" : summen[s]));
    zeile.appendChild(summe);
    liste.appendChild(zeile);
  }
  box.appendChild(liste);
  // Ein Tipp je Wert, danach springt die Eingabe zum nächsten offenen Feld.
  const tastatur = el("div", "ajs-tastatur"), tasten = el("div", "ajs-ganze");
  tastatur.setAttribute("role", "group");
  tastatur.setAttribute("aria-label", t("zifferntastatur"));
  const jetzt = p[wahl.gebiet][runde.startnummern.indexOf(wahl.nr)];
  for (let x = runde.gebiete[wahl.gebiet].null ? 0 : 1; x <= (runde.punkteMax || 10); ++x) {
    const k = knopf(x, "taste" + (x === jetzt ? " an" : ""), () => {
      const neu = bogenVon(runde), punkte = punkteVon(runde, neu);
      punkte[wahl.gebiet][runde.startnummern.indexOf(wahl.nr)] = x;
      neu.gebiete = gebietsliste(runde);
      neu.punkte = punkte;
      geaendert(runde, neu);
      const rest = punkteOffen(runde, neu), ort = (f) => folge.indexOf(f.nr) * runde.gebiete.length + f.gebiet;
      const naechstes = rest.find((f) => ort(f) > ort(wahl)) || rest[0];
      if (naechstes) Z.punktwahl = Object.assign({ freigabe: runde.freigabe }, naechstes);
      zeichne();
    });
    k.setAttribute("aria-label", t("punkteTaste", x));
    k.setAttribute("aria-pressed", x === jetzt ? "true" : "false");
    tasten.appendChild(k);
  }
  tastatur.appendChild(tasten);
  const zaehler = el("div", "zaehler " + (offen.length ? "" : "gut"), offen.length ? t("punkteFehlend", offen.length) : "✓");
  const weiter = knopf(t(runde.art === "plaetze" ? "punkteWeiterPlaetze" : "punkteWeiterKreuze"), "knopf haupt", () => {
    if (!tippFrei()) return;
    geaendert(runde, uebernimmPunkte(runde, bogenVon(runde)));
    Z.punkte = null; Z.punktwahl = null;
    zeichne();
    window.scrollTo(0, 0);
  });
  weiter.disabled = offen.length > 0;
  fuss([zaehler, weiter], tastatur);
  requestAnimationFrame(() => { const an = liste.querySelector(".an"); if (an) an.scrollIntoView({ block: "nearest" }); });
  return box;
}

// Merkpunkte (WDSF 7.17): 0 bis 3 Punkte je Paar und Tanz als Gedächtnisstütze. Sie bleiben auf dem
// Gerät, werden nie gesendet und werden nie zu einem Kreuz (7.7).
const MERK_MAX = 3;
function merkpunkte(b, i, nr) { return (b.merk && b.merk[i + ":" + nr]) || 0; }
function merkeWeiter(b, i, nr) {
  const n = (merkpunkte(b, i, nr) + 1) % (MERK_MAX + 1);
  b.merk = Object.assign({}, b.merk);
  if (n) b.merk[i + ":" + nr] = n; else delete b.merk[i + ":" + nr];
  return n;
}
function zeigeMerk(knoten, n) {
  if (!n) return;
  const m = el("span", "merk", "●".repeat(n));
  m.setAttribute("aria-hidden", "true");
  knoten.appendChild(m);
}
function merke(runde, i, nr) {
  const neu = bogenVon(runde);
  merkeWeiter(neu, i, nr);
  speichereBogen(runde, neu); // keine neue Revision: nichts zu senden
  zeichne();
}
// Langer Druck merkt, der kurze Tipp danach zählt nicht mehr als Kreuz.
let druckUhr = null, langGedrueckt = false;
function beiLangemDruck(k, aktion) {
  const aus = () => { clearTimeout(druckUhr); druckUhr = null; };
  k.addEventListener("pointerdown", () => { langGedrueckt = false; aus(); druckUhr = setTimeout(() => { langGedrueckt = true; druckUhr = null; aktion(); }, 550); });
  for (const e of ["pointerup", "pointercancel", "pointerleave"]) k.addEventListener(e, aus);
  k.addEventListener("contextmenu", (e) => { e.preventDefault(); if (e.button === 2 && !langGedrueckt) { aus(); aktion(); } });
}
// Fehlendes Paar melden (WDSF 7.21).
function paarFehltKnopf(runde) {
  return knopf(t("paarFehlt"), "knopf klein paar-fehlt", () => {
    const feld = el("input", "paarnummer");
    feld.type = "text"; feld.inputMode = "numeric"; feld.maxLength = 4; feld.autocomplete = "off";
    feld.setAttribute("aria-label", t("paarFehlt"));
    zeigeDialog(t("paarFehlt"), [el("p", "", t("paarFehltText")), feld], [
      [t("paarMelden"), "knopf haupt breit", async () => {
        const nr = parseInt(feld.value, 10);
        if (!(nr > 0)) return;
        const a = await api("POST", "/api/digi/v1/runde/" + encodeURIComponent(runde.freigabe) + "/paar", { startnummer: nr });
        if (a.status === 401) { sitzungVerloren(a); return; }
        const ok = a.status === 200 && a.json.gemeldet;
        zeigeDialog(t("paarFehlt"), [el("p", ok ? "" : "meldung fehler", ok ? t("paarGemeldet", nr) : a.status === 422 ? fehlerText(a.json, a.status) : t("paarNichtGemeldet", nr))],
                    [[t("zurWertung"), "knopf haupt breit", () => {}]]);
      }],
      [t("abbrechen"), "knopf breit", () => {}],
    ]);
    feld.focus();
  });
}

function ansichtKreuze(runde, b) {
  const box = el("div");
  const i = Z.tanz;
  const alle = heats(runde, i);
  Z.heat = Math.min(Z.heat, alle.length - 1);
  const ausgefallen = new Set(runde.taenze[i].ausgefallen || []);
  if (alle.length > 1) { // je Gruppe eine Seite; innerhalb des Tanzes frei hin und her
    const wahl = el("nav", "heats");
    alle.forEach((g, n) => {
      const kreuze = g.filter((nr) => b.werte[i][runde.startnummern.indexOf(nr)] === 1).length;
      const k = knopf(t("gruppe", n + 1), n === Z.heat ? "aktiv" : "", () => { Z.heat = n; zeichne(); window.scrollTo(0, 0); });
      k.appendChild(el("small", "", " ✕" + kreuze));
      k.setAttribute("aria-pressed", n === Z.heat ? "true" : "false");
      wahl.appendChild(k);
    });
    box.appendChild(wahl);
  }
  const raster = el("div", "nummern");
  for (const nr of alle[Z.heat]) {
    const s = runde.startnummern.indexOf(nr);
    const aus = ausgefallen.has(nr);
    const k = knopf(nr, "nummer" + (b.werte[i][s] === 1 ? " an" : "") + (aus ? " aus" : ""), () => {
      if (langGedrueckt) { langGedrueckt = false; return; }
      const neu = bogenVon(runde);
      neu.werte[i][s] = neu.werte[i][s] === 1 ? 0 : 1;
      geaendert(runde, neu);
      zeichne();
    });
    if (runde.gebiete && !aus) k.appendChild(el("small", "punktzahl", punktsummen(runde, b)[s]));
    if (runde.merkpunkte && !aus) {
      zeigeMerk(k, merkpunkte(b, i, nr));
      beiLangemDruck(k, () => merke(runde, i, nr));
    }
    k.setAttribute("aria-pressed", b.werte[i][s] === 1 ? "true" : "false");
    if (aus && b.werte[i][s] !== 1) k.disabled = true; // ein schon gesetztes Kreuz darf weg und neu vergeben werden
    raster.appendChild(k);
  }
  box.appendChild(raster);
  if (runde.merkpunkte) box.appendChild(el("p", "hinweis", t("merkpunkte")));
  if (runde.paarMelden) box.appendChild(paarFehltKnopf(runde));
  const st = kreuzStand(runde, b.werte[i]);
  const zaehler = el("div", "zaehler " + (st.ok ? "gut" : st.n > st.v && st.v ? "warn" : ""),
                     st.v ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n));
  if (st.v && st.n !== st.v) zaehler.appendChild(el("small", "", st.n > st.v ? t("kreuzeZuViel", st.n - st.v) : t("kreuzeZuWenig", st.v - st.n)));
  fussNavigation(runde, zaehler, alle.length);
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
    if (runde.merkpunkte) {
      const feld = zeile.querySelector(".nr");
      zeigeMerk(feld, merkpunkte(b, i, nr));
      feld.addEventListener("click", () => merke(runde, i, nr));
    }
    if (runde.gebiete) zeile.querySelector(".nr").appendChild(el("small", "punktzahl", punktsummen(runde, b)[s]));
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
  if (runde.merkpunkte) box.appendChild(el("p", "hinweis", t("merkpunkteNr")));
  let text = st.ok ? t("plaetzeVoll") : t("plaetzeOffen", st.vergeben, st.n);
  const zaehler = el("div", "zaehler " + (st.ok ? "gut" : st.doppelt.length ? "fehler" : ""), text);
  const details = st.doppelt.map((p) => t("platzDoppelt", p)).concat(st.vergeben ? st.fehlt.map((p) => t("platzFehlt", p)) : []);
  if (details.length && !st.ok) zaehler.appendChild(el("small", "", details.join(" · ")));
  fussNavigation(runde, zaehler, 1);
  return box;
}

// Letzter Tipp auf „Bestätigen“: Ein Doppeltipp darf nicht gleich den nächsten Tanz bestätigen.
let letzteBestaetigung = -10000;
function tippFrei() {
  if (performance.now() - letzteBestaetigung < 600) return false;
  letzteBestaetigung = performance.now();
  return true;
}
// Innerhalb des Tanzes geht es vor und zurück, aus ihm heraus nur über „Tanz bestätigen“.
function fussNavigation(runde, zaehler, gruppen) {
  const teile = [];
  if (Z.heat > 0 && gruppen > 1) {
    const z = knopf(t("zurueck"), "knopf", () => { Z.heat -= 1; zeichne(); window.scrollTo(0, 0); });
    z.setAttribute("aria-label", t("vorigeGruppe"));
    teile.push(z);
  }
  teile.push(zaehler);
  if (gruppen > 1 && Z.heat < gruppen - 1) {
    teile.push(knopf(t("weiter"), "knopf haupt", () => { Z.heat += 1; zeichne(); window.scrollTo(0, 0); }));
  } else {
    const ok = knopf(t("tanzBestaetigen"), "knopf haupt", () => { if (tippFrei()) frageBestaetigen(runde); });
    ok.disabled = runde.art === "plaetze" && !tanzOk(runde, bogenVon(runde), Z.tanz);
    teile.push(ok);
  }
  fuss(teile);
}
function frageBestaetigen(runde) {
  const i = Z.tanz, st = runde.art === "kreuze" ? kreuzStand(runde, bogenVon(runde).werte[i]) : { ok: true };
  if (!st.ok && runde.kreuzzahlFest) {
    zeigeDialog(t("abweichungTitel"), [el("p", "", bezeichne(runde.taenze[i], "name") + ": " + t("kreuze", st.n, st.v)), el("p", "", t("kreuzzahlFest"))],
      [[t("zurWertung"), "knopf haupt breit", () => {}]]);
    return;
  }
  const punkte = punktmaengel(runde, bogenVon(runde));
  const letzte = runde.art === "plaetze" && platzStand(runde, bogenVon(runde).werte[i], i).letzte;
  if (punkte.length || letzte) {
    const ul = el("ul");
    abweichungen(runde, bogenVon(runde)).forEach((x) => ul.appendChild(el("li", "", x)));
    zeigeDialog(t("wertungPruefen"), [ul, el("p", "hinweis", t("bestaetigenText"))], [
      [t("trotzdemBestaetigen"), "knopf gefahr breit", () => bestaetigeTanz(runde, i)],
      [t("zurWertung"), "knopf haupt breit", () => {}],
    ]);
    return;
  }
  if (st.ok) { bestaetigeTanz(runde, i); return; }
  zeigeDialog(t("abweichungTitel"), [el("p", "", t("abweichungText")),
    el("p", "", bezeichne(runde.taenze[i], "name") + ": " + (st.v ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n))), el("p", "hinweis", t("bestaetigenText"))], [
    [t("trotzdemBestaetigen"), "knopf gefahr breit", () => bestaetigeTanz(runde, i)],
    [t("zurWertung"), "knopf haupt breit", () => {}],
  ]);
}
function bestaetigeTanz(runde, i) {
  const b = bogenVon(runde);
  b.fest = runde.taenze.map((tz, n) => (n === i ? tz.stand || 1 : (b.fest || [])[n] || 0));
  geaendert(runde, b);
  const offen = offenerTanz(runde, b, i);
  if (offen < 0) Z.ansicht = "uebersicht"; else Z.tanz = offen;
  Z.heat = 0;
  zeichne();
  window.scrollTo(0, 0);
}

function ansichtUebersicht(runde, b) {
  const box = el("div");
  const alles = runde.art === "ajs" ? ajsHeat(runde, b) < 0 : offenerTanz(runde, b, 0) < 0;
  box.appendChild(el("h1", "", t("uebersicht")));
  if (runde.art !== "ajs") box.appendChild(el("p", "hinweis", t("uebersichtHinweis")));
  const tabelle = el("table", "uebersicht");
  const koerper = el("tbody");
  runde.taenze.forEach((tz, i) => {
    let klasse, stand;
    const fest = runde.art === "ajs" ? alles : istFest(runde, b, i);
    if (runde.art === "ajs") {
      const st = ajsStand(runde, b); klasse = st.fertig ? "gut" : "fehler"; stand = st.fertig ? "" : t("ajsFehlend", st.fehlend);
    } else if (runde.art === "plaetze") {
      const st = platzStand(runde, b.werte[i], i);
      klasse = st.ok ? "gut" : "fehler";
      stand = st.ok ? "" : st.doppelt.map((p) => t("platzDoppelt", p)).concat(st.fehlt.map((p) => t("platzFehlt", p))).join(", ");
    } else {
      const st = kreuzStand(runde, b.werte[i]);
      klasse = st.ok ? "gut" : "warn";
      stand = st.v ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n);
    }
    const zeile = el("tr", klasse + (fest ? " fest" : ""));
    zeile.appendChild(el("td", "", bezeichne(tz, "name")));
    zeile.appendChild(el("td", "stand", (fest ? "✓ " : "") + (stand || t("bestaetigt"))));
    zeile.appendChild(el("td", "pfeil", fest ? "" : "›"));
    if (!fest) zeile.addEventListener("click", () => { Z.tanz = i; Z.heat = 0; Z.ansicht = "wertung"; zeichne(); });
    koerper.appendChild(zeile);
  });
  tabelle.appendChild(koerper);
  box.appendChild(tabelle);
  const senden = knopf(t("absenden"), "knopf haupt breit", () => frageAbsenden(runde));
  const aktualisiereKnopf = () => {
    const fehlt = runde.unterschrift && !unterschriftGueltig(striche(runde));
    senden.disabled = !alles || fehlt;
    senden.textContent = alles && fehlt ? t("unterschriftFehlt") : t("absenden");
  };
  if (alles && runde.unterschrift) box.appendChild(unterschriftsfeld(runde, aktualisiereKnopf));
  aktualisiereKnopf();
  const teile = [];
  if (!alles) teile.push(knopf(t("zurWertung"), "knopf", () => { Z.ansicht = "wertung"; zeichne(); }));
  teile.push(senden);
  fuss(teile);
  return box;
}

// --- Unterschrift ---------------------------------------------------------------
// Striche als ganze Zahlen x0,y0,x1,y1 … im Feld 1000 × 300 (wie am Turnierrechner geprüft).
const FELD_B = 1000, FELD_H = 300, MAX_STRICHE = 150, MAX_ZAHLEN = 7000;
function striche(runde) { return Z.unterschrift && Z.unterschrift.freigabe === runde.freigabe ? Z.unterschrift.striche : []; }
// Ein einzelner Tipper ist keine Unterschrift.
function unterschriftGueltig(liste) {
  let laenge = 0;
  for (const s of liste) for (let i = 2; i < s.length; i += 2) laenge += Math.hypot(s[i] - s[i - 2], s[i + 1] - s[i - 1]);
  return laenge >= 150;
}
function unterschriftsfeld(runde, geaendertAm) {
  if (!Z.unterschrift || Z.unterschrift.freigabe !== runde.freigabe) Z.unterschrift = { freigabe: runde.freigabe, striche: [] };
  const liste = Z.unterschrift.striche;
  const box = el("div", "unterschrift");
  const titel = el("div", "tanzkopf");
  titel.appendChild(el("h2", "", t("unterschrift") + (Z.wr ? " – " + Z.wr.name : "")));
  titel.appendChild(knopf(t("unterschriftNeu"), "knopf klein", () => { Z.unterschrift = null; zeichne(); }));
  box.appendChild(titel);
  const NS = "http://www.w3.org/2000/svg";
  const svg = document.createElementNS(NS, "svg");
  svg.setAttribute("viewBox", "0 0 " + FELD_B + " " + FELD_H);
  svg.setAttribute("role", "img");
  svg.setAttribute("aria-label", t("unterschrift"));
  const linie = (s) => {
    const p = document.createElementNS(NS, "polyline");
    p.setAttribute("points", s.join(" "));
    svg.appendChild(p);
    return p;
  };
  liste.forEach(linie);
  let strich = null, form = null, finger = null;
  const punkt = (e) => {
    const r = svg.getBoundingClientRect();
    return [Math.max(0, Math.min(FELD_B, Math.round((e.clientX - r.left) / r.width * FELD_B))),
            Math.max(0, Math.min(FELD_H, Math.round((e.clientY - r.top) / r.height * FELD_H)))];
  };
  svg.addEventListener("pointerdown", (e) => {
    if (finger !== null || liste.length >= MAX_STRICHE) return;
    e.preventDefault();
    finger = e.pointerId; Z.zeichnet = true;
    svg.setPointerCapture(finger);
    strich = punkt(e);
    liste.push(strich);
    form = linie(strich);
  });
  svg.addEventListener("pointermove", (e) => {
    if (e.pointerId !== finger) return;
    const [x, y] = punkt(e), n = strich.length;
    if (Math.hypot(x - strich[n - 2], y - strich[n - 1]) < 5 || liste.reduce((a, s) => a + s.length, 0) >= MAX_ZAHLEN) return;
    strich.push(x, y);
    form.setAttribute("points", strich.join(" "));
  });
  const ende = (e) => { if (e.pointerId !== finger) return; finger = null; Z.zeichnet = false; geaendertAm(); };
  svg.addEventListener("pointerup", ende);
  svg.addEventListener("pointercancel", ende);
  box.appendChild(svg);
  box.appendChild(el("p", "hinweis", t("unterschriftHinweis")));
  return box;
}

function frageAbsenden(runde) {
  const b = bogenVon(runde);
  const fehler = maengel(runde, b);
  if (fehler.length) {
    const ul = el("ul"); fehler.forEach((f) => ul.appendChild(el("li", "", f)));
    const inhalt = runde.art === "ajs" ? [el("p", "meldung fehler", fehler[0])] : [el("p", "", t(runde.art === "kreuze" ? "kreuzzahlFest" : "plaetzeUnvollstaendig")), ul];
    zeigeDialog(t("absendenTitel"), inhalt, [[t("zurWertung"), "knopf haupt breit", () => {}]]);
    return;
  }
  // Abweichende Kreuzzahlen sind beim Bestätigen des Tanzes schon ausdrücklich bestätigt.
  const bestaetigt = abweichungen(runde, b).length > 0;
  if (runde.unterschrift) { starteAbsenden(runde, bestaetigt); return; } // die Unterschrift ist die Rückfrage
  zeigeDialog(t("absendenTitel"), [el("p", "", t("absendenText"))], [
    [t("absenden"), "knopf haupt breit", () => starteAbsenden(runde, bestaetigt)],
    [t("abbrechen"), "knopf breit", () => {}],
  ]);
}

function zeigeAbweichung(runde, liste) {
  const ul = el("ul"); liste.forEach((f) => ul.appendChild(el("li", "", f)));
  const nurPunkte = punktmaengel(runde, bogenVon(runde)).length > 0;
  const pruefen = nurPunkte || runde.art === "plaetze";
  zeigeDialog(t(pruefen ? "wertungPruefen" : "abweichungTitel"), (pruefen ? [] : [el("p", "", t("abweichungText"))]).concat([ul, el("p", "hinweis", t("absendenText"))]), [
    // „Zurück“ unten: dort lag eben „Wertung absenden“, ein zweiter Tipp darf nicht senden.
    [t("trotzdem"), "knopf gefahr breit", () => starteAbsenden(runde, true)],
    [t("zurWertung"), "knopf haupt breit", () => {}],
  ]);
}

function starteAbsenden(runde, bestaetigt) {
  const b = bogenVon(runde);
  b.ausstehend = true;
  b.bestaetigt = bestaetigt;
  if (runde.unterschrift && striche(runde).length) b.unterschrift = striche(runde);
  speichereBogen(runde, b);
  zeichne();
  abgleich();
}

function ansichtAbgesendet(runde, b) {
  const box = el("div", "erledigt");
  fuss(null);
  box.appendChild(el("div", "zeichen", b.abgesendet ? "✓" : "…"));
  box.appendChild(el("h1", "", b.abgesendet ? t("gesendet") : t(Z.serverFehler ? "nichtGespeichert" : "ausstehend")));
  const summe = wdsfSumme(runde, b);
  if (summe >= 0) {
    const p = el("p", "pruefsumme gross", summe);
    p.prepend(el("small", "", t("pruefsumme")));
    box.appendChild(p);
    if (b.wdsf >= 0 && b.wdsf !== summe) box.appendChild(el("p", "meldung fehler", t("pruefsummeAnders", b.wdsf)));
  }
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
    const flagge = el("img", "flagge");
    flagge.src = "/flaggen/" + SPRACHFLAGGEN[k] + ".png";
    flagge.alt = "";
    b.prepend(flagge);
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
  const summen = alleSummen();
  if (Z.sitzung && summen.length) {
    inhalt.push(el("div", "hinweis", t("pruefsummen")));
    const liste = el("table", "uebersicht pruefsummen");
    for (const x of summen) {
      const zeile = el("tr");
      zeile.appendChild(el("td", "", bezeichne(x, "turnier") + " · " + bezeichne(x, "rundenName")));
      zeile.appendChild(el("td", "stand", x.zahl));
      liste.appendChild(zeile);
    }
    inhalt.push(liste);
  }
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
// Die ältere Digi-App (siehe appBruecke) hält den Bildschirm selbst wach und meldet den Akku über setzeAkku().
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
  setInterval(zeigeUhr, 200);
  setInterval(() => {
    zeigeVerbindung();
    if (!Z.rueckkehr) return;
    pruefeRueckkehr();
    const rest = $("rueckkehr");
    if (rest) rest.textContent = t("zurueckIn", restSekunden());
  }, 1000);
}

start();
