# Format der Veranstaltungsdatei

Tanzturnier speichert eine Veranstaltung mit allen Turnieren in einer JSON-Datei (UTF-8). Dieser Ordner beschreibt sie für Programme, die solche Dateien lesen oder schreiben.

| Datei | Inhalt |
|---|---|
| `veranstaltung.schema.json` | Alle Felder mit Typ, Bedeutung und erlaubten Werten (JSON Schema 2020-12) |
| `AENDERUNGEN.md` | Neue Felder und Formatversionen, neueste oben |
| `beispiele/einzelturnier.json` | Ein abgeschlossenes Turnier mit Vorrunde und Endrunde, ein Paar nach der Vorrunde disqualifiziert |
| `beispiele/absolute-wertung.json` | Endrunde mit absoluter Wertung (AJS) |
| `beispiele/alle-felder.json` | Jedes Feld mindestens einmal. Nur zum Prüfen von Lesern, fachlich ohne Sinn |

Alle Namen und Nummern in den Beispielen sind erfunden.

## Lesen

- `format` zuerst prüfen. Ist die Zahl höher als die bekannte, die Datei ablehnen: Eine neue Version gibt es nur, wenn ein älteres Programm die Daten falsch verstünde.
- Unbekannte Felder übergehen. Neue Felder kommen ohne neue Version dazu.
- Ein fehlendes Feld gilt als leer, 0 oder `false`, wenn die Beschreibung nichts anderes sagt. Die meisten Felder schreibt das Programm nur, wenn sie davon abweichen.
- Platzierungen stehen nicht in der Datei. Sie werden aus den Wertungen gerechnet.
- Format 1 beschreibt das Schema nicht. Tanzturnier liest es und speichert danach das heutige Format.

## Schreiben

- Die niedrigste Version schreiben, die für den Inhalt reicht: 3, mit `direktWeiter` 4, mit einem Turnier des TAF 5, mit einer vorläufigen Sperre oder einem Duell-Finale 6, mit `nachmeldungOffen`, `digitalAbgegeben` oder `esvRanglistenId` 7, mit `ausfaelle` an einer Stichrunde oder `dqPlatzFrei` 8, mit `zielzahl` oder `kreuzeAusRunden` 9, mit `esvWettbewerbsart`, `abmeldungAusEsv`, `esvAngenommen`, `wdsfHochgeladen` oder `teams` in `netz` 10. Kommt mehreres vor, gilt die höchste.
- Wer eine fremde Datei ändert und zurückschreibt, erhält auch die Felder, die er nicht kennt.
- Das Schema prüft nur die Form. Tanzturnier prüft beim Laden mehr, zum Beispiel ob `feldAus.runde` auf eine frühere Runde zeigt. Steht bei Startern, Meldungen oder Runden statt einer ganzen Zahl etwas anderes, zum Beispiel `"12"`, lehnt es die Datei ab und nennt das Feld, ebenso bei Meldungen ganz ohne ihre Starter. Maßgeblich ist `ausJson` in `src/daten/speicher.cpp`.

## Was hier nicht steht

Der Inhalt von `regelwerk.tsoInhalt`, `wdsfInhalt` und `tafInhalt`, von `ajs.regeln` und den Parametern im `schnappschuss` steht in `docs/regelwerk-format.md`, der von `videovorlagen[].inhalt` in `docs/videovorlagen.md`. In den Beispielen fehlt das eingebettete Regelwerk oder ist gekürzt.

## Ein Feld ergänzen

1. Im Schema eintragen, mit `description` und `x-seit` (Datum oder „Format n“).
2. In `AENDERUNGEN.md` unter derselben Überschrift nennen.
3. In `beispiele/alle-felder.json` aufnehmen.

Der Test `tst_dateiformat` schlägt fehl, solange etwas davon fehlt. Eine Lücke hat er: Heißt das neue Feld wie eines, das es an anderer Stelle der Datei schon gibt, und kommt es in keinem Beispiel vor, bemerkt er es nicht.
