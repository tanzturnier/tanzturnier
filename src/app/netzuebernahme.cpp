#include "netzuebernahme.h"

#include "anzeigenamen.h"
#include "esv/esvimport.h"
#include "kern/stammdaten.h"
#include "netz/protokoll.h"
#include "netzabgleich.h"
#include "netzbetrieb.h"
#include "pruefliste.h"
#include "seiten.h"
#include "server/webserver.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QSet>

#include <algorithm>
#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

// Turniere, die ein anderer Rechner hält. Kennung, nicht Name (Namen sind nicht eindeutig).
QSet<int> gehaltenVonAnderen(const Netzbetrieb *nb, const QString &eigeneKennung)
{
    QSet<int> l;
    if (nb)
        for (const netz::Sperre &s : nb->sperren())
            if (s.turnier > 0 && s.inhaber != eigeneKennung)
                l.insert(s.turnier);
    return l;
}

void beauftrage(Netzbetrieb &nb, const QString &bereich, const QList<Teameingabe> &teams)
{
    // Arbeitsplatz: normaler Auftragsweg, wie eine Eingabe auf der Seite.
    if (const auto id = netz::turnierAusBereich(bereich)) {
        for (const Teameingabe &x : teams)
            nb.teamGeaendert(*id, x.team.id, x.aenderung);
        nb.turnierBearbeitet(*id);
    } else {
        nb.kopfBearbeitet(bereich);
    }
}

} // namespace

Netzuebernahme::Netzuebernahme(const Fensterzugang &fenster, Wege wege) : m_f(fenster), m_wege(std::move(wege)) {}

Netzbetrieb *Netzuebernahme::betrieb() const
{
    Netzbetrieb *nb = m_f.betrieb();
    return nb && nb->modus() != Netzbetrieb::Modus::Aus ? nb : nullptr;
}

bool Netzuebernahme::turnier(const Turnier &t, const QString &von)
{
    if (m_f.nurAnsicht() || m_f.zeigtAuswahl())
        return false;
    auto it = std::ranges::find(m_f.v.turniere, t.id, &Turnier::id);
    if (it == m_f.v.turniere.end()) {
        m_f.melde(Texte::tr("Turnier-Änderung von „%1“ nicht übernommen: Turnier gibt es nicht mehr.").arg(von),
                                 10000);
        return false;
    }
    m_f.kontext.server->digi().pruefeHandaenderungen(m_f.v, anmeldename()); // eigene Eingaben aus dem laufenden Takt
    // Drüben fallen erfasste Wertungen weg: vorher sichern, wie beim Ersetzen von Runden und beim Herausnehmen eines Starters hier (R13).
    if (QString f; verliertWertungen(*it, t) && m_f.kontext.kannSichern() && !m_f.kontext.sichereVorErsetzen(&f))
        m_f.melde(Texte::tr("Sicherung fehlgeschlagen: %1").arg(f), 20000);
    const auto vorher = it->ablauf;
    esv::ersetzeTurnier(m_f.v, t);
    m_f.kontext.server->digi().pruefeHandaenderungen(m_f.v, QStringLiteral("Rechner „%1“").arg(von)); // Protokoll: geändert hat es der andere
    m_wege.zeigeTurnierNeu(t.id);
    m_wege.bearbeitetAusNetz();
    // Wie Kontext::rundeAbgeschlossen am eigenen Fenster: nächste Runde, Ergebnis oder Abschluss.
    if (rundeBeendet(vorher, t.ablauf))
        m_f.kontext.rundeAbgeschlossen(t.id);
    m_f.speichereSofort();
    m_f.melde(Texte::tr("%1: Änderung von „%2“ übernommen")
                                 .arg(sperrbereichName(m_f.v, netz::turnierSperrbereich(t.id)), von),
                             6000);
    return true;
}

QString Netzuebernahme::turnierlisteHalten()
{
    Netzbetrieb *nb = betrieb();
    if (!nb)
        return {};
    if (m_f.nurAnsicht()) // Arbeitsplatz: Antwort käme verzögert – nur mit schon gehaltener Turnierliste
        return nb->haeltBereich(kSperreTurniere)
                   ? QString()
                   : Texte::tr("Turniere anlegen oder löschen geht am Arbeitsplatz nur auf der Seite „Turniere“ (dort zuerst "
                        "in die Liste klicken).");
    nb->bereichAnfordern(kSperreTurniere, QStringLiteral("aktion"));
    if (nb->haeltBereich(kSperreTurniere))
        return {};
    nb->bereichFreigeben(kSperreTurniere, QStringLiteral("aktion"));
    const QString bei = nb->bereichBei(kSperreTurniere);
    return bei.isEmpty() ? Texte::tr("Die Turnierliste kann gerade nicht bearbeitet werden.")
                         : Texte::tr("Die Turnierliste wird gerade an Rechner „%1“ bearbeitet.").arg(bei);
}

void Netzuebernahme::turnierlisteLoslassen()
{
    if (Netzbetrieb *nb = betrieb(); nb && !m_f.nurAnsicht())
        nb->bereichFreigeben(kSperreTurniere, QStringLiteral("aktion"));
}

QString Netzuebernahme::vorbereitungHalten()
{
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty())
        return grund;
    Netzbetrieb *nb = betrieb();
    if (!nb)
        return {};
    nb->bereichAnfordern(kSperreFlaechen, QStringLiteral("aktion"));
    if (nb->haeltBereich(kSperreFlaechen))
        return {};
    const QString bei = nb->bereichBei(kSperreFlaechen);
    vorbereitungLoslassen();
    return bei.isEmpty() ? Texte::tr("Die Flächen können gerade nicht bearbeitet werden.") : Texte::tr("Die Flächen werden gerade an Rechner „%1“ bearbeitet.").arg(bei);
}

