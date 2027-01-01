// Festlegungen bei Regelfragen, die die TSO nicht eindeutig beantwortet. Alle
// an EINER Stelle als benannte Einstellungen; vom Nutzer am 2026-12-19
// entschieden (docs/abnahme-kleines-turnier.md, Abschnitt „Vom Nutzer entschieden"). Wo der Kern die Annahme schon fest umsetzt (z. B.
// trageAusfallInEndrundeEin), dokumentiert der Schalter sie nur und wird im
// Turnierbericht genannt.
#pragma once

namespace tz {

struct Annahmen {
    // F1 (geändert 2026-12-19, Nutzerentscheidung „Regelkonform umstellen“):
    // Weniger Wertungsrichter als nach D 8.1 vorgesehen (z. B. drei statt fünf
    // beim offenen Turnier, D 8.1.4.2) sind nur mit Genehmigung des
    // LTV-Sportwarts oder der Chairperson zulässig (D 8.1.8, nur 8.1.3–8.1.5).
    // Prüfpunkt im Schritt Prüfung: der Start bleibt gesperrt, bis „Genehmigung
    // liegt vor“ mit „wer/wann“ bestätigt ist (Turnierablauf::genehmigungDurch,
    // Vermerk im Turnierbericht). Die ohne Genehmigung zulässigen Zahlen kommen
    // aus regelwerk/dtv-tso-<fassung>.json (wertungsrichterZulaessig).
    // Fassungen: D 8.1.4, 8.1.5, 8.1.8 lauten 2026 (Online-TSO) und 2027 (PDF)
    // gleich; die Regel gilt daher für beide.
    bool wrZahlUnterSollNurMitGenehmigung = true;
    // F2 (geändert 2026-12-19 „Regelkonform umstellen“ und 2026-12-29 „warnen statt sperren“):
    // Fällt ein Wertungsrichter während des Turniers aus, wird mit den
    // verbliebenen weitergewertet (gewertete Runden bleiben, Vermerk; Hinweis bei
    // gerader Zahl oder unter drei bzw. unter der Sollzahl). Ein Ersatz:
    //  - vor Turnierbeginn (turnierHatBegonnen): durch den Turnierleiter (D 4.4);
    //  - nach Beginn: kein Austausch (D 8.2); nur die Chairperson setzt einen
    //    Ersatz ein (D 6.2), ausdrücklich als ihre Entscheidung bestätigt, mit
    //    Begründung im Turnierbericht (D 6.1, C 16.3.2);
    //  - ist keine Chairperson benannt, warnt das Programm, sperrt aber nicht:
    //    Wer dann entscheidet, steht in Teil D nicht. Pflicht sind die Angabe,
    //    wer entschieden hat, und eine Begründung, beides im Turnierbericht.
    // Fassungen: Die Vorgabe sah unter TSO 2026 das bisherige Verhalten vor,
    // „sofern docs/regelwerk-quellen.md für 2026 nichts anderes belegt“. Es
    // belegt es: D 4.4 und D 8.2 sind dort ohne abweichende Nummer 2026 geführt,
    // und die Online-TSO 2026 (tso_d.htm, gelesen 2026-12-19) enthält D 4.4,
    // D 6.2 („Einsatz von Ersatzwertungsrichtern“) und D 8.2 wortgleich. Daher
    // gilt die regelkonforme Fassung für beide. Die Regel steht fest in
    // pruefeWertungsrichterErsatz; dieser Schalter wird nicht ausgewertet und
    // dokumentiert nur die Festlegung (Stand 2026-12-29).
    bool wrErsatzOhneChairpersonMitWarnung = true;
    // F3: Zwei Ausfälle im selben Endrundentanz: beide erhalten den letzten Platz.
    bool doppelterEndrundenausfallBeideLetzter = true;
    // F4: Paar in der Endrunde DISQUALIFIZIERT (auch wegen Schrittbegrenzung):
    // „bleibt Letzter“ – es steht ohne Platz mit Status D am Ende der
    // Endrunde, die Plätze der übrigen bleiben wie gerechnet (kein Aufrücken,
    // keine Neuauswertung; deckt sich mit C 19.1 „Platz bleibt unbesetzt“).
    // Seit 2026-12-30 ebenso in Vor- und Zwischenrunden: Der Platz, den das
    // Paar nach Kreuzen hätte, bleibt frei.
    // Seit 2026-12-31: Stand es in der Endrunde mit anderen gleich, bleibt der
    // letzte der geteilten Plätze frei, die übrigen teilen die besseren.
    // Ebenso bei den zur Meisterschaft berechtigten Plätzen: Der freie Platz zählt mit, bei acht berechtigten
    // Plätzen und einem Disqualifizierten auf Platz 7 ist der Achte der letzte Berechtigte. C 19.1 sagt „als
    // hätte es nicht teilgenommen“ und „Platz bleibt unbesetzt“; ob er einen Startplatz verbraucht, regelt die
    // TSO nicht (Frage an den DTV, docs/offene-punkte.md; 2026-12-31).
    // Gilt seit dem TSO-2027-Abgleich NUR für Disqualifikation: ein Paar, das
    // in der Endrunde ausfällt und schon gestartet war (sonst: nieGestartet
    // in kern/rundenablauf.h, ohne Platz), ohne disqualifiziert zu
    // sein, erhält je Tanz die schlechteste Wertung und wird normal platziert
    // (F I 6.7.5; trageAusfallInEndrundeEin), mit Platz und ohne Status D.
    bool endrundeDisqualifiziertBleibtLetzter = true;
    // F5 (geändert 2026-12-30, Rückmeldung Johannes Koch): Tritt beim DTV ein
    // qualifiziertes Paar nicht an, bleibt der Platz frei; niemand rückt nach.
    bool dtvPlatzBleibtFrei = true;
    // F7a: Gleichstand um Platz 1 nach Skating: Vorgabe geteilter Platz (F I
    // 6.8.4). TSO 2027 (geändert 2026-12-19): der Veranstalter entscheidet über
    // Stichrunde oder geteilten Platz (Anhang 2 Regel 11); der Text sagt das.
    // TSO 2026: wie bisher (der Turnierleiter kann eine Stichrunde ansetzen) –
    // so vorgegeben, obwohl docs/regelwerk-quellen.md auch für 2026 den
    // Veranstalter nennt (gleichstandPlatzEinsHinweis).
    // Stichrunde um Platz 1 (seit 2026-12-19 gewertet, kern/stichrunde.h).
    // Annahmen, weil Regel 11 dazu schweigt: es tanzen alle auf Platz 1
    // gleichstehenden Paare, in allen Turniertänzen (wie F I 6.5.6.2), mit dem
    // Wertungsgericht des Turniers; bleibt auch dort Gleichstand nach Skating,
    // bleibt der Platz geteilt (wie 6.5.6.3).
    bool gleichstandPlatzEinsGeteiltStichrundeWaehlbar = true;
    // F10: Nur als anwesend vermerkte Paare gehen in die erste Runde.
    bool nurAnwesendeInErsteRunde = true;
    // F11: Zettel mit falscher Kreuzzahl: Warnung, Wertung wie abgegeben.
    bool falscheKreuzzahlNurWarnung = true;
    // F6: Lift „L" wirkt nur in der Endrunde (wie schlechteste Wertung). Vom
    // Nutzer entschieden (2026-12-19): in Vor- und Zwischenrunden verändert ein
    // Lift die Kreuze NICHT – sie gelten, wie der Wertungsrichter sie gab
    // (effektiveKreuze wendet nur Ausfälle an); ein Vermerk für den
    // Turnierbericht bleibt möglich.
    bool liftNurInEndrunde = true;
    // Vom Nutzer entschieden (2026-12-19): kein automatischer Druck beim
    // Schrittwechsel, keine Autodruck-Profile; Listen je Schritt nur einzeln
    // über die Vorschau.
    bool keinAutodruck = true;

