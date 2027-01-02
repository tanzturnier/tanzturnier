// Texte und Zeilen des Check-ins: Zustände mit Uhrzeit, Turniere mit Termin, die Startbuch-Kontrolle
// und die Trefferliste der Suche. Ohne Oberfläche; die Fenster (checkin.h) setzen sie nur ein.
#pragma once

#include "kern/checkin.h"
#include "kern/startbuch.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace tz {

QString zustandText(Anwesenheit a);
// „anwesend 09:42“; leer ohne Zeitpunkt. Eine Sprechweise für Paare,
// Meldungen im Paar-Dialog und Wertungsrichter (UX-Prüfung B13).
QString seitText(const std::string &iso);
QString wrZustandText(WrAnwesenheit z, const std::string &seit);
QString isoDatumText(const std::string &iso); // "2026-12-19" → "19.12.2026"
QString fehlenText(int n);
QString verbandsnummern(const Starter &s); // alle IDs von Paar und Personen, ohne Doppel
// „Hauptgruppe D Standard, So. 20.12., 10:00“; der Tag nur bei mehreren Turniertagen.
QString titelMitTermin(const Veranstaltung &v, int turnier);
QStringList bedenkenTexte(const Veranstaltung &v, int turnier, int starterId, Sonderstart art);

// Startbuch-Kontrolle eines Paares in Worten
class Startbuchtext {
    Q_DECLARE_TR_FUNCTIONS(tz::PaarCheckinDialog)
public:
    explicit Startbuchtext(const Startbuchpruefung &p) : m_p(p) {}
    static QStringList zeile(const Startbuchsektion &s); // sechs Spalten
    QString hinweise() const; // nach Dringlichkeit, leer = nichts zu sagen
    QString quellen() const;  // woher Buchdaten und Grenzen stammen

private:
    static QString grenze(const Startbuchsektion &s);
    const Startbuchpruefung &m_p;
};

struct Trefferzeile {
    int id = 0;
    bool wertungsrichter = false;        // gescannter Code eines Wertungsrichters
    QStringList spalten;                 // Nummern, Name, Verein, IDs, Stand
    std::optional<QString> startgeld;    // offener Betrag; nur, wenn die Veranstaltung Startgeld nutzt
    std::optional<QString> artUndTag;
};

// Was die Suche im Check-in zeigt. Ohne Eingabe alle Paare des Bereichs.
class Checkinliste {
    Q_DECLARE_TR_FUNCTIONS(tz::CheckinFenster)
public:
    Checkinliste(const Veranstaltung &v, const Checkinbereich &b, const QString &text, bool nurOffene, bool mitStartgeld);

    const std::vector<Trefferzeile> &zeilen() const { return m_zeilen; }
    std::size_t ausgeblendet() const { return m_ausgeblendet; } // von „Nur offene“
    bool aehnlich() const { return m_aehnlich; }                 // nichts passt genau
    // Dieselbe Nummer kann ein Paar und ein Solist tragen oder an zwei Tagen jemand anders:
    // Art und Tag zeigen, sobald es im Bereich mehr als eine Art oder einen Tag gibt.
    bool mehrereArten() const { return m_arten.size() > 1; }
    bool artUndTagNoetig() const { return m_arten.size() > 1 || m_tage.size() > 1; }
    bool mitNummern() const; // steht in der Spalte „IDs“ etwas?
    QString leerhinweis() const;

private:
    std::vector<Checkintreffer> alleImBereich() const;
    bool erledigt(const Checkintreffer &t) const;
    Trefferzeile richterzeile(const Checkintreffer &t) const;
    Trefferzeile starterzeile(const Checkintreffer &t);
    QString standText(int starterId) const;
    QString artUndTag(const Starter &s, const Checkintreffer &t);

    const Veranstaltung &m_v;
    Checkinbereich m_bereich;
    bool m_mitStartgeld;
    std::vector<Trefferzeile> m_zeilen;
    std::size_t m_ausgeblendet = 0;
    bool m_aehnlich = false;
    std::set<StarterArt> m_arten;
    std::set<std::string> m_tage;
};

} // namespace tz
