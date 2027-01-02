#include "gerichtstext.h"

#include "namenstext.h"
#include "anzeigenamen.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/gerichtswechsel.h"
#include "kern/regelfassung.h"
#include "kern/sonderfaelle.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }

const Runde *laufendeRunde(const Turnier &t)
{
    const int i = t.ablauf.runde;
    return i < 0 || i >= static_cast<int>(t.runden.size()) ? nullptr : &t.runden[static_cast<std::size_t>(i)];
}
} // namespace

bool letzteRunde(const Turnier &t)
{
    const Runde *r = laufendeRunde(t);
    return r && istPlatzierungsrunde(*r) && t.ablauf.runde + 1 >= static_cast<int>(t.runden.size());
}

Gerichtstext::Gerichtstext(const Veranstaltung &v, const Turnier &t) : m_v(v), m_t(t), m_r(laufendeRunde(t)) {}

QString Gerichtstext::name(int id) const { return richterAnzeige(m_v, &m_t, m_r, id); }

QString Gerichtstext::wechsel(bool auchLaufende) const
{
    if (!m_r)
        return {};
    const QString runde = kernText(rundenName(m_t, m_t.ablauf.runde));
    if (gerichtswechselAbLaufenderRunde(m_t))
        return tr("Der Wechsel gilt ab dieser Runde (%1).\n"
                  "Schon gedruckte Zettel neu drucken; Digis übernehmen den Wechsel von selbst.").arg(runde);
    if (auchLaufende)
        return tr("Der Wechsel gilt schon in der laufenden Runde (%1): Sie wird ohne den Ausgefallenen zu Ende gewertet.").arg(runde);
    QStringList wer;
    for (int id : effektiveWertungsrichter(m_t, *m_r)) {
        const Wertungsrichter *w = findeWertungsrichter(m_v, id);
        wer << (w && !w->kennung.empty() ? qs(w->kennung) : name(id));
    }
    if (letzteRunde(m_t))
        return tr("Die laufende Runde (%1) ist die letzte; sie wird mit %2 zu Ende gewertet.").arg(runde, wer.join(QStringLiteral(", ")));
    return tr("Der Wechsel gilt ab der nächsten Runde; die laufende Runde (%1) wird mit %2 zu Ende gewertet.")
        .arg(runde, wer.join(QStringLiteral(", ")));
}

QString Gerichtstext::zuletzt() const
{
    const Gerichtswechsel *w = letzterGerichtswechsel(m_t);
    if (!w)
        return {};
    // Vor dem ersten Eintrag in der Folgerunde kann diese noch fehlen.
    const QString ab = w->abRunde < static_cast<int>(m_t.runden.size()) ? kernText(rundenName(m_t, w->abRunde)) : tr("nächste Runde");
    return w->neuId ? tr("Zuletzt geändert: %1 wertet für %2 (ab: %3).").arg(name(w->neuId), name(w->altId), ab)
                    : tr("Zuletzt geändert: %1 fällt aus, ohne Ersatz (ab: %2).").arg(name(w->altId), ab);
}

QString Gerichtstext::weiterOhne(int rest, int soll) const
{
    const Regelwerk &fassung = regelnDesTurniers(m_v, m_t);
    const Wertungsgerichtslage gericht = wertungsgerichtslage(m_v, m_t, soll);
    const bool vorgesehen = std::find(gericht.zulaessig.begin(), gericht.zulaessig.end(), rest) != gericht.zulaessig.end();
    if (rest < kMindestWertungsrichter)
        return vorgesehen ? QString()
                          : tr("Ausweg: Ersatzwertungsrichter einsetzen. Steht keiner bereit, nur vermerken; über den Fortgang entscheidet die Turnierleitung.");
    const QString fund = gericht.breitensport ? QString() : qs(fundstelle(fassung, Fundstelle::GenehmigungWrZahl));
    if (fund.isEmpty()) // WDSF, Breitensport: ohne Fundstelle; bei absoluter Wertung ist die gerade Zahl der Regelfall
        return rest % 2 == 0 && !(m_r && istAjsRunde(*m_r))
                   ? tr("Danach werten nur noch %1: gerade Zahl, Mehrheiten können unentschieden bleiben").arg(rest)
                   : tr("Danach werten nur noch %1").arg(rest);
    const WrZahl zahl = pruefeWertungsrichterzahl(rest, gericht.zulaessig, gericht.genehmigungMoeglich, {}, fassung).status;
    if (zahl == WrZahl::Unzulaessig)
        return tr("Danach werten nur noch %1: Mit dieser Zahl dürfte das Turnier nicht beginnen (%2)")
            .arg(rest).arg(qs(gericht.geradeVorgesehen ? genehmigungsFundstelle(fassung, true) : tsoFundstelle(fassung, Fundstelle::WertungsrichterZahl)));
    if (zahl == WrZahl::GenehmigungNoetig)
        return tr("Danach werten nur noch %1 statt %2: nur mit Genehmigung (%3)")
            .arg(rest).arg(soll).arg(qs(genehmigungsFundstelle(fassung, gericht.geradeVorgesehen)));
    if (vorgesehen)
        return {};
    if (rest % 2 == 0)
        return tr("Danach werten nur noch %1: gerade Zahl (%2)").arg(rest).arg(fund);
    return rest < soll ? tr("Danach werten nur noch %1 statt %2: nur mit Genehmigung (%3)").arg(rest).arg(soll).arg(fund) : QString();
}

QString Gerichtstext::streichung(int wertungsrichterId) const
{
    if (!m_r)
        return {};
    QString text = hatGewertet(m_t, *m_r, wertungsrichterId)
                       ? tr("Seine Wertungen der laufenden Runde werden gestrichen, sie wird ohne ihn zu Ende gewertet. Digis der übrigen werten weiter.")
                       : tr("Die laufende Runde wird ohne ihn zu Ende gewertet; erfasst ist von ihm dort noch nichts. Digis der übrigen werten weiter.");
    if (m_r->eingabeart == Eingabeart::Kreuzsumme && m_r->maske != Eingabemaske::Summenzettel && erfassungsart(*m_r) == Erfassungsart::Kreuze)
        text += QLatin1Char('\n') + tr("Die Kreuzsummen enthalten seine Kreuze: Sie werden geleert und sind ohne seinen Zettel neu einzugeben.");
    return text + QLatin1Char('\n') + tr("Zurücknehmen geht, solange die Runde nicht ausgewertet ist.");
}

} // namespace tz