    // --- Absolute Wertung (WDSF AJS, 2026-12-20, kern/ajs.h) -----------------
    // Was die AJS-Rechentabellen nicht regeln (docs/wdsf-ajs-berechnung.md,
    // Abschnitt 4). Jede Annahme steht zusätzlich in regelwerk/wdsf-2027.json
    // unter regeln.offen; was sich je Fassung ändern kann, steht als Daten im
    // Block regeln.ajs und ist dort einstellbar.
    // AJS-A1 (frühere Frage A3): Die Toleranz kommt je Turnierform und
    // Rundentyp aus regeln.ajs.geltung[].toleranz (HB 4.2). Eine Abweichung
    // darf beim Ansetzen gewählt werden; bei Chairperson-Festlegung bleibt
    // die Entscheidung ausdrücklich offen. Der alte globale Vorgabewert 0
    // ist nur noch der Fallback, wenn keine Geltungsvorgabe existiert.
    bool ajsToleranzBeimAnsetzenWaehlen = true;
    // AJS-A2 (Frage A5): Gleichstand = geteilter Platz (regeln.ajs.gleichstand
    // "geteilt"). An der Grenze kommen nach HB 3.11/Rules E.8.1.2 alle
    // Gleichstehenden weiter; nur beim Schnitt ins Finale darf die
    // Chairperson „keines“ wählen.
    bool ajsGleichstandGeteilt = true;
    // AJS-A3 (Frage A6): Tanzfolge im Finale nach Overview 2026: Gruppe, Solo,
    // Gruppe, Solo, Gruppe (regeln.ajs.finaleTanzfolge, als Liste).
    bool ajsFinaleTanzfolgeAusDaten = true;
    // AJS-A4 (Frage A2): Abzug der Chairperson als optionales Feld je Paar und
    // Tanz (Vorgabe 0, Tausendstel), wird vom Tanzergebnis abgezogen und im
    // Ausdruck ausgewiesen (regeln.ajs.abzug "tanz").
    bool ajsAbzugJePaarUndTanz = true;
    // AJS-A5 (Frage A10): Eine fehlende Wertung zählt NICHT als 0 (anders als die
    // Vorlage). Die Runde ist erst auswertbar, wenn alle Wertungen vorliegen oder
    // der WR für diese Runde ausdrücklich als ausgefallen markiert ist; dann
    // Median/Mittel über die vorhandenen der Gruppe, Vermerk im Bericht.
    bool ajsFehlendeWertungSperrt = true;
    // AJS-A6 (Frage A11): HTML-Export nur Platz und Punkte, keine Einzelwertungen
    // (Rules E.8.6.3 erlaubt nur Platz und Punkte nach jedem Finaltanz).
    bool ajsHtmlOhneEinzelwertungen = true;
    // AJS-A7: Tastatureingabe ohne Komma: 1–10 = ganze Punkte, zweistellig 11–99
    // = Zehntel (85 → 8,5), drei- und vierstellig = Hundertstel (875 → 8,75).
    bool ajsEingabeOhneKomma = true;
    // AJS-A8 (Frage A7/A9): Rundentyp aus Paarzahl und Runde: Endrunde =
    // Finale, bis 12 Paare Halbfinale, bis 24 Paare Viertelfinale. Die
    // Gleichstands-Ausnahmen 25–28 (Viertelfinale) und 13–14 (Halbfinale)
    // werden anhand der vorherigen Runde berücksichtigt. Wo es keine absolute
    // Wertung im Viertelfinale gibt (World Open), sind auch 15–24 Paare ein
    // Halbfinale, wenn nach der Vorgabe das Finale folgt.
    // Die erste Runde im Paartanz ist nur bis 12 Paare und nur vor dem Finale
    // ein Halbfinale, sonst „erste Runde“ mit Kreuzen (Rules E.8.1.1, R2-WR-3).
    bool ajsRundentypAusPaarzahl = true;
    // AJS-A9 (Frage A8): Ausgeschiedene einer AJS-Runde werden nach Gesamtpunkten
    // platziert, Gleichstand = geteilter Platz („13.–14.“).
    bool ajsAusgeschiedeneNachPunkten = true;

