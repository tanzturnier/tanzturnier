#include "wdsfoffizielle.h"

#include "wdsfimport.h"
#include "wdsfupload.h" // wdsfFehlerNurEintrag

#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"

#include <QPointer>
#include <QSet>

#include <algorithm>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s).trimmed(); }

// „Chairman“ (v1) und „Chairperson“ (v2) sind dieselbe Aufgabe.
QString aufgabenschluessel(const QString &aufgabe)
{
    const QString a = aufgabe.simplified().toLower();
    return a.startsWith(QLatin1String("chair")) ? QStringLiteral("chairperson") : a;
}

// MIN einer Person; ältere Dateien führen sie als Verbands-ID (kern/modell.h).
template <typename P>
int minVon(const P &p)
{
    const int min = qs(p.wdsfId).toInt();
    return min > 0 || p.ausEsv ? min : qMax(0, qs(p.verbandsId).toInt());
}

// Ein Lauf von planeWdsfOffizielle().
class Offiziellenplaner {
public:
    Offiziellenplaner(const Veranstaltung &v, const Turnier &t, const QList<WdsfOffizieller> &gemeldet, WdsfOffiziellenplan &plan)
        : m_v(v), m_t(t), m_gemeldet(gemeldet), m_plan(plan)
    {
        for (const WdsfOffizieller &o : gemeldet)
            if (!o.kennung.isEmpty())
                m_buchstaben.insert(o.kennung.toUpper(), o.name);
    }
    void plane(const WdsfWettbewerb &w, const QDate &heute);

private:
    struct Person { // eine Aufgabe im Turnier
        QString aufgabe, name;
        int min = 0;
        QString buchstabe;
        int wertungsrichterId = 0, funktionaerId = 0; // eins von beiden
        bool richter() const { return wertungsrichterId > 0; }
        QString wer() const { return (richter() && !buchstabe.isEmpty() ? buchstabe + QLatin1Char(' ') : QString()) + name; }
    };
    std::vector<int> wertungsgericht() const;
    void nimmFunktionaer(int id, const QString &aufgabe);
    void nimm(const Person &p);
    const WdsfOffizieller *beiDerWdsf(const Person &p) const;
    bool gemerkt(const Person &p, const WdsfOffizieller &o) const;
    QString buchstabenmangel(const Person &p) const;
    void nenneHinweise(const std::vector<int> &richter, const WdsfWettbewerb &w, const QDate &heute);

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const QList<WdsfOffizieller> &m_gemeldet;
    WdsfOffiziellenplan &m_plan;
    QSet<int> m_getroffen; // Kennungen der WDSF, die einer Person des Turniers gehören
    QHash<QString, QString> m_buchstaben; // vergeben: Buchstabe → Name
};

void Offiziellenplaner::plane(const WdsfWettbewerb &w, const QDate &heute)
{
    const std::vector<int> richter = wertungsgericht();
    for (int id : richter)
        if (const auto x = std::ranges::find(m_v.wertungsrichter, id, &Wertungsrichter::id); x != m_v.wertungsrichter.end())
            nimm({QStringLiteral("Adjudicator"), qs(x->name), minVon(*x), qs(x->kennung).toUpper(), id, 0});
    nimmFunktionaer(m_t.rollen.chairmanId, QStringLiteral("Chairperson"));
    for (int id : m_t.rollen.protokollIds)
        nimmFunktionaer(id, QStringLiteral("Scrutiny"));
    for (int id : m_t.rollen.musikIds)
        nimmFunktionaer(id, QStringLiteral("DJ"));
    nenneHinweise(richter, w, heute);
}

// Wertungsgericht, dazu wer in einer Runde als Ersatz gewertet hat.
std::vector<int> Offiziellenplaner::wertungsgericht() const
{
    std::vector<int> richter = m_t.wertungsrichterIds;
    for (const Runde &r : m_t.runden)
        for (int id : effektiveWertungsrichter(m_t, r))
            if (std::ranges::find(richter, id) == richter.end())
                richter.push_back(id);
    for (const Gerichtswechsel &w : m_t.ablauf.gerichtswechsel) // mitten in der Runde ausgefallen und gestrichen: hatte gewertet
        if (w.gestrichen.runde >= 0 && std::ranges::find(richter, w.altId) == richter.end())
            richter.push_back(w.altId);
    return richter;
}

void Offiziellenplaner::nimmFunktionaer(int id, const QString &aufgabe)
{
    if (const auto x = std::ranges::find(m_v.funktionaere, id, &Funktionaer::id); id > 0 && x != m_v.funktionaere.end())
        nimm({aufgabe, qs(x->name), minVon(*x), {}, 0, id});
}

