// Freie Funktionen des Netzbetriebs (netzbetrieb.h): den Stand in Kopf und Turniere zerlegen und wieder zusammensetzen,
// Prüfsummen, Ausschnitte des Kopfs je Sperrbereich. Ohne Zustand und ohne Netz, getestet in tst_netzteile.
#pragma once

#include "kern/checkin.h"
#include "kern/modell.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>

#include <optional>

namespace tz {

// Sperrbereiche des Kopfs (2026-12-21). Turniere: netz::turnierSperrbereich(id).
// Kein Sperrbereich, nur Bereich einer Datei der Prüfliste: Check-in-Buchungen (pruefliste.h).
inline const QString kPruefCheckin = QStringLiteral("checkin");
inline const QString kPruefStartgeld = QStringLiteral("startgeld"); // additiv 2026-12-31
inline const QString kSperreVeranstaltung = QStringLiteral("veranstaltung");
inline const QString kSperreFlaechen = QStringLiteral("flaechen");
inline const QString kSperreTurniere = QStringLiteral("turniere");
// Lesbarer Name eines Sperrbereichs („Stammdaten der Veranstaltung“, „Flächen“,
// „Turnierliste“, „Turnier ‹Name›“).
QString sperrbereichName(const Veranstaltung &v, const QString &bereich);
// Ausschnitt des Kopfs für einen Sperrbereich (feste Feldliste, nie ganze
// Listen wie Starter, Zahlungen oder Check-in). Für „turniere“: Reihenfolge der
// Turnier-IDs und die Turniere, deren ID nicht in `bekannt` steht (neu angelegt).
QJsonObject kopfteil(const Veranstaltung &v, const QString &bereich, const QSet<int> &bekannt = {});
// Wendet einen Ausschnitt auf das Modell an (Hauptrechner). Ändert nur die
// Felder des Bereichs. `gesperrt`: Turniere, die ein anderer Rechner hält –
// sie werden nicht angefasst (Flächen: Zuordnung bleibt) und dürfen nicht
// gelöscht werden. false mit Grund, dann bleibt das Modell unverändert.
bool wendeKopfteilAn(Veranstaltung &v, const QString &bereich, const QJsonObject &teil,
                     const QSet<int> &gesperrt = {}, QString *fehler = nullptr);

// Nur für den Netzbetrieb selbst.
namespace netzteile {

// Bausteinvergleich beim Koppeln (Regel-Engine Schritt 8, Entwurf 5.3): Der
// Hauptrechner legt in den Kopf des Stands die Liste aller Bausteine, die die
// Veranstaltung verwendet (Schnappschüsse der Runden und `bausteine.erfordert`
// der Regelfassungen ihrer Turniere, auch nur eingebettet). Der Arbeitsplatz
// prüft sie vor dem Zusammensetzen gegen seinen Katalog (findeBaustein). Nur
// Hülle des Netzes, nicht Teil des Dateiformats: zusammensetzen nimmt sie
// heraus. Keine neue Protokollversion: Version 3 ist noch nicht ausgeliefert.
inline constexpr const char *kBausteinliste = "bausteine";
// Ebenso nur Hülle: Der Hauptrechner nimmt Check-in-Buchungen an. Ein älterer
// Stand bestätigte sie und buchte nichts.
inline constexpr const char *kNimmtCheckin = "nimmtCheckin";
// Im Netzstand, den der Hauptrechner verteilt: „checkins“ ist hier immer da (auch leer), sonst ist er ein älterer Stand und
// sagt nichts über Check-ins. „vorher“ gibt es nur hier: Amtszeit der vorigen Bereitstellung, aus der seine Datei stammt.
inline constexpr const char *kNetzCheckins = "checkins";
inline constexpr const char *kNetzVorher = "vorher";
inline constexpr const char *kNetzTeams = "teams";
inline constexpr const char *kNetzstand = "netz"; // Schlüssel in nachJson
inline constexpr const char *kKopfAuftrag = "kopf:";

// Bereiche im Änderungsprotokoll: ganzer Stand, Kopf, ein Turnier.
inline constexpr const char *kBereich = "veranstaltung";
inline constexpr const char *kBereichKopf = "stand:kopf";
QString turnierBereich(int id);
// Startgeld-Buchungen (2026-12-20): eigener Bereich je Starter, keine Sperre.
QString startgeldBereich(int starterId);
bool istStartgeldBereich(const QString &b);
// Check-in-Buchungen (2026-12-28): ebenso, je Starter bzw. Wertungsrichter.
QString checkinBereich(const Checkinbuchung &b);
bool istCheckinBereich(const QString &b);
QString zahlungKurz(const Zahlung &z); // für das Protokoll
QString teilSchluessel(int id);        // verteilte Teile am Hauptrechner

QByteArray kompakt(const QJsonObject &o);
QJsonObject objektAus(const QByteArray &gepackt);

void zerlegen(const QJsonObject &doc, QJsonObject &kopf, QMap<int, QJsonObject> &teile);
QJsonObject zusammensetzen(QJsonObject kopf, const QMap<int, QJsonObject> &teile);
QJsonArray bausteinliste(const Veranstaltung &v, const QStringList &zusatz);
QStringList fehlendeBausteine(const QJsonObject &kopf);

QString pruefsumme(const QJsonObject &teil);
QString kurzsumme(const QJsonObject &teil);

QJsonObject ohneAnwesenheit(QJsonObject teil);
QJsonObject anwesenheiten(const QJsonObject &teil);
QJsonObject turnierTeil(const Turnier &t);
std::optional<Turnier> turnierAus(const QJsonObject &teil, QString *fehler = nullptr);
std::optional<QList<Checkinbuchung>> anwesenheitNachtragen(const Turnier &heute, const Turnier &neu, const QJsonObject &basis,
                                                           bool neuBereitgestellt);

bool istKopfSperre(const QString &b);
bool istKopfAuftrag(const QString &auftragsbereich);
QStringList kopfFelder(const QString &b);
QJsonObject kopfOhne(QJsonObject kopf, const QStringList &bereiche);
QByteArray kopfAusschnitt(const QJsonObject &kopf, const QString &b);

} // namespace netzteile

} // namespace tz
