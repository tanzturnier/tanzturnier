// Selbsttest-Schritt Diagnose (docs/diagnose.md): Bedienspur, geschwärztes
// Bildschirmfoto, „Problem melden“ bis zum verschlossenen Bericht, Verbindungsprüfung.
// Schreibt nur in einen Wegwerfordner und sendet nichts.
#include "demo.h"
#include "daten/speicher.h"
#include "diagnose/flugschreiber.h"
#include "diagnose/versiegelung.h"
#include "diagnoseanbindung.h"
#include "digiseite.h"
#include "hauptfenster.h"
#include "lizenzdialog.h"
#include "problemdialog.h"
#include "turnierfenster.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>

#include <functional>

namespace tz {

namespace {

bool warteAuf(const std::function<bool()> &da, int ms = 15000)
{
    QElapsedTimer uhr;
    uhr.start();
    while (!da() && uhr.elapsed() < ms) {
        QEventLoop l;
        QTimer::singleShot(20, &l, &QEventLoop::quit);
        l.exec();
    }
    return da();
}

} // namespace

void diagnoseTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    const auto bild = [&](QWidget *w, const char *name) {
        if (!bildPfad.isEmpty())
            w->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-") + QLatin1String(name) + QStringLiteral(".png")));
    };
    QTemporaryDir ort;
    // Wartende Berichte dieses Rechners gehen den Selbsttest nichts an.
    const QByteArray netzVorher = qgetenv("TANZTURNIER_KEIN_NETZ");
    qputenv("TANZTURNIER_KEIN_NETZ", "1");
    const QByteArray schluesselVorher = berichtSchluessel();
    const Schluesselpaar paar = neuesSchluesselpaar();
    setzeBerichtSchluessel(paar.oeffentlich);

    // Ein früherer Lauf, der mit Bericht abstürzte.
    const QString alt = ort.filePath(QStringLiteral("d/laeufe/20260101-000000-000-1"));
    QDir().mkpath(alt);
    for (const auto &[name, text] : {std::pair{"ablauf.log", "alt\n"}, {Flugschreiber::kGemeldet, "KMT-427"}}) {
        QFile g(alt + QLatin1Char('/') + QLatin1String(name));
        if (g.open(QIODevice::WriteOnly))
            g.write(text);
    }
    if (!Flugschreiber::starte(ort.filePath(QStringLiteral("d")), QStringLiteral("Selbsttest")))
        return pruefe(false, QStringLiteral("Diagnose: Flugschreiber startet"));
    f.diagnose()->starte();
    auto *hinweis = f.findChild<QMessageBox *>(QStringLiteral("absturzhinweis"));
    pruefe(hinweis && hinweis->text().contains(QStringLiteral("KMT-427")) && !hinweis->isModal(),
           QStringLiteral("Diagnose: Hinweis mit Berichtsnummer nach einem Absturz, ohne die Arbeit zu sperren"));
    if (hinweis) {
        bild(hinweis, "absturzhinweis");
        hinweis->close();
    }

    auto v = demoVeranstaltung();
    auto &t = v.turniere[0];
    t.runden.resize(1);
    for (auto &tanz : t.runden.front().wertungen)
        for (auto &paare : tanz)
            std::ranges::fill(paare, 0);
    t.ablauf = {};
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.runde = 0;
    QString fehler;
    const QString datei = ort.filePath(QStringLiteral("probe.json"));
    f.schliesseDatei();
    if (!speichere(v, datei, &fehler) || !f.oeffneVeranstaltungsdatei(datei, &fehler))
        pruefe(false, QStringLiteral("Diagnose: Veranstaltung öffnen %1").arg(fehler));
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    auto *seite = tf->findChild<DigiSeite *>();
    if (seite)
        seite->zeigeEinrichtung(0);
    warteAuf([] { return false; }, 100);

    // VA-3: Ohne Zugang für die App (hier läuft er nie) versprach die Seite, die App finde das Turnier von selbst.
    {
        const bool vorher = f.server().browserwertung();
        f.server().setzeBrowserwertung(true);
        if (seite)
            seite->zeigeEinrichtung(0);
        auto *info = seite ? seite->einrichtung()->findChild<QLabel *>(QStringLiteral("digiInfo")) : nullptr;
        pruefe(info && !f.server().appPort() && info->text().contains(QStringLiteral("Die Digi-App ist gerade nicht erreichbar"))
                   && info->text().contains(QStringLiteral("QR-Code")) && !info->text().contains(QStringLiteral("von selbst")),
               QStringLiteral("Diagnose: Digi-Seite nennt den fehlenden Zugang für die App (%1)").arg(info ? info->text() : QString()));
        f.server().setzeBrowserwertung(vorher);
    }

    for (QCheckBox *b : tf->findChildren<QCheckBox *>())
        if (b->text() == QStringLiteral("PINs anzeigen"))
            b->setChecked(true);
    warteAuf([] { return false; }, 100);
    // PIN-Spalte auf dem Foto schwarz, der Rest nicht.
    QTableWidget *liste = nullptr;
    const auto tabellen = tf->findChildren<QTableWidget *>();
    for (QTableWidget *w : tabellen)
        if (w->property("tzGeheim").isValid())
            liste = w;
    bool schwarz = false, sonst = false;
    if (liste && liste->rowCount() && liste->columnWidth(1) > 10) {
        const QList<QImage> fotos = fensterbilder();
        for (const QImage &b : fotos) {
            if (b.size() != liste->window()->size() * tf->devicePixelRatio())
                continue;
            const auto einfarbig = [&](int spalte) {
                const QRect z(liste->columnViewportPosition(spalte), liste->rowViewportPosition(0), liste->columnWidth(spalte), liste->rowHeight(0));
                const QRect r(liste->viewport()->mapTo(liste->window(), z.topLeft()), z.size());
                for (int y = r.top() + 1; y < r.bottom(); ++y)
                    for (int x = r.left() + 1; x < r.right(); ++x)
                        if (b.pixelColor(QPoint(x, y) * tf->devicePixelRatio()) != QColor(Qt::black))
                            return false;
                return true;
            };
            schwarz = einfarbig(1);
            sonst = !einfarbig(0);
            if (!bildPfad.isEmpty())
                b.save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-geschwaerzt.png")));
        }
    }
    pruefe(schwarz && sonst, QStringLiteral("Diagnose: PIN-Spalte auf dem Bild für den Bericht geschwärzt"));

