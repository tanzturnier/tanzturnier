#include "hilfemenue.h"

#include "assistentanbindung.h"
#include "diagnoseanbindung.h"
#include "hauptfenster.h"
#include "hilfefenster.h"
#include "lizenzdialog.h"
#include "lizenzendialog.h"
#include "updateanbindung.h"
#include "verbandsaktionen.h"

#include <QAction>
#include <QCoreApplication>
#include <QDate>
#include <QMenu>
#include <QMenuBar>

#include <optional>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

// Hilfe (B17) als letztes Menü, also nach „Netzwerk“. Bleibt auch am
// Arbeitsplatz „nur Ansicht“ bedienbar.
Hilfeteile baueHilfemenue(Hauptfenster *fenster, Verbandsaktionen *verband)
{
    Hilfeteile teile;
    QMenu *hilfe = fenster->menuBar()->addMenu(Texte::tr("&Hilfe"));
    hilfe->setObjectName(QStringLiteral("hilfemenue"));
    hilfe->addAction(Texte::tr("&Kurzanleitung …"), fenster, [fenster] { zeigeKurzanleitung(fenster); });
    hilfe->addAction(Texte::tr("&Tastenkürzel …"), fenster, [fenster] { zeigeTastenkuerzel(fenster, fenster->menuBar()); });
    hilfe->addSeparator();
    teile.diagnose = new DiagnoseAnbindung(fenster);
    teile.diagnose->baueMenue(hilfe);
    teile.assistent = new AssistentAnbindung(fenster);
    teile.assistent->baueMenue(hilfe);
    hilfe->addSeparator();
    QAction *lizenz = hilfe->addAction(Texte::tr("Programml&izenz …"), verband, &Verbandsaktionen::zeigeLizenz);
    QObject::connect(hilfe, &QMenu::aboutToShow, lizenz, [lizenz] {
        const QString h = lizenzablaufHinweis(eingetrageneLizenz(), QDate::currentDate());
        lizenz->setText(h.isEmpty() ? Texte::tr("Programml&izenz …") : Texte::tr("Programml&izenz (%1) …").arg(h));
    });
    hilfe->addAction(Texte::tr("Lizenzen &Dritter …"), fenster, [fenster] {
        LizenzenDialog d(fenster);
        d.exec();
    });
    hilfe->addSeparator();
    teile.update = new UpdateAnbindung(fenster);
    teile.update->baueMenue(hilfe);
    fenster->server().digiApp = [update = teile.update]() -> std::optional<Webserver::AppPaket> {
        const auto d = update->digiApp();
        return d ? std::optional(Webserver::AppPaket{d->version, d->pfad, d->sha256}) : std::nullopt;
    };
    hilfe->addSeparator();
    QAction *ueber = hilfe->addAction(Texte::tr("Über &Tanzturnier …"), fenster, [fenster] { zeigeUeber(fenster); });
    ueber->setObjectName(QStringLiteral("ueberAktion"));
    ueber->setMenuRole(QAction::AboutRole); // macOS: im Programmmenü
    return teile;
}

} // namespace tz
