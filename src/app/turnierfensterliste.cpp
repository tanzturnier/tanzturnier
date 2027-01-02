#include "turnierfensterliste.h"

#include "freiesfenster.h"
#include "netzbetrieb.h"
#include "fenstergroesse.h"
#include "seiten.h"
#include "turnierfenster.h"

#include <QCoreApplication>
#include <QTimer>

#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Turnierfensterliste::Turnierfensterliste(const Fensterzugang &fenster, Wege wege)
    : QObject(fenster.fenster), m_f(fenster), m_wege(std::move(wege)), m_takt(new QTimer(this))
{
    // Turnierfenster und Hauptfenster nach Änderungen abgleichen, entprellt.
    m_takt->setSingleShot(true);
    m_takt->setInterval(250);
    connect(m_takt, &QTimer::timeout, this, &Turnierfensterliste::abgleichen);
}

bool Turnierfensterliste::netzAn() const
{
    const Netzbetrieb *nb = m_f.betrieb();
    return nb && nb->modus() != Netzbetrieb::Modus::Aus;
}

TurnierFenster *Turnierfensterliste::aktives() const { return m_aktives && m_aktives->isVisible() ? m_aktives.data() : nullptr; }

void Turnierfensterliste::stosseAn() { m_takt->start(); }

void Turnierfensterliste::ausHauptfenster()
{
    m_ausHaupt = true;
    m_takt->start();
}

void Turnierfensterliste::nachAenderung()
{
    if (m_quelle)
        m_quellen.insert(m_quelle);
    else
        m_ausHaupt = true;
    m_takt->start();
}

TurnierFenster *Turnierfensterliste::oeffne(int turnier)
{
    if (m_f.nurAnsicht() && !netzAn()) { // Kopie ohne Verbindung: nichts mehr zu führen
        m_f.melde(Texte::tr("Dieser Rechner ist nicht mit dem Hauptrechner verbunden. Netzwerk → Verbindung trennen, dann neu suchen."), 8000);
        return nullptr;
    }
    if (turnier < 0 || turnier >= static_cast<int>(m_f.v.turniere.size()))
        return nullptr;
    const int id = m_f.v.turniere[static_cast<size_t>(turnier)].id;
    TurnierFenster *f = nullptr;
    for (const auto &x : m_fenster)
        if (x && x->turnierId() == id)
            f = x;
    if (!f) {
        f = new TurnierFenster(m_f.kontext, id, m_f.fenster);
        machFrei(f);
        connect(f, &TurnierFenster::geaendert, this, &Turnierfensterliste::aenderungAus);
        connect(f, &TurnierFenster::geschlossen, this, [this](TurnierFenster *g) {
            m_fenster.removeAll(g);
            if (m_aktives == g)
                m_aktives = nullptr;
            m_quellen.remove(g);
            m_wege.listeNeu();
        });
        // Versetzt zum Hauptfenster, damit mehrere Fenster nicht genau übereinander liegen.
        f->move(m_f.fenster->pos() + QPoint(60 + 30 * static_cast<int>(m_fenster.size() % 8), 60 + 30 * static_cast<int>(m_fenster.size() % 8)));
        begrenzeAufBildschirm(f);
        m_fenster.append(f);
        m_wege.listeNeu();
        // R2-DB-3: Jedes Fenster belegt Speicher, geschlossen wird nur von Hand.
        if (const auto offen = alle().size(); offen >= 10)
            m_f.melde(Texte::tr("%1 Turnierfenster sind offen, jedes belegt Speicher. Nicht mehr gebrauchte bitte schließen.").arg(offen), 15000);
    }
    m_aktives = f;
    holeNachVorn(f);
    return f;
}

QList<TurnierFenster *> Turnierfensterliste::alle() const
{
    QList<TurnierFenster *> l;
    for (const auto &f : m_fenster)
        if (f)
            l << f;
    return l;
}

void Turnierfensterliste::schliesse()
{
    const auto offen = alle();
    for (TurnierFenster *f : offen)
        f->close();
    m_fenster.clear();
    m_quellen.clear();
    m_wege.listeNeu();
}

void Turnierfensterliste::aenderungAus(TurnierFenster *f)
{
    m_quelle = f;
    m_f.kontext.geaendert();
    m_quelle = nullptr;
}

void Turnierfensterliste::abgleichen()
{
    m_takt->stop();
    const QSet<TurnierFenster *> quellen = m_quellen;
    const bool ausHaupt = m_ausHaupt;
    m_quellen.clear();
    m_ausHaupt = false;
    m_wege.nebenfensterNachziehen();
    for (TurnierFenster *f : alle()) {
        if (quellen.contains(f))
            continue;
        if (!f->aktualisiere())
            f->close(); // Turnier gelöscht
    }
    // Änderungen aus einem Turnierfenster: die gezeigte Seite des Hauptfensters
    // nachladen – nicht, wenn auch dort gerade bearbeitet wurde (Fokus bleibt).
    if (!quellen.isEmpty() && !ausHaupt && !m_f.zeigtAuswahl())
        m_wege.seiteNeu();
    m_wege.listeNeu();
}

} // namespace tz
