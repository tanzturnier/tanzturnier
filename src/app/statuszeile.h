// Die Zeile neben „Weiter“ auf der Ablaufseite: was fehlt oder sperrt, sonst nur Zahlen, die für den nächsten Schritt zählen.
// Ohne Fenster, damit sie sich allein prüfen lässt.
#pragma once

#include "kern/ablauf.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>

namespace tz {

struct Statuszeile {
    QString zustand; // bereit, wartet, blockiert, hinweis, erledigt (docs/design-system.md)
    QString wort;    // nur für Vorlesehilfen, am Schirm trägt es das Zeichen
    QString text;    // ohne die Zahl, die groß im Kopf steht
    QString ansage;  // für Vorlesehilfen: Wort und vollständiger Text
    bool mitZahl = false; // die Zahl des Hindernisses steht im Kopf
};

class Statustext {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    // „Weiter“ geht, ist aber noch nicht dran.
    struct Lage {
        bool paareOffen = false;    // Anwesenheit noch nicht bei allen vermerkt
        bool summenFalsch = false;  // die Kreuzsummen gehen nicht auf
        QString zettelAbweichung;   // des gewählten Zettels, leer = keine
    };
    Statustext(const Veranstaltung &v, const Turnier &t) : m_v(v), m_t(t) {}

    Statuszeile zeile(const Ablaufkontext &k, const Hindernis &hindernis, const Lage &lage) const;

private:
    void setze(Statuszeile &s, const char *zustand, const QString &wort, const QString &text) const;
    void abgeschlossen(Statuszeile &s, const Ablaufkontext &k) const;
    void bereit(Statuszeile &s, const Hindernis &hindernis, const Lage &lage) const;
    QString regelsatz(const std::string &deutsch) const;
    const Runde *runde() const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
};

} // namespace tz