void Offiziellenplaner::nimm(const Person &p)
{
    if (const WdsfOffizieller *da = beiDerWdsf(p)) {
        m_getroffen.insert(da->id);
        m_plan.kennungen.push_back({da->id, p.wertungsrichterId, p.funktionaerId});
        m_plan.vorhanden << QStringLiteral("%1 (%2)").arg(p.wer(), da->aufgabe);
        if (p.richter() && da->kennung.toUpper() != p.buchstabe)
            m_plan.hinweise << WdsfOffiziellenmelder::tr("%1: Bei der WDSF steht der Buchstabe „%2“. Er bleibt dort, wie er ist.").arg(p.wer(), da->kennung);
        return;
    }
    const QString mangel = p.min <= 0 ? WdsfOffiziellenmelder::tr("Die WDSF-ID (MIN) fehlt.") : p.richter() ? buchstabenmangel(p) : QString();
    if (!mangel.isEmpty()) {
        m_plan.nichtGesendet << QStringLiteral("%1 (%2): %3").arg(p.wer(), p.aufgabe, mangel);
        return;
    }
    if (p.richter())
        m_buchstaben.insert(p.buchstabe, p.name);
    WdsfOffiziellenplan::Schritt s;
    s.eintrag = {m_plan.wettbewerb, p.min, p.aufgabe, p.richter() ? p.buchstabe : QString()};
    s.wertungsrichterId = p.wertungsrichterId;
    s.funktionaerId = p.funktionaerId;
    s.zeile = QStringLiteral("%1 (%2, MIN %3)").arg(p.wer(), p.aufgabe).arg(p.min);
    m_plan.schritte << s;
}

const WdsfOffizieller *Offiziellenplaner::beiDerWdsf(const Person &p) const
{
    for (const WdsfOffizieller &o : m_gemeldet)
        if (aufgabenschluessel(o.aufgabe) == aufgabenschluessel(p.aufgabe) && !m_getroffen.contains(o.id) && ((p.min > 0 && o.min == p.min) || gemerkt(p, o)))
            return &o;
    return nullptr;
}

// Ohne MIN bleibt die Kennung vom letzten Abruf.
bool Offiziellenplaner::gemerkt(const Person &p, const WdsfOffizieller &o) const
{
    return m_t.wdsfZuordnung.wettbewerb == m_plan.wettbewerb && (p.min <= 0 || o.min <= 0)
           && std::ranges::any_of(m_t.wdsfZuordnung.offizielle, [&](const WdsfOffizielleneintrag &e) {
                  return e.id == o.id && (p.richter() ? e.wertungsrichterId == p.wertungsrichterId : e.funktionaerId == p.funktionaerId);
              });
}

// Warum der Buchstabe eines Wertungsrichters nicht geht; leer = er geht.
QString Offiziellenplaner::buchstabenmangel(const Person &p) const
{
    if (p.buchstabe.isEmpty())
        return WdsfOffiziellenmelder::tr("Der Buchstabe fehlt.");
    if (p.buchstabe.size() > 2)
        return WdsfOffiziellenmelder::tr("Die WDSF nimmt höchstens zwei Zeichen als Buchstaben an.");
    if (m_buchstaben.contains(p.buchstabe))
        return WdsfOffiziellenmelder::tr("Der Buchstabe ist im Wettbewerb schon vergeben (%1).").arg(m_buchstaben.value(p.buchstabe));
    return {};
}

void Offiziellenplaner::nenneHinweise(const std::vector<int> &richter, const WdsfWettbewerb &w, const QDate &heute)
{
    if (richter.empty())
        m_plan.hinweise << WdsfOffiziellenmelder::tr("Dem Turnier ist noch kein Wertungsgericht zugeteilt.");
    if (m_t.rollen.chairmanId <= 0)
        m_plan.hinweise << WdsfOffiziellenmelder::tr("Dem Turnier ist noch keine Chairperson zugeteilt.");
    QStringList nurDort;
    for (const WdsfOffizieller &o : m_gemeldet)
        if (!m_getroffen.contains(o.id))
            nurDort << QStringLiteral("%1 (%2)").arg((o.kennung + QLatin1Char(' ') + o.name).trimmed(), o.aufgabe);
    if (!nurDort.isEmpty())
        m_plan.hinweise << WdsfOffiziellenmelder::tr("Nur bei der WDSF, nicht im Turnier: %1. Das Programm entfernt dort niemanden.").arg(nurDort.join(QStringLiteral(", ")));
    const QDate tag = w.datum.isValid() ? w.datum : QDate::fromString(qs(m_t.datum).left(10), Qt::ISODate);
    if (m_gemeldet.isEmpty() && tag.isValid() && heute.addDays(1) < tag)
        m_plan.hinweise << WdsfOffiziellenmelder::tr("Die WDSF nennt noch keine Offiziellen. Bei geheimer Nominierung zeigt sie sie erst einen Tag vor dem Turnier; "
                                                   "dann könnten hier Personen doppelt gemeldet werden.");
}

} // namespace