    if (auto *knopf = tf->findChild<QPushButton *>(QStringLiteral("verbindungPruefen"))) {
        // Echte Mausereignisse: click() liefe an der Bedienspur vorbei.
        for (const QEvent::Type art : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
            const QPointF p = knopf->rect().center();
            QMouseEvent e(art, p, knopf->mapToGlobal(p), Qt::LeftButton, art == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(knopf, &e);
        }
        QDialog *d = tf->findChild<QDialog *>(QStringLiteral("verbindungspruefung"));
        pruefe(d && warteAuf([d] { return d->findChildren<QLabel *>().size() > 1; }), QStringLiteral("Diagnose: Verbindungsprüfung nennt Befunde"));
        if (d) {
            bild(d, "verbindung");
            d->close();
        }
    } else {
        pruefe(false, QStringLiteral("Diagnose: „Verbindung prüfen“ im Reiter Digis"));
    }

    const QString pin = f.server().digi().pin(t.wertungsrichterIds.front());
    Flugschreiber::vermerke(QStringLiteral("Probe PIN=%1").arg(pin));
    f.diagnose()->meldeProblem();
    ProblemDialog *d = f.diagnose()->offenerDialog();
    pruefe(d && d->isVisible(), QStringLiteral("Diagnose: „Problem melden“ öffnet"));
    if (d) {
        d->text()->setPlainText(QStringLiteral("Tablet 3 geht nicht"));
        bild(d, "problem");
        d->sende();
        const bool fertig = warteAuf([d] { return !d->nummer().isEmpty(); });
        const QStringList l = ausgang(ort.filePath(QStringLiteral("d")));
        std::optional<Geoeffnet> g;
        if (QFile b(l.value(0)); fertig && l.size() == 1 && b.open(QIODevice::ReadOnly))
            g = entsiegele(b.readAll(), paar.privat);
        const Dateiliste inhalt = g ? entpackeZip(g->inhalt) : Dateiliste();
        QStringList namen;
        QByteArray texte;
        for (const auto &[name, daten] : inhalt) {
            namen << name;
            if (!name.endsWith(QLatin1String(".png")))
                texte += daten;
        }
        const auto hat = [&namen](const char *n) { return !namen.filter(QLatin1String(n)).isEmpty(); };
        pruefe(g && g->kopf[QStringLiteral("nummer")].toString() == d->nummer() && hat("problem.txt") && hat("bild-1.png") && hat("system.json")
                   && hat("verbindung.txt") && hat("digiprotokoll-kurz") && hat("ablauf.log") && texte.contains("Tablet 3 geht nicht"),
               QStringLiteral("Diagnose: Bericht %1 verschlossen im Ausgang (%2)").arg(d->nummer(), namen.join(QStringLiteral(", "))));
        pruefe(!hat("veranstaltung.json") && !pin.isEmpty() && !texte.contains(pin.toUtf8()),
               QStringLiteral("Diagnose: Veranstaltungsdatei nur auf Wunsch, keine PIN im Bericht"));
        pruefe(texte.contains("„Verbindung prüfen …“"), QStringLiteral("Diagnose: Bedienung steht im Protokoll"));
        bild(d, "berichtsnummer");
        d->close();
    }
    {
        // Über einem offenen Dialog muss der Bericht bedienbar sein, also vor ihm und modal.
        LizenzDialog lizenz(&f);
        lizenz.setWindowModality(Qt::ApplicationModal);
        lizenz.show();
        if (auto *melden = f.findChild<QAction *>(QStringLiteral("problemMelden")))
            melden->trigger();
        ProblemDialog *p = f.diagnose()->offenerDialog();
        pruefe(p && p->isVisible() && p->parentWidget() == &lizenz && QApplication::activeModalWidget() == p,
               QStringLiteral("Diagnose: „Problem melden“ geht auch bei offenem Dialog"));
        if (p) {
            // R4-DS-1: Der gespeicherte Bericht enthält Protokolle und Bilder, andere Konten lesen ihn nicht.
            const QString bericht = ort.filePath(QStringLiteral("bericht.zip"));
            p->speichere(bericht);
            const bool da = warteAuf([&bericht] { return QFileInfo::exists(bericht); });
            bool eigen = da;
#ifndef Q_OS_WIN
            eigen = da && !(QFile::permissions(bericht) & (QFileDevice::ReadGroup | QFileDevice::ReadOther));
#endif
            pruefe(eigen, QStringLiteral("Diagnose: R4-DS-1 gespeicherter Bericht nur für das eigene Konto lesbar"));
            p->close();
        }
    }
    f.schliesseTurnierfenster();
    f.schliesseDatei();
    f.setzeVeranstaltung(Veranstaltung{});
    Flugschreiber::beende();
    setzeBerichtSchluessel(schluesselVorher);
    if (netzVorher.isNull())
        qunsetenv("TANZTURNIER_KEIN_NETZ");
    else
        qputenv("TANZTURNIER_KEIN_NETZ", netzVorher);
}

} // namespace tz
