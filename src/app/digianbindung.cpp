#include "digianbindung.h"

#include "anzeigenamen.h"
#include "digiabgabe.h"
#include "kern/ablauf.h"
#include "kern/kombiniert.h"
#include "kern/qsatz.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/zeitplan.h"
#include "netzbetrieb.h"
#include "seiten.h"
#include "server/webserver.h"
#include "systemmeldung.h"

#include <QCoreApplication>
#include <QDateTime>

#include <algorithm>
#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Digianbindung::Digianbindung(const Fensterzugang &fenster, Wege wege) : QObject(fenster.fenster), m_f(fenster), m_wege(std::move(wege))
{
    Webserver &server = *m_f.kontext.server;
    DigiDienst &digi = server.digi();
    digi.pruefeAbgabe = [this](const DigiFreigabe &f, int wr) { return digiAbgabeHindernis(m_f.v, f, wr); };
    connect(&digi, &DigiDienst::bogenAbgesendet, this, &Digianbindung::uebernehmeBogen);
    // Öffnen der Runde für die Wertungsrichter = Startsignal im Zeitplan. Eingereiht: Der
    // Dienst ist sonst noch mitten in der Freigabe.
    connect(&digi, &DigiDienst::rundeFreigegeben, this, &Digianbindung::rundeFreigegeben, Qt::QueuedConnection);
    // Tablet der Turnierleitung: „Läuft jetzt“ und Rücknahme im Zeitplan, mit
    // denselben Prüfungen wie auf der Seite „Zeitplan“.
    server.starteBlock = [this](int id, bool zurueck) { return starteBlock(id, zurueck); };
    digi.darfEntsperren = [this](const DigiBogen &b) { return bogenUnveraendertImModell(m_f.v, b); };
    connect(&digi, &DigiDienst::bogenEntsperrt, this, &Digianbindung::bogenEntsperrt);
    // Ein Wertungsrichter meldet ein Paar, das auf den Bögen fehlt (WDSF 7.21). Eingereiht: Der Dienst
    // beantwortet noch die Anfrage des Geräts.
    connect(&digi, &DigiDienst::paarFehlt, this, &Digianbindung::paarFehlt, Qt::QueuedConnection);
    connect(&digi, &DigiDienst::statusGeaendert, this, &Digianbindung::gleicheSperrenAb);
}

void Digianbindung::uebernehmeBogen(int id, int ri, int wr, int tanz)
{
    const auto *b = m_f.kontext.server->digi().bogen(id, ri, wr, tanz);
    auto *r = gewerteteRunde(m_f.v, id, ri);
    const bool uebernommen = r && b && trageBogenEin(m_f.v, *b);
    m_f.kontext.server->digi().meldeUebernahme(id, ri, wr, uebernommen, tanz); // Protokoll der digitalen Wertung
    if (uebernommen) {
        // Bei Importen ist „läuft“ zunächst nur aus der Runde abgeleitet.
        // Auch nach dem letzten Finalbogen muss die Korrektur möglich bleiben.
        for (auto &t : m_f.v.turniere)
            if (t.id == id)
                t.ablauf.zustand = Ablaufzustand::Laeuft;
        r->eingabe = Eingabeweg::Digital;
        m_f.kontext.geaendert();
        m_f.alleNachziehen();
        m_wege.seiteNeu();
    }
}

void Digianbindung::rundeFreigegeben(int id, int ri, int tanz)
{
    if (!gewerteteRunde(m_f.v, id, ri)
        || !meldeRundenstart(m_f.v, id, ri, tanz, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString()))
        return;
    m_f.kontext.geaendert();
    m_f.alleNachziehen(); // auch das Turnierfenster zeigt „läuft seit“
    m_wege.zeitplanNachziehen();
}

QString Digianbindung::starteBlock(int id, bool zurueck)
{
    if (m_f.nurAnsicht())
        return Texte::tr("Geplant wird am Hauptrechner, dieser Rechner zeigt nur an.");
    const Zeitplanposition *p = findePosition(m_f.v.zeitplan, id);
    if (!p)
        return Texte::tr("Der Block steht nicht mehr im Zeitplan.");
    if (p->art != Positionsart::FreierBlock)
        if (const QString bei = m_f.kontext.turnierBearbeitetVon(p->turnierId); !bei.isEmpty())
            return Texte::tr("Das Turnier wird gerade an Rechner „%1“ bearbeitet. Den Start dort im Turnierfenster melden oder zurücknehmen.").arg(bei);
    const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    if (!zurueck)
        if (const std::string grund = startHindernis(m_f.v, id, jetzt); !grund.empty())
            return kernText(grund);
    if (!(zurueck ? nimmStartZurueck(m_f.v, id) : startePosition(m_f.v, id, jetzt)))
        return Texte::tr("Der Beginn lässt sich nicht mehr ändern.");
    m_f.kontext.geaendert();
    m_f.alleNachziehen();
    m_f.kontext.server->setzeVeranstaltung(m_f.v); // das Tablet lädt gleich nach
    m_wege.zeitplanNachziehen();
    return {};
}