    // --- Aufstieg durch Beschluss (TSO 2027 D 5.5.6, F I 7.2.4, F III 76.2.4;
    // TSO 2026 F I 7.2.3, F III 76.2.3; 2026-12-20) ---
    // Regel und Begründung in kern/beschluss.h. Grundsatz: im Zweifel gesperrt,
    // weil der LTV einen fehlenden Eintrag bestätigen kann (2027 ausdrücklich
    // F I 7.2.4.4), ein falscher Eintrag aber an die ESV ginge. Die Regel steht
    // fest in beschlussrahmen/beschlussUnzulaessig; die Schalter dokumentieren nur.
    // AdB1 (geändert 2026-12-30): geteilter Platz über Platz 3 (LM A, DC) nur mit Rückfrage.
    bool beschlussGeteilterPlatzMitRueckfrage = true;
    // AdB2: in der Endrunde disqualifizierte Paare nicht erfassbar.
    bool beschlussDisqualifizierteGesperrt = true;
    // AdB3: DC nur Hauptgruppe (nicht Hauptgruppe II).
    bool beschlussDcNurHauptgruppe = true;
    // AdB4: Paare (Einzel) nach F I, Solo/Synchro Duo (Wettbewerbsart „Solo…“,
    // „Duo“) nach F III; andere Wettbewerbsarten gesperrt.
    bool beschlussNurPaareSoloDuo = true;
    // AdB5: „übermittelt“ = ESV-Datei gespeichert und laut Rückfrage hochgeladen;
    // eine Änderung davor setzt den Merker „ESV-Datei erstellt“ zurück.
    bool beschlussSperreNachUebermittlung = true;
    // AdB6: DC-Pflicht (F I 7.2.4.2) nur als Hinweis, kein automatischer Eintrag.
    bool beschlussDcPflichtNurHinweis = true;
    // AdB7: Gemeinsame LM = Paare aus mehreren Landesverbänden gemeldet; dann zählt der Platz im eigenen.
    bool beschlussGemeinsameLmJeLandesverband = true;

