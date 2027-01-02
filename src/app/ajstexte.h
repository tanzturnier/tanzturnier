// Texte der absoluten Wertung: was für die Runde festgelegt ist, das Ergebnis und seine Aufschlüsselung
// je Paar. Ohne Oberfläche; der Dialog (ajsdialog.h) und die Rundenreiter setzen sie nur ein.
#pragma once

#include "kern/ajs.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tz {

QString kernzeilen(const std::vector<std::string> &l); // übersetzt, je Eintrag eine Zeile

// Geltung, Toleranz und Vollständigkeit der Festlegung; auch für Runden, die noch nicht absolut gewertet werden
class AjsFestlegung {
    Q_DECLARE_TR_FUNCTIONS(tz::AjsRundenDialog)
public:
    AjsFestlegung(const Turnier &t, int runde, const Regelwerk &regelwerk);

    const AjsRegeln &regeln() const { return m_regeln; }
    bool skating() const { return ajsMitSkating(m_regeln); }
    bool auswahl() const; // Auswahlrunde mit Kreuzen
    bool eineGruppe() const { return skating() || m_regeln.gruppen.size() == 1; }
    bool vorschlagSinnvoll() const; // „Abwechselnd vorschlagen“
    std::vector<std::string> fassungen() const; // die der Runde ist immer dabei
    QString geltung() const;
    QString ohneToleranz() const; // erster Eintrag der Auswahl
    QString toleranz(int hundertstel) const;
    QString kriterien(int zahl) const;
    QString stand() const;
    std::optional<int> weiter() const; // Vorschlag für „Weiter kommen“

private:
    QString verfahren() const;
    const Turnier &m_t;
    int m_ri;
    const Regelwerk &m_regelwerk;
    const Runde &m_r;
    bool m_ajs;
    AjsRegeln m_regeln;
    AjsToleranzvorgabe m_toleranz;
    int m_kriterien;
};

class AjsErgebnistext {
    Q_DECLARE_TR_FUNCTIONS(tz::AjsRundenDialog)
public:
    AjsErgebnistext(const Veranstaltung &v, const Turnier &t, const Runde &r);

    bool auswertbar() const { return m_e.auswertbar; }
    QStringList kopf() const;
    int zeilenzahl() const { return static_cast<int>(m_e.rangfolge.size()); }
    QStringList zeile(int z) const;
    QString hinweise() const; // oder was noch fehlt
    QString aufschluesselung(int z) const;

private:
    const AjsPaarergebnis &paar(int z) const { return m_e.paare[m_e.rangfolge[static_cast<std::size_t>(z)]]; }
    QString gesamt(const AjsPaarergebnis &p) const;
    QString tanzname(std::size_t d) const;
    std::map<int, QString> kennungen() const;
    QString skating(const AjsPaarergebnis &p) const;  // Kreuze oder Plätze je Tanz
    QString stufen(const AjsPaarergebnis &p) const;   // Buchstaben oder Klassen
    QString punkte(const AjsPaarergebnis &p) const;
    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Runde &m_r;
    AjsAuswertung m_e;
};

} // namespace tz
