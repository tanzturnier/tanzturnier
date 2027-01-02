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
    ohneVerbindung: "Keine Verbindung zum Turnierrechner. Weiter werten: Alles wird auf diesem Gerät gespeichert und von selbst nachgesendet.",
    nichtAngemeldet: "nicht angemeldet",
    ungesendet: "offline – {0} ungesendet",
    pinTitel: "Anmeldung",
    pinHinweis: "PIN von der Wertungsrichter-PIN-Liste eingeben",
    loeschen: "⌫",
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
    warten: "Warte auf Freigabe einer Runde …",
    wartenHinweis: "Der Turnierrechner gibt die nächste Runde frei. Diese Seite aktualisiert sich selbst.",
    offen: "offen",
    gruppe: "Gruppe {0}",
    kreuze: "{0} von {1} Kreuzen",
    kreuzeOhneVorgabe: "{0} Kreuze",
    kreuzeWort: "Kreuze",
    gesetzt: "gesetzt",
    zuViel: "zu viel",
    zuWenig: "zu wenig",
    ajsFehlend: "{0} Werte fehlen",
    ajsWert: "Wert",
    wertVergeben: "{0} hat schon Nr. {1}",
    wertMehrfach: "{0} steht mehrfach: Nr. {1}",
    grenzeOffen: "Gleichstand an der Grenze bei {0}: Nr. {1}",
    grenzeWahl: "Wer kommt weiter? Noch {0} antippen.",
    grenzeGewaehlt: "Kommt weiter: Nr. {0}",
    zuruecknehmen: "Zurücknehmen",
    grenzeHinweis: "Der Wert der Gewählten steigt um 0,1. Bei 10,0 sinkt der Wert der anderen um 0,1.",
    ausreisser: "Nr. {0}: {1} weicht stark ab. Bitte prüfen.",
    aendernHinweis: "Zum Ändern ein Paar antippen, bis die Wertung abgesendet ist.",
    uebernehmenWert: "Übernehmen",
    heatVon: "Gruppe {0} von {1}",
    heatBestaetigen: "Gruppe bestätigen",
    soloVon: "Nr. {0}, Auftritt {1} von {2}",
    soloBestaetigen: "Nr. {0} bestätigen",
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
    geteilterLetzter: "Platz {0} für {1} Paare",
    plaetzeOffen: "{0} von {1} Plätzen",
    platzDoppelt: "Platz {0} doppelt",
    soloTanz: "erst solo, dann in der Gruppe: eine Wertung",
    solofolge: "Startfolge im Solo: {0}",
    mehrereLetzte: "Platz {0} für {1} Paare: nur, wenn sie aufgehört haben zu tanzen.",
    mehrereLetzteLift: "Platz {0} für {1} Paare, Lift mitgezählt: ohne Lift nur, wer aufgehört hat zu tanzen.",
    platzFehlt: "Platz {0} fehlt",
    lift: "Lift",
    liftWerten: "Lift werten",
    gruppenwahl: "Gruppe wählen",
    liftHinweis: "Paar mit Lift antippen",
    liftZeile: "Lift, zählt als letzter Platz",
    liftBei: "Lift: {0}",
    liftTaste: "Nr. {0}, Lift",
    zumStart: "Start",
    abschluss: "Abschluss",
    paareInGruppen: "{0} Paare in {1} Gruppen",
    plaetzeBis: "Plätze 1 bis {0}",
    uebersicht: "Übersicht vor dem Absenden",
    uebersichtHinweis: "Bestätigte Tänze sind fest. Offene Tänze antippen, um sie zu werten.",
    absenden: "Wertung absenden",
    absendenTitel: "Wertung absenden?",
    absendenText: "Nach dem Absenden ist die Wertung gesperrt. Änderungen nur nach Freigabe am Turnierrechner.",
    merkpunkteKreuze: "Kreise antippen: Merkpunkte (nur für Sie, zählen nicht). Unten antippen: Paare ankreuzen",
    merkKreuzeTaste: "Paare mit Merkpunkten {0} ankreuzen: {1}",
    auffuellen: "Mit Merkpunkten auffüllen", auffuellenText: "Vorgemerkt, noch ohne Kreuz: Nr. {0}",
    abweichungTitel: "Kreuzzahl weicht ab",
    abweichungText: "Die Kreuzzahl entspricht nicht der Vorgabe:",
    merkpunkte: "Kreise antippen: Merkpunkte (nur für Sie, zählen nicht)", merkpunktTaste: "Nr. {0}, Merkpunkte: {1}",
    paarFehlt: "Paar fehlt", paarFehltText: "Tanzt ein Paar, das hier fehlt? Startnummer eingeben. Der Turnierrechner nimmt es auf, danach erscheint es bei allen Wertungsrichtern.",
    paarMelden: "Melden", paarGemeldet: "Nr. {0} ist gemeldet. Bitte weiterwerten, das Paar erscheint, sobald der Turnierrechner es aufgenommen hat.",
    paarNichtGemeldet: "Nr. {0} konnte nicht gemeldet werden. Bitte der Turnierleitung Bescheid geben.",
    kreuzzahlFest: "Bei diesem Turnier muss die Kreuzzahl genau stimmen. Erst dann lässt sich der Tanz bestätigen.",
    trotzdem: "Trotzdem absenden",
    zurWertung: "Zurück zur Wertung",
    plaetzeUnvollstaendig: "Jeder Platz muss je Tanz genau einmal vergeben sein:",
    gesendet: "Wertung abgesendet",
    ausstehend: "Wird abgesendet, sobald die Verbindung steht …",
    nochNichtUebertragen: "Noch nicht übertragen",
    nochNichtUebertragenHinweis: "Keine Verbindung zum Turnierrechner. Bitte das Gerät eingeschaltet lassen und diese Seite nicht schließen: Die Wertung ist hier gespeichert und wird von selbst gesendet.",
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
    taenzeGeaendert: "Die Tänze dieser Runde haben sich geändert. Ihre Eingaben für die übrigen Tänze sind noch da: bitte prüfen und jeden Tanz neu bestätigen.",
    kreuzAusgefallen: "Nr. {0} ist ausgefallen: Das Kreuz zählt nicht. Tippen nimmt es weg.",
    beideKreuz: "Nr. {0} gegen Nr. {1}: Nur einer bekommt das Kreuz. Bitte entscheiden, dann den Tanz bestätigen.",
    kreuzTanztNicht: "Nr. {0} tanzt in dieser Runde nicht. Das Kreuz dafür zählt im Ergebnis nicht.",
    kreuzeTanztNicht: "Nr. {0} tanzt in dieser Runde nicht. {1} Kreuze dafür zählen im Ergebnis nicht.",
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
    ohneVerbindung: "No connection to the competition computer. Keep judging: everything is stored on this device and sent automatically later.",
    nichtAngemeldet: "not signed in",
    ungesendet: "offline – {0} unsent",
    pinTitel: "Sign in",
    pinHinweis: "Enter the PIN from the adjudicator PIN list",
    loeschen: "⌫",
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
    warten: "Waiting for a round to be released …",
    wartenHinweis: "The competition computer releases the next round. This page updates itself.",
    offen: "open",
    gruppe: "Heat {0}",
    kreuze: "{0} of {1} marks",
    kreuzeOhneVorgabe: "Marks: {0}",
    kreuzeWort: "marks",
    gesetzt: "given",
    zuViel: "too many",
    zuWenig: "to go",
    ajsFehlend: "Missing scores: {0}",
    ajsWert: "Score",
    wertVergeben: "{0} is already given to no. {1}",
    wertMehrfach: "{0} is given more than once: no. {1}",
    grenzeOffen: "Tie at the cut-off with {0}: no. {1}",
    grenzeWahl: "Who qualifies? Tap {0} more.",
    grenzeGewaehlt: "Qualifies: no. {0}",
    zuruecknehmen: "Undo",
    grenzeHinweis: "The score of the chosen couples rises by 0.1. At 10.0 the score of the others drops by 0.1.",
    ausreisser: "No. {0}: {1} is far from your other scores. Please check.",
    aendernHinweis: "Tap a couple to change its scores until the marks are submitted.",
    uebernehmenWert: "Apply",
    heatVon: "Heat {0} of {1}",
    heatBestaetigen: "Confirm heat",
    soloVon: "No. {0}, performance {1} of {2}",
    soloBestaetigen: "Confirm no. {0}",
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
    geteilterLetzter: "Place {0} for {1} couples",
    plaetzeOffen: "{0} of {1} places",
    platzDoppelt: "Place {0} given twice",
    soloTanz: "solo first, then as a group: one mark",
    solofolge: "Solo starting order: {0}",
    mehrereLetzte: "Place {0} for {1} couples: only if they have stopped dancing.",
    mehrereLetzteLift: "Place {0} for {1} couples, lift included: without a lift only those who have stopped dancing.",
    platzFehlt: "Place {0} missing",
    lift: "Lift",
    liftWerten: "Mark a lift",
    gruppenwahl: "Choose a heat",
    liftHinweis: "Tap the couple with a lift",
    liftZeile: "Lift, counts as last place",
    liftBei: "Lift: {0}",
    liftTaste: "No. {0}, lift",
    zumStart: "Start",
    abschluss: "Finish",
    paareInGruppen: "{0} couples in {1} heats",
    plaetzeBis: "Places 1 to {0}",
    uebersicht: "Overview before submitting",
    uebersichtHinweis: "Confirmed dances are final. Tap an open dance to judge it.",
    absenden: "Submit marks",
    absendenTitel: "Submit marks?",
    absendenText: "Once submitted, your marks are locked. They can only be changed after being released at the competition computer.",
    merkpunkteKreuze: "Tap the circles: remember points (for you only, do not count). Tap below: mark these couples",
    merkKreuzeTaste: "Mark couples with remember points {0}: {1}",
    auffuellen: "Fill up from remember points", auffuellenText: "Remembered, not yet marked: No. {0}",
    abweichungTitel: "Number of marks differs",
    abweichungText: "The number of marks does not match the required number:",
    merkpunkte: "Tap the circles: remember points (for you only, do not count)", merkpunktTaste: "No. {0}, remember points: {1}",
    paarFehlt: "Couple missing", paarFehltText: "Is a couple dancing that is missing here? Enter its number. The scrutineer adds it, then it appears for all adjudicators.",
    paarMelden: "Report", paarGemeldet: "No. {0} has been reported. Please keep judging; the couple appears as soon as the scrutineer has added it.",
    paarNichtGemeldet: "No. {0} could not be reported. Please tell the chairperson.",
    kreuzzahlFest: "This competition requires the exact number of marks. Only then can the dance be confirmed.",
    trotzdem: "Submit anyway",
    zurWertung: "Back to judging",
    plaetzeUnvollstaendig: "Every place must be given exactly once in each dance:",
    gesendet: "Marks submitted",
    ausstehend: "Will be submitted as soon as the connection is back …",
    nochNichtUebertragen: "Not yet transmitted",
    nochNichtUebertragenHinweis: "No connection to the competition computer. Please keep the device switched on and this page open: your marks are stored here and will be sent automatically.",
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
    taenzeGeaendert: "The dances of this round have changed. Your entries for the remaining dances are still here: please check them and confirm each dance again.",
    kreuzAusgefallen: "No. {0} has withdrawn: the mark does not count. Tap to remove it.",
    beideKreuz: "No. {0} against No. {1}: only one gets the mark. Please decide, then confirm the dance.",
    kreuzTanztNicht: "No. {0} does not dance in this round. The mark for it does not count in the result.",
    kreuzeTanztNicht: "No. {0} does not dance in this round. {1} marks for it do not count in the result.",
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
    f_unklar: "In the final every score may be given only once; in the other rounds a tie at the cut-off has to be decided.",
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
// Eigenes Protokoll (docs/diagnose.md): Verbindungsabbrüche und Fehler bleiben auf dem Gerät und
// gehen zum Turnierrechner, sobald er erreichbar ist. Keine PINs, keine Wertungen.
const PROTOKOLL = "tz-digi-protokoll", PROTOKOLL_MAX = 200, PROTOKOLL_TEIL = 40;
let protokollLaeuft = false, protokollAb = 0;
function vermerke(text) {
  const p = speicher.lies(PROTOKOLL, null) || [];
  p.push(new Date().toLocaleString("sv") + " " + String(text).slice(0, 250));
  speicher.schreib(PROTOKOLL, p.slice(-PROTOKOLL_MAX));
}
async function sendeProtokoll() {
  if (protokollLaeuft || Date.now() < protokollAb || Z.nurApp) return;
  const zeilen = (speicher.lies(PROTOKOLL, null) || []).slice(0, PROTOKOLL_TEIL);
  if (!zeilen.length) return;
  protokollLaeuft = true;
  protokollAb = Date.now() + 5000;
  try {
    // Nicht über api(): Ein Turnierrechner ohne diese Adresse ändert nichts an der Verbindungsanzeige.
    const a = await fetch("/api/digi/v1/geraeteprotokoll", { method: "POST", headers: { "Content-Type": "application/json" },
                                                            body: JSON.stringify({ geraet: Z.geraet, zeilen }) });
    if (a.ok) {
      const p = speicher.lies(PROTOKOLL, null) || [];
      const i = p.indexOf(zeilen[zeilen.length - 1]); // inzwischen kann vorn gekürzt worden sein
      speicher.schreib(PROTOKOLL, p.slice(i + 1));
    }
  } catch (e) { /* kein Netz: beim nächsten Mal */ }
  protokollLaeuft = false;
}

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
  liftFuer: null,         // „Freigabe/Tanz“, solange der nächste Tipp „L“ gibt
  ansicht: null,          // wertung | start (Startseite der Runde); null = nach dem Laden noch offen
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
  ajsWahl: null,          // {freigabe, nr, k}: Feld, in das die AJS-Tastatur schreibt; k = der wievielte Wert
  ajsBlatt: null,         // AJS 24: {freigabe, h}, zum Ändern noch einmal geöffneter Auftritt oder Heat
  grenzRueck: {},         // AJS 24: getroffene Wahl je Freigabe und Kriterium, bis zum Absenden zurückzunehmen
  grenzwahl: {},          // AJS 24: an der Grenze schon angetippte Paare, solange noch welche fehlen
  ajsGanze: {},           // ganze Zahl getippt, der Bruchteil fehlt noch: zählt nicht als Wert und wird nicht gesendet
  punkte: null,           // Formation: Freigabe-ID, deren Punkteingabe offen ist
  punktwahl: null,        // {freigabe, nr, gebiet}: Feld, in das die Punkttastatur schreibt
  uhren: {},              // Freigabe-ID → Ende des Countdowns (performance.now)
  unterschrift: null,     // {freigabe, striche}: angefangene Unterschrift
  zeichnet: false,        // Finger auf dem Unterschriftsfeld: nicht neu aufbauen
  serverFehler: false,    // Turnierrechner erreichbar, nimmt die Abgabe aber nicht an (5xx)
  nurApp: false,          // Turnierrechner nimmt über den Browser nichts mehr an
  gesendeteRunde: speicher.lies("tz-digi-gesendet", null), // {turnierId, runde, freigabe}: zuletzt in dieser Sitzung abgesendet
  quittungBis: 0,         // so lange bleibt die Quittung stehen, wenn schon die nächste Runde wartet
  rueckkehr: 0,           // nur in der App: Zeitpunkt der Rückkehr zur Startseite nach dem Rundenende
};