    // --- Sternchenpaare DM/RLT (TSO 2027 F I 4.2.4, 4.4.4, 6.5.4.7; 2026-12-20) ---
    // Belegt und umgesetzt: ab 18 Paaren; ein Stern = gesetzt für die erste,
    // zwei Sterne = für die zweite Zwischenrunde; Tabelle 6.5.4.6 nach „Paaren
    // im Turnier“; Kreuzvorgabe minus die für die nächste Runde Gesetzten.
    // STERN-1: Gesetzte Paare zählen für Schwelle, Tabelle 6.5.4.6 und Abzug
    // 6.5.4.7 auch, wenn sie noch nicht eingecheckt sind (sie tanzen die
    // Vorrunde nicht). In ihre Zwischenrunde eingefügt werden bei Check-in-
    // Betrieb nur die eingecheckten (wie WDSF-Freilose); fehlt eines, hat die
    // Runde ein Paar weniger.
    bool sternchenZaehlenOhneCheckin = true;
    // STERN-2 (geändert 2026-12-31, Rückmeldung Johannes Koch): Starten weniger
    // Paare als die Schwelle (4.2.4.1/4.4.4.1), gelten veröffentlichte Sterne
    // trotzdem, Hinweis im Schritt Prüfung. Gibt es bei der Paarzahl keine
    // Zwischenrunde (bis 12 Paare), tanzen alle ab der ersten Runde. Tabelle 4.2.4.5 (Zahl der Sterne) nur als Hinweis, weil
    // die Meldezahl bei Veröffentlichung verbindlich ist (4.2.4.4).
    bool sternchenGeltenUnterSchwelle = true;
    // STERN-3: Scheidet ein Sternchenpaar in seiner Einstiegsrunde aus, wird es
    // nach seinen Kreuzen dieser Runde zusammen mit den dort Ausgeschiedenen
    // platziert (wie jedes Paar dieser Runde); die TSO sagt dazu nichts Eigenes.
    bool sternchenAusgeschiedenNachEinstiegsrunde = true;
    // STERN-4: Nachrücken für nicht angetretene Sternchenpaare (4.2.4.4) macht
    // das Programm nicht selbst; die Turnierleitung markiert das nachrückende
    // Paar vor dem Anlegen der Vorrunde als gesetzt.
    bool sternchenNachrueckenVonHand = true;
    // STERN-6: Welche Rangliste „am Vortag des Turnierwochenendes“ gilt (4.2.4.1):
    // vorgeschlagen ist der Freitag vor Samstag und Sonntag, sonst der Vortag des
    // Turniers. Teilen sich Paare den Rang an der Grenze zu zwei Sternen, bekommen
    // sie alle einen (4.2.4.3 setzt Geteilte nur für die 1. Zwischenrunde).
    // STERN-5 (geändert 2026-12-30, Rückmeldung Johannes Koch): Sinkt die
    // Kreuzvorgabe durch den Abzug auf die Endrundengröße oder darunter (z. B. 23
    // Paare, 6 Sterne bei geteilten Ranglistenplätzen: 12 − 6 = 6), wird die
    // Zwischenrunde mit den Gesetzten trotzdem getanzt. Nicht angelegt wird die
    // erste Runde, wenn ein Paar für eine Runde gesetzt ist, die nach der
    // Rundenfolge keine Zwischenrunde ist. Solange Gesetzte ausstehen, gibt es
    // keine Endrunde.
    bool sternchenNurInZwischenrunden = true;
    // Weitere Festlegungen ohne eigenen Schalter: Tabelle 6.5.4.6 und die
    // Höchstzahl der Zwischenrunden (6.5.1.1) nach allen Paaren im Turnier;
    // die Hälfte-Regel 6.5.4.1 zählt die Gesetzten als Teilnehmer der nächsten
    // Runde; die Markierung ist nach dem Anlegen der ersten Runde gesperrt;
    // „RLT nicht gleichzeitig WDSF“ (4.4.4.1) ist nur für WDSF-Open-Turniere
    // erkannt (eigene Turnierform), sonst Sache der Turnierleitung.

