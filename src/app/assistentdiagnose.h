// Diagnose für den KI-Assistenten (ADR-37, Stufe 2): der Programmzustand ohne Personen.
//
// Die Meldungen kommen aus derselben Prüfung wie im Turnierfenster (kern/ablauf.h). Hinaus geht
// ihr fester Text; Werte darin nur an den Stellen, die `kErlaubt` nennt, und nur in der dort
// erwarteten Form. Alles andere wird „[ausgeblendet]“. Es wird nie mit der Meldeliste verglichen:
// Ein solcher Vergleich ließe sich zum Erraten von Namen benutzen.
#pragma once

#include "diagnose/verbindungsbefund.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace tz {

struct Regelwerk;
struct Turnier;
struct Veranstaltung;

// Was die Anbindung über das Programm weiß, nicht über die Veranstaltung.
struct Programmlage {
    enum class Rolle { Einzeln, Hauptrechner, Arbeitsplatz };
    Rolle rolle = Rolle::Einzeln;
    bool gespeichert = true;        // letzte Änderung steht in der Datei
    bool datei = true;              // die Veranstaltung hat eine Datei
    bool verbunden = true;          // Arbeitsplatz: Verbindung zum Hauptrechner steht
    bool nurAnsicht = false;
    const Regelwerk *regelwerk = nullptr; // wie im Turnierfenster
    QList<int> offeneFenster;       // Kennungen der Turniere mit offenem Fenster
    QList<int> woandersBearbeitet;  // Kennungen der Turniere, die ein anderer Rechner bearbeitet
};

// Meldung des Kerns ohne Personen, Vereine, Startnummern und freie Texte.
QString kernmeldungOhnePersonen(const QString &meldung);
// Begriff eines mitgelieferten Regelwerks; in eigenen Regeldateien kann beliebiger Text stehen.
bool bekannterBegriff(const QString &s);
// Vorlagen, an denen Werte hinausgehen; für den Test gegen kernvorlagen().
QStringList freigegebeneKernvorlagen();
// „Hgr. B Standard“ aus geprüften Begriffen, nie der Titel des Turniers.
QString turnierOhneTitel(const Turnier &t);

QJsonObject diagnoseVeranstaltung(const Veranstaltung &v, const Programmlage &p);
// `nummer` ab 1, wie in der Liste. `jetzt`: ISO 8601.
QJsonObject diagnoseTurnier(const Veranstaltung &v, const Turnier &t, int nummer, const Programmlage &p, const std::string &jetzt);
// `b` aus DiagnoseAnbindung::messeVerbindungOhneNamen.
QJsonObject diagnoseVerbindung(const QList<Befund> &b);

} // namespace tz
