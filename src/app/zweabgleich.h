// Nach dem Import aus dem ZWE-Portal: was die ESV zu den Eingelesenen anders weiß. Sammelt die Antworten und
// fasst sie in Worte. Ohne Oberfläche; gefragt wird in WertungsrichterSeite.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

class Zweabgleich {
    Q_DECLARE_TR_FUNCTIONS(tz::WertungsrichterSeite)
public:
    struct Antwort {
        bool gefunden = false, unbekannt = false;
        bool ohneLizenz = false; // gefunden, aber ohne Lizenz
        QString fehler;
    };
    void nimmAuf(const QString &dtvId, int person) { m_wen.insert(dtvId, person); }
    int person(const QString &dtvId) const { return m_wen.value(dtvId); }
    void setzeGesamt(int n) { m_gesamt = n; }

    void zaehle(const Antwort &a);
    // `vorher` laut Export, `jetzt` mit den Angaben der ESV
    void vergleiche(const QString &dtvId, const Wertungsrichter &vorher, const Wertungsrichter &jetzt, const Antwort &a);

    QString fortschritt() const;
    QString ergebnis() const;     // nennt je Gruppe höchstens acht Namen
    QString einzelheiten() const; // alle Namen; leer = nichts Auffälliges
    bool vollstaendig() const { return m_fehler.isEmpty(); }

private:
    struct Gruppe {
        QString satz; // mit %1 für die Namen
        QStringList namen;
    };
    QList<Gruppe> gruppen() const; // nur die mit Namen
    static QStringList abweichungen(const Wertungsrichter &vorher, const Wertungsrichter &jetzt, const Antwort &a);

    QHash<QString, int> m_wen; // DTV-ID → Person
    int m_gesamt = 0, m_erledigt = 0;
    QStringList m_anders, m_unbekannt, m_ohneLizenz;
    QString m_fehler;
};

} // namespace tz