    // Druck, Web, Moderation (P2, 2027-01-01), ohne eigene Schalter:
    // R2-MT-4: Bei der Siegerehrung wird der letzte Platz zuerst genannt.
    // MT3-7: Das Kleine Finale steht mit auf der Siegerehrungsliste.
    // MT3-1: Ein um Platz 1 geteilter Stand hält Ergebnis und Urkunden nur im
    // laufenden Ablauf bis zur Entscheidung über die Stichrunde zurück.
    // R2-MT-14: Die Turnierform steht nur am Titel, wenn er sonst nicht eindeutig ist.
    // R2-MOD-3: Sprache je Turnier (WDSF englisch, sonst deutsch); bei gemischten
    // Veranstaltungen bleibt der gemeinsame Rahmen deutsch.
    // OP-1: Ein widersprüchliches Feld wird öffentlich zurückgehalten („Ergebnis wird geprüft“).
    // R2-DTV-1: Bei DM, Deutschland-Cup und Rangliste fehlen vor dem Start nur die
    // Startnummern auf den Webseiten; die Namen bleiben.
    // R2-AG-5: Die TV-Datei führt „D“ in einem eigenen Feld „disqualified“ am Ende der Ergebnisdateien.
    // WDSF-K1 (2027-01-01, Rückmeldung aus der Praxis): Hat ein Wertungsrichter ein Paar angekreuzt, das nicht getanzt hat, darf die
    // Chairperson das Kreuz auch nach der Abgabe umsetzen lassen (setzeKreuzeUm). Das Chairperson's Handbook 3.6 (2023) lässt das
    // nicht zu, die vorrangigen Rules 2027 sagen dazu nichts. Darum bietet das Programm es nur an, nennt die Stelle und vermerkt,
    // wer es angeordnet hat; ohne Entscheidung bleibt das Kreuz stehen und zählt nicht.
    // R2-DTV-Z-03: Beim DTV-Papierweg eine Chairperson-Linie, wenn eine eingetragen ist.
};

// Die geltenden Annahmen (feste Vorgabe).
inline const Annahmen &annahmen()
{
    static const Annahmen a;
    return a;
}

// Pausen zwischen den Runden sind Regel, keine Annahme: Minuten, Pflicht und
// die Pause nach einem General Look stehen je Fassung in der Regeldatei
// (regeln.pausen, pausenvorgabe() in kern/auswertung.h).

} // namespace tz
