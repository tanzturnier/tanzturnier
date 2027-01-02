// Check-in eines Paares: der Entwurf bis zum Speichern. Geplante Anwesenheit, Nachmeldungen und deren Rücknahme,
// neue Startnummern und vorgelegte Startbücher, dazu Prüfung und Übernahme ins Modell. Ohne Oberfläche;
// PaarCheckinDialog (checkin.h) zeigt ihn nur und fragt nach.
#pragma once

#include "kern/checkin.h"
#include "kern/startbuchpunkte.h"

#include <QCoreApplication>
#include <QString>

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace tz {

class Paarcheckin {
    Q_DECLARE_TR_FUNCTIONS(tz::PaarCheckinDialog)
public:
    // Name des Rechners, der das Turnier (ID) gerade bearbeitet; leer = frei.
    using Sperrpruefung = std::function<QString(int)>;
    // Ordnet eine Buchung ins Netzprotokoll ein; Fehltext oder leer (PaarCheckinDialog::setzeEinordnung).
    using Einordnung = std::function<QString(const Checkinbuchung &)>;
    // Trägt das Startbuch aus der Starterliste der ESV beim Starter ein.
    using Esvabgleich = std::function<void(Starter &, const Turnier &)>;

    Paarcheckin(Veranstaltung &v, const Checkinbereich &b, int starterId);
    void setzeSperrpruefung(Sperrpruefung f) { m_bearbeitetVon = std::move(f); }
    void setzeEinordnung(Einordnung f) { m_einordnen = std::move(f); }

    const Veranstaltung &veranstaltung() const { return m_v; } // gespeicherter Stand
    const Veranstaltung &entwurf() const { return m_entwurf; } // mit den Nachmeldungen von hier
    const Checkinbereich &bereich() const { return m_bereich; }
    int starterId() const { return m_starter; }
    const Starter *starter() const;
    const std::vector<Checkinzeile> &zeilen() const { return m_zeilen; }
    const Turnier &turnier(const Checkinzeile &c) const { return m_entwurf.turniere[static_cast<std::size_t>(c.turnier)]; }

    // --- Anwesenheit
    void setzeAnwesenheit(int zeile, Anwesenheit a) { m_zeilen[static_cast<std::size_t>(zeile)].anwesenheit = a; }
    // Entschuldigte nur mit Einstellung, abgeschlossene Turniere gar nicht.
    bool darfSetzen(int zeile, Anwesenheit a) const;
    bool entschuldigtGeblieben(const Checkinzeile &c) const; // vermerkt entschuldigt und nicht auf „anwesend“ gesetzt
    // Spalte „Check-in“: der gespeicherte Stand, „anwesend 09:42“, und was erst mit dem Speichern gilt.
    QString stand(const Checkinzeile &c) const;
    QString titel(const Checkinzeile &c) const; // Turnier mit Termin und allem, was daran besonders ist

    // --- Nachmeldung
    // Nur am Arbeitsplatz: Eine andere Nummer gälte auch in anderen Turnieren, das bleibt beim Hauptrechner.
    bool braeuchteNeueNummer(int turnier, Sonderstart art) const;
    bool meldeNach(int turnier, Sonderstart art, QString *fehler);
    Turnier &ziel(int turnier);                // wo die Nachmeldung steht; kombiniert: das führende
    int freieNummer(int turnier);              // im WDSF-Turnier statt einer unzulässigen; 0 = nicht nötig oder keine frei
    QString nummernsperre(int turnier) const;  // Hinweis, wenn die neue Nummer ein Turnier an einem anderen Rechner träfe
    void setzeNummer(int turnier, int nummer);
    void schliesseNachmeldungAb(int turnier, Sonderstart art); // danach stimmen die Zeilen, geplante Zustände bleiben
    // Turnier, zu dem hier nachgemeldet wurde und dessen Meldung in `ort` steht (kombiniert das führende); -1 = keins.
    int nachgemeldetZu(int ort) const;
    // Gespeicherte Nachmeldung; ohne `auchVorgemerkte` nur, was noch nicht zurückgenommen ist.
    bool zuruecknehmbar(const Checkinzeile &c, bool auchVorgemerkte) const;
    void nimmZurueck(int turnier) { m_ruecknahmen.insert(turnier); }
    bool wirdZurueckgenommen(int turnier) const { return m_ruecknahmen.count(turnier) > 0; }

    // --- Startbuch
    int nachmeldeturnierEsv() const; // erstes nachgemeldetes Turnier mit Erlaubnis der ESV, -1 = keins
    // Übernimmt den Abgleich in den Entwurf und merkt ihn für das Speichern. false = passt nicht.
    bool gleicheMitEsvAb(const std::function<bool(Starter &, const Turnier &)> &uebernimm);
    const std::vector<Startbuchangabe> &angaben() const { return m_angaben; }
    bool erneuereAngaben(); // false: andere Zeilen als bisher
    void trageStartbuchEin(int zeile, const std::string &klasse, int punkte, int platzierungen, const std::string &jetzt);

    // --- Übernehmen
    // Prüft erst vollständig: Ein Fehler hinterlässt weder Nachmeldungen noch teilweise geänderte Anwesenheit.
    bool speichere(const std::string &jetzt, QString *fehler);
    // Nur was sich gegenüber dem geöffneten Stand ändert. Hat inzwischen jemand anders
    // etwas eingetragen, lehnt der Hauptrechner ab, statt es zu überschreiben.
    Checkinbuchung buchung(const std::string &jetzt) const;
    bool sichtbar(const Checkinbuchung &b) const; // steht die Buchung schon im Stand dieses Rechners?
    void nachBuchung(const Checkinbuchung &b);

private:
    struct Startbuchaenderung {
        Startbuchstand vorher, neu; // leere Klasse: kein Eintrag bzw. zurücknehmen
    };
    std::vector<Startbuchaenderung> startbuchaenderungen() const;
    const Meldung *meldung(const Checkinzeile &c) const;
    QString inzwischenGeaendert() const;
    std::set<int> betroffeneTurniere(Checkinbuchung &anderswo) const;
    QString anderswoBearbeitet(const std::set<int> &betroffen) const;
    void trageNachmeldungenEin(Veranstaltung &kandidat, const std::string &jetzt, QStringList &fehler) const;
    void trageAnwesenheitEin(Veranstaltung &kandidat, const std::string &jetzt, QStringList &fehler) const;
    void trageStartbuecherEin(Veranstaltung &kandidat, QStringList &fehler) const;
    void uebernimm(Veranstaltung &&kandidat);
    Sonderstart sonderstart(int turnier) const;

    Veranstaltung &m_v;
    Veranstaltung m_entwurf;
    Checkinbereich m_bereich;
    int m_starter;
    std::vector<Checkinzeile> m_zeilen;
    std::vector<int> m_nachmeldungen;
    std::set<int> m_ruecknahmen;               // Turnierindex einer Nachmeldung, die beim Speichern zurückgenommen wird
    std::map<int, Sonderstart> m_sonderstarts; // Turnierindex → Art der Nachmeldung
    std::map<int, int> m_umnummern;            // Turnierindex → neue Nummer
    std::vector<Startbuchangabe> m_angaben;
    std::vector<Startbuchstand> m_buchBeimOeffnen; // dagegen wird verglichen: m_v ändert sich über das Netz
    Esvabgleich m_ausEsv;
    Sperrpruefung m_bearbeitetVon;
    Einordnung m_einordnen;
};

} // namespace tz