function bogenSchluessel(freigabe) { return "tz-digi-bogen:" + (Z.wr ? Z.wr.id : 0) + ":" + freigabe; }
function leererBogen(runde) {
  const leer = runde.art === "ajs" ? -1 : 0;
  return { werte: runde.art === "ajs" ? [runde.startnummern.map(() => leer)] : runde.taenze.map(() => runde.startnummern.map(() => leer)),
           werte2: runde.art === "ajs" ? ajsLeer(runde) : [],
           revision: 0, gesendet: 0, abgesendet: false, ausstehend: false, bestaetigt: false, verworfen: 0, fest: [], unterschrift: [] };
}
function bogenVon(runde) {
  const b = speicher.lies(bogenSchluessel(runde.freigabe), null);
  if (b && Array.isArray(b.werte) && (runde.art === "ajs" ? b.werte.length === 1 : b.werte.length === runde.taenze.length)
      && b.werte.every((z) => z.length === runde.startnummern.length)) {
    const n = runde.art === "ajs" ? ajsSpalten(runde) - 1 : 0;
    if (!n || (Array.isArray(b.werte2) && b.werte2.length === n && (!runde.ajs.skating || b.werte2.every((z) => z.length === runde.startnummern.length)))) return b;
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
    else if ((offen || !neu.bogen) && behaeltTaenze(neu, alt)) Z.hinweise[neu.freigabe] = "taenzeGeaendert";
    else {
      // Kam nur ein Paar dazu, hat der Turnierrechner den Bogen schon angepasst; die Merkpunkte kennt nur dieses Gerät.
      const taenze = (a) => JSON.stringify(JSON.parse(a)[2]); // andere Tänze: Die Punkte gehörten zum falschen Tanz
      if (offen || !neu.bogen) Z.hinweise[neu.freigabe] = "nichtUebertragen";
      else if (taenze(alt.runde.abdruck) !== taenze(abdruck(neu))) Z.hinweise[neu.freigabe] = "taenzeGeaendert"; // neu zu bestätigen
      if (alt.merk && taenze(alt.runde.abdruck) === taenze(abdruck(neu))) speichereBogen(neu, Object.assign(leererBogen(neu), { merk: alt.merk }));
    }
    speicher.weg(schluessel);
  }
}
// Nur die Tänze haben sich geändert: Was für die übrigen eingegeben ist, bleibt (wie am Turnierrechner). Zu bestätigen und zu
// unterschreiben ist neu. Punkte je Gebiet und „L“ hängen an der Stelle des Tanzes, die gibt es dort nicht mehr.
function behaeltTaenze(neu, alt) {
  const [art, nummern, namen] = JSON.parse(alt.runde.abdruck);
  const stelle = neu.taenze.map((x) => namen.indexOf(x.name));
  if (art !== neu.art || art === "ajs" || neu.gebiete || (alt.lifts || []).length || JSON.stringify(nummern) !== JSON.stringify(neu.startnummern)
      || stelle.every((i) => i < 0) || new Set(namen).size !== namen.length || !Array.isArray(alt.werte) || alt.werte.length !== namen.length) return false;
  if (neu.bogen && (neu.bogen.eigen === false || neu.bogen.abgesendet)) return false; // ein anderes Gerät hat weitergewertet
  const b = leererBogen(neu);
  b.werte = stelle.map((i, t) => (i < 0 ? b.werte[t] : alt.werte[i]));
  b.gesendet = neu.bogen ? neu.bogen.revision : 0;
  b.revision = Math.max(b.gesendet, alt.revision) + 1; // damit dieser Stand gilt und noch hinausgeht
  b.verworfen = neu.bogen ? Number(neu.bogen.verworfen || 0) : 0;
  if (alt.merk) {
    b.merk = {};
    for (const [k, n] of Object.entries(alt.merk)) {
      const [i, nr] = k.split(":"), t = stelle.indexOf(Number(i));
      if (t >= 0) b.merk[t + ":" + nr] = n;
    }
  }
  speichereBogen(neu, b);
  return true;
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
    if (Z.online !== false || !Z.netzFehler) vermerke("Keine Verbindung: " + methode + " " + pfad.split("?")[0] + ", " + (e && e.name));
    Z.netzFehler = true;
    setzeOnline(false);
    return { netz: true, status: 0, json: {} };
  } finally {
    clearTimeout(frist);
  }
  if (Z.netzFehler) vermerke("Wieder verbunden nach " + Math.round((Date.now() - (Z.letzterKontakt || Date.now())) / 1000) + " s");
  if (antwort.status >= 400) vermerke(methode + " " + pfad.split("?")[0] + ": " + antwort.status);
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
// Länger ohne Kontakt: Ein einzelner Aussetzer beim Abfragen lässt die Maske in Ruhe.
function ohneKontakt() {
  const seit = Date.now() - Z.letzterKontakt;
  return !Z.nurApp && (Z.netzFehler ? seit >= 5000 : Z.letzterKontakt > 0 && seit >= 9000);
}
// Wie in der App über Start, Eingabe und Abschluss; ein abgesendeter Bogen sagt es selbst.
function zeigeOhneVerbindung() {
  const kasten = $("ohneVerbindung"), r = Z.auftrag && aktiveRunde();
  const b = r && r.passt && Z.wr ? bogenVon(r) : null;
  const zeigen = !!Z.sitzung && ohneKontakt() && (!Z.auftrag || !!b && !b.abgesendet && !b.ausstehend);
  if (zeigen) kasten.textContent = t("ohneVerbindung");
  if (kasten.hidden === !zeigen) return;
  kasten.hidden = !zeigen;
  verschobenUm = performance.now(); // die Maske rückt: der Tipp, der schon unterwegs war, träfe das falsche Feld
  passeSaeuleEin();
}
let verschobenUm = -1e9;
function zeigeAusstehend() {
  const titel = $("ausstehendTitel"), hinweis = $("ausstehendHinweis");
  if (!titel || !hinweis) return;
  const aus = Z.serverFehler || ohneKontakt();
  titel.textContent = t(aus ? "nochNichtUebertragen" : "ausstehend");
  hinweis.textContent = Z.serverFehler ? t("nichtGespeichert") : aus ? t("nochNichtUebertragenHinweis") : "";
}
function zeigeVerbindung() {
  zeigeOhneVerbindung();
  zeigeAusstehend();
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
  const b = r && r.passt && Z.wr && bogenVon(r); // sonst fehlen die Tänze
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
  Z.quittungBis = runde ? Date.now() + RUECKKEHR_MS : 0;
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
    // Wertet dort gerade jemand, ist eher die PIN vertippt: Dann ist „Abbrechen“ die Haupttaste.
    const belegt = !!a.json.andererVerbunden;
    zeigeDialog(t("uebernehmenTitel"), inhalt, [
      [t("uebernehmen"), belegt ? "knopf gefahr breit" : "knopf haupt breit", () => anmelden(daten, true)],
      [t("abbrechen"), belegt ? "knopf haupt breit" : "knopf breit", () => { Z.anmeldung = false; zeichne(); }],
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
      // Ging die Quittung verloren und ist der Bogen inzwischen zur Korrektur geöffnet (R4-WT-2), war die Abgabe angekommen:
      // nicht noch einmal senden, sondern unten wieder öffnen.
      if (b.ausstehend && s && !s.abgesendet && s.korrektur && s.revision > b.revision) { b.ausstehend = false; b.abgesendet = true; }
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
        if (s.werte2) b.werte2 = ajsSpalten(runde) > 1 ? s.werte2 : [];
        if (runde.gebiete) { b.gebiete = s.punkte ? gebietsliste(runde) : []; b.punkte = s.punkte || []; }
        b.lifts = s.lifts || [];
        if (s.fest) b.fest = s.fest;
      }
      if (s && Number(s.verworfen || 0) > Number(b.verworfen || 0) && !b.ausstehend) {
        b.werte = s.werte; b.werte2 = ajsSpalten(runde) > 1 ? s.werte2 || [] : []; b.fest = []; b.lifts = s.lifts || [];
        if (runde.gebiete) { b.gebiete = []; b.punkte = []; }
        b.revision = s.revision; b.gesendet = s.revision; b.verworfen = s.verworfen;
      }
      if (s && s.abgesendet && !b.abgesendet) { b.abgesendet = true; b.ausstehend = false; }
      if (s && !s.abgesendet && b.abgesendet && !b.ausstehend) {
        b.abgesendet = false; // zur Korrektur freigegeben: alles wieder offen, danach neu unterschreiben
        b.fest = []; b.unterschrift = [];
        if (runde.freigabe === Z.aktiv) { Z.unterschrift = null; Z.tanz = 0; Z.heat = 0; Z.ansicht = "wertung"; }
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
    folgeVorgabe();
    if (!Z.ansicht) Z.ansicht = unberuehrt(aktiveRunde()) ? "start" : "wertung"; // neu geladen
    pruefeRueckkehr();
    zeichneNachAbgleich();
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
                        gebiete: runde.gebiete ? b.gebiete : undefined, punkte: runde.gebiete ? b.punkte : undefined, lifts: runde.lift ? b.lifts || [] : undefined });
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
    neu.werte2 = runde.art === "ajs" ? ajsLeer(runde) : [];
    neu.verworfen = Number(neu.verworfen || 0) + 1; neu.fest = []; neu.lifts = [];
    if (runde.gebiete) { neu.gebiete = []; neu.punkte = []; }
  } else if (a.status === 409 && a.json.fehler === "warnung") {
    zeigeAbweichung(runde, absendefrage(runde, neu, a.json.warnungen || []));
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
                            gebiete: runde.gebiete ? b.gebiete : undefined, punkte: runde.gebiete ? b.punkte : undefined, lifts: runde.lift ? b.lifts || [] : undefined });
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
// „L“ für einen Lift (DTV, TSO F I 6.7.2): b.lifts[Tanz] = Startnummern, aufsteigend; [] = nirgends.
// Je Paar gilt eine Wertung: „L“ steht an der Stelle von Platz oder Kreuz.
function liftsIn(b, i) { return (b.lifts || [])[i] || []; }
// Setzen oder zurücknehmen. In der Endrunde gibt das Paar seinen Platz frei, wer dahinter lag, rückt auf.
function wechsleLift(runde, b, i, nr) {
  if (!runde.lift || !runde.startnummern.includes(nr) || (runde.taenze[i].ausgefallen || []).includes(nr)) return b;
  const neu = !liftsIn(b, i).includes(nr);
  const lifts = runde.taenze.map((_, t) => (t !== i ? liftsIn(b, t) : neu ? liftsIn(b, t).concat(nr).sort((x, y) => x - y) : liftsIn(b, t).filter((x) => x !== nr)));
  const w = b.werte[i], s = runde.startnummern.indexOf(nr), platz = w[s], plaetze = runde.art === "plaetze";
  const vorher = plaetze && platzStand(runde, w, i, b).letzter, hatte = liftsIn(b, i).some((x) => !(runde.taenze[i].ausgefallen || []).includes(x));
  b.lifts = lifts.some((l) => l.length) ? lifts : [];
  if (neu) w[s] = 0;
  if (!plaetze) return b;
  const { n, letzter } = platzStand(runde, w, i, b);
  // Wer sich den letzten Platz schon teilte (auch mit einem Lift), bleibt dort; ein einzelner Letzter rückt auf wie die übrigen.
  const auf = runde.startnummern.map((x, k) => k).filter((k) => w[k] === vorher && !(runde.taenze[i].ausgefallen || []).includes(runde.startnummern[k]));
  const geteilt = runde.mehrereLetzte && auf.length + (neu && platz === vorher ? 1 : 0) >= (hatte ? 1 : 2) ? auf : [];
  geteilt.forEach((k) => { w[k] = letzter; });
  if (!neu) return b;
  if (platz > 0) w.forEach((p, k) => { if (p > platz && !geteilt.includes(k)) w[k] = p - 1; });
  const frei = !w.includes(n); // sonst wäre der letzte Platz unbemerkt doppelt
  w.forEach((p, k) => { if (p > n && !geteilt.includes(k)) w[k] = frei ? n : 0; });
  return b;
}
function wechsleKreuz(runde, b, i, nr) {
  if (liftsIn(b, i).includes(nr)) wechsleLift(runde, b, i, nr);
  const s = runde.startnummern.indexOf(nr);
  b.werte[i][s] = b.werte[i][s] === 1 ? 0 : 1;
  // Battle: In jeder Paarung bekommt einer das Kreuz, das neue löst das alte ab.
  if (runde.begegnungen && b.werte[i][s])
    (runde.taenze[i].gruppen.find((g) => g.includes(nr)) || []).forEach((x) => { if (x !== nr) b.werte[i][runde.startnummern.indexOf(x)] = 0; });
  return b;
}
function platzStand(runde, alle, i, b) {
  // Wer ausgefallen ist oder „L“ hat, bekommt keinen Platz; die übrigen teilen sich 1 bis n (wie am Server).
  const aus = new Set((runde.taenze[i].ausgefallen || []).concat(liftsIn(b || {}, i)));
  const werte = alle.filter((p, s) => !aus.has(runde.startnummern[s]));
  const n = werte.length, N = runde.startnummern.length;
  // „L“ zählt als schlechteste Wertung der Runde (TSO F I 6.7.2). Auf diesem letzten Platz darf daneben noch jemand stehen.
  const lifts = liftsIn(b || {}, i).filter((nr) => !(runde.taenze[i].ausgefallen || []).includes(nr)).length;
  const letzter = runde.mehrereLetzte && lifts ? N : n;
  const zaehl = new Array(N + 1).fill(0);
  werte.forEach((p) => { if (p > 0) zaehl[p] += 1; });
  const doppelt = [], fehlt = [];
  for (let p = 1; p < zaehl.length; ++p) { if (zaehl[p] > 1) doppelt.push(p); if (p <= n && zaehl[p] === 0) fehlt.push(p); }
  // WDSF 7.20, TSO F I 6.7.5: Wer aufgehört hat zu tanzen, teilt sich den letzten Platz; die übrigen haben 1 bis zu ihrer Zahl.
  const k = zaehl[letzter];
  const vergeben = werte.filter((p) => p > 0 && (p <= n || p === letzter)).length;
  if (letzter > n) {
    const m = Math.min(n, Math.max(1, n - k)), d = doppelt.filter((p) => p < letzter), f = fehlt.filter((p) => p <= m), ok = !d.length && !f.length;
    return { n, letzter, lifts, vergeben, doppelt: d, fehlt: f, letzte: ok && k ? k + lifts : 0, ok };
  }
  const letzte = runde.mehrereLetzte && k > 1 && k < n && doppelt.length === 1 && fehlt.length === k - 1 && fehlt.every((p) => p > n - k) ? k : 0;
  return { n, letzter, lifts, vergeben, doppelt: letzte ? [] : doppelt, fehlt: letzte ? [] : fehlt, letzte,
           ok: !!letzte || (!doppelt.length && !fehlt.length) };
}
// Stand der Plätze für Zählleiste und Tanzliste. Ein geteilter letzter Platz ist zulässig, kann aber ein Vertipper sein: nie „alle vergeben“.
function platzAussage(st) {
  return st.letzte ? t("geteilterLetzter", st.letzter, st.letzte) : st.ok ? t("plaetzeVoll") : t("plaetzeOffen", st.vergeben, st.n);
}
function tanzOk(runde, b, i) {
  if (runde.art === "ajs") return ajsStand(runde, b).fehlend === 0 && !ajsUnklar(runde, b).length;
  return runde.art === "plaetze" ? platzStand(runde, b.werte[i], i, b).ok : kreuzStand(runde, b.werte[i]).ok;
}

