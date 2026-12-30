// Selbsttest-Schritt „schutz“: dieselbe Veranstaltung in zwei Programmfenstern, von
// anderer Seite geänderte Datei, Mausrad über Feldern in rollenden Listen und Seiten.
#include "demo.h"
#include "daten/dateisperre.h"
#include "daten/sicherung.h"
#include "daten/speicher.h"
#include "hauptfenster.h"
#include "ordner.h"
#include "seiten.h"

#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QWheelEvent>

#include <functional>

namespace tz {

namespace {

using Pruefe = std::function<void(bool, const QString &)>;

QMessageBox *fremdfrage(Hauptfenster &f)
{
    for (auto *b : f.findChildren<QMessageBox *>(QStringLiteral("fremdeAenderung")))
        if (b->isVisible())
            return b;
    return nullptr;
}

void doppeltOeffnen(Hauptfenster &f, const Pruefe &pruefe)
{
    QTemporaryDir tmp;
    QString fehler;
    const QString a = ordner::neu(tmp.path(), QStringLiteral("Sperrprobe"), QStringLiteral("2027-05-01"), QString(), &fehler);
    const QString b = ordner::neu(tmp.path(), QStringLiteral("Andere"), QStringLiteral("2027-05-02"), QString(), &fehler);
    pruefe(!a.isEmpty() && !b.isEmpty() && f.oeffneVeranstaltungsdatei(a, &fehler), QStringLiteral("Dateisperre: Veranstaltung geöffnet %1").arg(fehler));
    int fragen = 0;
    f.setzeSperrfrage([&](const QString &, const QString &) {
        ++fragen;
        return false;
    });

    // Zweites Programmfenster: eigenes Hauptfenster mit eigener Sperre.
    {
        Hauptfenster zweites;
        const bool andere = zweites.oeffneVeranstaltungsdatei(b, &fehler);
        QString grund;
        const bool nochmal = zweites.oeffneVeranstaltungsdatei(a, &grund);
        pruefe(andere && !nochmal && grund.contains(QStringLiteral("schon in einem anderen Fenster")) && zweites.pfad() == b
                   && zweites.veranstaltung().titel == "Andere",
               QStringLiteral("Dateisperre: zweites Öffnen abgelehnt, das zweite Fenster behält seine Veranstaltung (%1)").arg(grund));
        pruefe(f.oeffneVeranstaltungsdatei(a, &fehler), QStringLiteral("Dateisperre: dieselbe Datei im selben Fenster erneut öffnen geht %1").arg(fehler));
        f.oeffneVeranstaltungsdatei(tmp.filePath(QStringLiteral("gibt-es-nicht.json")), &fehler);
        pruefe(f.pfad() == a && Dateisperre::belegt(a), QStringLiteral("Dateisperre: ein gescheitertes Öffnen gibt die offene Veranstaltung nicht frei"));
        f.schliesseDatei();
        pruefe(zweites.oeffneVeranstaltungsdatei(a, &fehler) && !Dateisperre::belegt(b),
               QStringLiteral("Dateisperre: nach dem Schließen öffnet das zweite Fenster, die vorige ist frei %1").arg(fehler));
        zweites.schliesseDatei();
    }

    // Eintrag eines anderen Rechners (Netzlaufwerk): Rückfrage, „Nein“ öffnet nicht, „Ja“ übernimmt.
    {
        QFile s(Dateisperre::sperrdatei(a));
        const bool angelegt = s.open(QIODevice::WriteOnly) && s.write("4711\ntanzturnier\nturnierbuero-2\n") > 0;
        s.close();
        const bool nein = !f.oeffneVeranstaltungsdatei(a, &fehler) && fragen == 1 && fehler.contains(QStringLiteral("turnierbuero-2"));
        QString text;
        f.setzeSperrfrage([&](const QString &, const QString &t) {
            text = t;
            return true;
        });
        pruefe(angelegt && nein && f.oeffneVeranstaltungsdatei(a, &fehler) && text.contains(QStringLiteral("turnierbuero-2")),
               QStringLiteral("Dateisperre: anderer Rechner nur nach Rückfrage %1").arg(fehler));
    }

    // Eigenes Speichern, auch mehrfach und nach dem Wiederherstellen, fragt nie.
    Veranstaltung v = f.veranstaltung();
    bool ruhig = true;
    for (int i = 0; i < 3; ++i)
        ruhig = ruhig && f.speichereJetzt(&fehler) && !fremdfrage(f);
    pruefe(ruhig, QStringLiteral("Dateistand: eigenes Speichern ohne Rückfrage %1").arg(fehler));

    // Jemand anders schreibt die Datei: nicht überschreiben, sichtbar melden, einmal fragen.
    v.titel = "Fremder Stand";
    pruefe(speichere(v, a, &fehler), QStringLiteral("Dateistand: fremder Stand geschrieben"));
    QString grund;
    Veranstaltung datei;
    const bool gehalten = !f.speichereJetzt(&grund) && lade(a, datei) && datei.titel == "Fremder Stand";
    QMessageBox *frage = fremdfrage(f);
    const bool nochmal = !f.speichereJetzt(&grund) && fremdfrage(f) == frage && frage;
    pruefe(gehalten && nochmal && !grund.isEmpty(), QStringLiteral("Dateistand: fremde Änderung bleibt stehen, eine Rückfrage (%1)").arg(grund));
    if (frage) {
        frage->findChild<QPushButton *>(QStringLiteral("fremdUeberschreiben"))->click();
        QApplication::processEvents();
    }
    const auto sich = sicherungen(a);
    Veranstaltung gesichert;
    pruefe(lade(a, datei) && datei.titel == "Sperrprobe" && !fremdfrage(f) && !sich.isEmpty()
               && sich.first().anlass == Sicherungsanlass::VorUeberschreiben && lade(sich.first().pfad, gesichert) && gesichert.titel == "Fremder Stand"
               && f.speichereJetzt(&fehler),
           QStringLiteral("Dateistand: „Überschreiben“ sichert den fremden Stand vorher, danach speichert das Fenster wieder"));
    f.setzeSperrfrage({});
    f.schliesseDatei();
}

QString wert(const QWidget *w)
{
    if (auto *c = qobject_cast<const QComboBox *>(w))
        return QString::number(c->currentIndex()) + c->currentText();
    return qobject_cast<const QAbstractSpinBox *>(w)->text();
}

void rolle(QWidget *w, int schritt)
{
    const QPoint mitte = w->rect().center();
    QWheelEvent rad(mitte, w->mapToGlobal(mitte), QPoint(), QPoint(0, schritt), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(w, &rad);
}

void mausrad(Hauptfenster &f, const Pruefe &pruefe)
{
    f.setzeVeranstaltung(demoVeranstaltung());
    f.zeigeSeite(Seitenart::Startliste, 0);
    QApplication::processEvents();
    QTableWidget *tab = f.startlisteSeite()->tabelle();
    const auto vorher = f.veranstaltung().turniere.front().meldungen;
    int gerollt = 0;
    QStringList geaendert;
    for (int spalte = 4; spalte <= 7; ++spalte)
        if (auto *feld = qobject_cast<QComboBox *>(tab->cellWidget(0, spalte))) {
            const QString alt = wert(feld);
            rolle(feld, -120);
            ++gerollt;
            if (wert(feld) != alt)
                geaendert << tab->horizontalHeaderItem(spalte)->text();
        }
    const auto &nachher = f.veranstaltung().turniere.front().meldungen;
    pruefe(gerollt >= 3 && geaendert.isEmpty() && nachher.front().anwesenheit == vorher.front().anwesenheit && nachher.front().status == vorher.front().status,
           QStringLiteral("Startliste: Mausrad verstellt weder Anwesenheit noch Meldung (%1 Felder; verstellt: %2)").arg(gerollt).arg(geaendert.join(u',')));

    // Alle Seiten: kein Auswahl-, Zahlen- oder Datumsfeld, das in etwas Rollbarem liegt, folgt dem Rad.
    int felder = 0;
    geaendert.clear();
    for (int s = 0; s < static_cast<int>(Seitenart::Video); ++s) {
        f.zeigeSeite(static_cast<Seitenart>(s), 0);
        QApplication::processEvents();
        for (QWidget *w : f.findChildren<QWidget *>()) {
            if ((!qobject_cast<QComboBox *>(w) && !qobject_cast<QAbstractSpinBox *>(w)) || !w->isVisible() || !w->isEnabled())
                continue;
            bool rollbar = false;
            for (QWidget *p = w->parentWidget(); p && !p->isWindow(); p = p->parentWidget())
                rollbar = rollbar || qobject_cast<QAbstractScrollArea *>(p);
            if (!rollbar)
                continue;
            ++felder;
            const QString alt = wert(w);
            rolle(w, -120);
            rolle(w, -120);
            if (wert(w) != alt)
                geaendert << QStringLiteral("%1/%2 %3").arg(s).arg(QLatin1String(w->metaObject()->className()), alt);
        }
    }
    pruefe(felder > 20 && geaendert.isEmpty(),
           QStringLiteral("Mausrad: %1 Felder in rollenden Listen und Seiten behalten ihren Wert; verstellt: %2").arg(felder).arg(geaendert.join(QStringLiteral(", "))));
}

} // namespace

void schutzTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    qInfo("Dateisperre und Mausrad");
    f.schliesseDatei();
    doppeltOeffnen(f, pruefe);
    mausrad(f, pruefe);
}

} // namespace tz
