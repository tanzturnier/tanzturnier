#include "sperrtext.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "starterbezeichnung.h"
#include "turniertitel.h"

#include "kern/nachtrag.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>

#include <algorithm>

namespace tz {

namespace {
QString tr(const char *text) { return QCoreApplication::translate("tz", text); }

// Meldet das Programm das Ergebnis an ESV oder WDSF?
bool gehtAnVerband(const Turnier &t)
{
    return verbandDesTurniers(t) != Verband::TAF && (t.ausEsv || !t.turnierNummer.empty() || !t.wdsfNummer.empty());
}

// Steht die Startnummer in der Runde, die gerade gewertet wird?
bool tanztGerade(const Turnier &t, int startnummer)
{
    if (t.ablauf.zustand != Ablaufzustand::Laeuft || t.ablauf.schritt != Ablaufschritt::Wertung || t.ablauf.runde < 0
        || t.ablauf.runde >= static_cast<int>(t.runden.size()))
        return false;
    const auto &feld = t.runden[static_cast<std::size_t>(t.ablauf.runde)].startnummern;
    return std::find(feld.begin(), feld.end(), startnummer) != feld.end();
}

QStringList laufendeTurniere(const Veranstaltung &v, int starterId)
{
    QStringList laufend;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        if (const Meldung *m = meldungVon(t, starterId); m && tanztGerade(t, m->startnummer))
            laufend << QStringLiteral("„%1“").arg(anzeigeTitel(t, i));
    }
    return laufend;
}

QStringList weitereMeldungen(const Veranstaltung &v, int starterId)
{
    QStringList andere;
    for (int id : weitereStarterDerPersonen(v, starterId))
        if (const Starter *x = findeStarter(v, id); x && !x->gesperrt)
            andere << QStringLiteral("„%1“").arg(paarName(*x));
    return andere;
}

// Nach dem Aufheben: wo der Starter trotzdem fehlt.
QStringList fehltNachSperre(const Veranstaltung &v, const Turnier &t, int index, int starterId, int startnummer)
{
    QStringList hinweise;
    // Während der Sperre angelegt: Er steht nicht in der ersten Runde.
    if (const std::string h = checkinRundenhinweis(v, t, starterId, anzeigeTitel(t, index).toStdString()); !h.empty())
        hinweise << kernText(h);
    // Während der Sperre wurde die Runde begonnen: Das entscheidet die Turnierleitung.
    for (const Runde &r : t.runden)
        for (const Rundenausfall &a : r.ausfaelle)
            if (a.sperre && a.startnummer == startnummer)
                hinweise << tr("„%1“: Nr. %2 fehlt in einer Runde, die inzwischen begonnen hat. Soll es dort noch gewertet werden, bitte den Ausfall von Hand entfernen.").arg(anzeigeTitel(t, index)).arg(startnummer);
    return hinweise;
}
} // namespace

QString sperrRueckfrage(const Veranstaltung &v, int starterId, bool sperren)
{
    const Starter *s = findeStarter(v, starterId);
    const QString name = s ? paarName(*s) : QString();
    if (!sperren)
        return tr("Sperre von „%1“ aufheben?\n\n"
                  "Der Starter ist mit allen Wertungen und Plätzen sofort wieder zu sehen und tritt zu Runden, die noch nicht begonnen haben, wieder an.").arg(name);
    QString text = tr("„%1“ vorläufig sperren?\n\n"
                      "Der Starter verschwindet sofort von Webseiten, Monitoren, Ergebnisdaten, TV-Export und Videoausgabe, in allen Turnieren. "
                      "Zu Runden, die noch nicht begonnen haben, tritt er nicht an. Alle Wertungen bleiben erhalten; „Sperre aufheben“ stellt alles wieder her.\n\n"
                      "Im Programm, auf den Geräten der Wertungsrichter und der Turnierleitung und in Ausdrucken steht er weiterhin.").arg(name);
    if (std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return meldungVon(t, starterId) && gehtAnVerband(t); }))
        text += QLatin1Char(' ') + tr("Auch die Ergebnismeldung an den Verband nennt ihn mit Namen, sie ist Pflicht. Soll sein Name dort vorerst fehlen, bitte vor dem Hochladen mit dem Verband sprechen.");
    if (const QStringList laufend = laufendeTurniere(v, starterId); !laufend.isEmpty())
        text += QStringLiteral("\n\n") + tr("In der laufenden Runde von %1 bleibt er im Feld. Tanzt er dort nicht weiter, bitte wie sonst als Ausfall eintragen.").arg(laufend.join(QStringLiteral(", ")));
    if (const QStringList andere = weitereMeldungen(v, starterId); !andere.isEmpty())
        text += QStringLiteral("\n\n") + tr("Dieselbe Person ist auch gemeldet als: %1. Das bleibt sichtbar, bis Sie es ebenfalls sperren.").arg(andere.join(QStringLiteral(", ")));
    return text;
}

QStringList sperreImTurnier(Veranstaltung &v, int index, int starterId, bool sperren, const std::string &zeit,
                            const QString &bearbeitetVon)
{
    Turnier &t = v.turniere[static_cast<std::size_t>(index)];
    const Meldung *m = meldungVon(t, starterId);
    if (!m)
        return {};
    QStringList hinweise;
    if (!bearbeitetVon.isEmpty()) {
        hinweise << tr("„%1“ wird an %2 bearbeitet: Im Turnierbericht fehlt dort der Vermerk mit der Uhrzeit, bitte unter „Vorkommnisse“ eintragen.").arg(anzeigeTitel(t, index), bearbeitetVon);
        if (!t.runden.empty())
            hinweise << tr("„%1“ wird an %2 bearbeitet. Das Feld der nächsten Runde passt dort „Weiter“ an.").arg(anzeigeTitel(t, index), bearbeitetVon);
        return hinweise;
    }
    const int nr = m->startnummer;
    vermerkeSperre(t, nr, sperren, zeit);
    gleicheSperrenAb(v, t, zeit);
    if (const std::string h = sperrHinweisErsteRunde(v, t); sperren && !h.empty())
        hinweise << QStringLiteral("„%1“: %2").arg(anzeigeTitel(t, index), regelText(v, t, kernText(h)));
    if (!sperren)
        hinweise << fehltNachSperre(v, t, index, starterId, nr);
    return hinweise;
}

} // namespace tz
