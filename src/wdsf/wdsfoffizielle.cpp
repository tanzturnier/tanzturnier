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

    const bool zuordnungPasst = t.wdsfZuordnung.wettbewerb == plan.wettbewerb;
    QSet<int> getroffen; // Kennungen der WDSF, die einer Person des Turniers gehören
    QHash<QString, QString> buchstaben; // vergeben: Buchstabe → Name
    for (const WdsfOffizieller &o : gemeldet)
        if (!o.kennung.isEmpty())
            buchstaben.insert(o.kennung.toUpper(), o.name);

    const auto nimm = [&](const QString &aufgabe, const QString &name, int min, const QString &buchstabe, int wrId, int funkId) {
        const bool richter = wrId > 0;
        const QString wer = (richter && !buchstabe.isEmpty() ? buchstabe + QLatin1Char(' ') : QString()) + name;
        const WdsfOffizieller *da = nullptr;
        for (const WdsfOffizieller &o : gemeldet) {
            if (aufgabenschluessel(o.aufgabe) != aufgabenschluessel(aufgabe) || getroffen.contains(o.id))
                continue;
            // Ohne MIN bleibt die Kennung vom letzten Abruf.
            const bool gemerkt = zuordnungPasst && (min <= 0 || o.min <= 0)
                                 && std::ranges::any_of(t.wdsfZuordnung.offizielle, [&](const WdsfOffizielleneintrag &e) {
                                        return e.id == o.id && (richter ? e.wertungsrichterId == wrId : e.funktionaerId == funkId);
                                    });
            if ((min > 0 && o.min == min) || gemerkt) {
                da = &o;
                break;
            }
        }
        if (da) {
            getroffen.insert(da->id);
            plan.kennungen.push_back({da->id, wrId, funkId});
            plan.vorhanden << QStringLiteral("%1 (%2)").arg(wer, da->aufgabe);
            if (richter && da->kennung.toUpper() != buchstabe)
                plan.hinweise << WdsfOffiziellenmelder::tr("%1: Bei der WDSF steht der Buchstabe „%2“. Er bleibt dort, wie er ist.").arg(wer, da->kennung);
            return;
        }
        const auto nicht = [&](const QString &grund) { plan.nichtGesendet << QStringLiteral("%1 (%2): %3").arg(wer, aufgabe, grund); };
        if (min <= 0)
            return nicht(WdsfOffiziellenmelder::tr("Die WDSF-ID (MIN) fehlt."));
        if (richter) {
            if (buchstabe.isEmpty())
                return nicht(WdsfOffiziellenmelder::tr("Der Buchstabe fehlt."));
            if (buchstabe.size() > 2)
                return nicht(WdsfOffiziellenmelder::tr("Die WDSF nimmt höchstens zwei Zeichen als Buchstaben an."));
            if (buchstaben.contains(buchstabe))
                return nicht(WdsfOffiziellenmelder::tr("Der Buchstabe ist im Wettbewerb schon vergeben (%1).").arg(buchstaben.value(buchstabe)));
            buchstaben.insert(buchstabe, name);
        }
        WdsfOffiziellenplan::Schritt s;
        s.eintrag = {plan.wettbewerb, min, aufgabe, richter ? buchstabe : QString()};
        s.wertungsrichterId = wrId;
        s.funktionaerId = funkId;
        s.zeile = QStringLiteral("%1 (%2, MIN %3)").arg(wer, aufgabe).arg(min);
        plan.schritte << s;
    };

    // Wertungsgericht, dazu wer in einer Runde als Ersatz gewertet hat.
    std::vector<int> richter = t.wertungsrichterIds;
    for (const Runde &r : t.runden)
        for (int id : effektiveWertungsrichter(t, r))
            if (std::ranges::find(richter, id) == richter.end())
                richter.push_back(id);
    for (const Gerichtswechsel &w : t.ablauf.gerichtswechsel) // mitten in der Runde ausgefallen und gestrichen: hatte gewertet
        if (w.gestrichen.runde >= 0 && std::ranges::find(richter, w.altId) == richter.end())
            richter.push_back(w.altId);
    for (int id : richter)
        if (const auto x = std::ranges::find(v.wertungsrichter, id, &Wertungsrichter::id); x != v.wertungsrichter.end())
            nimm(QStringLiteral("Adjudicator"), qs(x->name), minVon(*x), qs(x->kennung).toUpper(), id, 0);
    const auto funktionaer = [&](int id, const QString &aufgabe) {
        if (const auto x = std::ranges::find(v.funktionaere, id, &Funktionaer::id); id > 0 && x != v.funktionaere.end())
            nimm(aufgabe, qs(x->name), minVon(*x), {}, 0, id);
    };
    funktionaer(t.rollen.chairmanId, QStringLiteral("Chairperson"));
    for (int id : t.rollen.protokollIds)
        funktionaer(id, QStringLiteral("Scrutiny"));
    for (int id : t.rollen.musikIds)
        funktionaer(id, QStringLiteral("DJ"));

    // --- Hinweise ------------------------------------------------------------------
    if (richter.empty())
        plan.hinweise << WdsfOffiziellenmelder::tr("Dem Turnier ist noch kein Wertungsgericht zugeteilt.");
    if (t.rollen.chairmanId <= 0)
        plan.hinweise << WdsfOffiziellenmelder::tr("Dem Turnier ist noch keine Chairperson zugeteilt.");
    QStringList nurDort;
    for (const WdsfOffizieller &o : gemeldet)
        if (!getroffen.contains(o.id))
            nurDort << QStringLiteral("%1 (%2)").arg((o.kennung + QLatin1Char(' ') + o.name).trimmed(), o.aufgabe);
    if (!nurDort.isEmpty())
        plan.hinweise << WdsfOffiziellenmelder::tr("Nur bei der WDSF, nicht im Turnier: %1. Das Programm entfernt dort niemanden.").arg(nurDort.join(QStringLiteral(", ")));
    const QDate tag = w.datum.isValid() ? w.datum : QDate::fromString(qs(t.datum).left(10), Qt::ISODate);
    if (gemeldet.isEmpty() && tag.isValid() && heute.addDays(1) < tag)
        plan.hinweise << WdsfOffiziellenmelder::tr("Die WDSF nennt noch keine Offiziellen. Bei geheimer Nominierung zeigt sie sie erst einen Tag vor dem Turnier; "
                                                   "dann könnten hier Personen doppelt gemeldet werden.");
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
