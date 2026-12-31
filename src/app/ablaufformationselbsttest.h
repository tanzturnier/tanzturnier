// Ganze Turnierabläufe mit Formationen und absoluter Wertung (WDSF AJS): Bedienung und Lesen, was ablaufwerkzeugselbsttest.h
// dafür nicht kennt. Dort steht auch, wie verglichen wird. Anders als im Einzel heißt hier:
//   - Feld::Heats   Startfolge der Vorträge, „VO: 14 | 11 | 12“
//   - Feld::Summen  Punkte, „11=35,625“; wer zurückgezogen oder disqualifiziert ist, hat keine
// Jede Liste und der Turnierbericht werden deutsch und englisch gelesen.
#pragma once

#include "ablaufwdsfwerkzeugselbsttest.h"

namespace tz {
class AjsRundenDialog;
}

namespace tz::ablauf {

struct Leser;

// Werte einer AJS-Runde, in Hundertsteln. Jeder in `gruppen[0]` wertet TQ und MM, jeder in `gruppen[1]` TS und CP.
struct Wertungsbogen {
    QStringList gruppen;                // „A C E G I“, „B D F H J“
    QMap<int, QList<int>> note;         // Startnummer → TQ, MM, TS, CP; so werten alle …
    QMap<QString, int> anders = {};     // … außer hier: „I 11 TQ“ → 700
    int gruppe(const QString &wr) const { return gruppen.value(0).split(u' ').contains(wr) ? 0 : 1; }
    int wert(const QString &wr, int nr, int k) const; // k: 0 oder 1, erster oder zweiter Wert des Zettels
};

class Formationsbuehne : public Buehne {
public:
    using Buehne::Buehne;
    // Menü „Kennwort der Chairperson …“; danach beantwortet papier() die Frage danach und zählt sie.
    void setzeKennwort(const QString &kennwort);
    int kennwortFragen = 0;
    // Dialog „Aufstellungen …“: für jedes Team alle Aktiven ankreuzen.
    void stelleAuf();
    // „Festlegung“ der AJS-Runde: Toleranz (Hundertstel) und Gruppen; ohne Gruppen bleiben sie.
    void legeFest(int toleranz, const QStringList &gruppen = {});
    void erfassen(const std::function<void(AjsRundenDialog *)> &mit); // „Wertungen erfassen …“, danach „Übernehmen“
    void papier(const QString &wr, const Wertungsbogen &w); // Erfassung im Dialog, in der Folge des Zettels
    void digi(const QString &wr, const Wertungsbogen &w);
    // „Rückzug / Disqualifikation …“ im Ergebnis des AJS-Dialogs. art: Anfang der Auswahl; grund leer: danach wird nicht gefragt.
    void rueckzug(int nr, const QString &art, const QString &grund = {});
    // „Weiter“ nach einer Auswahlrunde: Ergebnis im AJS-Dialog, „Folgerunde anlegen …“, `gleichstand`: Knopf der Rückfrage.
    // Liefert die Knöpfe der Rückfrage.
    QStringList folgerunde(const QString &was, const QString &gleichstand = {}, const QStringList &erwarteteFragen = {});
    QStringList angebot; // Knöpfe des AJS-Dialogs vor der letzten Folgerunde

    QList<Ausgabe> lies(int runde) override;
    QString startfolge(int runde); // wie gedruckt, Form von Feld::Heats
    // Jeder einzelne Wert in „Einzelwertungen AJS“ (deutsch, englisch) und nach dem Melden bei der WDSF wie auf den Zetteln.
    // teams: wer getanzt hat; gestrichen: Werte außerhalb der Toleranz, „I 11 TQ, J 14 TS“.
    void pruefeWerte(int runde, const Wertungsbogen &w, const QString &teams, const QString &gericht, const QString &gestrichen);
    // Saalmonitor, Webseite und Feed nennen keine einzelne Wertung; in der offenen Runde stehen die Teams nach Nummern.
    void pruefeOeffentlich(int offeneRunde = -1);

private:
    void nurAusgeschiedene(Leser &s, int runde) const;
    QList<Ausgabe> liesTurnierfenster(int runde);
    QList<Ausgabe> liesListen(int runde, bool englisch) const;
    Ausgabe liesTurnierbericht(int runde, bool englisch) const;
    QList<Ausgabe> liesTurniertablet(int runde);
    QList<Ausgabe> liesSeitenUndFeed(int runde) const;
    QString m_kennwort;
};

// Ein Team mit acht Paaren im Bestand der WDSF; seine Kennung wie bei WdsfGegenstelle::paar().
void wdsfTeam(WdsfGegenstelle &w, int wettbewerb, int startnummer);

} // namespace tz::ablauf
