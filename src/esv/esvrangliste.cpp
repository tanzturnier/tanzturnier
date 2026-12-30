#include "esv/esvrangliste.h"

#include "esv/esvimport.h"
#include "esv/zuordnung.h"
#include "kern/ablauf.h"
#include "kern/doppelstart.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"

#include <QCoreApplication>

#include <algorithm>

namespace tz {

namespace {
struct L {
    Q_DECLARE_TR_FUNCTIONS(tz::EsvRangliste)
};
int sterneVon(const Meldung &m) { return m.gesetztFuerRunde >= 3 ? 2 : m.gesetztFuerRunde == 2 ? 1 : 0; }
} // namespace

QString esvRanglisteZumTurnier(const Turnier &t, const Regelwerk &regeln, QString *grund)
{
    const auto nein = [grund](const QString &g) {
        if (grund)
            *grund = g;
        return QString();
    };
    const Sternchenregeln &s = regeln.regeln.sternchen;
    if (verbandDesTurniers(t) != Verband::DTV)
        return nein(L::tr("Sterne nach der DTV-Rangliste gibt es nur bei Turnieren des DTV."));
    if (!s.vorhanden || std::find(s.formen.begin(), s.formen.end(), t.turnierform) == s.formen.end())
        return nein(L::tr("Sterne gibt es nur bei Deutschen Meisterschaften und Ranglistenturnieren (TSO F I 4.2.4 und 4.4.4)."));
    if (!t.wdsfNummer.empty() && t.turnierform == "RLT")
        return nein(L::tr("Dieses Ranglistenturnier ist zugleich ein Turnier der WDSF: Dafür sieht die TSO keine Sterne vor (F I 4.4.4.1)."));
    if (!t.esvRanglistenId.empty())
        return QString::fromStdString(t.esvRanglistenId);
    QString gruppe = esv::startgruppe(startgruppeKurz(t.startgruppe));
    for (const char *k : {"U21", "MCI", "MCII", "G55", "Ls66"}) // ausgeschrieben, wie der Import sie einträgt
        if (gruppe.isEmpty() && esvStartgruppeLang(QLatin1String(k)) == QString::fromStdString(t.startgruppe))
            gruppe = QLatin1String(k);
    const QString art = t.turnierart == "Standard" ? QStringLiteral("Std") : t.turnierart == "Latein" ? QStringLiteral("Lat") : QString();
    if (gruppe.isEmpty() || art.isEmpty() || esvWettbewerbsartSchluessel(t) != QLatin1String("Einzel"))
        return nein(L::tr("Zu diesem Turnier nennt die ESV keine Rangliste."));
    return gruppe + QLatin1Char('-') + art;
}

EsvSternvorschlag esvSternvorschlag(const Veranstaltung &v, const Turnier &t, const EsvRangliste &liste, const Regelwerk &regeln)
{
    EsvSternvorschlag e;
    for (const Meldung &m : t.meldungen)
        e.paare += startet(m);
    if (const Sternchenregeln::Zeile *z = sternchenzeile(e.paare, regeln)) {
        e.einStern = z->einStern;
        e.zweiSterne = z->zweiSterne;
    }
    QList<EsvRanglistenplatz> plaetze = liste.starter;
    std::stable_sort(plaetze.begin(), plaetze.end(), [](const EsvRanglistenplatz &a, const EsvRanglistenplatz &b) { return a.rang < b.rang; });
    for (const EsvRanglistenplatz &p : std::as_const(plaetze)) {
        EsvSternzeile z;
        z.rang = p.rang;
        z.rangDm = p.rangDm;
        z.punkte = p.punkte;
        z.club = p.club.name;
        QStringList namen;
        for (const EsvPerson &x : p.personen)
            namen << (x.vorname + QLatin1Char(' ') + x.nachname).trimmed();
        z.name = namen.join(QStringLiteral(" / "));
        EsvStarter es;
        es.id = p.starter;
        es.personen = p.personen;
        for (const Meldung &m : t.meldungen) {
            const Starter *s = findeStarter(v, m.starterId);
            if (!s || !istDerselbeStarter(*s, es))
                continue;
            z.starterId = s->id;
            z.startnummer = m.startnummer;
            z.startet = startet(m);
            z.sterne = sterneVon(m);
            e.inRangliste += z.startet;
            break;
        }
        e.zeilen.push_back(z);
    }
    // Der Reihe nach unter den Startenden: erst zwei Sterne, dann einer. Wer an einer Grenze denselben Rang teilt, bekommt
    // einen Stern (4.2.4.3): an der oberen Grenze alle Geteilten, an der unteren zusätzlich zur Zahl der Tabelle.
    QList<int> feld;
    for (int i = 0; i < e.zeilen.size(); ++i)
        if (e.zeilen[i].startet && e.zeilen[i].rang > 0)
            feld << i;
    const int zwei = std::min<int>(e.zweiSterne, static_cast<int>(feld.size()));
    const int alle = std::min<int>(e.zweiSterne + e.einStern, static_cast<int>(feld.size()));
    const auto rang = [&](int k) { return e.zeilen[feld[k]].rang; };
    const auto grenzeGeteilt = [&](int k) { return k > 0 && k < feld.size() && rang(k - 1) == rang(k); };
    e.geteilt = grenzeGeteilt(zwei) || grenzeGeteilt(alle);
    for (int k = 0; k < feld.size(); ++k) {
        const bool drin = k < alle || (grenzeGeteilt(alle) && rang(k) == rang(alle));
        const bool oben = k < zwei && !(grenzeGeteilt(zwei) && rang(k) == rang(zwei));
        e.zeilen[feld[k]].vorschlag = oben ? 2 : drin ? 1 : 0;
    }
    return e;
}

int uebernimmEsvSterne(Turnier &t, const QHash<int, int> &sterne, const EsvRangliste &liste, const std::string &jetzt)
{
    if (!t.runden.empty())
        return 0;
    int geaendert = 0, eins = 0, zwei = 0;
    for (Meldung &m : t.meldungen) {
        const int neu = startet(m) ? sterne.value(m.starterId) : 0;
        eins += neu == 1;
        zwei += neu == 2;
        const int runde = neu > 0 ? neu + 1 : 0;
        geaendert += m.gesetztFuerRunde != runde;
        m.gesetztFuerRunde = runde;
    }
    if (geaendert > 0)
        vermerke(t, jetzt, "Sternchenpaare",
                 satz("Sterne nach der DTV-Rangliste %1 vom %2 vergeben. Paare mit einem Stern: %3, mit zwei Sternen: %4.", liste.id.toStdString(),
                      liste.stand.toString(QStringLiteral("dd.MM.yyyy")).toStdString(), eins, zwei));
    return geaendert;
}

} // namespace tz
