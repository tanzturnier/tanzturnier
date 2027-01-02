#include "sicherungsanzeige.h"

#include "anzeigenamen.h"
#include "daten/sicherung.h"
#include "netzbetrieb.h"
#include "sicherungsdialog.h"
#include "systemfarben.h"
#include "veranstaltungsdatei.h"

#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QStatusBar>
#include <QTime>

#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

void zeigeErgebnis(QStatusBar *zeile, QLabel *status, const Sicherungsergebnis &r, Sicherungsanlass a)
{
    const QString zeit = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    if (r.zweitFehler.isEmpty() && !r.platzWarnung.isEmpty()) {
        status->setProperty("warnung", true);
        setzeTextrolle(status, Farbrolle::Fehler, true);
        status->setText(Texte::tr("Gesichert %1, Platte fast voll!").arg(zeit));
        status->setToolTip(kernText(r.platzWarnung));
        zeile->showMessage(kernText(r.platzWarnung), 10000);
    } else if (r.zweitFehler.isEmpty()) {
        status->setProperty("warnung", false);
        setzeTextrolle(status, Farbrolle::Keine);
        status->setText(Texte::tr("Gesichert %1").arg(zeit));
        status->setToolTip(Texte::tr("Letzte Sicherung (%1): %2")
                               .arg(kernText(anlassText(a)), QDir::toNativeSeparators(r.pfad)));
    } else {
        status->setProperty("warnung", true);
        setzeTextrolle(status, Farbrolle::Fehler, true);
        status->setText(Texte::tr("Gesichert %1, zweites Ziel fehlt!").arg(zeit));
        status->setToolTip(kernText(r.zweitFehler));
        zeile->showMessage(kernText(r.zweitFehler), 10000);
    }
}

} // namespace

// R13: Sicherungskopien (daten/sicherung.h), Stand der letzten Sicherung in der Statuszeile.
void baueSicherungsstatus(QWidget *fenster, QStatusBar *zeile, std::function<const Veranstaltung *()> veranstaltung, std::function<QString()> pfad)
{
    auto *sicherung = new Sicherungsdienst(fenster);
    sicherung->setzeQuelle(std::move(veranstaltung), std::move(pfad));
    sicherung->setzeEinstellungen(Sicherungseinstellungen::laden());
    auto *status = new QLabel(Texte::tr("Noch keine Sicherung"));
    status->setObjectName(QStringLiteral("sicherungsstatus"));
    zeile->addPermanentWidget(status);
    QObject::connect(sicherung, &Sicherungsdienst::gesichert, fenster,
                     [zeile, status](const Sicherungsergebnis &r, Sicherungsanlass a) { zeigeErgebnis(zeile, status, r, a); });
    QObject::connect(sicherung, &Sicherungsdienst::fehlgeschlagen, fenster, [zeile, status](const QString &meldung) {
        status->setProperty("warnung", true);
        setzeTextrolle(status, Farbrolle::Fehler, true);
        status->setText(Texte::tr("Sicherung fehlgeschlagen!"));
        status->setToolTip(meldung);
        zeile->showMessage(Texte::tr("Sicherung fehlgeschlagen: %1").arg(meldung), 10000);
    });
}

void zeigeSicherungen(const Fensterzugang &f, Veranstaltungsdatei &datei, std::function<void(const Veranstaltung &)> wiederhergestellt)
{
    // R13: nicht modal, ein Fenster je Hauptfenster.
    if (auto *offen = f.fenster->findChild<SicherungsDialog *>()) {
        offen->aktualisiere();
        offen->raise();
        offen->activateWindow();
        return;
    }
    auto *dlg = new SicherungsDialog(
        f.fenster->findChild<Sicherungsdienst *>(), [&v = f.v] { return &v; }, [&datei] { return datei.pfad(); },
        std::move(wiederhergestellt), f.fenster);
    dlg->setzeDateipruefung([&datei] { return datei.hindernis(); });
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
}

bool sichereJetzt(const Fensterzugang &f, Sicherungsanlass anlass, QString *fehler)
{
    if (f.nurAnsicht()) { // der Hauptrechner sichert beim Übernehmen; ohne Verbindung hier festhalten
        Netzbetrieb *nb = f.betrieb();
        const bool ok = nb && nb->modus() != Netzbetrieb::Modus::Aus && nb->sichereGehaltene(anlass == Sicherungsanlass::VorHerausnehmen ? Texte::tr("Vor dem Herausnehmen eines Starters") : Texte::tr("Vor dem Ersetzen von Runden"));
        if (!ok && fehler)
            *fehler = Texte::tr("Der Stand ließ sich an diesem Rechner nicht festhalten.");
        return ok;
    }
    auto *dienst = f.fenster->findChild<Sicherungsdienst *>();
    if (!dienst) {
        if (fehler)
            *fehler = Texte::tr("Keine Sicherung eingerichtet.");
        return false;
    }
    const Sicherungsergebnis r = dienst->ereignis(anlass);
    if (!r.ok && fehler)
        *fehler = r.fehler.isEmpty() ? Texte::tr("Die Sicherung ist ausgeschaltet.") : r.fehler;
    return r.ok;
}

} // namespace tz
