# Testdaten ESV-Ergebnisdatei

Abgerufen am 2026-12-19 aus dem öffentlichen Repository
https://github.com/tanzsport/esv-json-schema (Branch `master`, Commit
`85965902946ecb4ff95f3e56f9fcfe17e21ebe00` vom 2018-12-15), Dokumentation dazu:
https://tanzsport.github.io/esv-json-schema/

Lizenz: Apache License 2.0 (Angabe des Repositorys; Text in
`LICENSE-esv-json-schema.txt`). Die Dateien sind unverändert kopiert.
Personennamen in den Schema-Beispielen sind Platzhalter („Max Mustermann“).

| Datei hier | Quelle im Repository |
|---|---|
| `schema/common.json` | `schema/v1/common.json` |
| `schema/ergebnis-level1.json` | `schema/v1/ergebnis-level1.json` |
| `schema/ergebnis-level2.json` | `schema/v1/ergebnis-level2.json` |
| `beispiele/er.json`, `stichrunde.json`, `vr-einzelkreuze.json`, `vr-summen.json` | `java-model-jackson/src/test/resources/de/tanzsport/esv/api/v1/jackson/` |
| `beispiele/common-ergebnis-*-valid.json`, `common-stichrundenwertung-valid-full.json` | `java-schema/src/test/resources/de/tanzsport/schema/json/esv/v1/` |

SHA-256 der Schemata:

- `common.json` 5155ef6a7024871a8fa7850b9fb90703dcbb01953e1b6bc1b9a7e662e872e71e
- `ergebnis-level1.json` 1e3e747dba71d7db719c29b84c636a468ff5411571b3d036ece368c361d7f196
- `ergebnis-level2.json` 61c292c329119b5f793f3bb7e72f52e34f9c580554f1bb56811d05cd870dfa69

Das Testturnier in `tests/tst_esv.cpp` ist erfunden (keine echten Personen, IDs
oder Vereine).
