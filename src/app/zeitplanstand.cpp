#include "zeitplanstand.h"

#include "anzeigenamen.h"
#include "sprache.h"

#include <QDateTime>
#include <QStringList>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
bool belegt(const Zeitplantag &t) { return !t.positionen.empty(); }
} // namespace

bool Zeitplanstand::leer() const
{
    const auto &tage = m_t.veranstaltung().zeitplan.tage;
    return std::none_of(tage.begin(), tage.end(), belegt);
}

bool Zeitplanstand::ohneBeginn() const
{
    const auto &tage = m_t.veranstaltung().zeitplan.tage;
    return std::any_of(tage.begin(), tage.end(), [](const Zeitplantag &t) { return belegt(t) && t.beginn.empty(); });
}

Standtext Zeitplanstand::stand(bool ohneTage, const std::string &minute) const
{
    const Zeitplan &z = m_t.veranstaltung().zeitplan;
    Standtext s;
    if (ohneTage) {
        s = {tr("Zuerst das Datum der Veranstaltung oder eines Turniers eintragen."), Planton::Wartet};
    } else if (leer()) {
        s.text = tr("Noch leer. Turniere aus „Noch nicht eingeplant“ auf die Zeitachse ziehen oder alle auf einmal einplanen.");
    } else if (z.veroeffentlichtUm.empty()) {
        s.text = tr("Entwurf");
    } else {
        const QString um = anzeigeLocale().toString(QDateTime::fromString(qs(z.veroeffentlichtUm), Qt::ISODate), datumsmuster(QStringLiteral("dd.MM.yyyy, HH:mm")));
        s = abweichendVomVeroeffentlichten(m_t.veranstaltung())
                ? Standtext{tr("Geändert seit der Veröffentlichung am %1").arg(um), Planton::Wartet}
                : Standtext{tr("Veröffentlicht am %1").arg(um), Planton::Erfolg};
    }
    if (m_t.prognose())
        s.text += tr(" · Turniertag: Ist-Zeiten und Prognose, Stand %1 Uhr").arg(planuhr(minute));
    return s;
}

// --- Regelprüfung -----------------------------------------------------------------------

QString Zeitplanstand::hinweise(int zahl) { return zahl == 1 ? tr("1 Hinweis") : tr("%1 Hinweise").arg(zahl); }

Standtext Zeitplanstand::regelknopf(const std::vector<Regelergebnis> &pruefung) const
{
    const Befundzahl n = zaehleBefunde(pruefung);
    if (leer())
        return {tr("Regeln prüfen"), Planton::Gedaempft};
    if (n.verstoesse > 0)
        return {n.verstoesse == 1 ? tr("1 Regelverstoß") : tr("%1 Regelverstöße").arg(n.verstoesse), Planton::Fehler};
    if (ohneBeginn())
        return {tr("Regeln: Beginn fehlt"), Planton::Wartet};
    if (n.hinweise > 0)
        return {tr("Regeln: %1").arg(hinweise(n.hinweise)), Planton::Wartet};
    return {tr("Regeln eingehalten"), Planton::Erfolg};
}

Standtext Zeitplanstand::regelstand(const std::vector<Regelergebnis> &pruefung) const
{
    const Befundzahl n = zaehleBefunde(pruefung);
    Standtext s = regelknopf(pruefung);
    if (leer())
        s.text = tr("Der Zeitplan ist leer.");
    else if (n.verstoesse > 0)
        s.text = n.hinweise > 0 ? tr("%1 und %2.").arg(s.text, hinweise(n.hinweise)) : s.text + QLatin1Char('.');
    else if (ohneBeginn())
        s.text = tr("Für mindestens eine Fläche fehlt der Beginn, ihre Zeiten sind nicht geprüft.");
    else if (n.hinweise > 0)
        s.text = tr("Kein Regelverstoß, aber %1.").arg(hinweise(n.hinweise));
    else
        s.text = tr("Alle Regeln sind eingehalten.");
    return s;
}

QList<Regelzeile> Zeitplanstand::regelzeilen(const std::vector<Regelergebnis> &pruefung) const
{
    QList<Regelzeile> l;
    for (const Regelergebnis &r : pruefung)
        l << regelzeile(r);
    return l;
}

Regelzeile Zeitplanstand::regelzeile(const Regelergebnis &r) const
{
    Regelzeile z;
    z.name = kernText(r.name);
    z.fundstelle = kernText(r.fundstelle);
    for (const Planbefund &b : r.befunde)
        z.befunde << Regelzeile::Befund{QStringLiteral("%1: %2").arg(m_t.nennung(b.positionId), kernText(b.text)), b.positionId, b.verstoss};
    const bool verstoss = std::any_of(r.befunde.begin(), r.befunde.end(), [](const Planbefund &b) { return b.verstoss; });
    if (!r.befunde.empty()) {
        z.stand = verstoss ? tr("Verstoß") : tr("Hinweis");
        z.ton = verstoss ? Planton::Fehler : Planton::Wartet;
    } else if (r.geprueft > 0) {
        z.stand = tr("eingehalten");
        z.ton = Planton::Erfolg;
    } else {
        z.stand = tr("trifft nicht zu");
    }
    return z;
}