WdsfOffiziellenplan planeWdsfOffizielle(const Veranstaltung &v, const Turnier &t, const WdsfWettbewerb &w,
                                        const QList<WdsfOffizieller> &gemeldet, const QDate &heute)
{
    WdsfOffiziellenplan plan;
    plan.wettbewerb = wdsfWettbewerbsnummer(t);
    if (istTestveranstaltung(v)) // docs/testmodus.md: Üben ändert nichts beim Verband
        plan.hindernisse << WdsfOffiziellenmelder::tr("Testveranstaltung: Es wird nichts an die WDSF gesendet.");
    if (verbandDesTurniers(t) == Verband::TAF) {
        plan.hindernisse << WdsfOffiziellenmelder::tr("TAF-Turnier: Es wird nicht an die WDSF gesendet.");
        return plan;
    }
    if (plan.wettbewerb <= 0) {
        plan.hindernisse << WdsfOffiziellenmelder::tr("Das Turnier hat keine WDSF-Nummer. Sie steht in den Turnierdaten.");
        return plan;
    }
    const QString status = w.status.simplified().toLower();
    if (status == QLatin1String("closed") || status.startsWith(QLatin1String("cancel")))
        plan.hindernisse << WdsfOffiziellenmelder::tr("Der Wettbewerb ist bei der WDSF abgeschlossen oder abgesagt (%1). Er lässt sich nicht mehr ändern.").arg(w.status);

    Offiziellenplaner(v, t, gemeldet, plan).plane(w, heute);
    return plan;
}

void uebernimmWdsfKennungen(Turnier &t, int wettbewerb, const std::vector<WdsfOffizielleneintrag> &kennungen)
{
    if (wettbewerb <= 0 || kennungen.empty())
        return;
    if (t.wdsfZuordnung.wettbewerb != wettbewerb) {
        t.wdsfZuordnung = {wettbewerb, {}};
        for (Meldung &m : t.meldungen)
            m.wdsfTeilnehmer = 0;
    }
    std::vector<WdsfOffizielleneintrag> neu = kennungen;
    for (const WdsfOffizielleneintrag &alt : t.wdsfZuordnung.offizielle)
        if (std::ranges::none_of(kennungen, [&](const WdsfOffizielleneintrag &e) {
                return e.id == alt.id || (alt.wertungsrichterId && e.wertungsrichterId == alt.wertungsrichterId);
            }))
            neu.push_back(alt);
    t.wdsfZuordnung.offizielle = std::move(neu);
}

// --- Senden --------------------------------------------------------------------

WdsfOffiziellenmelder::WdsfOffiziellenmelder(WdsfClient &client, QObject *eltern) : QObject(eltern), m_client(client) {}

void WdsfOffiziellenmelder::starte(const WdsfOffiziellenplan &plan)
{
    if (m_laeuft)
        return;
    m_plan = plan;
    m_ergebnis = {};
    m_stelle = 0;
    m_stopp = false;
    m_laeuft = true;
    if (!plan.moeglich()) {
        m_plan.schritte.clear();
        QMetaObject::invokeMethod(this, [this] { beende(tr("Es gibt nichts zu senden.")); }, Qt::QueuedConnection);
        return;
    }
    emit fortschritt(0, static_cast<int>(m_plan.schritte.size()));
    naechster();
}

void WdsfOffiziellenmelder::abbrechen()
{
    m_stopp = true;
}

void WdsfOffiziellenmelder::naechster()
{
    if (m_stelle >= m_plan.schritte.size())
        return beende({});
    if (m_stopp)
        return beende(tr("Auf Wunsch abgebrochen."));
    const QPointer<WdsfOffiziellenmelder> ich(this);
    m_client.meldeOffiziellen(m_plan.schritte.at(m_stelle).eintrag, [ich, this](const WdsfErgebnis<int> &e) {
        if (!ich)
            return;
        const WdsfOffiziellenplan::Schritt &s = m_plan.schritte.at(m_stelle);
        if (e.ok()) {
            ++m_ergebnis.gesendet;
            m_ergebnis.kennungen.push_back({e.wert, s.wertungsrichterId, s.funktionaerId});
        } else {
            if (!wdsfFehlerNurEintrag(e.fehler))
                return beende(e.fehler.text);
            m_ergebnis.fehler << QStringLiteral("%1 – %2").arg(s.zeile, e.fehler.text);
        }
        ++m_stelle;
        emit fortschritt(static_cast<int>(m_stelle), static_cast<int>(m_plan.schritte.size()));
        if (ich)
            naechster();
    });
}

void WdsfOffiziellenmelder::beende(const QString &abbruch)
{
    m_laeuft = false;
    m_ergebnis.abbruch = abbruch;
    m_ergebnis.offen = static_cast<int>(m_plan.schritte.size() - m_stelle);
    emit fertig(m_ergebnis);
}

} // namespace tz
