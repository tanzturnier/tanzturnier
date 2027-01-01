// Regeldateien laden, streng prüfen, kanonisieren (ADR „Regelwerk als Daten,
// Verfahren als Code“). Schema: docs/regelwerk-format.md.
//
// Eine fehlerhafte Datei wird mit feldbezogener Meldung abgelehnt; es gibt
// keinen stillen Rückfall auf Vorgaben. Unbekannte Zusatzfelder ergeben nur
// eine Warnung.
#pragma once

#include "kern/regelwerk.h"

#include <QByteArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace tz {

// Höchste unterstützte Schema-Version. Der Lader liest 1 und 2 (Schema 2:
// Abläufe, Wertungsschemata, Beispielrechnungen; Regel-Engine-Entwurf Schritt 4).
constexpr int kRegelwerkSchema = 2;

// Prüft und liest eine Regeldatei. `fehler`: alle Fehler, je Zeile einer
// („Feld regeln.runden.tabelle[2].bis: …“). Setzt r.inhalt (kanonisches
// JSON) und r.pruefsumme (SHA-256, hex).
bool ladeRegelwerk(const QByteArray &json, Regelwerk &r, QString *fehler = nullptr, QStringList *warnungen = nullptr);
// Kanonische Form: Schlüssel sortiert, kompakt, UTF-8 (unabhängig von
// Einrückung und Reihenfolge der Datei).
QByteArray kanonischesJson(const QByteArray &json, QString *fehler = nullptr);
QString pruefsumme(const QByteArray &kanonisch);
// Ein einzelner Wert in derselben Form: so stehen Bausteinparameter im Regelwerk
// (Bausteinbezug::parameter) und im Rundenschnappschuss der Veranstaltungsdatei
// (Bausteinvermerk::parameter). Der Kern vergleicht sie wörtlich, deshalb nur
// diese eine Funktion für beide.
QString kompakterWert(const QJsonValue &v);
// Rechengrundlage: kanonisches JSON ohne reine Textfelder (kommentar, hinweis
// auf jeder Ebene; regeln.offen, regeln.nichtUmgesetzt). Grundlage der zweiten
// Prüfsumme (Regelwerk::pruefsummeRechengrundlage, Entscheidung 5).
QByteArray rechengrundlage(const QByteArray &kanonisch);

// AJS-Block (regeln.ajs) streng lesen bzw. schreiben. Auch für die Kopie in
// einer AJS-Runde der Veranstaltungsdatei. `pfad` nur für Meldungen.
bool leseAjsRegeln(const QJsonObject &o, AjsRegeln &a, QStringList *fehler, const QString &pfad = QStringLiteral("regeln.ajs"),
                   QStringList *warnungen = nullptr);
QJsonObject ajsRegelnJson(const AjsRegeln &a);

// Ordner für eigene Regelwerke (AppData/regelwerke). Mit gesetzter
// Umgebungsvariable TANZTURNIER_REGELWERKE dieser Ordner (Tests, Selbsttest).
QString benutzerRegelwerkOrdner();
// Mitgelieferte Ressourcen (":/regelwerk/*.json" ohne Aufstiegstabelle)
// anmelden; Meldungen (Ablehnungen) an `meldungen`, Lader-Warnungen
// (unbekannte Zusatzfelder) je Datei an `warnungen` („datei: Feld …“).
// Rückgabe: Zahl der angemeldeten.
int meldeMitgelieferteRegelwerkeAn(QStringList *meldungen = nullptr, const QString &ordner = QStringLiteral(":/regelwerk"),
                                   QStringList *warnungen = nullptr);
// Eigene Fassungen aus dem Benutzerordner neu einlesen.
int meldeEigeneRegelwerkeAn(QStringList *meldungen = nullptr, QStringList *warnungen = nullptr);
// Lader-Warnungen der letzten Anmeldung mitgelieferter und eigener Fassungen
// (für Protokoll und Veranstaltungsdaten).
QStringList regelwerkLaderWarnungen();
// Datei prüfen und als eigene Fassung in den Benutzerordner übernehmen.
bool spieleRegelwerkEin(const QString &pfad, QString *fehler, QStringList *warnungen = nullptr, Regelwerk *ergebnis = nullptr);
// Angemeldete Fassung als Datei speichern (Ausgangspunkt für eigene).
bool exportiereRegelwerk(const Regelwerk &r, const QString &pfad, QString *fehler = nullptr);

} // namespace tz
