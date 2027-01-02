// Erfassung einer Stichrunde (kern/stichrunde.h): je Wertungsrichter die
// Plätze je Tanz und Paar, getippt wie ein Zettel der Endrunde (ZettelTabelle): Ziffer springt weiter,
// Eingabe am Ende geht zum nächsten Wertungsrichter. Tritt ein Paar nicht an oder bricht ab, trägt „Paar fällt aus“
// ihm bei allen Wertungsrichtern den letzten Platz ein und vermerkt den Ausfall (F I 6.7.5). Arbeitet auf einer Kopie, bis „Übernehmen“.
// Geöffnet über fuehreAus() (druckoptionen.h), damit der Selbsttest ersetzen kann.
#pragma once

#include "kern/modell.h"

#include <QDialog>

#include <functional>
#include <vector>

class QComboBox;
class QLabel;
class QPushButton;

namespace tz {

struct Regelwerk;
class ZettelTabelle;

class StichrundenDialog : public QDialog
{
    Q_OBJECT
public:
    StichrundenDialog(const Veranstaltung &v, const Turnier &t, const Stichrunde &s, const Regelwerk &regeln,
                      QWidget *eltern = nullptr);
    const Stichrunde &stichrunde() const { return m_s; }
    // Selbsttest und Tastatur: Platz für Wertungsrichter (Index), Tanz, Paar (Index); 0 löscht.
    void setzePlatz(int richter, int tanz, int paar, int platz);
    // Ausfall ab Tanz `abTanz`: bei allen Wertungsrichtern der letzte Platz, die übrigen rücken auf. Zurücknehmen stellt die
    // Zettel wieder her, wie sie vor dem Ausfall eingegeben waren. Wurde danach getippt oder der Dialog neu geöffnet, ist der
    // Platz des Paares unter den anderen unbekannt: Dann sind die Plätze dieser Tänze neu einzugeben.
    void setzeAusfall(int paar, int abTanz);
    void nimmAusfallZurueck(int paar);
    QPushButton *ausfallKnopf() const { return m_ausfall; }
    int richterZahl() const;
    ZettelTabelle *zettel() const { return m_tabelle; }
    QComboBox *richterwahl() const { return m_wr; }
    // Speichert jeden Platz sofort in der Veranstaltung, wie beim Wertungszettel.
    void setzeSofortspeicher(std::function<void(const Stichrunde &)> f) { m_speichere = std::move(f); }
    bool geaendert() const { return m_geaendert; }

private:
    void baueOberflaeche();
    void bereiteWertungenVor(); // Wertungsfeld und Auswahl der Zettel
    void verbindeZettel();
    void fuelle();
    void zeigeStand();
    void fuelleAusfallmenue();
    void ordneNeu(const Stichrunde &vorher); // Plätze nach geänderten Ausfällen
    void zaehleZettel();
    void zettelEnde();            // vollständig und ohne doppelte Plätze: nächster offener Zettel, sonst zum Fehler
    bool zettelStimmt(int richter, int *tanz = nullptr) const; // je Tanz jeder Platz genau einmal

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Regelwerk &m_regeln;
    Stichrunde m_s;
    QComboBox *m_wr = nullptr;
    ZettelTabelle *m_tabelle = nullptr;
    QPushButton *m_ok = nullptr;
    QPushButton *m_ausfall = nullptr;
    std::vector<std::vector<std::vector<int>>> m_eingabe; // [tanz][paar][wr] wie eingegeben, ohne Ausfälle
    std::vector<std::vector<bool>> m_eingabeGilt;         // [tanz][wr]
    QLabel *m_stand = nullptr;
    bool m_fuellt = false;
    bool m_geaendert = false;
    std::function<void(const Stichrunde &)> m_speichere;
};

} // namespace tz
