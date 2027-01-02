#include "startnummerntext.h"

#include "namenstext.h"
#include "turniertitel.h"

#include <QStringList>

namespace tz {

QString Startnummerntext::bereich(const Nummernbereich &b)
{
    return b.von == 0      ? QString()
           : b.von == b.bis ? tr(" (Nr. %1)").arg(b.von)
                            : tr(" (Nr. %1)").arg(QStringLiteral("%1–%2").arg(b.von).arg(b.bis));
}

QString Startnummerntext::zeile(const Veranstaltung &v, const Nummernkreisergebnis &k)
{
    QString kopf = k.turnier >= 0 ? anzeigeTitel(v.turniere[static_cast<size_t>(k.turnier)], k.turnier)
                   : k.art == StarterArt::Paar   ? tr("Paare")
                   : k.art == StarterArt::Einzel ? tr("Einzelstarter")
                                                 : tr("Teams");
    if (!k.tag.empty())
        kopf = tagFilterText(k.tag) + QStringLiteral(", ") + kopf;
    QStringList teile;
    if (k.wdsf.anzahl > 0)
        teile << tr("%1 mit WDSF-Turnier").arg(k.wdsf.anzahl) + bereich(k.wdsf);
    if (k.uebrige.anzahl > 0)
        teile << (k.wdsf.anzahl > 0 ? tr("%1 übrige") : tr("%1 Starter")).arg(k.uebrige.anzahl) + bereich(k.uebrige);
    if (k.behalten > 0)
        teile << tr("davon behalten %1 ihre Nummer").arg(k.behalten);
    return kopf + QStringLiteral(": ") + teile.join(QStringLiteral(", "));
}

QString Startnummerntext::vorschau(const Veranstaltung &v, const Nummernvergabe &e)
{
    QStringList zeilen;
    for (const Nummernkreisergebnis &k : e.kreise)
        zeilen << zeile(v, k);
    return zeilen.join(QLatin1Char('\n'));
}

QString Startnummerntext::wdsfWarnung(const Veranstaltung &v)
{
    int verstoesse = 0;
    for (const Turnier &t : v.turniere)
        verstoesse += wdsfNummernHinweis(v, t).empty() ? 0 : 1;
    if (verstoesse == 0)
        return {};
    const QString text = tr("In %1 WDSF-Turnier(en) lägen Nummern außerhalb %2 bis %3; dort sind sie nicht zulässig.")
                             .arg(verstoesse)
                             .arg(kWdsfStartnummerVon)
                             .arg(kWdsfStartnummerBis)
                         + QLatin1Char(' ');
    return text
           + (v.startnummernWdsfZuerst || v.startnummernModus == StartnummernModus::JeTurnier
                  ? tr("Das betrifft Starter, die ihre Nummer behalten. Ihre Nummern danach in der Startliste ändern.")
                  : tr("Abhilfe: Abbrechen und unter „Veranstaltung“ die Nummern bis %1 zuerst an die Starter der WDSF-Turniere vergeben.")
                        .arg(kWdsfStartnummerBis));
}

} // namespace tz
