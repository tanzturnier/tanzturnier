#include "app/expertenmodus.h"
#include "app/paarsperre.h"

#include "app/sperrtext.h"
#include "app/systemmeldung.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QDateTime>

#include <algorithm>

namespace tz {

namespace {
QString tr(const char *text) { return QCoreApplication::translate("tz", text); }

// In allen Turnieren des Starters; liefert, was danach zu sagen ist.
QStringList trageSperreEin(const Kontext &k, int starterId, bool sperren)
{
    const std::string zeit = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    QStringList hinweise;
    for (int i = 0; i < static_cast<int>(k.v->turniere.size()); ++i) {
        const Turnier &t = k.v->turniere[static_cast<std::size_t>(i)];
        if (meldungVon(t, starterId))
            hinweise << sperreImTurnier(*k.v, i, starterId, sperren, zeit, k.turnierBearbeitetVon ? k.turnierBearbeitetVon(t.id) : QString());
    }
    return hinweise;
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
    const QString text = sperrRueckfrage(*k.v, starterId, sperren);
    if (!(f.frage ? f.frage(titel, text)
                  : Systemmeldung::bestaetige(eltern, titel, text, sperren ? tr("Sperren") : tr("Sperre aufheben"),
                                              sperren ? QMessageBox::Warning : QMessageBox::Question)))
        return false;
    Starter *jetzt = findeStarter(*k.v, starterId); // während der Rückfrage kann sich alles geändert haben
    if (!jetzt || jetzt->gesperrt == sperren)
        return false;
    jetzt->gesperrt = sperren;

    QStringList hinweise = trageSperreEin(k, starterId, sperren);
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
