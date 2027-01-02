#include "ablaufuebersichttext.h"

#include "anzeigenamen.h"

#include <algorithm>

namespace tz {

namespace {
QStringList wertungsnamen(const Uebersichtsrunde &r, const std::vector<std::string> &nur = {})
{
    QStringList l;
    for (const Wertungsangebot &w : r.wertungen)
        if (nur.empty() || std::find(nur.begin(), nur.end(), w.name) != nur.end())
            l << anzeigeWertung(w.erfassung, w.auswertung);
    return l;
}

QStringList kernTexte(const std::vector<std::string> &texte)
{
    QStringList l;
    for (const auto &x : texte)
        l << kernText(x);
    return l;
}
} // namespace

QString Ablaufuebersichttext::name(const Ablaufuebersicht &a)
{
    QString name = anzeigeWettbewerbsart(a.variante.art);
    for (const auto &x : a.variante.startgruppen)
        name += QStringLiteral(" · %1").arg(a.variante.cup ? tr("%1 Cup").arg(kernText(x)) : kernText(x));
    if (a.gesperrt)
        name += tr(" (gesperrt)");
    return name;
}

QString Ablaufuebersichttext::turnierformen(const std::vector<Ablaufuebersicht> &alle, const Ablaufuebersicht &a)
{
    if (!a.variante.turnierformen.empty())
        return kernTexte(a.variante.turnierformen).join(QStringLiteral(", "));
    const bool einziger = std::count_if(alle.begin(), alle.end(), [&](const Ablaufuebersicht &x) { return x.variante.art == a.variante.art; }) == 1;
    return einziger ? tr("alle") : tr("alle übrigen");
}

QString Ablaufuebersichttext::absolut(const Ablaufuebersicht &a)
{
    if (a.ajsAb.empty())
        return {};
    QString absolut = tr("absolut ab %1").arg(anzeigeRundenname(QString::fromStdString(a.ajsAb)));
    if (a.ajsSolotaenze > 0)
        absolut += tr(", %n Solotänze im Finale", nullptr, a.ajsSolotaenze);
    const QStringList gruppen = kernTexte(a.ajsStartgruppen);
    return gruppen.isEmpty() ? absolut : QStringLiteral("%1: %2").arg(gruppen.join(QStringLiteral(", ")), absolut);
}

bool Ablaufuebersichttext::gewoehnlicheRunden(const std::vector<Ablaufuebersicht> &alle, const Ablaufuebersicht &a)
{
    return a.variante.cup && std::any_of(alle.begin(), alle.end(), [&](const Ablaufuebersicht &x) {
        return !x.variante.cup && x.variante.art == a.variante.art && x.variante.ablauf == a.variante.ablauf;
    });
}

QString Ablaufuebersichttext::runde(const Uebersichtsrunde &u)
{
    const QString runde = anzeigeRundenname(QString::fromStdString(u.name));
    return u.wiederholbar ? runde + tr(" (auch mehrmals)") : runde;
}

QString Ablaufuebersichttext::wertungen(const Uebersichtsrunde &u)
{
    const QStringList w = wertungsnamen(u);
    return w.isEmpty() ? tr("ohne Wertung") : w.join(tr(" oder "));
}

QString Ablaufuebersichttext::danach(const Uebersichtsrunde &u)
{
    QStringList danach, unklar; // erst die nächsten Runden, dann der Sonderfall
    for (const Uebersichtsfolge &f : u.danach)
        (f.ziele.empty() ? unklar : danach) << folge(u, f);
    danach += unklar;
    return danach.isEmpty() ? tr("Ende") : danach.join(u'\n');
}

QString Ablaufuebersichttext::folge(const Uebersichtsrunde &u, const Uebersichtsfolge &f)
{
    QStringList ziele;
    for (const auto &z : f.ziele)
        ziele << anzeigeRundenname(QString::fromStdString(z));
    QString text;
    if (ziele.isEmpty())
        text = tr("Schnitt nicht eindeutig: Turnierleitung entscheidet");
    else if (!f.durch.empty())
        text = tr("%1 (%2 entscheidet)").arg(ziele.join(tr(" oder ")), stelle(f.durch));
    else
        text = ziele.join(tr(" oder "));
    if (!f.wertungen.empty())
        text = tr("%1: %2").arg(wertungsnamen(u, f.wertungen).join(tr(" oder ")), text);
    return text;
}

QString Ablaufuebersichttext::stelle(const std::string &durch)
{
    return durch == "chairperson"      ? tr("Chairperson")
           : durch == "turnierleiter" ? tr("Turnierleiter")
           : durch == "veranstalter"  ? tr("Veranstalter")
                                      : tr("Turnierleitung");
}

} // namespace tz
