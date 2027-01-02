#include "ajszettel.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/ajs.h"
#include "kern/ajsskating.h"
#include "kern/auswertung.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

AjsZettel::AjsZettel(Turnier &t, int runde, int tanz, int wertungsrichterId, int felder)
    : m_t(t)
    , m_r(t.runden[static_cast<std::size_t>(runde)])
    , m_tanz(tanz)
    , m_wr(wertungsrichterId)
    , m_felder(felder)
{
}

QString AjsZettel::setzeAbzug(int nr, const QString &text, const std::string &grund)
{
    const int h = text.isEmpty() ? 0 : ajsWertAusEingabe(text.toStdString());
    if (h < 0)
        return tr("Abzug „%1“ nicht lesbar.").arg(text);
    setzeAjsAbzug(m_r.ajs, m_tanz, nr, h * 10, grund);
    return {};
}

QString AjsZettel::setzeWert(int nr, int feld, const QString &text, const std::vector<int> &nummern)
{
    const int wert = text.isEmpty() ? -1 : ajsWertAusEingabe(text.toStdString(), m_r.ajs.regeln, feld);
    if (const QString fehler = pruefe(nr, feld, text, wert, nummern); !fehler.isEmpty())
        return fehler;
    const AjsEintrag *e = ajsWertung(m_r.ajs, m_tanz, nr, m_wr);
    std::vector<int> werte;
    for (int k = 0; k < m_felder; ++k)
        werte.push_back(ajsWert(e, k));
    werte[static_cast<std::size_t>(feld)] = wert;
    setzeAjsWerte(m_r.ajs, m_tanz, nr, m_wr, werte);
    return {};
}

QString AjsZettel::pruefe(int nr, int feld, const QString &text, int wert, const std::vector<int> &nummern) const
{
    if (text.isEmpty())
        return {};
    const QString grund = kernText(pruefeAjsWert(wert, m_r.ajs.regeln, feld));
    if (wert < 0)
        return grund.isEmpty() || !ajsStufenspalte(m_r.ajs.regeln, feld) ? tr("„%1“ ist keine Wertung.").arg(text) : grund;
    if (grund.isEmpty() && ajsMitSkating(m_r.ajs.regeln) && istPlatzierungsrunde(m_r))
        return schonVergeben(nr, feld, wert, nummern);
    return grund;
}

// Im Finale ist jeder Wert ein Platz und darf nur einmal stehen.
QString AjsZettel::schonVergeben(int nr, int feld, int wert, const std::vector<int> &nummern) const
{
    for (int andere : nummern) {
        const auto i = std::find(m_r.startnummern.begin(), m_r.startnummern.end(), andere) - m_r.startnummern.begin();
        if (andere != nr && tanzt(static_cast<std::size_t>(i)) && ajsWert(ajsWertung(m_r.ajs, m_tanz, andere, m_wr), feld) == wert)
            return tr("%1 hat schon Nr. %2. Im Finale bekommt jedes Paar einen eigenen Wert.")
                .arg(anzeigeZahl(ajsWertText(wert, m_r.ajs.regeln))).arg(andere);
    }
    return {};
}

bool AjsZettel::tanzt(std::size_t starter) const
{
    return !feldDurchAusfall(m_r, m_tanz, static_cast<int>(starter));
}

QString AjsZettel::anzeige(const QString &text, int feld) const
{
    const std::string t = text.toStdString();
    return anzeigeZahl(m_wr < 0 ? ajsWertText(ajsWertAusEingabe(t)) : ajsWertText(ajsWertAusEingabe(t, m_r.ajs.regeln, feld), m_r.ajs.regeln, feld));
}

bool AjsZettel::ausreisser(int nr, int feld) const
{
    std::vector<int> reihe;
    for (int k : m_r.startnummern)
        reihe.push_back(ajsWert(ajsWertung(m_r.ajs, m_tanz, k, m_wr), feld));
    const std::vector<int> weit = ajsAusreisser(reihe);
    return std::any_of(weit.begin(), weit.end(), [&](int i) { return m_r.startnummern[static_cast<std::size_t>(i)] == nr; });
}

int AjsZettel::offeneFelder() const
{
    int fehlend = 0;
    for (std::size_t i = 0; i < m_r.startnummern.size(); ++i) {
        if (!tanzt(i))
            continue;
        const AjsEintrag *e = ajsWertung(m_r.ajs, m_tanz, m_r.startnummern[i], m_wr);
        for (int s = 0; s < m_felder; ++s)
            fehlend += ajsWertFehlt(ajsWert(e, s), m_r.ajs.regeln, s);
    }
    return fehlend;
}

QString AjsZettel::stand(const Veranstaltung &v) const
{
    if (!istAjsRunde(m_r) || m_wr < 0)
        return starterText(v, m_t, tr("Abzug der Chairperson je Paar und Tanz (Vorgabe 0); wird vom Tanzergebnis abgezogen."));
    const AjsRegeln &regeln = m_r.ajs.regeln;
    const int fehlend = offeneFelder();
    if (ajsBuchstaben(regeln) || ajsEinstufung(regeln))
        return (fehlend ? tr("%1 Feld(er) dieses Zettels offen.").arg(fehlend) : tr("Zettel vollständig.")) + QLatin1Char(' ') + erlaubt();
    if (!fehlend)
        return tr("Zettel vollständig.");
    return tr("%1 Feld(er) dieses Zettels offen. Erlaubt: %2 bis %3 in Schritten von %4.")
        .arg(fehlend)
        .arg(anzeigeZahl(ajsWertText(regeln.wertMin, regeln)), anzeigeZahl(ajsWertText(regeln.wertMax, regeln)),
             anzeigeZahl(ajsWertText(regeln.schritt, regeln)));
}

QString AjsZettel::erlaubt() const
{
    const auto &komponenten = m_r.ajs.regeln.komponenten;
    QStringList namen;
    for (const AjsKomponentenregel &k : komponenten)
        for (const auto &[name, wert] : k.stufen)
            if (wert > 0)
                namen << QString::fromStdString(name);
    QString text = namen.isEmpty() ? QString() : tr("Erlaubt: %1.").arg(namen.join(QStringLiteral(", ")));
    if (ajsBuchstaben(m_r.ajs.regeln)) // so viele hat dieser Zettel schon
        for (const AjsKomponentenregel &k : komponenten)
            if (!k.stufen.empty())
                text += QLatin1Char(' ') + vergeben(k);
    return text;
}

QString AjsZettel::vergeben(const AjsKomponentenregel &k) const
{
    QStringList zahl;
    for (const auto &[name, wert] : k.stufen) {
        if (wert <= 0)
            continue;
        const auto n = std::count_if(m_r.startnummern.begin(), m_r.startnummern.end(),
                                     [&, w = wert](int nr) { return ajsWert(ajsWertung(m_r.ajs, m_tanz, nr, m_wr), k.wert) == w; });
        zahl << QStringLiteral("%1 × %2").arg(n).arg(QString::fromStdString(name));
    }
    return tr("Vergeben: %1 (vorgesehen je %2 von A bis D).").arg(zahl.join(QStringLiteral(", "))).arg(ajsBuchstabenJeWr(m_r.ajs.regeln, static_cast<int>(m_r.startnummern.size())));
}

} // namespace tz
