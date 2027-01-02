#include "zeitplantabelle.h"

#include "anzeigenamen.h"
#include "kern/stammdaten.h"

#include <QRegularExpression>
#include <QStringList>

namespace tz {

using namespace planspalte;

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

std::optional<QString> leseUhrzeit(const QString &eingabe)
{
    const QString t = eingabe.trimmed();
    if (t.isEmpty())
        return QString();
    static const QRegularExpression muster(QStringLiteral("^(\\d{1,2})(?:[:.]?(\\d{2}))?$"));
    const auto m = muster.match(t);
    const int h = m.captured(1).toInt(), min = m.captured(2).toInt();
    if (!m.hasMatch() || h > 23 || min > 59)
        return std::nullopt;
    return QStringLiteral("%1:%2").arg(h, 2, 10, QLatin1Char('0')).arg(min, 2, 10, QLatin1Char('0'));
}

Zelleneingabe Zellenpruefung::lies(const QString &text, bool gruppen, bool freierBlock)
{
    if (text.isEmpty() && !freierBlock)
        return {};
    bool ok = false;
    const int n = text.toInt(&ok);
    if (!ok || n < (gruppen ? 1 : 0) || n > (gruppen ? 99 : 1440))
        return {-1, gruppen ? tr("Bitte eine Zahl von 1 bis 99 eingeben oder das Feld leeren.")
                            : tr("Bitte die Dauer in ganzen Minuten eingeben.")};
    return {n, {}};
}

QList<Planzeile> Zeitplantabelle::zeilen() const
{
    QList<Planzeile> l;
    if (m_t.tag().isEmpty())
        return l;
    for (int fl : m_t.flaechen()) {
        const Zeitplantag *plan = m_t.plan(fl);
        l << kopfzeile(fl, plan);
        if (!plan)
            continue;
        for (const Zeitplanposition &p : plan->positionen)
            l << zeile(p, fl);
    }
    return l;
}

Planzeile Zeitplantabelle::kopfzeile(int fl, const Zeitplantag *plan) const
{
    Planzeile z;
    z.flaecheId = fl;
    const bool belegt = plan && !plan->positionen.empty();
    z.zellen[Beginn] = {plan ? qs(plan->beginn) : QString(), tr("Beginn des Tages auf dieser Fläche, z. B. 09:30"), true};
    if (belegt)
        z.zellen[Ende].text = planuhr(m_t.zeiten(plan->positionen.back().id).second);
    const Flaeche *f = findeFlaeche(m_t.veranstaltung(), fl);
    z.zellen[Punkt].text = m_t.flaechenName(fl) + (f && f->maxPaare > 0 ? tr(" (höchstens %1 Paare zugleich)").arg(f->maxPaare) : QString());
    if (belegt && plan->beginn.empty()) {
        z.zellen[Bemerkung].text = tr("Beginn fehlt, noch keine Uhrzeiten");
        z.ernst = Planhinweis::Weich;
    } else {
        z.zellen[Bemerkung].text = m_t.verspaetungText(fl);
        if (m_t.istVerspaetet(fl))
            z.ernst = Planhinweis::Weich;
    }
    return z;
}

Planzeile Zeitplantabelle::zeile(const Zeitplanposition &p, int fl) const
{
    const Planzeit &t = *m_t.rechnung().zeit(p.id);
    const Prognosezeit *l = m_t.lauf(p.id);
    const bool frei = p.art == Positionsart::FreierBlock;
    const bool fest = istFest(m_t.veranstaltung(), p.id);
    Planzeile z;
    z.positionId = p.id;
    z.flaecheId = fl;
    z.ernst = ernst(p.id);
    const auto [von, bis] = m_t.zeiten(p.id);
    const QString plan = geplant(p, t);
    z.zellen[Beginn] = {planuhr(von), plan};
    z.zellen[Ende] = {planuhr(bis), plan};
    const QString name = frei ? anzeigeBlocktitel(p.titel) : m_t.turnierName(p.turnierId) + QStringLiteral(" – ") + m_t.positionsName(p, &t);
    z.zellen[Punkt] = {name, name};
    setzeRundenangaben(z, p, t, fest);
    z.zellen[Dauer] = {minutenText(t.dauer), frei ? tr("Dauer in Minuten") : tr("Dauer in Minuten von Hand; leeren = wieder berechnen"),
                       !t.ohneRunde && !fest};
    z.zellen[NichtVor] = {qs(p.nichtVor), tr("Frühester Beginn, z. B. 14:00; leeren = ohne"), !fest};
    const QString bemerkung = bemerkungen(p, t, fl, z.ernst).join(QStringLiteral(" · "));
    z.zellen[Bemerkung] = {bemerkung, bemerkung};
    z.laeuft = l && l->stand == Prognosezeit::Stand::Laeuft;
    z.gedaempft = !z.laeuft && (t.ohneRunde || frei || (l && l->stand == Prognosezeit::Stand::Beendet));
    z.bemerkungGedaempft = z.gedaempft && t.ohneRunde;
    return z;
}

// Paare, Gruppen und Tänze; nur der Hinweis zu den Gruppen steht auch an Blöcken ohne Runde.
void Zeitplantabelle::setzeRundenangaben(Planzeile &z, const Zeitplanposition &p, const Planzeit &t, bool fest) const
{
    z.zellen[Gruppen].hilfe = tr("Zahl der Gruppen von Hand; leeren = wieder berechnen");
    QStringList taenze;
    for (const auto &x : t.taenze)
        taenze << anzeigeTanz(x);
    z.zellen[Taenze].hilfe = taenze.join(QStringLiteral(", "));
    if (!istRundenblock(p) || t.ohneRunde)
        return;
    if (t.vorlaeufig)
        z.zellen[Paare] = {QStringLiteral("–"), tr("Noch zu wenige Meldungen: vorläufig mit der kürzesten Rundenfolge geplant")};
    else
        z.zellen[Paare].text = (t.erwartet ? tr("etwa %1") : QStringLiteral("%1")).arg(t.paare);
    z.zellen[Gruppen].text = QString::number(t.gruppen);
    z.zellen[Gruppen].bearbeitbar = !fest;
    z.zellen[Taenze].text = QString::number(t.taenze.size());
}

// Am Turniertag unter der angezeigten Zeit: die geplante und die veröffentlichte.
QString Zeitplantabelle::geplant(const Zeitplanposition &p, const Planzeit &t) const
{
    if (!m_t.lauf(p.id))
        return {};
    QStringList l;
    if (!t.start.empty())
        l << tr("geplant %1 bis %2").arg(planuhr(t.start), planuhr(t.ende));
    if (!p.veroeffentlicht.empty())
        l << tr("veröffentlicht %1").arg(planuhr(p.veroeffentlicht));
    return l.join(QStringLiteral(", "));
}

int Zeitplantabelle::ernst(int positionId) const
{
    int art = Planhinweis::Vorschlag;
    for (const Planhinweis &h : m_hinweise)
        if (h.positionId == positionId)
            art = std::max(art, h.art);
    return art;
}

QString Zeitplantabelle::laufText(const Zeitplanposition &p) const
{
    const Prognosezeit *l = m_t.lauf(p.id);
    if (l && l->stand == Prognosezeit::Stand::Laeuft)
        return tr("▶ läuft");
    if (l && l->stand == Prognosezeit::Stand::Beendet)
        return !l->ende.empty()                        ? tr("✓ beendet")
               : p.art == Positionsart::FreierBlock ? tr("übersprungen")
                                                       : tr("✓ vorbei, Zeit nicht gemeldet");
    return istFest(m_t.veranstaltung(), p.id) ? tr("begonnen") : QString();
}

QStringList Zeitplantabelle::bemerkungen(const Zeitplanposition &p, const Planzeit &t, int fl, int ernst) const
{
    const Veranstaltung &v = m_t.veranstaltung();
    QStringList l;
    if (const QString lauf = laufText(p); !lauf.isEmpty())
        l << lauf;
    if (const Prognosezeit *x = m_t.lauf(p.id); x && x->geschaetzt)
        l << tr("Beginn geschätzt");
    if (t.ohneRunde)
        l << tr("entfällt nach heutigem Stand");
    if (ernst > Planhinweis::Vorschlag)
        l << (ernst == Planhinweis::Hart ? tr("⚠ Verstoß, siehe Hinweise") : tr("⚠ siehe Hinweise"));
    l << vonHand(p, t);
    if (p.art == Positionsart::Runde && !t.ohneRunde && hatSektionswechsel(t.taenze))
        if (const int s = zeitvorgabenDesTurniers(v, *findeTurnierMitId(v, p.turnierId), fl).umziehpause; s > 0)
            l << tr("mit %1 min Umziehpause").arg(minutenText(s));
    return l;
}

QStringList Zeitplantabelle::vonHand(const Zeitplanposition &p, const Planzeit &t) const
{
    QStringList l;
    const bool runde = istRundenblock(p) && !t.ohneRunde;
    if (p.gruppen > 0 && runde)
        l << tr("Gruppen von Hand");
    else if (p.paareJeGruppe > 0 && runde)
        l << tr("höchstens %1 Paare je Gruppe").arg(p.paareJeGruppe);
    if (p.dauer >= 0 && p.art != Positionsart::FreierBlock)
        l << tr("Dauer von Hand");
    return l;
}

} // namespace tz
