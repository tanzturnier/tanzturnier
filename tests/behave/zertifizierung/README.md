# Behave-Szenarien der Zertifizierung

Jeder Punkt der Anforderungskataloge von DTV (`docs/anforderungen-dtv.md` von 2017, `docs/anforderungen-dtv-2014.md`, `docs/anforderungen-esv-2015.md`) und WDSF (`docs/anforderungen-wdsf.md`) hat hier mindestens ein Szenario auf Deutsch. Die Nummer der Anforderung steht als Tag darüber: `@dtv-1.2.3`, `@dtv14-4.8` (Fassung 2014), `@esv15-1.2` (ESV 2015), `@wdsf-7.18`.

Gesteuert wird das gebaute Programm (`tanzturnier --zertifizierung-pruefstand`): das echte Hauptfenster ohne Bildschirm, dieselben Dialoge, Ausdrucke als Daten. Gegenüber stehen die nachgebauten Schnittstellen `esv_testserver` und `wdsf_testserver`. Es geht nie eine Anfrage an die echte ESV oder WDSF, alle Namen sind erfunden. Die digitale Wertung läuft im echten Browser (Chromium über Playwright) und wird mit Tipps bedient.

## Einrichten und starten

Python wie in `tests/behave/README.md` einrichten, dazu einmal den Browser holen:

```bash
tests/behave/.venv/bin/playwright install chromium
```

Ein anderes Chromium nennt man mit `TZ_CHROMIUM=/pfad/chromium`.

```bash
QT_QPA_PLATFORM=offscreen ctest --preset linux -R behave_zertifizierung -j 4
```

Nur eine Anforderung, von Hand:

```bash
cd tests/behave && QT_QPA_PLATFORM=offscreen TANZTURNIER=../../build/linux/src/app/tanzturnier .venv/bin/behave zertifizierung/wdsf -t @wdsf-7.18
```

## Offene Punkte

`@offen` heißt: nicht oder nicht ganz umgesetzt. Behave überspringt das Szenario und zählt es nie als bestanden; der Grund steht darunter. Wird der Punkt gebaut, fällt der Tag weg.

```bash
cd tests/behave && grep -rn -A 2 "@offen" zertifizierung --include=*.feature
```

`vollstaendig.py` (ctest `behave_zertifizierung_vollstaendig`) schlägt an, wenn ein Punkt der Kataloge kein Szenario hat oder der Stand in der Dokumentation nicht dazu passt: „erfüllt“ verlangt laufende Szenarien und kein offenes, „teilweise“ und „abweichend“ mindestens ein offenes, „fehlt“ nur offene.

## Was die Szenarien nicht leisten

- Der Nachbau beantwortet Anfragen, wie wir die Dokumentation von ESV und WDSF verstehen. Ob die echten Schnittstellen genauso antworten, zeigt erst ein Testzugang.
- Die amtlichen Testfälle der WDSF (2.1) liegen nicht vor; gerechnet wird mit dem Lehrbuch „The Skating System“.
- Android- und iOS-App: eigene Tests in `mobil/`. Hier läuft nur die Wertungsseite im Browser.
- Papier: Geprüft wird, was gedruckt würde, nicht das Aussehen des Blatts.
- Dass keine Datei gesperrt ist (1.4), ist nur unter Linux geprüft.

## Was wo steht

| Datei | Inhalt |
|---|---|
| `dtv/`, `dtv14/`, `esv15/`, `wdsf/` | Szenarien, nach den Kapiteln der Kataloge |
| `ablauf/` | Rundenfolge, Storno, Drucken aus jedem Schritt, Finale mit Solotänzen, Ausfall und Tausch von Wertungsrichtern, Berichte über Wertungsabweichungen und Abgleich der digitalen Wertung, „Veranstaltung prüfen“, Zahl der Wertungsrichter vor dem Start, Ergebnisdaten für Grafik und Medien; keine Punkte der Kataloge, deshalb ohne Nummern |
| `steps/` | Schritte: `gemeinsam.py`, `dtv.py`, `dtv14.py`, `esv15.py`, `wdsf.py`, `ablauf.py`, `solofinale.py`, `abgleich.py`, `ausfall.py`, `ergebnisdaten.py`, `pruefung.py`, `unterlagen.py`, `wertungsabweichungen.py`, `wertungsrichterzahl.py` |
| `modell.py` | erfundene Veranstaltungen und das Fahren eines Turniers durch den Ablauf |
| `esvdaten.py`, `wdsfdaten.py` | was die Nachbauten zu Beginn führen |
| `unterbau.py`, `hilfen.py` | Programm, Nachbauten, Geräte der Wertungsrichter |

Die Befehle des Prüfstands stehen in `src/app/zertifizierungspruefstand.cpp`.
