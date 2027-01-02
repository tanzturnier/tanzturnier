// Weltrangliste der WDSF den Meldungen eines Turniers zuordnen und die
// Freilose („Sternpaare“) vorschlagen (wdsfimport.h).
#include "wdsfimport.h"

#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

namespace tz {

bool wdsfRanglisteZumTurnier(const Turnier &t, WdsfRanglistenFilter &f, QString *grund)
{
    const auto nicht = [&](const QString &text) {
        if (grund)
            *grund = text;
        return false;
    };
    if (verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        return nicht(WdsfVeranstaltungslader::tr("Das Turnier ist kein WDSF-Turnier."));
    if (t.wettbewerbsart != "Einzel" && t.wettbewerbsart != "SoloWeiblich" && t.wettbewerbsart != "SoloMaennlich")
        return nicht(WdsfVeranstaltungslader::tr("Freilose nach der Weltrangliste gibt es nur für Paare in Standard, Latein und Kombination."));
    static const QHash<QString, QString> disziplin{{QStringLiteral("Standard"), QStringLiteral("Standard")},
                                                   {QStringLiteral("Latein"), QStringLiteral("Latin")},
                                                   {QStringLiteral("Kombination"), QStringLiteral("Ten Dance")}};
    const QString d = disziplin.value(QString::fromStdString(t.turnierart));
    if (d.isEmpty() || t.startgruppe.empty())
        return nicht(WdsfVeranstaltungslader::tr("Zu Turnierart „%1“ und Startgruppe „%2“ gibt es keine Weltrangliste.")
                         .arg(QString::fromStdString(t.turnierart), QString::fromStdString(t.startgruppe)));
    f = {};
    // Die Professional Division hat eigene Ranglisten; „PD“ ist dort die Division, nicht Teil der Altersgruppe.
    const bool pd = t.startgruppe.starts_with("PD ");
    f.altersgruppe = QString::fromStdString(pd ? t.startgruppe.substr(3) : t.startgruppe);
    f.disziplin = d;
    f.division = pd ? QStringLiteral("Professional") : QStringLiteral("General");
    // Maßgeblich ist die Rangliste vom Ersten des Turniermonats.
    const QDate tag = QDate::fromString(QString::fromStdString(t.datum).left(10), Qt::ISODate);
    const QDate heute = QDate::currentDate();
    QDate stand = tag.isValid() ? QDate(tag.year(), tag.month(), 1) : QDate(heute.year(), heute.month(), 1);
    if (stand > heute)
        stand = QDate(heute.year(), heute.month(), 1);
    f.datum = stand;
    return true;
}

WdsfSternvorschlag wdsfSternpaare(const Veranstaltung &v, const Turnier &t, const QList<WdsfRanglistenplatz> &rangliste, const Regelwerk &regeln)
{
    WdsfSternvorschlag e;
    QHash<QString, const Meldung *> nachPaar, nachMin;
    for (const Meldung &m : t.meldungen) {
        const Starter *s = findeStarter(v, m.starterId);
        if (!s || s->art != StarterArt::Paar)
            continue;
        e.paare += startet(m);
        if (!s->wdsfKennung.empty())
            nachPaar.insert(QString::fromStdString(s->wdsfKennung).toLower(), &m);
        if (!s->partner.wdsfId.empty() && !s->partnerin.wdsfId.empty())
            nachMin.insert(QString::fromStdString(s->partner.wdsfId + "/" + s->partnerin.wdsfId), &m);
    }
    e.hoechstens = wdsfHoechstensGesetzt(t, e.paare, regeln);
    int frei = std::max(e.hoechstens, 0);
    for (const WdsfRanglistenplatz &r : rangliste) {
        if (r.art != WdsfTeilnehmerart::Paar)
            continue;
        WdsfSternzeile z;
        z.platz = r.platz;
        z.punkte = r.punkte;
        z.name = r.name;
        z.land = r.land;
        const Meldung *m = r.paarId.isEmpty() ? nullptr : nachPaar.value(r.paarId.toLower());
        if (!m && r.minHerr > 0 && r.minDame > 0)
            m = nachMin.value(QStringLiteral("%1/%2").arg(r.minHerr).arg(r.minDame));
        if (m) {
            z.starterId = m->starterId;
            z.startnummer = m->startnummer;
            z.startet = startet(*m);
            z.gesetztFuerRunde = m->gesetztFuerRunde;
            e.inRangliste += z.startet;
            if (z.startet && frei > 0 && z.platz >= 1 && z.platz <= e.grenze) {
                z.vorschlag = true;
                --frei;
            }
        }
        e.zeilen << z;
    }
    return e;
}

int uebernimmSternpaare(Turnier &t, const WdsfSternvorschlag &vorschlag, const QSet<int> &gesetzt, const QDate &stand)
{
    QHash<int, int> platz;
    for (const WdsfSternzeile &z : vorschlag.zeilen)
        if (z.starterId)
            platz.insert(z.starterId, z.platz);
    int geaendert = 0;
    for (Meldung &m : t.meldungen) {
        m.weltranglistenplatz = platz.value(m.starterId);
        if (!t.runden.empty())
            continue; // das Starterfeld steht
        const int neu = gesetzt.contains(m.starterId) ? std::max(m.gesetztFuerRunde, 2) : 0;
        geaendert += neu != m.gesetztFuerRunde;
        m.gesetztFuerRunde = neu;
    }
    t.weltranglisteStand = stand.isValid() ? stand.toString(Qt::ISODate).toStdString() : std::string();
    return geaendert;
}

} // namespace tz