// Was dem Absenden entgegensteht, als Texte (Plätze doppelt/fehlend, AJS-Werte offen).
function maengel(runde, b) {
  const liste = [];
  if (runde.art === "ajs") {
    const n = ajsStand(runde, b).fehlend;
    if (n) liste.push(t("ajsFehlend", n));
    ajsUnklar(runde, b).forEach((u) => liste.push(ajsUnklarText(runde, u)));
  } else if (runde.art === "plaetze") {
    runde.taenze.forEach((tz, i) => {
      const st = platzStand(runde, b.werte[i], i, b);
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
// Tänze mit mehreren Paaren auf dem letzten Platz: zulässig, aber nur mit Rückfrage.
function geteilteLetzte(runde, b) {
  return runde.taenze.map((tz, i) => [tz, platzStand(runde, b.werte[i], i, b)]).filter(([, st]) => st.letzte)
    .map(([tz, st]) => bezeichne(tz, "name") + ": " + t(st.lifts && st.letzter > st.n ? "mehrereLetzteLift" : "mehrereLetzte", st.letzter, st.letzte));
}
function abweichungen(runde, b) {
  return (runde.art === "kreuze" ? kreuzabweichungen(runde, b) : runde.art === "plaetze" ? geteilteLetzte(runde, b) : []).concat(punktmaengel(runde, b));
}
// Hinweise über den Kreuzen eines Tanzes: Kreuz für ein ausgefallenes Paar, zwei Kreuze in einer Begegnung.
function kreuzhinweise(runde, b, i) {
  const aus = runde.taenze[i].ausgefallen || [], an = (nr) => b.werte[i][runde.startnummern.indexOf(nr)] === 1;
  const liste = runde.startnummern.filter((nr) => aus.includes(nr) && an(nr)).map((nr) => t("kreuzAusgefallen", nr));
  // Von einem Gerät mit älterem Programmstand: Der Turnierrechner nimmt so keine Bestätigung an.
  if (runde.begegnungen)
    for (const paarung of heats(runde, i)) {
      const beide = paarung.filter((nr) => !aus.includes(nr) && an(nr));
      if (beide.length > 1) liste.push(t("beideKreuz", beide[0], beide[1]));
    }
  return liste;
}
// Kreuze für Paare, die schon zum ersten Tanz ausgefallen sind: Danach fragt der Turnierrechner beim Absenden.
function kreuzeOhnePaar(runde, b) {
  if (runde.art !== "kreuze") return [];
  const aus = runde.taenze[0].ausgefallen || [];
  return runde.startnummern.map((nr, s) => [nr, aus.includes(nr) ? b.werte.filter((z) => z[s] === 1).length : 0]).filter(([, n]) => n)
    .map(([nr, n]) => (n === 1 ? t("kreuzTanztNicht", nr) : t("kreuzeTanztNicht", nr, n)));
}
// Rückfrage nach der Warnung des Turnierrechners. „pruefen“: Es geht nicht nur um die Kreuzzahl, die Überschrift bleibt allgemein.
// Kennt nur der Turnierrechner den Grund, beginnen seine Zeilen zu einzelnen Paaren mit „Nr.“.
function absendefrage(runde, b, warnungen) {
  const ohnePaar = kreuzeOhnePaar(runde, b), eigene = abweichungen(runde, b).concat(ohnePaar);
  const pruefen = runde.art === "plaetze" || ohnePaar.length > 0 || punktmaengel(runde, b).length > 0 || (!eigene.length && warnungen.some((x) => x.startsWith("Nr. ")));
  return { pruefen, zeilen: eigene.length ? eigene : warnungen };
}

// Werte je Paar: AJS 3.0 im Solotanz zwei, sonst einer; AJS 24 einer bis vier; Vorträge einer bis fünf.
function ajsBekannt(runde) { return ["ajs-3", "ajs-skating@1", "notensumme@1"].includes(runde.ajs.verfahren); }
function ajsSpalten(runde) { const a = runde.ajs || {}; return Math.max(1, a.werte || (a.solo ? 2 : 1)); }
function ajsZeile(b, k) { return (k ? (b.werte2 || [])[k - 1] : (b.werte || [])[0]) || []; }
function ajsLeer(runde) { return Array.from({ length: ajsSpalten(runde) - 1 }, () => runde.startnummern.map(() => -1)); }
function ajsStand(runde, b) {
  const fehlend = new Set(ajsOffen(runde, b, runde.startnummern).map((f) => f.nr)).size;
  return { fehlend, fertig: fehlend === 0 };
}
// AJS 24: Wer hat diesen Wert im Finale schon? 0 = niemand.
function ajsBelegt(runde, b, feld, wert) {
  if (!runde.ajs.skating || !runde.ajs.finale) return 0;
  const aus = ajsAusgefallen(runde), z = ajsZeile(b, feld.k);
  return runde.startnummern.find((nr, s) => nr !== feld.nr && !aus.has(nr) && z[s] === wert) || 0;
}
// AJS 24: im Finale doppelte Werte, sonst je Wertspalte ein Gleichstand an der Grenze (wie src/kern/ajs24.cpp).
// Ausgefallene zählen in der Auswahlrunde mit, wenn sie schon einen Wert haben.
function ajsUnklar(runde, b) {
  const a = runde.ajs, liste = [];
  if (!a.skating || (!a.finale && !(a.verlangt > 0))) return liste;
  const aus = ajsAusgefallen(runde);
  for (let k = 0; k < ajsSpalten(runde); ++k) {
    const z = ajsZeile(b, k);
    const reihe = runde.startnummern.map((nr, s) => ({ nr, w: z[s] })).filter((x) => !aus.has(x.nr) || (!a.finale && x.w >= 0)).sort((x, y) => y.w - x.w || x.nr - y.nr);
    if (a.finale) {
      for (const w of new Set(reihe.map((x) => x.w))) {
        const nummern = reihe.filter((x) => x.w === w).map((x) => x.nr);
        if (w >= 0 && nummern.length > 1) liste.push({ k, wert: w, nummern, waehlen: 0 });
      }
    } else if (a.verlangt < reihe.length && reihe.every((x) => x.w >= 0) && reihe[a.verlangt - 1].w === reihe[a.verlangt].w) {
      const w = reihe[a.verlangt].w;
      liste.push({ k, wert: w, nummern: reihe.filter((x) => x.w === w).map((x) => x.nr), waehlen: a.verlangt - reihe.filter((x) => x.w > w).length });
    }
  }
  return liste;
}
// Die Gewählten steigen um einen Schritt; steht der Wert schon ganz oben, sinken die anderen.
function ajsWaehle(runde, b, u, gewaehlt) {
  const hoch = u.wert + runde.ajs.schritt <= runde.ajs.max, z = ajsZeile(b, u.k);
  for (const nr of u.nummern) {
    const dabei = gewaehlt.includes(nr);
    if (dabei === hoch) z[runde.startnummern.indexOf(nr)] += hoch ? runde.ajs.schritt : -runde.ajs.schritt;
  }
  return b;
}
// AJS 24: Werte, die mindestens 3,0 neben der Mitte der eigenen Wertung liegen, meist ein Tippfehler.
function ajsAusreisser(runde, b) {
  const liste = [];
  if (!runde.ajs.skating) return liste;
  const aus = ajsAusgefallen(runde);
  for (let k = 0; k < ajsSpalten(runde); ++k) {
    const z = ajsZeile(b, k), da = z.filter((w, s) => w >= 0 && !aus.has(runde.startnummern[s])).sort((x, y) => x - y);
    if (da.length < 3) continue;
    const mitte2 = da[(da.length - 1) >> 1] + da[da.length >> 1];
    z.forEach((w, s) => { if (w >= 0 && !aus.has(runde.startnummern[s]) && Math.abs(2 * w - mitte2) >= 600) liste.push({ nr: runde.startnummern[s], k, wert: w }); });
  }
  return liste;
}
function ajsUnklarText(runde, u) {
  const was = ajsSpalten(runde) > 1 ? komponentenText(runde, u.k) + ": " : "";
  return was + t(u.waehlen ? "grenzeOffen" : "wertMehrfach", ajsZahl(runde, u.wert), u.nummern.join(", "));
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
  const g = alle.length ? alle : [runde.startnummern];
  return runde.ajs && runde.ajs.solo ? g.flat().map((nr) => [nr]) : g; // Solotanz: einer nach dem anderen, gewertet wird nach jedem Auftritt
}
function ajsAusgefallen(runde) { return new Set((runde.taenze[0] && runde.taenze[0].ausgefallen) || []); }
// Laufender AJS-Heat: der erste, in dem noch ein Paar unbestätigt ist; -1 = alle bestätigt.
function ajsHeat(runde, b) {
  const aus = ajsAusgefallen(runde);
  // AJS 24: Bestätigte Paare bleiben änderbar. Fehlt danach ein Wert, ist der Heat wieder offen.
  return heats(runde, 0).findIndex((g) => g.some((nr) => !aus.has(nr) && !(b.fest || [])[runde.startnummern.indexOf(nr)]) || (runde.ajs.skating && ajsOffen(runde, b, g).length));
}
// Offene Felder eines Heats in Zeilenreihenfolge.
function ajsOffen(runde, b, heat) {
  const aus = ajsAusgefallen(runde), liste = [];
  for (const nr of heat) {
    if (aus.has(nr)) continue;
    const i = runde.startnummern.indexOf(nr);
    for (let k = 0; k < ajsSpalten(runde); ++k) if (!(ajsZeile(b, k)[i] >= 0)) liste.push({ nr, k });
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
  const paare = runde.startnummern.map((nr, s) => ({ nr, w: b.werte[i][s], alle: [b.werte[i][s], ...(b.werte2 || []).map((z) => z[s])] }));
  if (runde.art === "plaetze") return paare.filter((p) => p.w > 0).sort((x, y) => x.w - y.w || x.nr - y.nr).map((p) => p.nr).join("");
  paare.sort((x, y) => x.nr - y.nr);
  if (runde.art === "kreuze") return paare.filter((p) => p.w === 1).map((p) => p.nr).join("");
  const aus = ajsAusgefallen(runde);
  return paare.filter((p) => p.w >= 0 && !aus.has(p.nr)).map((p) => p.nr + p.alle.filter((w) => w >= 0).map((w) => String(w / 100)).join("")).join("");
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
// Kopf der Maske: Turnier | Runde, darunter der Tanz, rechts groß der Buchstabe des Wertungsrichters.
function kopf(teile) {
  const setze = (id, text) => { const e = $(id); e.textContent = text || ""; e.title = text || ""; };
  setze("kopfTurnier", teile.turnier);
  setze("kopfRunde", teile.runde);
  setze("kopfTanz", teile.tanz);
  setze("kopfName", Z.sitzung && Z.wr ? Z.wr.name : "");
  $("kopfWr").textContent = (Z.sitzung && Z.wr && Z.wr.kennung) || "";
}
function fuss(inhalt, darueber) {
  const f = $("fuss");
  f.replaceChildren();
  if (!inhalt) { f.hidden = true; return; }
  const innen = el("div", "fuss-innen" + (inhalt.length > 1 ? "" : " allein"));
  inhalt.forEach((x) => innen.appendChild(x));
  if (darueber) f.appendChild(darueber);
  f.appendChild(innen);
  f.hidden = false;
}

// Liegt gerade ein Finger auf, baut der Abgleich die Maske erst danach neu: Sonst verschwindet
// das Feld unter dem Finger, und der Browser meldet den Tipp nie. Zeigt die Maske inzwischen
// etwas anderes (Runde, Tanz, Quittung), gilt der Tipp nicht mehr, dann gleich.
const KLICK_MS = 100;      // so lange nach dem Loslassen kann der Klick noch kommen
const FINGER_MS = 3000;    // danach gilt ein Finger als vergessen (Loslassen nie gemeldet)
const finger = new Map();  // pointerId → Beginn
let gezeigt = "", nachholen = false;
function stelle() {
  const r = aktiveRunde(), b = r && r.passt && Z.wr ? bogenVon(r) : null;
  return JSON.stringify([!!Z.sitzung, Z.nurApp, Z.aktiv, !!r && r.passt, Z.tanz, Z.heat, Z.ansicht, Z.punkte, !!Z.rueckkehr, b && [b.abgesendet, b.ausstehend, b.fest]]);
}
function fingerLiegt() { return [...finger.values()].some((seit) => performance.now() - seit < FINGER_MS); }
function fingerDrauf(e) { finger.set(e.pointerId, performance.now()); }
function fingerWeg(e) {
  const seit = finger.get(e.pointerId);
  setTimeout(() => {
    if (finger.get(e.pointerId) === seit) finger.delete(e.pointerId); // sonst schon der nächste Tipp
    if (nachholen && !fingerLiegt()) zeichne();
  }, KLICK_MS);
}
function zeichneNachAbgleich() {
  if (Z.zeichnet) return;
  if (fingerLiegt() && stelle() === gezeigt) { nachholen = true; return; }
  zeichne();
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
    kopf({ tanz: t("titel") });
    fuss(null);
    teile.push(ansichtNurApp());
  } else if (!Z.sitzung) {
    kopf({ tanz: t("titel") });
    fuss(null);
    teile.push(Z.verdraengt ? ansichtVerdraengt() : ansichtAnmeldung());
  } else {
    const runde = (Z.rueckkehr && fertigeRunde()) || aktiveRunde();
    if (!runde) {
      kopf({ tanz: (Z.auftrag && Z.auftrag.veranstaltung) || t("titel") });
      fuss(null);
      teile.push(ansichtWarten());
    } else {
      teile.push(ansichtRunde(runde));
    }
  }
  w.replaceChildren(...teile);
  gezeigt = stelle();
  nachholen = false;
  zeigeUhr();
  passeSaeuleEin();
  // Platz für die Fußleiste, die mit der Tastatur höher ist.
  const hoehe = $("fuss").hidden ? 0 : $("fuss").offsetHeight;
  w.style.paddingBottom = hoehe ? hoehe + 24 + "px" : "";
  document.documentElement.style.scrollPaddingBottom = hoehe + 8 + "px";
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
  tasten.appendChild(knopf("0", "taste", () => tippe("0")));
  const l = knopf(t("loeschen"), "taste weit", () => { Z.pin = Z.pin.slice(0, -1); zeichne(); });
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

// Wo nichts mehr zu werten ist, steht der Weg hinaus gleich da und nicht nur unter „Aa“.
function ausgang() {
  const stapel = el("div", "stapel");
  if (!ungesendet()) stapel.appendChild(knopf(t("abmelden"), "knopf breit abmelden", frageAbmelden));
  return stapel;
}

function ansichtWarten() {
  const box = el("section");
  const e = el("div", "erledigt");
  e.appendChild(el("h1", "", t("warten")));
  e.appendChild(el("p", "hinweis", t("wartenHinweis")));
  e.appendChild(ausgang());
  box.appendChild(e);
  return box;
}

// Der Turnierrechner gibt genau eine Runde vor, ausgewählt wird hier nie.
// Ein älterer Turnierrechner nennt keine: dann die erste offene.
function vorgabe() {
  const alle = runden();
  return alle.find((r) => r.freigabe === (Z.auftrag || {}).vorgabe) || alle.find((r) => r.passt && !bogenVon(r).abgesendet) || alle[alle.length - 1] || null;
}
// Was nach der Quittung folgt; null = nichts mehr offen.
function naechsteRunde(runde) {
  const v = vorgabe();
  return v && v.freigabe !== runde.freigabe && !(v.passt && bogenVon(v).abgesendet) ? v : null;
}
// Zeigt die vorgegebene Runde. Eine begonnene bleibt bis zum Absenden, die Quittung
// so lange, dass sie zu lesen ist. Bei absoluter Wertung geht es gleich zum nächsten Tanz.
function folgeVorgabe() {
  const jetzige = aktiveRunde(), v = vorgabe();
  if (!v || (jetzige && v.freigabe === jetzige.freigabe)) return;
  if (jetzige && jetzige.passt) {
    const b = bogenVon(jetzige);
    if (b.ausstehend || (!b.abgesendet && b.revision > 0)) return;
    if (b.abgesendet) {
      if (!naechsteRunde(jetzige)) return;
      const naechsterTanz = v.art === "ajs" && v.turnierId === jetzige.turnierId && v.runde === jetzige.runde;
      if (!naechsterTanz && (fertigeRunde() || Date.now() < Z.quittungBis)) return;
    }
  }
  waehleRunde(v.freigabe, false);
}

// Eine neue Runde beginnt mit ihrer Startseite; wer schon gewertet hat, landet gleich im Tanz.
function unberuehrt(runde) { return !!runde && runde.passt && runde.art !== "ajs" && !bogenVon(runde).revision; }
function waehleRunde(freigabe, neuZeichnen) {
  Z.aktiv = freigabe;
  speicher.schreib("tz-digi-aktiv", freigabe);
  // Weiter beim ersten Tanz, der noch nicht bestätigt ist (Ersatzgerät, neu geladen).
  const runde = aktiveRunde();
  const b = runde && runde.passt && runde.art !== "ajs" && bogenVon(runde);
  Z.tanz = b ? Math.max(0, offenerTanz(runde, b, 0)) : 0;
  Z.heat = 0;
  Z.ansicht = unberuehrt(runde) ? "start" : "wertung";
  if (neuZeichnen) zeichne();
}

function ansichtRunde(runde) {
  const box = el("section");
  const zeigeKopf = (tanz) => kopf({ turnier: bezeichne(runde, "turnier"), runde: bezeichne(runde, "rundenName"), tanz });
  const tanzname = () => bezeichne(runde.taenze[Z.tanz] || {}, "name");
  if (Z.hinweise[runde.freigabe]) box.appendChild(el("div", "meldung warn", t(Z.hinweise[runde.freigabe])));
  if (!runde.passt) { zeigeKopf(""); fuss(null); box.appendChild(ausgang()); return box; }
  const b = bogenVon(runde);
  if (b.abgesendet || b.ausstehend) { zeigeKopf(runde.art === "ajs" ? bezeichne(runde.taenze[0], "name") : ""); box.appendChild(ansichtAbgesendet(runde, b)); return box; }
  // Alles bestätigt: nur noch unterschreiben und absenden.
  const offen = runde.art === "ajs" ? ajsHeat(runde, b) : offenerTanz(runde, b, Z.tanz);
  const blatt = Z.ajsBlatt && Z.ajsBlatt.freigabe === runde.freigabe && Z.ajsBlatt.h < heats(runde, 0).length ? Z.ajsBlatt.h : -1;
  if (blatt >= 0) { zeigeKopf(bezeichne(runde.taenze[0], "name")); box.appendChild(ansichtAjs(runde, b, blatt)); return box; }
  if (offen < 0) { zeigeKopf(t("abschluss")); box.appendChild(ansichtUebersicht(runde, b)); return box; }
  if (runde.art === "ajs") { zeigeKopf(bezeichne(runde.taenze[0], "name")); box.appendChild(ansichtAjs(runde, b, offen)); return box; }

  Z.tanz = Math.min(Z.tanz, runde.taenze.length - 1);
  if (istFest(runde, b, Z.tanz)) { Z.tanz = offen; Z.heat = 0; }
  if (Z.ansicht === "start") { zeigeKopf(t("zumStart")); box.appendChild(ansichtStart(runde, b)); return box; }
  zeigeKopf(tanzname());
  // Formation: erst die Punkte je Wertungsgebiet, dann Kreuze oder Plätze.
  if (runde.gebiete && (punkteOffen(runde, b).length || Z.punkte === runde.freigabe)) {
    Z.punkte = runde.freigabe;
    box.appendChild(ansichtPunkte(runde, b));
    return box;
  }
  box.appendChild(tanzangaben(runde, Z.tanz));
  if (runde.gebiete) {
    const offenBleibt = punktvorschlag(runde, b).gleich;
    if (offenBleibt.length && !tanzOk(runde, b, Z.tanz)) box.appendChild(el("div", "meldung warn", t("punkteGleich", offenBleibt.join(", "))));
    box.appendChild(knopf(t("punkteAendern"), "knopf klein punkte-aendern", () => { Z.punkte = runde.freigabe; zeichne(); window.scrollTo(0, 0); }));
  }
  box.appendChild(runde.art === "plaetze" ? ansichtPlaetze(runde, b) : ansichtKreuze(runde, b));
  return box;
}

// Startseite der Runde: was zu werten ist, für wen, und die Tänze mit ihrem Stand.
function ansichtStart(runde, b) {
  const box = el("div", "start");
  box.appendChild(el("h1", "", bezeichne(runde, "turnier")));
  box.appendChild(el("p", "start-runde", bezeichne(runde, "rundenName")));
  const paare = runde.startnummern.length, gruppen = heats(runde, 0).length;
  box.appendChild(el("p", "", runde.starter ? t("starter", paare, bezeichne(runde, "starter")) : gruppen > 1 ? t("paareInGruppen", paare, gruppen) : t("paare", paare)));
  if (runde.art === "plaetze") box.appendChild(el("p", "", t("plaetzeBis", platzStand(runde, b.werte[0], 0, b).n)));
  else if (runde.kreuzvorgabe) box.appendChild(el("p", "", t("kreuzeOhneVorgabe", runde.kreuzvorgabe)));
  if (Z.wr) {
    const wr = el("div", "start-wr");
    wr.append(el("strong", "", Z.wr.kennung), el("span", "", Z.wr.name));
    box.appendChild(wr);
  }
  box.appendChild(tanzliste(runde, b, (i) => { Z.tanz = i; Z.heat = 0; Z.liftFuer = null; Z.ansicht = "wertung"; zeichne(); window.scrollTo(0, 0); }));
  if (runde.taenze.length > 1) box.appendChild(el("p", "hinweis", t("uebersichtHinweis")));
  box.appendChild(sprachwahl(zeichne));
  fuss([knopf(bezeichne(runde.taenze[Z.tanz], "name") + " ›", "knopf haupt", () => { Z.ansicht = "wertung"; zeichne(); window.scrollTo(0, 0); })]);
  return box;
}

// Zahl der Paare und wie viele weiterkommen (WDSF 7.16).
function tanzangaben(runde, i, nummern) {
  const aus = new Set(runde.taenze[i].ausgefallen || []);
  const n = (nummern || runde.startnummern).filter((nr) => !aus.has(nr)).length;
  const teile = [runde.starter ? t("starter", n, bezeichne(runde, "starter")) : t("paare", n)];
  if (runde.taenze[i].solo) teile.push(t("soloTanz"));
  if (runde.taenze[i].solofolge) teile.push(t("solofolge", runde.taenze[i].solofolge.join(" – ")));
  if (runde.kreuzvorgabe) teile.push(t("weiterkommen", runde.kreuzvorgabe));
  return el("p", "angaben", teile.join(", "));
}

// AJS 24 wertet in Zehnteln und schreibt sie so: 8,5 statt 8,50.
function ajsZahl(runde, v) { return v < 0 ? "–" : (v / 100).toFixed(runde.ajs.skating ? 1 : 2).replace(".", t("komma")); }
function komponentenText(runde, i) { return ((runde.ajs.komponentenNamen || [])[i] || []).map((k) => k.kuerzel).join(" + ") || (runde.ajs.komponenten || [])[i] || t("ajsWert"); }
function setzeAjs(runde, feld, wert) {
  const neu = bogenVon(runde);
  ajsZeile(neu, feld.k)[runde.startnummern.indexOf(feld.nr)] = wert;
  delete Z.ajsGanze[ajsFeldname(runde, feld)];
  geaendert(runde, neu);
  return neu;
}
function ajsFeldname(runde, feld) { return runde.freigabe + ":" + feld.nr + "abcd"[feld.k]; }
// Die ganze Zahl eines Felds, auch solange der Bruchteil fehlt; -1 = noch nichts getippt.
function ajsGanze(runde, b, feld) {
  const v = ajsWertVon(runde, b, feld), z = Z.ajsGanze[ajsFeldname(runde, feld)];
  return v >= 0 ? Math.floor(v / 100) : z === undefined ? -1 : z;
}
// Erster Tipp: Der Bruchteil ist nie vorbelegt, bis er getippt ist, fehlt der Wert. Nur wo es keine Wahl gibt (10),
// steht er gleich fest; dann ist das Ergebnis der Bogen, sonst null.
function ajsTippeGanze(runde, feld, z) {
  const b = bogenVon(runde), a = runde.ajs;
  if (z === ajsGanze(runde, b, feld)) return null;
  const teile = ajsTeile(a).filter((x) => z * 100 + x >= a.min && z * 100 + x <= a.max && !ajsBelegt(runde, b, feld, z * 100 + x));
  if (teile.length === 1) return setzeAjs(runde, feld, z * 100 + teile[0]);
  if (ajsWertVon(runde, b, feld) >= 0) setzeAjs(runde, feld, -1);
  Z.ajsGanze[ajsFeldname(runde, feld)] = z;
  return null;
}
// „7,–“, solange nach der ganzen Zahl der Bruchteil fehlt.
function ajsText(runde, b, feld) {
  const v = ajsWertVon(runde, b, feld), z = ajsGanze(runde, b, feld);
  return v < 0 && z >= 0 ? z + t("komma") + "–" : ajsZahl(runde, v);
}
// Säule mit den Werten eines Felds, oben der höchste. Zwei Tipper je Wert: ganze Zahl, dann der Bruchteil.
function ajsSaeule(runde, b, feld, beiFertig) {
  const saeule = el("div", "saeule" + (runde.ajs.skating ? " zehntel" : ""));
  saeule.setAttribute("role", "group");
  saeule.setAttribute("aria-label", t("nr", feld.nr) + ", " + komponentenText(runde, feld.k));
  const a = runde.ajs, teile = ajsTeile(a), wert = ajsWertVon(runde, b, feld);
  const nummer = el("div", "saeule-nr" + (wert < 0 ? "" : " fertig"), feld.nr);
  if (ajsSpalten(runde) > 1) nummer.appendChild(el("small", "", komponentenText(runde, feld.k) + "\u2002" + ajsText(runde, b, feld)));
  saeule.appendChild(nummer);
  const taste = (text, ziel, an, tu) => {
    const k = knopf(text, "taste" + (an ? " an" : ""), tu || (() => beiFertig(setzeAjs(runde, feld, ziel))));
    k.disabled = ziel < a.min || ziel > a.max;
    k.setAttribute("aria-label", t("ajsTaste", ajsZahl(runde, ziel)));
    k.setAttribute("aria-pressed", an ? "true" : "false");
    return k;
  };
  // Im Finale der AJS 24 gibt es jeden Wert nur einmal: gesperrt, und darunter steht, wer ihn hat.
  const vergeben = (k, nr, ziel) => {
    k.disabled = true;
    k.classList.add("vergeben");
    k.appendChild(el("small", "", t("nr", nr)));
    k.setAttribute("aria-label", t("wertVergeben", ajsZahl(runde, ziel), nr));
  };
  const tasten = el("div", "saeule-tasten");
  if (teile.length) {
    const ganze = el("div", "ganze"), rest = el("div", "teile");
    const g = ajsGanze(runde, b, feld);
    for (let z = Math.floor(a.max / 100); z >= Math.ceil(a.min / 100); --z) {
      const k = taste(z, z * 100, z === g, () => { const neu = ajsTippeGanze(runde, feld, z); if (neu) beiFertig(neu); else zeichne(); });
      const moeglich = teile.filter((x) => z * 100 + x >= a.min && z * 100 + x <= a.max);
      if (moeglich.length && moeglich.every((x) => ajsBelegt(runde, b, feld, z * 100 + x))) vergeben(k, ajsBelegt(runde, b, feld, z * 100 + moeglich[0]), z * 100 + moeglich[0]);
      ganze.appendChild(k);
    }
    for (const teil of teile.slice().reverse()) {
      const k = taste(t("komma") + (a.skating ? String(teil / 10) : String(teil).padStart(2, "0")), (g < 0 ? 0 : g * 100) + teil, wert >= 0 && wert % 100 === teil);
      if (g < 0) k.disabled = true;
      else if (ajsBelegt(runde, b, feld, g * 100 + teil)) vergeben(k, ajsBelegt(runde, b, feld, g * 100 + teil), g * 100 + teil);
      rest.appendChild(k);
    }
    tasten.append(ganze, rest);
  } else { // ungewöhnliches Raster: jeden Wert einzeln
    const alle = el("div", "alle"), schritt = Math.max(1, a.schritt || 1);
    for (let w = a.min + Math.floor((a.max - a.min) / schritt) * schritt; w >= a.min; w -= schritt) alle.appendChild(taste(ajsZahl(runde, w), w, w === wert));
    tasten.appendChild(alle);
  }
  saeule.appendChild(tasten);
  return saeule;
}
function ajsWertVon(runde, b, feld) { return ajsZeile(b, feld.k)[runde.startnummern.indexOf(feld.nr)]; }
// Die Säulen reichen bis zur Fußleiste (per CSSOM, CSP-verträglich).
function passeSaeuleEin() {
  if (!$("wurzel").querySelectorAll) return;
  const unten = $("fuss").hidden ? 0 : $("fuss").offsetHeight;
  $("wurzel").querySelectorAll(".saeulenplatz").forEach((platz) => {
    const oben = platz.getBoundingClientRect().top + window.scrollY;
    platz.style.setProperty("--frei", Math.floor(window.innerHeight - oben - unten - 8) + "px");
  });
}
// Quer auf dem Tablet und im Solotanz hat jedes Feld seine eigene Säule, sonst gibt es Kacheln und eine Säule für die gewählte.
// Die Säulen haben zwei Spalten (Solotanz: Zahl und Bruchteil), jede Taste mindestens 60 px breit; Zehntel gibt es so nur im Solotanz.
function ajsNebeneinander(felder, breite) { return window.innerWidth >= 900 && window.innerHeight >= 560 && felder * (breite || 130) + 300 <= window.innerWidth; }
// AJS 24: die schon gewerteten Auftritte oder Heats, zum Ändern antippen.
function ajsVerlauf(runde, b, h) {
  const alle = heats(runde, 0), aus = ajsAusgefallen(runde), solo = runde.ajs.solo;
  const leiste = el("div", "ajs-verlauf");
  alle.forEach((g, i) => {
    const da = g.filter((nr) => !aus.has(nr));
    if (i === h || !da.length || !da.every((nr) => (b.fest || [])[runde.startnummern.indexOf(nr)])) return;
    const k = knopf(solo ? t("nr", g[0]) : t("gruppe", i + 1), "knopf klein", () => { Z.ajsBlatt = { freigabe: runde.freigabe, h: i }; Z.ajsWahl = null; zeichne(); window.scrollTo(0, 0); });
    if (solo) k.appendChild(el("small", "", Array.from({ length: ajsSpalten(runde) }, (_, x) => ajsZahl(runde, ajsZeile(b, x)[runde.startnummern.indexOf(g[0])])).join(" ")));
    leiste.appendChild(k);
  });
  return leiste.children && !leiste.children.length ? null : leiste;
}
function ansichtAjs(runde, b, h) {
  const box = el("div", "ajs" + (runde.ajs.skating ? " skating" : ""));
  if (!ajsBekannt(runde)) { box.appendChild(el("div", "meldung fehler", t("ajsUnbekannt"))); fuss(null); return box; }
  const alle = heats(runde, 0), heat = alle[h], aus = ajsAusgefallen(runde);
  const anzahl = ajsSpalten(runde), skating = !!runde.ajs.skating, geoeffnet = skating && !!Z.ajsBlatt && Z.ajsBlatt.freigabe === runde.freigabe;
  const uhr = el("div", "countdown");
  uhr.id = "countdown"; uhr.hidden = true;
  uhr.setAttribute("role", "timer");
  uhr.append(el("span", "text"), el("span", "zeit"));
  // Was zu werten ist: Kürzel und voller Name, im Solotanz je Wert.
  const komponenten = el("div", "komponenten");
  for (let i = 0; i < anzahl; ++i) {
    const k = el("div", "band");
    k.appendChild(el("strong", "", komponentenText(runde, i)));
    const namen = anzahl > 2 ? "" : ((runde.ajs.komponentenNamen || [])[i] || []).map((x) => x.name).join(" + ");
    if (namen) k.appendChild(el("span", "", namen));
    komponenten.appendChild(k);
  }
  if (runde.ajs.nurPraesentation) komponenten.lastChild.appendChild(el("em", "", t("nurPraesentation")));
  // Mit Gruppen zählt die Zeile die noch tanzenden Paare dieser Gruppe.
  const solo = runde.ajs.solo;
  const angaben = solo ? el("p", "angaben", t("soloVon", heat[0], h + 1, alle.length)) : tanzangaben(runde, 0, alle.length > 1 ? heat : null);
  if (!solo && alle.length > 1) angaben.textContent = t("heatVon", h + 1, alle.length) + ", " + angaben.textContent;

  const offen = ajsOffen(runde, b, heat);
  const passt = Z.ajsWahl && Z.ajsWahl.freigabe === runde.freigabe && heat.includes(Z.ajsWahl.nr) && !aus.has(Z.ajsWahl.nr) && Z.ajsWahl.k < anzahl;
  const erstes = offen[0] || { nr: heat.find((nr) => !aus.has(nr)), k: 0 };
  if (!passt) Z.ajsWahl = Object.assign({ freigabe: runde.freigabe }, erstes);

  const letzter = h === alle.length - 1 || alle.slice(h + 1).every((g) => g.every((nr) => aus.has(nr) || (b.fest || [])[runde.startnummern.indexOf(nr)]));
  const auffaellig = ajsAusreisser(runde, b).filter((x) => heat.includes(x.nr));
  const unklar = letzter && !offen.length && ajsUnklar(runde, b).length > 0;
  const zaehler = el("div", "zaehler " + (offen.length ? "" : "gut"), offen.length ? t("ajsFehlend", offen.length) : "✓");
  // Bestätigen geht erst, wenn alle Paare des Heats gewertet sind; danach kein Zurück.
  // AJS 24: Bis zum Absenden lässt sich jedes Paar wieder öffnen; ein Gleichstand an der Grenze kommt vorher in der Übersicht.
  const gleichSenden = letzter && !runde.unterschrift && !geoeffnet && !unklar;
  const ok = knopf(geoeffnet ? t("uebernehmenWert") : gleichSenden ? t("bestaetigenAbsenden") : solo ? t("soloBestaetigen", heat[0]) : t("heatBestaetigen"), "knopf haupt", () => {
    if (!tippFrei()) return;
    const neu = bogenVon(runde);
    neu.fest = runde.startnummern.map((nr, i) => ((neu.fest || [])[i] || heat.includes(nr) ? 1 : 0));
    geaendert(runde, neu);
    Z.ajsWahl = null; Z.ajsBlatt = null;
    if (gleichSenden) { starteAbsenden(runde, false); return; }
    zeichne();
    window.scrollTo(0, 0);
  });
  ok.disabled = offen.length > 0;

  const felder = heat.filter((nr) => !aus.has(nr)).flatMap((nr) => Array.from({ length: anzahl }, (_, k) => ({ nr, k })));
  const verlauf = skating ? ajsVerlauf(runde, b, h) : null;
  const warnungen = auffaellig.map((x) => el("p", "meldung warn", t("ausreisser", x.nr, ajsZahl(runde, x.wert))));
  if (ajsNebeneinander(felder.length, skating ? 104 : 130)) {
    box.classList.add("nebeneinander");
    const seite = el("aside", "ajs-seite");
    seite.append(komponenten, angaben, uhr, ...(verlauf ? [verlauf] : []), ...warnungen, zaehler, ok);
    const saeulen = el("div", "saeulen saeulenplatz" + (skating ? " solo zehntel" : solo ? " solo" : ""));
    for (const feld of felder) saeulen.appendChild(ajsSaeule(runde, b, feld, () => zeichne()));
    box.append(seite, saeulen);
    for (const nr of heat) if (aus.has(nr)) seite.insertBefore(el("p", "hinweis", t("nr", nr) + ": " + t("ausgefallen")), zaehler);
    fuss(null);
    return box;
  }

  box.append(komponenten, angaben, uhr, ...(verlauf ? [verlauf] : []), ...warnungen);
  if (solo && (skating ? window.innerHeight > 560 && window.innerWidth >= anzahl * 150 : anzahl <= 2 || window.innerWidth >= anzahl * 150)) { // einer nach dem anderen: beide Werte nebeneinander, ohne Auswahl
    box.classList.add("einzeln");
    const saeulen = el("div", "saeulen saeulenplatz solo");
    for (const feld of felder) saeulen.appendChild(ajsSaeule(runde, b, feld, () => zeichne()));
    box.appendChild(saeulen);
    fuss([zaehler, ok]);
    return box;
  }
  const flaeche = el("div", "ajs-flaeche");
  const liste = el("div", "ajs-kacheln" + (anzahl > 1 ? " werte" + anzahl : ""));
  for (const nr of heat) {
    const kachel = el("div", "ajs-kachel" + (aus.has(nr) ? " aus" : Z.ajsWahl.nr === nr ? " gewaehlt" : ""));
    kachel.appendChild(el("div", "nr", nr));
    if (aus.has(nr)) kachel.appendChild(el("span", "hinweis", t("ausgefallen")));
    else {
      const reihe = el("div", "ajs-werte");
      for (let i = 0; i < anzahl; ++i) {
        const feld = { freigabe: runde.freigabe, nr, k: i };
        const v = ajsWertVon(runde, b, feld);
        const an = Z.ajsWahl.nr === nr && Z.ajsWahl.k === i;
        const k = knopf(ajsText(runde, b, feld), "ajs-wert" + (an ? " an" : "") + (v < 0 ? " leer" : ""), () => { Z.ajsWahl = feld; zeichne(); });
        if (anzahl > 1) k.appendChild(el("small", "", komponentenText(runde, i)));
        k.setAttribute("aria-label", t("nr", nr) + ", " + komponentenText(runde, i) + ": " + ajsText(runde, b, feld));
        k.setAttribute("aria-pressed", an ? "true" : "false");
        reihe.appendChild(k);
      }
      kachel.querySelector(".nr").addEventListener("click", () => { Z.ajsWahl = { freigabe: runde.freigabe, nr, k: 0 }; zeichne(); });
      kachel.appendChild(reihe);
    }
    liste.appendChild(kachel);
  }
  // Nach dem Bruchteil springt die Eingabe zum nächsten offenen Feld.
  const wahl = Z.ajsWahl;
  const weiter = (neu) => {
    const rest = ajsOffen(runde, neu, heat), ort = (f) => heat.indexOf(f.nr) * anzahl + f.k;
    const naechstes = rest.find((f) => ort(f) > ort(wahl)) || rest[0];
    if (naechstes) Z.ajsWahl = Object.assign({ freigabe: runde.freigabe }, naechstes);
    zeichne();
  };
  const platz = el("div", "saeulenplatz");
  platz.appendChild(ajsSaeule(runde, b, wahl, weiter));
  flaeche.append(liste, platz);
  box.appendChild(flaeche);
  fuss([zaehler, ok]);
  return box;
}

// Formation: Spalten sind die Startnummern in Startfolge, Zeilen die Wertungsgebiete, unten die Summe.
function ansichtPunkte(runde, b) {
  const box = el("div", "punkte");
  const aus = new Set(runde.taenze[0].ausgefallen || []);
  const folge = (runde.folge || runde.startnummern).filter((nr) => runde.startnummern.includes(nr));
  box.appendChild(tanzangaben(runde, 0));
  const p = punkteVon(runde, b), offen = punkteOffen(runde, b), summen = punktsummen(runde, b);
  const w = Z.punktwahl;
  if (!w || w.freigabe !== runde.freigabe || !folge.includes(w.nr) || aus.has(w.nr) || w.gebiet >= runde.gebiete.length)
    Z.punktwahl = Object.assign({ freigabe: runde.freigabe }, offen[0] || { nr: folge.find((nr) => !aus.has(nr)), gebiet: 0 });
  const wahl = Z.punktwahl;
  const tabelle = el("table", "matrix"), koerper = el("tbody");
  tabelle.style.minWidth = (folge.length + 1) * 2.1 + "rem"; // viele Formationen: seitlich rollen
  const spalte = (nr) => (nr === wahl.nr ? " spalte" : "") + (aus.has(nr) ? " aus" : "");
  const kopfzeile = el("tr");
  kopfzeile.appendChild(el("td"));
  for (const nr of folge) kopfzeile.appendChild(el("th", "nr" + spalte(nr), nr));
  koerper.appendChild(kopfzeile);
  runde.gebiete.forEach((g, i) => {
    const zeile = el("tr");
    zeile.appendChild(el("th", "gebiet", g.kuerzel));
    for (const nr of folge) {
      const zelle = el("td", spalte(nr).trim());
      zeile.appendChild(zelle);
      if (aus.has(nr)) continue;
      const v = p[i][runde.startnummern.indexOf(nr)], an = wahl.nr === nr && wahl.gebiet === i;
      const k = knopf(v < 0 ? "" : v, "feld" + (an ? " an" : "") + (v < 0 ? " leer" : ""), () => { Z.punktwahl = { freigabe: runde.freigabe, nr, gebiet: i }; zeichne(); });
      k.setAttribute("aria-label", t("nr", nr) + ", " + g.kuerzel + ": " + (v < 0 ? "–" : v));
      k.setAttribute("aria-pressed", an ? "true" : "false");
      zelle.appendChild(k);
    }
    koerper.appendChild(zeile);
  });
  const fusszeile = el("tr", "summe");
  fusszeile.appendChild(el("th", "", "Σ"));
  for (const nr of folge) {
    const s = summen[runde.startnummern.indexOf(nr)];
    const zelle = el("td", spalte(nr).trim(), aus.has(nr) ? "" : s < 0 ? "–" : s);
    zelle.setAttribute("aria-label", aus.has(nr) ? t("ausgefallen") : t("punkteSumme", s < 0 ? "–" : s));
    fusszeile.appendChild(zelle);
  }
  koerper.appendChild(fusszeile);
  tabelle.appendChild(koerper);
  const rolle = el("div", "matrix-rolle");
  rolle.appendChild(tabelle);
  box.appendChild(rolle);
  const legende = el("p", "hinweis legende");
  runde.gebiete.forEach((g) => legende.append(el("strong", "", g.kuerzel), el("span", "", " " + g.name + (g.null ? " (" + t("punkteLift") + ")" : ""))));
  box.appendChild(legende);
  // Ein Tipp je Wert, danach springt die Eingabe zum nächsten offenen Feld.
  const tasten = el("div", "punkttasten");
  tasten.setAttribute("role", "group");
  tasten.setAttribute("aria-label", t("zifferntastatur"));
  const jetzt = p[wahl.gebiet][runde.startnummern.indexOf(wahl.nr)];
  const von = runde.gebiete[wahl.gebiet].null ? 0 : 1, bis = runde.punkteMax || 10;
  tasten.style.setProperty("--reihe", bis - von + 1);
  tasten.style.setProperty("--halb", Math.ceil((bis - von + 1) / 2));
  for (let x = von; x <= bis; ++x) {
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
  const eingabe = el("div", "punkteingabe");
  const wohin = el("div", "wohin");
  wohin.append(el("span", "", t("nr", wahl.nr) + ", " + runde.gebiete[wahl.gebiet].kuerzel), el("span", offen.length ? "" : "gut-text", offen.length ? t("punkteFehlend", offen.length) : "✓"));
  eingabe.append(wohin, tasten);
  const weiter = knopf(t(runde.art === "plaetze" ? "punkteWeiterPlaetze" : "punkteWeiterKreuze") + " ›", "knopf haupt", () => {
    if (!tippFrei()) return;
    geaendert(runde, uebernimmPunkte(runde, bogenVon(runde)));
    Z.punkte = null; Z.punktwahl = null;
    zeichne();
    window.scrollTo(0, 0);
  });
  weiter.disabled = offen.length > 0;
  fuss([knopf("‹ " + t("zumStart"), "knopf", () => { Z.ansicht = "start"; zeichne(); window.scrollTo(0, 0); }), weiter], eingabe);
  requestAnimationFrame(() => { const an = tabelle.querySelector(".an"); if (an) an.scrollIntoView({ block: "nearest", inline: "nearest" }); });
  return box;
}

// Merkpunkte (WDSF 7.17): 0 bis 3 Punkte je Paar und Tanz als Gedächtnisstütze. Sie bleiben auf dem
// Gerät, werden nie gesendet und werden nie von selbst zu einem Kreuz (7.7). Nur mit `merkKreuze` (nicht
// im Battle) kreuzt der Wertungsrichter vorgemerkte Paare auf einmal an.
const MERK_MAX = 3;
function merkpunkte(b, i, nr) { return (b.merk && b.merk[i + ":" + nr]) || 0; }
function merkeWeiter(b, i, nr) {
  const n = (merkpunkte(b, i, nr) + 1) % (MERK_MAX + 1);
  b.merk = Object.assign({}, b.merk);
  if (n) b.merk[i + ":" + nr] = n; else delete b.merk[i + ":" + nr];
  return n;
}
// Paare mit genau m Merkpunkten, die noch ein Kreuz bekommen können.
function vorgemerkt(runde, b, i, m) {
  return runde.startnummern.filter((nr, s) => b.werte[i][s] !== 1 && merkpunkte(b, i, nr) === m && !(runde.taenze[i].ausgefallen || []).includes(nr) && !liftsIn(b, i).includes(nr));
}
function kreuzeAn(runde, b, i, nummern) {
  nummern.filter((nr) => !(runde.taenze[i].ausgefallen || []).includes(nr)).forEach((nr) => { b.werte[i][runde.startnummern.indexOf(nr)] = 1; });
  return b;
}
function uebernimmMerk(runde, b, i, m) { return runde.merkKreuze ? kreuzeAn(runde, b, i, vorgemerkt(runde, b, i, m)) : b; }
// Vorschlag bei zu wenigen Kreuzen: von drei Merkpunkten abwärts, nur ganze Gruppen. Passt eine nicht mehr ganz, entscheidet der Wertungsrichter.
function auffuellbar(runde, b, i) {
  const st = kreuzStand(runde, b.werte[i]), liste = [];
  if (!runde.merkKreuze) return liste;
  for (let m = MERK_MAX; m > 0; --m) {
    const gruppe = vorgemerkt(runde, b, i, m);
    if (st.n + liste.length + gruppe.length > st.v) break;
    liste.push(...gruppe);
  }
  return liste.sort((x, y) => x - y);
}
function merkKreise(n) {
  const m = el("span", "kreise");
  m.setAttribute("aria-hidden", "true");
  for (let k = 0; k < MERK_MAX; ++k) m.appendChild(el("i", k < n ? "voll" : ""));
  return m;
}
// Eigenes Feld unter der Nummer: Ein Tipp merkt vor und setzt nie ein Kreuz.
function merkfeld(runde, b, i, nr) {
  const n = merkpunkte(b, i, nr);
  const k = knopf("", "merk", () => {
    const neu = bogenVon(runde);
    merkeWeiter(neu, i, nr);
    speichereBogen(runde, neu); // keine neue Revision: nichts zu senden
    zeichne();
  });
  k.appendChild(merkKreise(n));
  k.setAttribute("aria-label", t("merkpunktTaste", nr, n));
  return k;
}
// „L“ in der Fußzeile: Der nächste Tipp auf ein Paar wertet es damit, danach wird wieder normal gewertet.
function liftAn(runde) { return !!runde.lift && Z.liftFuer === runde.freigabe + "/" + Z.tanz; }
function liftKnopf(runde) {
  const an = liftAn(runde);
  const k = knopf("L", "knopf lift-werten" + (an ? " an" : ""), () => { Z.liftFuer = an ? null : runde.freigabe + "/" + Z.tanz; zeichne(); });
  k.setAttribute("aria-label", t("liftWerten"));
  k.setAttribute("aria-pressed", an ? "true" : "false");
  return k;
}
function tippeLift(runde, i, nr) {
  Z.liftFuer = null;
  geaendert(runde, wechsleLift(runde, bogenVon(runde), i, nr));
  zeichne();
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

// Direkt zu jeder Gruppe, wenn jede ihre eigene Seite hat. Bei zweien genügen die Knöpfe im Fuß.
function gruppenleiste(seiten) {
  const leiste = el("nav", "gruppenleiste");
  leiste.setAttribute("aria-label", t("gruppenwahl"));
  for (let n = 0; n < seiten; ++n) {
    const k = knopf(n + 1, n === Z.heat ? "an" : "", () => { Z.heat = n; zeichne(); window.scrollTo(0, 0); });
    k.setAttribute("aria-label", t("gruppe", n + 1));
    if (n === Z.heat) k.setAttribute("aria-current", "true");
    leiste.appendChild(k);
  }
  return leiste;
}

// Kreuzrunde: je Gruppe ein Band, darunter die Kacheln. WDSF 7.9: dort je Heat eine eigene Seite.
function ansichtKreuze(runde, b) {
  const box = el("div");
  const i = Z.tanz;
  const alle = heats(runde, i);
  const seiten = runde.kreuzzahlFest ? alle.length : 1;
  Z.heat = Math.min(Z.heat, seiten - 1);
  const ausgefallen = new Set(runde.taenze[i].ausgefallen || []);
  const summen = runde.gebiete ? punktsummen(runde, b) : null;
  if (seiten > 2) box.appendChild(gruppenleiste(seiten));
  kreuzhinweise(runde, b, i).forEach((x) => box.appendChild(el("div", "meldung warn", x)));
  alle.forEach((gruppe, n) => {
    if (seiten > 1 && n !== Z.heat) return;
    if (alle.length > 1) {
      const band = el("h2", "band", t("heatVon", n + 1, alle.length));
      band.appendChild(el("small", "", t("paare", gruppe.filter((nr) => !ausgefallen.has(nr)).length)));
      box.appendChild(band);
    }
    const raster = el("div", "nummern");
    for (const nr of gruppe) {
      const s = runde.startnummern.indexOf(nr);
      const aus = ausgefallen.has(nr), an = b.werte[i][s] === 1;
      const kachel = el("div", "kachel" + (an ? " an" : "") + (aus ? " aus" : ""));
      const k = knopf(nr, "nummer", () => {
        if (liftAn(runde) && !aus) { tippeLift(runde, i, nr); return; }
        geaendert(runde, wechsleKreuz(runde, bogenVon(runde), i, nr));
        zeichne();
      });
      k.setAttribute("aria-pressed", an ? "true" : "false");
      if (liftsIn(b, i).includes(nr)) { k.appendChild(el("small", "", t("lift"))); k.setAttribute("aria-label", t("liftTaste", nr)); }
      if (aus && !an) k.disabled = true; // ein schon gesetztes Kreuz darf weg und neu vergeben werden
      kachel.appendChild(k);
      if (summen && !aus) kachel.appendChild(el("div", "punktzahl", summen[s]));
      if (runde.merkpunkte && !aus) kachel.appendChild(merkfeld(runde, b, i, nr));
      raster.appendChild(kachel);
    }
    box.appendChild(raster);
  });
  if (runde.merkpunkte) box.appendChild(el("p", "hinweis", t(runde.merkKreuze ? "merkpunkteKreuze" : "merkpunkte")));
  if (runde.paarMelden) box.appendChild(paarFehltKnopf(runde));
  fussNavigation(runde, zaehlleiste(runde, b, i), seiten);
  return box;
}

// Zählleiste über der Fußleiste: verlangt, vorgemerkt (noch ohne Kreuz), gesetzt, was fehlt.
// Mit `merkKreuze` kreuzt ein Tipp auf die Zahl der Vorgemerkten diese Paare an.
function zaehlleiste(runde, b, i) {
  const st = kreuzStand(runde, b.werte[i]);
  const leiste = el("div", "zaehlleiste");
  leiste.setAttribute("role", "status");
  const feld = (zahl, text, klasse, taste) => {
    const f = taste || el("div", klasse || "");
    f.appendChild(el("strong", "", zahl));
    if (typeof text === "string") f.appendChild(el("span", "", text)); else f.appendChild(text);
    leiste.appendChild(f);
  };
  if (st.v) feld(st.v, t("kreuzeWort"));
  if (runde.merkpunkte)
    for (let m = 1; m <= MERK_MAX; ++m) {
      const zahl = vorgemerkt(runde, b, i, m).length;
      const taste = runde.merkKreuze ? knopf("", "vorgemerkt", () => { geaendert(runde, uebernimmMerk(runde, bogenVon(runde), i, m)); zeichne(); }) : null;
      if (taste) { taste.disabled = !zahl; taste.setAttribute("aria-label", t("merkKreuzeTaste", m, zahl)); }
      feld(zahl, merkKreise(m), "vorgemerkt", taste);
    }
  feld(st.n, t(st.v ? "gesetzt" : "kreuzeWort"), "gesetzt");
  if (st.v) feld(st.ok ? "✓" : Math.abs(st.v - st.n), st.ok ? "" : t(st.n > st.v ? "zuViel" : "zuWenig"), st.ok ? "gut" : st.n > st.v ? "warn" : "");
  return leiste;
}

// Endrunde: je Paar eine Zeile. Vergebene Plätze verschwinden bei den anderen, neben dem eigenen
// bleibt die Zeile leer; ein Tipp auf den gewählten Platz gibt ihn wieder frei.
function ansichtPlaetze(runde, b) {
  const box = el("div", "platzliste");
  const i = Z.tanz;
  const st = platzStand(runde, b.werte[i], i, b);
  const n = st.n;
  const aus = new Set(runde.taenze[i].ausgefallen || []), lifts = liftsIn(b, i);
  const vergeben = new Set(b.werte[i].filter((p, s) => p > 0 && !aus.has(runde.startnummern[s]) && !lifts.includes(runde.startnummern[s])));
  if (runde.mehrereLetzte) vergeben.delete(st.letzter); // den letzten Platz können sich mehrere teilen, wenn sie abgebrochen haben
  const auswahl = Array.from({ length: n }, (_, k) => k + 1).concat(st.letzter > n ? [st.letzter] : []); // neben „L“ bleibt der letzte Platz der Runde
  const summen = runde.gebiete ? punktsummen(runde, b) : null;
  for (const nr of runde.startnummern.slice().sort((x, y) => x - y)) {
    const s = runde.startnummern.indexOf(nr);
    const eigener = auswahl.includes(b.werte[i][s]) ? b.werte[i][s] : 0; // den Platz gibt es seit einem Ausfall nicht mehr
    const zeile = el("div", "platzzeile" + (eigener && !aus.has(nr) && st.doppelt.includes(eigener) ? " doppelt" : ""));
    const links = el("div", "nr", nr);
    zeile.appendChild(links);
    if (aus.has(nr)) { zeile.classList.add("aus"); zeile.appendChild(el("span", "hinweis", t("ausgefallen"))); box.appendChild(zeile); continue; }
    if (liftAn(runde)) {
      const an = lifts.includes(nr), k = knopf(t("lift"), "platz" + (an ? " an" : ""), () => tippeLift(runde, i, nr));
      k.setAttribute("aria-label", t("liftTaste", nr));
      k.setAttribute("aria-pressed", an ? "true" : "false");
      const knoepfe = el("div", "platzknoepfe");
      knoepfe.appendChild(k);
      zeile.appendChild(knoepfe);
      box.appendChild(zeile);
      continue;
    }
    if (lifts.includes(nr)) { zeile.classList.add("lift"); zeile.appendChild(el("strong", "", t("liftZeile"))); box.appendChild(zeile); continue; }
    if (summen) links.appendChild(el("small", "punktzahl", summen[s]));
    if (runde.merkpunkte) links.appendChild(merkfeld(runde, b, i, nr));
    const knoepfe = el("div", "platzknoepfe");
    // Bis 8 Plätze in einer Zeile, sonst zwei gleich lange Zeilen; auf dem Handy höchstens 4 nebeneinander (per CSSOM, CSP-verträglich).
    knoepfe.style.setProperty("--spalten", auswahl.length <= 8 ? auswahl.length : Math.ceil(auswahl.length / 2));
    knoepfe.style.setProperty("--schmal", Math.ceil(auswahl.length / Math.ceil(auswahl.length / 4)));
    for (const p of auswahl) {
      const an = eigener === p, frei = an || (!eigener && !vergeben.has(p));
      const k = knopf(frei ? p : "", "platz" + (an ? " an" : ""), () => {
        const neu = bogenVon(runde);
        neu.werte[i][s] = neu.werte[i][s] === p ? 0 : p;
        geaendert(runde, neu);
        zeichne();
      });
      k.disabled = !frei;
      k.setAttribute("aria-label", t("nrPlatz", nr, p));
      k.setAttribute("aria-pressed", an ? "true" : "false");
      knoepfe.appendChild(k);
    }
    zeile.appendChild(knoepfe);
    box.appendChild(zeile);
  }
  if (runde.merkpunkte) box.appendChild(el("p", "hinweis", t("merkpunkte")));
  const leiste = el("div", "zaehlleiste");
  leiste.setAttribute("role", "status");
  const stand = el("div", st.letzte ? "warn" : st.ok ? "gut" : st.doppelt.length ? "fehler" : "");
  stand.appendChild(el("strong", "", platzAussage(st)));
  if (!st.ok && st.doppelt.length) stand.appendChild(el("span", "", st.doppelt.map((p) => t("platzDoppelt", p)).join(", ")));
  else if (!st.ok && st.vergeben === n) stand.appendChild(el("span", "", st.fehlt.map((p) => t("platzFehlt", p)).join(", "))); // sonst „5 von 5“ und doch gesperrt
  leiste.appendChild(stand);
  fussNavigation(runde, leiste, 1);
  return box;
}

// Letzter Tipp auf „Bestätigen“: Ein Doppeltipp darf nicht gleich den nächsten Tanz bestätigen.
let letzteBestaetigung = -10000;
function tippFrei() {
  if (performance.now() - letzteBestaetigung < 600) return false;
  letzteBestaetigung = performance.now();
  return true;
}
// Links zurück, rechts weiter: Innerhalb des Tanzes geht es frei hin und her, aus ihm heraus
// nur über „Tanz bestätigen“. Darunter steht, wohin es danach geht.
function fussNavigation(runde, leiste, gruppen) {
  const hin = (aktion) => () => { aktion(); zeichne(); window.scrollTo(0, 0); };
  const teile = [Z.heat > 0 && gruppen > 1
    ? knopf("‹ " + t("gruppe", Z.heat), "knopf", hin(() => { Z.heat -= 1; }))
    : knopf("‹ " + t("zumStart"), "knopf", hin(() => { Z.ansicht = "start"; Z.liftFuer = null; }))];
  if (runde.lift) teile.push(liftKnopf(runde));
  if (gruppen > 1 && Z.heat < gruppen - 1) {
    teile.push(knopf(t("gruppe", Z.heat + 2) + " ›", "knopf haupt", hin(() => { Z.heat += 1; })));
  } else {
    const b = bogenVon(runde);
    const ok = knopf(t("tanzBestaetigen"), "knopf haupt zweizeilig", () => { if (tippFrei()) frageBestaetigen(runde); });
    const n = runde.taenze.length;
    let ziel = -1;
    for (let k = 1; k < n && ziel < 0; ++k) if (!istFest(runde, b, (Z.tanz + k) % n)) ziel = (Z.tanz + k) % n;
    ok.appendChild(el("small", "", (ziel < 0 ? t("abschluss") : bezeichne(runde.taenze[ziel], "name")) + " ›"));
    ok.disabled = runde.art === "plaetze" && !tanzOk(runde, b, Z.tanz);
    teile.push(ok);
  }
  if (liftAn(runde)) {
    leiste = el("div", "zaehlleiste");
    leiste.setAttribute("role", "status");
    const x = el("div");
    x.appendChild(el("strong", "", t("liftHinweis")));
    leiste.appendChild(x);
  }
  fuss(teile, leiste);
}
function frageBestaetigen(runde) {
  const i = Z.tanz, st = runde.art === "kreuze" ? kreuzStand(runde, bogenVon(runde).werte[i]) : { ok: true };
  const mehr = st.ok ? [] : auffuellbar(runde, bogenVon(runde), i); // zu wenige Kreuze, aber noch Vorgemerkte: auffüllen anbieten, bestätigt wird danach
  const vorschlag = mehr.length ? [el("p", "", t("auffuellenText", mehr.join(", ")))] : [];
  const fuelle = mehr.length ? [[t("auffuellen"), "knopf haupt breit", () => { geaendert(runde, kreuzeAn(runde, bogenVon(runde), i, mehr)); zeichne(); }]] : [];
  if (!st.ok && runde.kreuzzahlFest) {
    zeigeDialog(t("abweichungTitel"), [el("p", "", bezeichne(runde.taenze[i], "name") + ": " + t("kreuze", st.n, st.v)), el("p", "", t("kreuzzahlFest"))].concat(vorschlag),
      [[t("zurWertung"), mehr.length ? "knopf breit" : "knopf haupt breit", () => {}]].concat(fuelle));
    return;
  }
  const punkte = punktmaengel(runde, bogenVon(runde));
  const letzte = runde.art === "plaetze" && platzStand(runde, bogenVon(runde).werte[i], i, bogenVon(runde)).letzte;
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
    el("p", "", bezeichne(runde.taenze[i], "name") + ": " + (st.v ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n)))]
    .concat(vorschlag, [el("p", "hinweis", t("bestaetigenText"))]), [
    [t("trotzdemBestaetigen"), "knopf gefahr breit", () => bestaetigeTanz(runde, i)],
    [t("zurWertung"), mehr.length ? "knopf breit" : "knopf haupt breit", () => {}],
  ].concat(fuelle));
}
function bestaetigeTanz(runde, i) {
  const b = bogenVon(runde);
  b.fest = runde.taenze.map((tz, n) => (n === i ? tz.stand || 1 : (b.fest || [])[n] || 0));
  geaendert(runde, b);
  const offen = offenerTanz(runde, b, i);
  if (offen >= 0) Z.tanz = offen;
  Z.heat = 0;
  zeichne();
  window.scrollTo(0, 0);
}

// Die Tänze mit ihrem Stand; offene lassen sich antippen.
function tanzliste(runde, b, waehle) {
  const tabelle = el("table", "uebersicht");
  const koerper = el("tbody");
  runde.taenze.forEach((tz, i) => {
    let klasse, stand;
    const fest = runde.art === "ajs" ? ajsHeat(runde, b) < 0 : istFest(runde, b, i);
    if (runde.art === "ajs") {
      const st = ajsStand(runde, b); klasse = st.fertig ? "gut" : "fehler"; stand = st.fertig ? "" : t("ajsFehlend", st.fehlend);
    } else if (runde.art === "plaetze") {
      const st = platzStand(runde, b.werte[i], i, b);
      klasse = st.letzte && !fest ? "warn" : st.ok ? "gut" : st.vergeben ? "fehler" : "";
      stand = st.ok ? (st.letzte && !fest ? platzAussage(st) : "") : st.vergeben ? platzAussage(st) : t("offen");
    } else {
      const st = kreuzStand(runde, b.werte[i]);
      klasse = st.ok ? "gut" : st.n ? "warn" : "";
      stand = !st.n && !fest ? t("offen") : st.v ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n);
    }
    const zeile = el("tr", klasse + (fest ? " fest" : ""));
    zeile.appendChild(el("td", "", bezeichne(tz, "name")));
    const feld = el("td", "stand", (fest ? "✓ " : "") + (stand || t(fest ? "bestaetigt" : "plaetzeVoll")));
    if (liftsIn(b, i).length) feld.appendChild(el("small", "", t("liftBei", liftsIn(b, i).join(", "))));
    zeile.appendChild(feld);
    zeile.appendChild(el("td", "pfeil", fest ? "" : "›"));
    if (!fest) zeile.addEventListener("click", () => waehle(i));
    koerper.appendChild(zeile);
  });
  tabelle.appendChild(koerper);
  return tabelle;
}

function ansichtUebersicht(runde, b) {
  const box = el("div");
  box.appendChild(el("h1", "", t("uebersicht")));
  box.appendChild(tanzliste(runde, b, () => {}));
  const skating = runde.art === "ajs" && !!runde.ajs.skating, unklar = skating && ajsUnklar(runde, b).length > 0;
  if (skating) box.append(...ajsAbschluss(runde, b));
  const senden = knopf(t("absenden"), "knopf haupt", () => frageAbsenden(runde));
  const aktualisiereKnopf = () => {
    const fehlt = runde.unterschrift && !unterschriftGueltig(striche(runde));
    senden.disabled = fehlt || unklar;
    senden.textContent = t(fehlt ? "unterschriftFehlt" : "absenden");
  };
  if (runde.unterschrift) box.appendChild(unterschriftsfeld(runde, aktualisiereKnopf));
  aktualisiereKnopf();
  fuss([senden]);
  return box;
}

// AJS 24 vor dem Absenden: Gleichstände an der Grenze auflösen, dann die eigene Wertung zum Prüfen und Ändern.
function ajsAbschluss(runde, b) {
  const teile = [], spalten = Array.from({ length: ajsSpalten(runde) }, (_, k) => k), aus = ajsAusgefallen(runde);
  for (const u of ajsUnklar(runde, b)) {
    const box = el("div", "grenze");
    box.appendChild(el("p", "meldung warn", ajsUnklarText(runde, u)));
    if (u.waehlen) {
      const schluessel = runde.freigabe + ":" + u.k + ":" + u.wert + ":" + u.nummern.join(",");
      const gewaehlt = Z.grenzwahl[schluessel] || [];
      box.appendChild(el("p", "", t("grenzeWahl", u.waehlen - gewaehlt.length)));
      const reihe = el("div", "grenze-paare");
      for (const nr of u.nummern) {
        const an = gewaehlt.includes(nr);
        const k = knopf(nr, "knopf" + (an ? " haupt" : ""), () => {
          if (!tippFrei()) return;
          const neu = an ? gewaehlt.filter((x) => x !== nr) : gewaehlt.concat(nr);
          if (neu.length < u.waehlen) { Z.grenzwahl[schluessel] = neu; zeichne(); return; }
          delete Z.grenzwahl[schluessel];
          const bogen = bogenVon(runde), werte = () => u.nummern.map((x) => ajsZeile(bogen, u.k)[runde.startnummern.indexOf(x)]);
          const vorher = werte();
          ajsWaehle(runde, bogen, u, neu);
          Z.grenzRueck[runde.freigabe + ":" + u.k] = { nummern: u.nummern, gewaehlt: neu, vorher, nachher: werte() };
          geaendert(runde, bogen);
          zeichne();
        });
        k.setAttribute("aria-label", t("nr", nr));
        k.setAttribute("aria-pressed", an ? "true" : "false");
        reihe.appendChild(k);
      }
      box.append(reihe, el("p", "hinweis", t("grenzeHinweis")));
    }
    teile.push(box);
  }
  // Ein Fehltipp lässt sich zurücknehmen, solange die Werte noch die der Wahl sind.
  for (const k of spalten) {
    const r = Z.grenzRueck[runde.freigabe + ":" + k];
    if (!r || r.nummern.some((nr, i) => ajsZeile(b, k)[runde.startnummern.indexOf(nr)] !== r.nachher[i])) continue;
    const zeile = el("div", "grenze gewaehlt");
    zeile.appendChild(el("p", "", (spalten.length > 1 ? komponentenText(runde, k) + ": " : "") + t("grenzeGewaehlt", r.gewaehlt.join(", "))));
    zeile.appendChild(knopf(t("zuruecknehmen"), "knopf klein", () => {
      if (!tippFrei()) return;
      const neu = bogenVon(runde);
      r.nummern.forEach((nr, i) => { ajsZeile(neu, k)[runde.startnummern.indexOf(nr)] = r.vorher[i]; });
      delete Z.grenzRueck[runde.freigabe + ":" + k];
      geaendert(runde, neu);
      zeichne();
    }));
    teile.push(zeile);
  }
  for (const x of ajsAusreisser(runde, b)) teile.push(el("p", "meldung warn", t("ausreisser", x.nr, ajsZahl(runde, x.wert))));
  const tabelle = el("table", "uebersicht ajs-uebersicht"), kopfzeile = el("tr"), koerper = el("tbody");
  kopfzeile.appendChild(el("th", "", ""));
  spalten.forEach((k) => kopfzeile.appendChild(el("th", "", komponentenText(runde, k))));
  koerper.appendChild(kopfzeile);
  const auftritt = (nr) => heats(runde, 0).findIndex((g) => g.includes(nr));
  runde.startnummern.forEach((nr, s) => {
    if (aus.has(nr)) return;
    const zeile = el("tr");
    zeile.appendChild(el("td", "", t("nr", nr)));
    spalten.forEach((k) => zeile.appendChild(el("td", "", ajsZahl(runde, ajsZeile(b, k)[s]))));
    zeile.addEventListener("click", () => { Z.ajsBlatt = { freigabe: runde.freigabe, h: auftritt(nr) }; Z.ajsWahl = { freigabe: runde.freigabe, nr, k: 0 }; zeichne(); window.scrollTo(0, 0); });
    koerper.appendChild(zeile);
  });
  tabelle.appendChild(koerper);
  teile.push(tabelle, el("p", "hinweis", t("aendernHinweis")));
  return teile;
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
  const titel = el("div", "titelzeile");
  titel.appendChild(el("h2", "", t("unterschrift") + (Z.wr ? ", " + Z.wr.name : "")));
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
  // Abweichende Kreuzzahlen sind beim Bestätigen des Tanzes schon ausdrücklich bestätigt, ein Kreuz für ein ausgefallenes Paar nicht.
  const bestaetigt = abweichungen(runde, b).length > 0 && !kreuzeOhnePaar(runde, b).length;
  if (runde.unterschrift) { starteAbsenden(runde, bestaetigt); return; } // die Unterschrift ist die Rückfrage
  zeigeDialog(t("absendenTitel"), [el("p", "", t("absendenText"))], [
    [t("absenden"), "knopf haupt breit", () => starteAbsenden(runde, bestaetigt)],
    [t("abbrechen"), "knopf breit", () => {}],
  ]);
}

function zeigeAbweichung(runde, { pruefen, zeilen }) {
  const ul = el("ul"); zeilen.forEach((f) => ul.appendChild(el("li", "", f)));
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
  const titel = el("h1", "", b.abgesendet ? t("gesendet") : t("ausstehend"));
  box.appendChild(titel);
  if (!b.abgesendet) { // den Text setzt zeigeAusstehend, auch wenn die Verbindung wechselt
    const hinweis = el("p", "meldung warn");
    titel.id = "ausstehendTitel"; hinweis.id = "ausstehendHinweis";
    box.appendChild(hinweis);
  }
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
  const naechste = naechsteRunde(runde);
  if (naechste) {
    const stapel = el("div", "stapel");
    stapel.appendChild(knopf(t("naechste"), "knopf haupt breit", () => waehleRunde(naechste.freigabe, true)));
    box.appendChild(stapel);
  } else if (b.abgesendet) {
    box.appendChild(el("p", "hinweis", t("wartenHinweis")));
    if (runde.rundeFertig) box.appendChild(ausgang()); // bei absoluter Wertung kommt sonst noch ein Tanz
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

function frageAbmelden() {
  zeigeDialog(t("abmelden"), [el("p", "", t("abmeldenFrage"))], [
    [t("abmelden"), "knopf gefahr breit", async () => {
      await api("POST", "/api/digi/v1/abmelden");
      Z.sitzung = null; speicher.weg("tz-digi-sitzung"); Z.auftrag = null; setzeSprachwahl(null); zeichne();
    }],
    [t("abbrechen"), "knopf haupt breit", () => {}],
  ]);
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
      zeile.appendChild(el("td", "", bezeichne(x, "turnier") + ", " + bezeichne(x, "rundenName")));
      zeile.appendChild(el("td", "stand", x.zahl));
      liste.appendChild(zeile);
    }
    inhalt.push(liste);
  }
  if (!("wakeLock" in navigator) && !IN_APP) inhalt.push(el("p", "hinweis", t("wachHinweis")));
  if (Z.akku !== null) inhalt.push(el("p", "hinweis", t("akku", Math.round(Z.akku * 100))));
  const knoepfe = [[t("schliessen"), "knopf haupt breit", () => {}]];
  if (Z.sitzung) knoepfe.push([t("abmelden"), "knopf gefahr breit", frageAbmelden]);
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

// Angemeldet bleibt die Zurück-Taste in der Wertung: Vor der Seite liegt ein zweiter Eintrag, der danach wieder angelegt wird.
function bleibHier() {
  if (Z.sitzung && !(history.state && history.state.wertung)) history.pushState({ wertung: true }, "");
}

function start() {
  vermerke("Seite geöffnet, " + navigator.userAgent);
  window.addEventListener("error", (e) => vermerke("Fehler: " + e.message + " " + (e.filename || "").split("/").pop() + ":" + e.lineno));
  window.addEventListener("unhandledrejection", (e) => vermerke("Fehler: " + ((e.reason && (e.reason.stack || e.reason.message)) || e.reason)));
  wendeAnzeigeAn();
  $("knopfEinstellungen").addEventListener("click", zeigeEinstellungen);
  document.addEventListener("gesturestart", (e) => e.preventDefault()); // iOS: kein Zoom per Geste
  document.addEventListener("dblclick", (e) => e.preventDefault());
  window.addEventListener("wheel", (e) => { if (e.ctrlKey) e.preventDefault(); }, { passive: false });
  document.addEventListener("contextmenu", (e) => e.preventDefault());
  // Ohne Verbindung käme die Seite nach dem Verlassen erst wieder, wenn der Turnierrechner antwortet.
  window.addEventListener("beforeunload", (e) => { if (Z.wr && (ungesendet() || (Z.sitzung && ohneKontakt()))) { e.preventDefault(); e.returnValue = ""; } });
  window.addEventListener("popstate", bleibHier);
  document.addEventListener("click", bleibHier, true); // Browser beachten den Eintrag erst nach einem Tipp
  document.addEventListener("visibilitychange", () => { if (document.visibilityState === "visible") { halteWach(); abgleich(); } });
  document.addEventListener("pointerdown", halteWach, { once: true });
  document.addEventListener("pointerdown", fingerDrauf, true);
  for (const ende of ["pointerup", "pointercancel"]) document.addEventListener(ende, fingerWeg, true);
  window.addEventListener("online", abgleich);
  // Gedreht: Die absolute Wertung ist quer anders aufgeteilt.
  $("wurzel").addEventListener("click", (e) => { if (performance.now() - verschobenUm < 350) { e.preventDefault(); e.stopPropagation(); } }, true);
  window.addEventListener("resize", () => { if (!Z.zeichnet && aktiveRunde() && aktiveRunde().art === "ajs") zeichne(); });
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
    if (Z.online && !Z.netzFehler) sendeProtokoll();
    if (!Z.rueckkehr) return;
    pruefeRueckkehr();
    const rest = $("rueckkehr");
    if (rest) rest.textContent = t("zurueckIn", restSekunden());
  }, 1000);
}

start();