void Digianbindung::bogenEntsperrt(int id, int ri, int wr, int tanz, const QString &begruendung, const QString &wer)
{
    if (!gewerteteRunde(m_f.v, id, ri))
        return;
    nimmBogenHeraus(m_f.v, id, ri, wr, tanz, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(),
                    begruendung.toStdString(), wer.toStdString());
    m_f.kontext.geaendert();
    m_f.alleNachziehen();
    m_wege.seiteNeu();
}

void Digianbindung::paarFehlt(int id, int ri, int wr, int nr)
{
    const Runde *r = gewerteteRunde(m_f.v, id, ri);
    const auto t = std::ranges::find(m_f.v.turniere, id, &Turnier::id);
    if (!r || t == m_f.v.turniere.end())
        return;
    const auto w = std::ranges::find(m_f.v.wertungsrichter, wr, &Wertungsrichter::id);
    const QString wer = w == m_f.v.wertungsrichter.end() ? QString::number(wr) : QString::fromStdString(w->kennung.empty() ? w->name : w->kennung);
    if (const std::string grund = paarFehltHindernis(*t, ri, nr); !grund.empty()) { // inzwischen disqualifiziert oder aufgenommen
        Systemmeldung::information(m_f.fenster, Texte::tr("Paar fehlt auf dem Bogen"), kernText(grund));
        return;
    }
    const std::string raus = paarFehltHinweis(*t, ri, nr);
    if (Systemmeldung::bestaetige(m_f.fenster, Texte::tr("Paar fehlt auf dem Bogen"),
                                  (raus.empty() ? QString() : kernText(raus) + QStringLiteral("\n\n")) +
                                  Texte::tr("Wertungsrichter %1 meldet in %2: Nr. %3 tanzt, steht aber nicht auf dem Bogen.\n\nIn die Runde aufnehmen? Alle Geräte bekommen das "
                                     "Paar, die bisherigen Wertungen bleiben. Schon bestätigte Tänze bestätigen die Wertungsrichter noch einmal.")
                                      .arg(wer, QString::fromStdString(rundenName(*t, ri))).arg(nr),
                                  Texte::tr("Aufnehmen")))
        nimmFehlendesPaarAuf(id, ri, nr, wer);
}

bool Digianbindung::nimmFehlendesPaarAuf(int turnierId, int ri, int nr, const QString &wer)
{
    const auto t = std::ranges::find(m_f.v.turniere, turnierId, &Turnier::id);
    if (t == m_f.v.turniere.end())
        return false;
    if (const std::string grund = paarFehltHindernis(*t, ri, nr); !grund.empty()) {
        Systemmeldung::information(m_f.fenster, Texte::tr("Paar fehlt auf dem Bogen"), kernText(grund));
        return false;
    }
    auto &digi = m_f.kontext.server->digi();
    // Schon abgesendete Bögen gehen zurück an die Geräte: Das Paar ist dort noch nicht gewertet.
    for (int id : effektiveWertungsrichter(*t, t->runden[static_cast<std::size_t>(ri)]))
        digi.entsperreBogen(turnierId, ri, id, Texte::tr("Nr. %1 fehlte auf dem Bogen").arg(nr), wer);
    if (!tz::nimmFehlendesPaarAuf(*t, ri, nr))
        return false;
    unterlagenVeraltet(*t);
    vermerke(*t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Paar",
             satz("%1: Nr. %2 fehlte auf den Bögen und wurde aufgenommen (Meldung von %3).", rundenName(*t, ri), nr, wer.toStdString()));
    m_f.kontext.geaendert();
    digi.setzeVeranstaltung(m_f.v);
    QString fehler;
    if (digi.gibFrei(turnierId, ri, &fehler).isEmpty())
        Systemmeldung::warning(m_f.fenster, Texte::tr("Paar fehlt auf dem Bogen"), fehler);
    m_f.alleNachziehen();
    m_wege.seiteNeu();
    return true;
}

void Digianbindung::sperreBeendete()
{
    DigiDienst &digi = m_f.kontext.server->digi();
    for (const auto &f : digi.freigaben()) {
        const auto &ts = m_f.v.turniere;
        const auto t = std::ranges::find(ts, f.turnierId, &Turnier::id);
        if (t == ts.end() || t->ablauf.schritt != Ablaufschritt::Wertung || t->ablauf.runde != f.rundenIndex)
            digi.sperre(f.turnierId, f.rundenIndex);
    }
}

void Digianbindung::gleicheSperrenAb()
{
    Netzbetrieb *nb = m_f.betrieb();
    if (!nb || nb->modus() != Netzbetrieb::Modus::Hauptrechner || m_f.zeigtAuswahl()) {
        m_sperren.clear();
        return;
    }
    const DigiDienst &d = m_f.kontext.server->digi();
    QSet<int> digital;
    for (const auto &f : d.freigaben())
        digital.insert(f.turnierId);
    for (const Turnier &t : m_f.v.turniere)
        if (d.pinsFrei(t.id))
            digital.insert(t.id);
    const QString halter = QStringLiteral("digi");
    const QSet<int> vorher = std::exchange(m_sperren, digital);
    for (int id : digital - vorher)
        nb->bereichAnfordern(netz::turnierSperrbereich(id), halter);
    for (int id : vorher - digital)
        nb->bereichFreigeben(netz::turnierSperrbereich(id), halter);
}

} // namespace tz