// --- Rückfragen -------------------------------------------------------------------------

QString Zeitplanstand::frageVeroeffentlichen() const
{
    const int fehler = zaehleBefunde(pruefePlanregeln(m_t.veranstaltung())).verstoesse;
    QString text = tr("Die geplanten Zeiten werden festgeschrieben. Am Turniertag wird die Verspätung an ihnen gemessen. "
                      "Der Plan lässt sich danach weiter ändern.");
    if (!m_t.veranstaltung().zeitplan.veroeffentlichtUm.empty())
        text += QStringLiteral("\n\n") + tr("Die bisher veröffentlichten Zeiten werden ersetzt.");
    if (fehler > 0)
        text += QStringLiteral("\n\n") + tr("Achtung: Der Plan verstößt an %1 Stellen gegen die Regeln, siehe „Hinweise“.").arg(fehler);
    return text;
}

QString Zeitplanstand::leerlauf(const Planoptimierung &o) const
{
    QStringList warten;
    for (const Wartezeit &w : o.warten)
        warten << tr("%1 Uhr %2 (%3 min)").arg(qs(w.uhrzeit), m_t.nennung(w.positionId)).arg(w.minuten);
    if (warten.size() > 6)
        warten = warten.mid(0, 6) << tr("%1 weitere").arg(o.warten.size() - 6);
    return warten.isEmpty() ? QString() : tr("Leerlauf bleibt vor eingetragenen Uhrzeiten: %1.").arg(warten.join(QStringLiteral(", ")));
}

QString Zeitplanstand::ohneVerbesserung(const Planoptimierung &o) const
{
    return tr("Kein besserer Plan: %1 %2").arg(kernText(o.grund), leerlauf(o)).trimmed();
}

QStringList Zeitplanstand::festeUhrzeiten(const Planoptimierung &o) const
{
    QStringList l;
    for (const Zeitverschiebung &z : o.feste)
        if (z.spaeterNachher > 0)
            l << tr("%1: eingetragen %2 Uhr, beginnt %3 Minuten später (bisher %4)")
                     .arg(m_t.nennung(z.positionId), qs(z.soll)).arg(z.spaeterNachher).arg(z.spaeterVorher);
    if (!l.isEmpty())
        l = QStringList{QString(), tr("Achtung, diese eingetragenen Uhrzeiten lassen sich nicht halten:")} << l;
    return l;
}

QString Zeitplanstand::frageOptimieren(const Planoptimierung &o) const
{
    QStringList text;
    for (const Flaechenvergleich &x : o.flaechen)
        text << tr("%1: Ende %2 statt %3 Uhr, Leerlauf %4 statt %5 Minuten")
                    .arg(m_t.flaechenName(x.flaecheId), planuhr(x.endeNachher), planuhr(x.endeVorher)).arg(x.leerlaufNachher).arg(x.leerlaufVorher);
    const auto wieder = std::count_if(o.feste.begin(), o.feste.end(), [](const Zeitverschiebung &z) { return z.spaeterNachher == 0; });
    if (wieder > 0)
        text << (wieder == 1 ? tr("Eine eingetragene Uhrzeit, die bisher überzogen war, wird wieder eingehalten.")
                             : tr("%1 eingetragene Uhrzeiten, die bisher überzogen waren, werden wieder eingehalten.").arg(wieder));
    if (const QString l = leerlauf(o); !l.isEmpty())
        text << l;
    text << festeUhrzeiten(o);
    Veranstaltung neu = m_t.veranstaltung();
    neu.zeitplan = o.plan;
    const Befundzahl n = zaehleBefunde(pruefePlanregeln(neu));
    text << QString()
         << (n.verstoesse > 0 ? tr("Im ganzen Plan bleiben %1 Regelverstöße, siehe „Hinweise“.").arg(n.verstoesse)
                              : tr("Alle Pflichtregeln sind eingehalten."))
         << tr("Die Reihenfolge der Blöcke ändert sich. „Widerrufen“ stellt den alten Plan wieder her.");
    if (!m_t.veranstaltung().zeitplan.veroeffentlichtUm.empty())
        text << QString() << tr("Der Zeitplan ist schon veröffentlicht. Die neuen Zeiten gelten nach außen erst, wenn du erneut veröffentlichst.");
    return text.join(QLatin1Char('\n'));
}

} // namespace tz