void Netzuebernahme::vorbereitungLoslassen()
{
    if (Netzbetrieb *nb = betrieb(); nb && !m_f.nurAnsicht())
        nb->bereichFreigeben(kSperreFlaechen, QStringLiteral("aktion"));
    turnierlisteLoslassen();
}

bool Netzuebernahme::kopfteil(const QString &bereich, const QJsonObject &teil, const QString &von,
                                      const QString &vonKennung, QString *fehler)
{
    if (m_f.nurAnsicht() || m_f.zeigtAuswahl()) {
        if (fehler)
            *fehler = Texte::tr("Keine Veranstaltung zum Bearbeiten geöffnet.");
        return false;
    }
    const QSet<int> gesperrt = gehaltenVonAnderen(betrieb(), vonKennung); // behalten ihre Fläche
    QString f;
    const auto zeigeWieder = m_wege.merkeSeite();
    if (!wendeKopfteilAn(m_f.v, bereich, teil, gesperrt, &f)) {
        m_f.melde(Texte::tr("Änderung von „%1“ nicht übernommen: %2").arg(von, f), 10000);
        if (fehler)
            *fehler = f;
        return false;
    }
    // Ansicht nachziehen wie nach dem Bearbeiten der Turnierliste.
    zeigeWieder();
    m_f.kontext.geaendert(); // verteilt den Kopf an alle Arbeitsplätze
    m_f.speichereSofort();
    m_f.melde(Texte::tr("%1: Änderung von „%2“ übernommen").arg(sperrbereichName(m_f.v, bereich), von),
                             6000);
    return true;
}

bool Netzuebernahme::gesicherteEingabe(const GesicherteEingabe &e, QString *fehler)
{
    auto fehlschlag = [fehler](const QString &t) {
        if (fehler)
            *fehler = t;
        return false;
    };
    if (m_f.zeigtAuswahl())
        return fehlschlag(Texte::tr("Keine Veranstaltung geöffnet."));
    Netzbetrieb *nb = betrieb();
    if (nb && !nb->haeltBereich(e.bereich))
        return fehlschlag(Texte::tr("%1 ist für diesen Rechner nicht (mehr) freigegeben.").arg(sperrbereichName(m_f.v, e.bereich)));
    if (m_f.nurAnsicht() && (!nb || nb->modus() != Netzbetrieb::Modus::Arbeitsplatz))
        return fehlschlag(m_wege.nurAnsichtText());
    const QSet<int> gesperrt = nb ? gehaltenVonAnderen(nb, nb->einstellungen().rechnerKennung) : QSet<int>();
    Veranstaltung neu = m_f.v;
    QString f;
    if (!wendeGesicherteEingabeAn(neu, e, gesperrt, &f))
        return fehlschlag(f);
    QList<Teameingabe> teams = teamsAus(e.starter);
    for (Teameingabe &x : teams) // verglichen wurde mit dem Stand von jetzt, nicht mit dem von damals
        if (const Starter *s = findeStarter(m_f.v, x.team.id); s && x.aenderung.startende)
            x.aenderung.vorher = {aufgestellte(*s)};
    const auto zeigeWieder = m_wege.merkeSeite();
    m_f.v = std::move(neu);
    zeigeWieder();
    m_wege.abgleichen(); // offene Turnierfenster nachziehen
    if (m_f.nurAnsicht()) {
        beauftrage(*nb, e.bereich, teams);
        m_wege.titelNachziehen();
    } else {
        m_f.kontext.geaendert(); // Hauptrechner: verteilt den Stand
        if (!m_wege.speichere(&f))
            return fehlschlag(Texte::tr("Übernommen, aber nicht gespeichert: %1").arg(f));
    }
    m_f.melde(Texte::tr("%1: gesicherte Eingabe übernommen").arg(sperrbereichName(m_f.v, e.bereich)), 6000);
    return true;
}

void Netzuebernahme::starter(const Starter &s)
{
    if (!m_f.nurAnsicht() && !m_f.zeigtAuswahl() && !findeStarter(m_f.v, s.id))
        m_f.v.starter.push_back(s); // gespeichert und verteilt mit dem Turnier
}

QStringList Netzuebernahme::team(const Starter &team, const Teamaenderung &a)
{
    if (m_f.zeigtAuswahl())
        return {};
    QStringList offen;
    for (const std::string &x : uebernimmTeamaenderung(m_f.v, team, a))
        offen << QString::fromStdString(x);
    m_wege.abgleichAnstossen();
    if (!m_f.nurAnsicht()) {
        m_f.kontext.geaendert(); // verteilt
        m_f.speichereSofort();
    }
    return offen;
}

void Netzuebernahme::laufendes(const Turnier &t, const QList<Starter> &neueStarter)
{
    const auto it = std::ranges::find(m_f.v.turniere, t.id, &Turnier::id);
    if (!m_f.nurAnsicht() || it == m_f.v.turniere.end())
        return;
    for (const Starter &s : neueStarter)
        if (!findeStarter(m_f.v, s.id))
            m_f.v.starter.push_back(s);
    *it = t;
    m_wege.abgleichAnstossen();
    m_wege.leisteNachziehen();
}

} // namespace tz
