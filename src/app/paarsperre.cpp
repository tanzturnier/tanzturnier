#include "app/expertenmodus.h"
#include "app/paarsperre.h"

#include "app/anzeigenamen.h"
#include "app/starterbezeichnung.h"
#include "app/systemmeldung.h"
#include "kern/nachtrag.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QDateTime>

#include <algorithm>

namespace tz {

namespace {
QString tr(const char *text) { return QCoreApplication::translate("tz", text); }

// Meldet das Programm das Ergebnis an ESV oder WDSF?
bool gehtAnVerband(const Turnier &t)
{
    return verbandDesTurniers(t) != Verband::TAF && (t.ausEsv || !t.turnierNummer.empty() || !t.wdsfNummer.empty());
}
} // namespace

bool stehtInRunde(const Turnier &t, int starterId)
{
    const Meldung *m = meldungVon(t, starterId);
    return m && m->startnummer > 0 && std::any_of(t.runden.begin(), t.runden.end(), [m](const Runde &r) {
        return std::find(r.startnummern.begin(), r.startnummern.end(), m->startnummer) != r.startnummern.end();
    });
}

QString herausnehmenText(const Kontext &k)
{
    if (!expertenmodus()) // sonst gäbe es den genannten Knopf nicht
        return sicherungVorErsetzenText(k);
    return sicherungVorErsetzenText(k) + QStringLiteral("\n\n")
           + tr("Soll der Starter nur vorübergehend verschwinden, bitte stattdessen „Vorläufig sperren …“ benutzen: Dann bleiben alle Wertungen erhalten.");
}

bool sichereVorHerausnehmen(QWidget *eltern, const Kontext &k)
{
    if (!k.kannSichern || !k.sichereVorHerausnehmen || !k.kannSichern())
        return true; // steht schon in der Rückfrage
    QString fehler;
    return k.sichereVorHerausnehmen(&fehler)
           || Systemmeldung::bestaetige(eltern, tr("Sicherung fehlgeschlagen"),
                                        tr("Die Sicherung vor dem Herausnehmen ist nicht gelungen:\n%1\n\nOhne Sicherung sind die Wertungen danach nicht "
                                           "wiederherstellbar.").arg(fehler),
                                        tr("Trotzdem herausnehmen"), QMessageBox::Warning);
}

bool schalteSperre(QWidget *eltern, Kontext &k, int starterId, const Sperrfragen &f)
{
    const Starter *s = findeStarter(*k.v, starterId);
    if (!s)
        return false;
    const bool sperren = !s->gesperrt;
    const QString titel = sperren ? tr("Vorläufig sperren") : tr("Sperre aufheben");
    const auto melde = [&](const QString &text) {
        if (f.meldung)
            f.meldung(titel, text);
        else
            Systemmeldung::information(eltern, titel, text);
    };
    if (k.starterGesperrt && !k.starterGesperrt().isEmpty()) {
        melde(tr("Starter sperren und die Sperre aufheben geht nur am Hauptrechner."));
        return false;
    }
    const QString name = paarName(*s);
    QString text;
    if (sperren) {
        text = tr("„%1“ vorläufig sperren?\n\n"
                  "Der Starter verschwindet sofort von Webseiten, Monitoren, Ergebnisdaten, TV-Export und Videoausgabe, in allen Turnieren. "
                  "Zu Runden, die noch nicht begonnen haben, tritt er nicht an. Alle Wertungen bleiben erhalten; „Sperre aufheben“ stellt alles wieder her.\n\n"
                  "Im Programm, auf den Geräten der Wertungsrichter und der Turnierleitung und in Ausdrucken steht er weiterhin.").arg(name);
        if (std::any_of(k.v->turniere.begin(), k.v->turniere.end(), [&](const Turnier &t) { return meldungVon(t, starterId) && gehtAnVerband(t); }))
            text += QLatin1Char(' ') + tr("Auch die Ergebnismeldung an den Verband nennt ihn mit Namen, sie ist Pflicht. Soll sein Name dort vorerst fehlen, bitte vor dem Hochladen mit dem Verband sprechen.");
        QStringList laufend;
        for (int i = 0; i < static_cast<int>(k.v->turniere.size()); ++i) {
            const Turnier &t = k.v->turniere[static_cast<std::size_t>(i)];
            const Meldung *m = meldungVon(t, starterId);
            if (!m || t.ablauf.zustand != Ablaufzustand::Laeuft || t.ablauf.schritt != Ablaufschritt::Wertung || t.ablauf.runde < 0
                || t.ablauf.runde >= static_cast<int>(t.runden.size()))
                continue;
            const auto &feld = t.runden[static_cast<std::size_t>(t.ablauf.runde)].startnummern;
            if (std::find(feld.begin(), feld.end(), m->startnummer) != feld.end())
                laufend << QStringLiteral("„%1“").arg(anzeigeTitel(t, i));
        }
        if (!laufend.isEmpty())
            text += QStringLiteral("\n\n") + tr("In der laufenden Runde von %1 bleibt er im Feld. Tanzt er dort nicht weiter, bitte wie sonst als Ausfall eintragen.").arg(laufend.join(QStringLiteral(", ")));
        QStringList andere;
        for (int id : weitereStarterDerPersonen(*k.v, starterId))
            if (const Starter *x = findeStarter(*k.v, id); x && !x->gesperrt)
                andere << QStringLiteral("„%1“").arg(paarName(*x));
        if (!andere.isEmpty())
            text += QStringLiteral("\n\n") + tr("Dieselbe Person ist auch gemeldet als: %1. Das bleibt sichtbar, bis Sie es ebenfalls sperren.").arg(andere.join(QStringLiteral(", ")));
    } else {
        text = tr("Sperre von „%1“ aufheben?\n\n"
                  "Der Starter ist mit allen Wertungen und Plätzen sofort wieder zu sehen und tritt zu Runden, die noch nicht begonnen haben, wieder an.").arg(name);
    }
    if (!(f.frage ? f.frage(titel, text)
                  : Systemmeldung::bestaetige(eltern, titel, text, sperren ? tr("Sperren") : tr("Sperre aufheben"),
                                              sperren ? QMessageBox::Warning : QMessageBox::Question)))
        return false;
    Starter *jetzt = findeStarter(*k.v, starterId); // während der Rückfrage kann sich alles geändert haben
    if (!jetzt || jetzt->gesperrt == sperren)
        return false;
    jetzt->gesperrt = sperren;

    const std::string zeit = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    QStringList hinweise;
    for (int i = 0; i < static_cast<int>(k.v->turniere.size()); ++i) {
        Turnier &t = k.v->turniere[static_cast<std::size_t>(i)];
        const Meldung *m = meldungVon(t, starterId);
        if (!m)
            continue;
        if (const QString wer = k.turnierBearbeitetVon ? k.turnierBearbeitetVon(t.id) : QString(); !wer.isEmpty()) {
            hinweise << tr("„%1“ wird an %2 bearbeitet: Im Turnierbericht fehlt dort der Vermerk mit der Uhrzeit, bitte unter „Besondere Vorkommnisse“ eintragen.").arg(anzeigeTitel(t, i), wer);
            if (!t.runden.empty())
                hinweise << tr("„%1“ wird an %2 bearbeitet. Das Feld der nächsten Runde passt dort „Weiter“ an.").arg(anzeigeTitel(t, i), wer);
            continue;
        }
        const int nr = m->startnummer;
        vermerkeSperre(t, nr, sperren, zeit);
        gleicheSperrenAb(*k.v, t, zeit);
        if (const std::string h = sperrHinweisErsteRunde(*k.v, t); sperren && !h.empty())
            hinweise << QStringLiteral("„%1“: %2").arg(anzeigeTitel(t, i), regelText(*k.v, t, kernText(h)));
        if (sperren)
            continue;
        // Während der Sperre angelegt: Er steht nicht in der ersten Runde.
        if (const std::string h = checkinRundenhinweis(*k.v, t, starterId, anzeigeTitel(t, i).toStdString()); !h.empty())
            hinweise << kernText(h);
        // Während der Sperre wurde die Runde begonnen: Das entscheidet die Turnierleitung.
        for (const Runde &r : t.runden)
            for (const Rundenausfall &a : r.ausfaelle)
                if (a.sperre && a.startnummer == nr)
                    hinweise << tr("„%1“: Nr. %2 fehlt in einer Runde, die inzwischen begonnen hat. Soll es dort noch gewertet werden, bitte den Ausfall von Hand entfernen.").arg(anzeigeTitel(t, i)).arg(nr);
    }
    if (k.geaendert)
        k.geaendert();
    if (k.verteile)
        k.verteile();
    if (k.veroeffentlicheSofort)
        if (const QString h = k.veroeffentlicheSofort(); !h.isEmpty())
            hinweise << h;
    if (!hinweise.isEmpty())
        melde(hinweise.join(QStringLiteral("\n\n")));
    return true;
}

} // namespace tz
