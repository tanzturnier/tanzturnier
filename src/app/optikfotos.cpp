#include "optikfotos.h"

#include "ablaufplanansicht.h"
#include "druckdialog.h"
#include "hauptfenster.h"
#include "nativ/nativformular.h"
#include "seiten.h"
#include "systemmeldung.h"

#include <QMessageBox>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLabel>
#include <QMenu>
#include <QPixmap>
#include <QProcess>
#include <QScreen>
#include <QStackedWidget>
#include <QTimer>

#include <functional>

namespace tz {

namespace {

void warte(int ms)
{
    QEventLoop schleife;
    QTimer::singleShot(ms, &schleife, &QEventLoop::quit);
    schleife.exec();
}

bool fotografiere(const QString &pfad)
{
#ifdef Q_OS_MACOS
    // screencapture nimmt auch Titelleiste, Menüleiste und Materialien auf.
    QProcess::execute(QStringLiteral("/usr/sbin/screencapture"), {QStringLiteral("-x"), pfad});
#else
    if (QScreen *s = QGuiApplication::primaryScreen())
        s->grabWindow(0).save(pfad);
#endif
    return QFileInfo(pfad).size() > 0;
}

} // namespace

int schreibeOptikFotos(Hauptfenster &fenster, const QString &ordner)
{
    QDir ziel(ordner);
    if (!ziel.mkpath(QStringLiteral(".")))
        return 1;
    int fehler = 0;
    auto foto = [&](const char *name) {
        warte(900);
        const QString pfad = ziel.filePath(QString::fromLatin1(name) + QStringLiteral(".png"));
        if (!fotografiere(pfad)) {
            qWarning("Foto fehlgeschlagen: %s", qPrintable(pfad));
            ++fehler;
        }
    };
    fenster.schliesseTurnierfenster();
    const QRect platz = fenster.screen()->availableGeometry();
    fenster.setGeometry(platz.adjusted(20, 50, -20, -20));
    fenster.raise();
    // Mindestbreiten: Das Fenster muss auf kleine Bildschirme passen (1366 Pixel bei 125 % = 1093).
    qInfo("Mindestbreite Fenster: %d", fenster.minimumSizeHint().width());
    for (QStackedWidget *s : fenster.findChildren<QStackedWidget *>())
        for (int i = 0; i < s->count(); ++i)
            if (const int b = s->widget(i)->minimumSizeHint().width(); b > 600) {
                const auto *kopf = s->widget(i)->findChild<QLabel *>(QStringLiteral("ueberschrift"));
                qInfo("  Seite %s „%s“: %d", s->widget(i)->metaObject()->className(),
                      kopf ? qPrintable(kopf->text()) : "", b);
            }
    fenster.activateWindow();

    const std::pair<Seitenart, const char *> seiten[] = {
        {Seitenart::Veranstaltung, "01-veranstaltung"}, {Seitenart::Turniere, "02-turniere"},
        {Seitenart::Wertungsrichter, "03-wertungsrichter"}, {Seitenart::Starter, "04-starter"},
    };
    for (const auto &[art, name] : seiten) {
        fenster.zeigeSeite(art);
        foto(name);
    }
    fenster.zeigeSeite(Seitenart::Turnier, 0);
    foto("05-turnier");
    // Eingabe über das System im nativen Formular muss in der Veranstaltung ankommen.
    if (auto *f = fenster.veranstaltungSeite()->findChild<NativFormular *>()) {
        fenster.zeigeSeite(Seitenart::Veranstaltung);
        for (int n = 1; n <= 3; ++n) {
            const QString text = QStringLiteral("Tippprobe Ä %1").arg(n);
            // Jedes Mal vom Qt-Fenster aus, damit der Wechsel in das Systemformular geprüft wird.
            fenster.activateWindow();
            fenster.setFocus();
            warte(500);
            const bool geklickt = f->probeKlicken();
            warte(300);
            const bool getippt = geklickt && f->probeTippen(text);
            warte(900);
            const QString titel = QString::fromStdString(fenster.veranstaltung().titel);
            const bool ok = getippt && titel == text;
            qInfo("Tippprobe %d: %s (Titel jetzt „%s“)", n, ok ? "ok" : "FEHLER", qPrintable(titel));
            fehler += ok ? 0 : 1;
        }
        foto("08-tippprobe");
    }
    // Dialoge laufen wie im Betrieb modal; das Foto entsteht aus deren eigener Schleife.
    auto dialogfoto = [&](QDialog &d, const char *name, const std::function<void()> &zeige) {
        QTimer::singleShot(600, &d, [&] {
            foto(name);
            d.done(QDialog::Rejected);
        });
        zeige();
    };
    {
        DruckDialog d(fenster.veranstaltung(), 0, -1, ordner, &fenster);
        dialogfoto(d, "09-druckdialog", [&] { d.exec(); });
    }
    {
        AblaufplanAnsicht d("WDSF", "2027", &fenster);
        dialogfoto(d, "21-ablaeufe", [&] { d.exec(); });
    }
    {
        QMessageBox d(QMessageBox::Question, QStringLiteral("Turnier löschen"),
                      QStringLiteral("„Hauptgruppe C Standard“ mit Startliste und allen Wertungen löschen?"),
                      QMessageBox::Yes | QMessageBox::No, &fenster);
        dialogfoto(d, "10-rueckfrage", [&] { Systemmeldung::zeige(d, QStringLiteral("Turnier löschen")); });
    }
    // Übrige Dialoge über ihre Menüpunkte: Foto, dann alles schließen, was neu aufging.
    const std::pair<QString, const char *> menuepunkte[] = {
        {QStringLiteral("Sicherungen"), "11-sicherungen"},   {QStringLiteral("Webseiten"), "12-webexport"},
        {QStringLiteral("Check-in"), "13-checkin"},          {QStringLiteral("Startgeld"), "14-startgeld"},
        {QStringLiteral("Videoausgabe"), "15-video"},        {QStringLiteral("Kurzanleitung"), "16-kurzanleitung"},
        {QStringLiteral("Tastenkürzel"), "17-tastenkuerzel"}, {QStringLiteral("Über Tanzturnier"), "18-ueber"},
        {QStringLiteral("Bereitstellung im Netz"), "19-netz-bereitstellen"}, {QStringLiteral("im Netz suchen"), "20-netz-suchen"},
        {QStringLiteral("Startgelder festlegen"), "22-startgelder-festlegen"},
    };
    for (const auto &[text, name] : menuepunkte) {
        QAction *aktion = nullptr;
        for (QAction *a : fenster.findChildren<QAction *>())
            if (!aktion && !a->menu() && a->isEnabled() && a->text().remove(u'&').contains(text))
                aktion = a;
        if (!aktion) {
            qWarning("Kein Menüpunkt für: %s", qPrintable(text));
            continue;
        }
        const QWidgetList vorher = QApplication::topLevelWidgets();
        bool fertig = false;
        QTimer::singleShot(900, &fenster, [&] {
            foto(name);
            // Von oben nach unten, damit geschachtelte Dialoge sauber enden.
            for (int n = 0; n < 5 && QApplication::activeModalWidget(); ++n)
                QApplication::activeModalWidget()->close();
            for (QWidget *w : QApplication::topLevelWidgets())
                if (w->isVisible() && !vorher.contains(w)) {
                    qInfo("Dialog %s: %dx%d, mindestens %dx%d", name, w->width(), w->height(),
                          w->minimumSizeHint().width(), w->minimumSizeHint().height());
                    w->close();
                }
            fertig = true;
        });
        aktion->trigger();
        while (!fertig)
            warte(50);
        warte(200);
    }
    if (TurnierFenster *t = fenster.oeffneTurnierfenster(0)) {
        t->move(platz.topLeft() + QPoint(30, 50));
        t->raise();
        t->activateWindow();
        foto("06-turnierfenster-ablauf");
        t->waehleReiter(2);
        foto("07-turnierfenster-runden");
        t->close();
    }
    return fehler ? 1 : 0;
}

} // namespace tz
