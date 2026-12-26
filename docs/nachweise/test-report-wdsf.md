# Test report for the WDSF certification

Test run of 2026-12-26 12:41 UTC, program version `d5d3bc7081f2af247c8c78d7c23b7c90059d5aa0`, Linux x86_64. Created by `werkzeuge/pruefprotokoll.py`; the results come from this run.

Complete run: 74 test programs, 74 without errors. Self-test of the user interface: 816 checks passed, 1 not passed (names in German): Speichern in schreibgeschützten Ordner scheitert sichtbar (), danach wieder möglich. The run used administrator rights. A write-protected folder does not stop an administrator, so this check cannot pass here.

Requirements are given in our own words. The WDSF interface was tested against a simulated server only. Test names are in German because they refer to the source code.

Result: 71 items, 54 met, 2 described, 9 partly met, 3 deviates, 3 not met.

Items that are not fully met: 2.1, 2.3, 4.1, 4.3, 5.5, 5.6, 5.14, 6.1, 6.2, 6.3, 6.4, 6.5, 6.6, 7.5, 7.6.

| No. | Requirement | Status | Implementation and remarks | Tests and results |
|---|---|---|---|---|
| 1.1 | The scrutineer must not be able to change marks (must) | met | At WDSF competitions marks are locked when the round has ended, electronic sheets as soon as they are submitted. Until then typing errors from paper sheets can be corrected. Please confirm this reading | `tst_rundenablauf::wertungsSperreDerWdsf`: passed; UI self-test „WDSF: Abgegebene Wertungen ändert nur die Chairperson mit Kennwort“: passed |
| 1.2 | Only the chairperson can unlock marks with a PIN or password (must) | met | Password dialog on every way to change locked marks. Unlocking lasts ten minutes for one competition and is recorded in the competition report | `tst_speicher::kennwortDerChairperson`: passed; UI self-test „WDSF: Abgegebene Wertungen ändert nur die Chairperson mit Kennwort“: passed |
| 1.3 | The chairperson sets the password before the event; not stored as plain text (must) | met | Menu "Turnier". Stored as salted PBKDF2-HMAC-SHA256. A notice appears before the start if no password is set | `tst_speicher::kennwortDerChairperson`: passed; `tst_auswertung::wdsfKennwortHinweisVorDemStart`: passed |
| 1.4 | Backup of all data during the competition without locking files (must) | met | Timed backups and backups at important steps, on request to a second drive. That files stay unlocked is not covered by a test | `tst_sicherung::anlegenUndPruefen`: passed; `tst_sicherung::dienstZeitUndEreignis`: passed; `tst_sicherung::zweitesZiel`: passed; `tst_sicherung::wiederherstellen`: passed |
| 1.5 | Describe further security functions (action) | described | See `docs/wdsf-system-description.md` | – |
| 2.1 | Prove correct Skating calculation with the WDSF test cases (must) | partly met | Examples and exercises of the WDSF textbook "The Skating System" are automated tests, and the calculation was compared with an independent program. We believe one printed solution is a misprint and have asked the WDSF. We have not received official test cases for certification | `tst_skatingbuch::einzeltaenze`: passed; `tst_skatingbuch::summen`: passed; `tst_skatingbuch::boegen`: passed; `tst_skatingbuch::gegenrechnungFellmann`: passed; `tst_skating::endrunde`: passed |
| 2.2 | Skating rules 1 to 11 (must) | met | Implemented | `tst_skating::einzeltanz`: passed; `tst_skating::platztabelle`: passed; `tst_skating::endrunde`: passed; `tst_skating::regel11BleibtGeteilt`: passed; `tst_skating::pruefeEndrunde`: passed; `tst_skatingbuch::vollstaendig`: passed; `tst_skatingbuch::boegen`: passed; `tst_digi::kreuzzahlMussBeiWdsfStimmen`: passed |
| 2.3 | WDSF rules including redance, star couples, disqualification (must) | partly met | Star couples and disqualification are implemented. A redance cannot be created, see 5.6 | `tst_rundenablauf::wdsfOpenTabelle`: passed; `tst_rundenablauf::wdsfTabelle`: passed; `tst_auswertung::wdsfDisqualifikationInDerEndrunde`: passed; `tst_auswertung::hoffnungsrundeUndGesetztePaare`: passed |
| 2.4 | Calculation of places according to WDSF rules (must) | met | Implemented | `tst_auswertung::wdsfRueckzugVerhindertNachruecken`: passed; `tst_auswertung::wdsfRueckzugHinterNullKreuzen`: passed; `tst_auswertung::wdsfSchnittMitAbwesenden`: passed; `tst_wdsf::ergebnisseAbgeschlossen`: passed |
| 2.5 | Input after each dance with every single mark | met | Implemented | `tst_eingabemaske::tanzzettelErgebenDenZettel`: passed |
| 2.6 | At WDSF competitions allow only this input of single marks (should) | met | Input of totals is not offered at WDSF competitions | UI self-test „WDSF: Kreuzsummen sind nicht wählbar“: passed |
| 3.1 | List of dancing couples (must) | met | Start list, corrected start list, qualified couples | `tst_druck::pdfStartlisteMitUmbruch`: passed; `tst_druck::korrigierteStartliste`: passed; `tst_druck::qualifizierteUndAusgeschiedene`: passed |
| 3.2 | Round drawing by heat, then by number (must) | met | Implemented | `tst_druck::auslosungslisten`: passed; `tst_rundenablauf::jedesPaarGenauEinmalJeTanz`: passed |
| 3.3 | Round drawing by couple with heat and dance | met | Implemented | `tst_druck::auslosungslisten`: passed |
| 3.4 | Marks of a round (must) | met | Implemented, also for the absolute judging system | `tst_druck::wertungenKreuzrunde`: passed; UI self-test „AJS-Druck: Wertungsrichterzettel, Ergebnisliste (Toleranz, Gruppen, Abzug, Fassung), Einzelwertungen“: passed |
| 3.5 | List of eliminated couples with names and places (must) | met | Available when the next round has been created | `tst_druck::qualifizierteUndAusgeschiedene`: passed; `tst_druck::ausgeschiedeneOhneKreuze`: passed |
| 3.6 | Blank judging sheets with the numbers of the dancing couples (must) | met | Implemented | `tst_druck::wrZettelKreuzrunde`: passed; `tst_druck::wrZettelEndrunde`: passed; `tst_druck::wrZettelFortsetzung`: passed; UI self-test „AJS-Druck: Wertungsrichterzettel, Ergebnisliste (Toleranz, Gruppen, Abzug, Fassung), Einzelwertungen“: passed |
| 3.7 | Couple numbers in ascending order (must) | met | Implemented | `tst_druck::wrZettelReihenfolge`: passed |
| 3.8 | Numbers optionally by heat, then by number (should) | met | Option in the print dialog | `tst_druck::wrZettelReihenfolge`: passed |
| 3.9 | All printouts in English in Latin script (must) | met | All lists are available in English. The language is a setting of the computer. Names entered in another script are not checked | `tst_druck::englischeAusdrucke`: passed |
| 3.10 | List of officials (must) | met | "Officials of the Competition": function, letter, name, country | `tst_druck::offizielleDesTurniers`: passed |
| 3.11 | Results of the qualifying rounds (must) | met | Implemented | `tst_druck::wertungsmatrixen`: passed |
| 3.12 | Final result with calculation and Skating table (must) | met | Implemented | `tst_druck::skatingTabelle`: passed; `tst_druck::wertungstabelleInhalt`: passed; `tst_druck::ergebnislisteStimmtMitSkating`: passed |
| 3.13 | List of missing or excused couples (must) | met | Section of the corrected start list. Couples who withdraw later are not in this section | `tst_druck::korrigierteStartliste`: passed |
| 3.14 | Scoring checksum report in three copies with signature lines (must) | met | "Scoring Checksum Agreement": one per adjudicator with all rounds, three copies, signature lines for adjudicator, scrutineer and chairperson. The WDSF gives no layout, please confirm | `tst_druck::wdsfPruefsummen`: passed |
| 4.1 | Submit results through the WDSF API (must) | partly met | Built and tested against a simulated server only. Switched off until a test access is available | `tst_wdsf::hochladenHinUndZurueck`: passed; `tst_wdsf::hochladenAbsoluteWertung`: passed; `tst_wdsf::hochladenFormation`: passed; `tst_wdsf::hochladenZwischendurch`: passed; `tst_wdsf::schreibenIstAbgeschaltet`: passed |
| 4.2 | Export results as HTML (should) | met | Implemented | `tst_html::dateienUndLinks`: passed; `tst_html::platzierungenWieKern`: passed; `tst_html::skatingRechenweg`: passed; `tst_html::optionen`: passed |
| 4.3 | Report missing couples through the API (must) | partly met | Part of the upload, see 4.1 | `tst_wdsf::hochladenStatusUndHindernisse`: passed |
| 5.1 | Random drawing for each dance (must) | met | Implemented | `tst_rundenablauf::jeTanzNeuGemischt`: passed; `tst_rundenablauf::jedesPaarGenauEinmalJeTanz`: passed; `tst_rundenablauf::auslosungsartenDerWdsf`: passed |
| 5.2 | Random drawing, same heats for all dances (must) | met | Implemented | `tst_rundenablauf::auslosungsartenDerWdsf`: passed |
| 5.3 | Fixed heats by number (must) | met | Implemented | `tst_rundenablauf::auslosungsartenDerWdsf`: passed |
| 5.4 | Order of dances can be changed (must) | met | Possible for every round until something has been entered | `tst_rundenablauf::tanzfolgeDerRunde`: passed |
| 5.5 | Support the rules of all relevant WDSF competitions (must) | partly met | Rules 2025 to 2027. Solo, synchro, choreographic and finals with solo dances are built for the 2027 rules, with a few assumptions that need confirmation. Above 192 couples (Open) and 280 couples the program only proposes rounds, up to 384 couples. No source: onScaleSkating and duel finals | `tst_rundenablauf::wdsfTabelle`: passed; `tst_rundenablauf::wdsfOpenTabelle`: passed; `tst_rundenablauf::wdsfGleichstand`: passed; `tst_ajs::neueTurnierformenUndWertungsrichter`: passed; `tst_wdsfarten::soloDuoTrioNurSkating`: passed; `tst_wdsfarten::synchroPlan`: passed; `tst_wdsfarten::choreographicAbsolut`: passed; `tst_wdsfarten::solofinale`: passed; `tst_wdsfarten::grosseFelder`: passed |
| 5.6 | Redance (must) | deviates | Not built. "Competition Management 2025 V2a" does not contain a redance any more, while this requirement does. Existing redance rounds are imported and calculated | `tst_auswertung::hoffnungsrundeUndGesetztePaare`: passed; `tst_wdsf::ergebnisseRedance`: passed; `tst_wdsf::hochladenGesetzteUndRedance`: passed |
| 5.7 | Disqualification according to WDSF rules (must) | met | Implemented. The handbook is ambiguous about the place after a disqualification in the final, please confirm | `tst_auswertung::wdsfDisqualifikationInDerEndrunde`: passed; `tst_auswertung::wdsfAufrueckenSkatetOhneDisqualifiziertesPaar`: passed; `tst_ajs::disqualifikationWdsfImGesamtergebnis`: passed |
| 5.8 | Star couples (must) | met | Implemented | `tst_rundenablauf::wdsfOpenTabelle`: passed; `tst_wdsf::sternpaareNachRangliste`: passed; `tst_wdsf::ergebnisseGesetztePaare`: passed |
| 5.9 | Number of marks for the next round can be set and is printed on the sheet (must) | met | Implemented. Number of marks and number of qualifying couples are one field | `tst_druck::wrZettelKreuzrunde`: passed; `tst_digi::auftragKreuzrunde`: passed |
| 5.10 | User interface in English (must) | met | Implemented. Messages about faulty rule files are in German | `tst_sprache::alleVorlagen`: passed; `tst_sprache::texteUndFormate`: passed; `tst_sprache::kernsaetze`: passed |
| 5.11 | Mark absent couples as missing or excused (must) | met | Implemented | `tst_druck::korrigierteStartliste`: passed; `tst_wdsf::hochladenStatusUndHindernisse`: passed |
| 5.12 | Change the order of dances in the final (must) | met | See 5.4 | `tst_rundenablauf::tanzfolgeDerRunde`: passed |
| 5.13 | Electronic judging devices | met | Browser page, Android app, iOS app. Not yet tested at a real event | `tst_digi::kreuzrundeBisInsModell`: passed; `tst_digi::endrunde`: passed; `digi_live`: passed |
| 5.14 | Adjudicator letters must match those sent to the WDSF | partly met | One letter per person for the whole event. Letters are taken over from the WDSF; a deviation is shown as a notice | `tst_wdsf::zuordnungBeiDerUebernahme`: passed |
| 6.1 | Judging System 2.1 (optional) | deviates | Not built. The program supports the Absolute Judging System 3.0 | `tst_ajs::testvektoren`: passed |
| 6.2 | Write data in the format of the WDSF media team (should) | not met | Not built | – |
| 6.3 | Read results back from the official WDSF software (should) | deviates | Not built. The program calculates AJS 3.0 itself and compares with imported WDSF places | `tst_ajs::testvektoren`: passed; `tst_wdsf::ergebnisseAbsoluteWertung`: passed |
| 6.4 | One component per adjudicator (should) | partly met | Only according to AJS 3.0 | `tst_ajs::zettelstandJeWertungsrichterUndTanz`: passed |
| 6.5 | All components per adjudicator (should) | not met | Not built | – |
| 6.6 | Variable number of components (should) | partly met | The rule file contains the components; no rule set with fewer components exists | `tst_ajs::regeldatei`: passed |
| 7.1 | Data recovery after a crash of the device (must) | met | Implemented | `tst_digiablage::neustartRundgang`: passed; `tst_digiablage::getauschtesDigiMachtWeiter`: passed; `digi_live`: passed |
| 7.2 | At least English (must) | met | English and German | `tst_digi::sprachen`: passed; `digi_live`: passed; `app_texte`: passed |
| 7.3 | The adjudicator signs after every round (must) | met | Signature with a finger. The device enforces it, the computer accepts a sheet without signature | `tst_digiablage::bestaetigungUnterschriftPruefsumme`: passed; `digi_live`: passed |
| 7.4 | Signature on the printed sheets (must) | met | Implemented | `tst_digilisten::wertungsboegen`: passed |
| 7.5 | Digital signature (optional) | not met | Not built | – |
| 7.6 | Help marks (optional) | partly met | Covered by the remember points (7.17) | `digi_live`: passed |
| 7.7 | Help marks never become marks (must) | met | Remember points are stored separately and never sent | `digi_live`: passed |
| 7.8 | Couples by heat, then by number (must) | met | Implemented | `tst_rundenablauf::auslosungsartenDerWdsf`: passed; `tst_digi::auftragKreuzrunde`: passed; `digi_live`: passed |
| 7.9 | Heats on separate pages (should) | met | Implemented | `digi_live`: passed |
| 7.10 | The adjudicator confirms each dance (must) | met | Implemented | `tst_digiablage::bestaetigungUnterschriftPruefsumme`: passed |
| 7.11 | No return to a confirmed dance (must) | met | Implemented, also checked by the computer | `tst_digiablage::bestaetigungUnterschriftPruefsumme`: passed; `tst_digiajs::heatsBestaetigungUnterschrift`: passed |
| 7.12 | Changes are free until the dance is confirmed (must) | met | Implemented | `tst_digi::kreuzrundeBisInsModell`: passed; `digi_live`: passed |
| 7.13 | Describe how the marks get to the computer (action) | described | See `docs/wdsf-system-description.md` | – |
| 7.14 | The adjudicator is identified by name, the competition is shown (must) | met | Implemented | `tst_digi::anmeldungPin`: passed; `tst_digi::auftragKreuzrunde`: passed |
| 7.15 | Return to earlier heats of the same dance (must) | met | Implemented. With the absolute judging system only the current heat is shown | `digi_live`: passed |
| 7.16 | Show number of couples and number of qualifying couples (must) | met | Implemented | `tst_digi::auftragKreuzrunde`: passed; `digi_live`: passed |
| 7.17 | Remember points (must) | met | Long press on a number, up to three points for each dance | `tst_digi::fehlendesPaarMelden`: passed; `digi_live`: passed |
| 7.18 | Next dance only with the correct number of couples (must) | met | Device and computer reject a different number at WDSF competitions | `tst_digi::kreuzzahlMussBeiWdsfStimmen`: passed; `digi_live`: passed |
| 7.19 | Duplicate places in the final are shown as an error or blocked (must) | met | Blocked | `tst_digi::endrunde`: passed; `digi_live`: passed |
| 7.20 | Several couples in last place if two or more stop dancing (must) | met | The adjudicator can give the last place to several couples on the device, after a confirmation. The result is calculated when the scrutineer has marked these couples | `tst_digi::mehrereLetzteNurWdsf`: passed; `tst_digi::endrundeMitAusfall`: passed; `tst_sonderfaelle::ausfallEndrundeZweiPaare`: passed; `digi_live`: passed |
| 7.21 | Add a missing couple on the device (must) | met | The adjudicator enters the number, the scrutineer accepts it, and the couple appears on all devices. Qualifying rounds only | `tst_digi::fehlendesPaarMelden`: passed; `digi_live`: passed |
| 7.22 | Calculate and show the checksum on the device from local data (must) | met | Implemented with the examples of the WDSF as tests | `tst_digiablage::bestaetigungUnterschriftPruefsumme`: passed; `tst_druck::wdsfPruefsummen`: passed; `digi_live`: passed |
| 7.23 | Checksums of all rounds available at any time, encrypted on a server (should) | met | Printable at the computer at any time. The adjudicator sees the checksums of all own rounds on any device after signing in. Stored on the server with AES-256-GCM, one block per adjudicator, key derived from the PIN (PBKDF2). The scrutineer computer issues the PINs, so this does not protect against its operator. Please confirm that the PIN is acceptable as the password | `tst_digiablage::bestaetigungUnterschriftPruefsumme`: passed; `tst_druck::wdsfPruefsummen`: passed |
