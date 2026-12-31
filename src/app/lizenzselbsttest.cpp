// Selbsttest-Schritt Lizenz: eintragen, Tippfehler und falschen Namen ablehnen,
// entfernen. Das Geheimnis ist weggeworfen und steckt in keinem Paket.
#include "lizenzdialog.h"
#include "lizenzendialog.h"

#include <QListWidget>
#include <QPlainTextEdit>

#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include <functional>

namespace tz {

// Beschriftungen, Felder und Knöpfe, die niedriger sind als ihr Inhalt oder ein anderes überdecken (auch layoutselbsttest.cpp;
// dort mit `grob`: ein Punkt Spiel für Tabellenzeilen, ohne Überdeckung, weil Inhalt hinter die Knopfreihe rollt).
QStringList gequetscht(const QWidget &fenster, bool grob)
{
    QStringList fund;
    QList<QWidget *> teile;
    for (QWidget *w : fenster.findChildren<QWidget *>())
        if (w->isVisible() && !qobject_cast<QAbstractSpinBox *>(w->parentWidget()) && !qobject_cast<QComboBox *>(w->parentWidget()) // deren Innenleben
            && (qobject_cast<QLabel *>(w) || qobject_cast<QLineEdit *>(w) || qobject_cast<QPushButton *>(w)))
            teile << w;
    const auto lage = [&](const QWidget *w) { return QRect(w->mapTo(&fenster, QPoint()), w->size()); };
    for (qsizetype i = 0; i < teile.size(); ++i) {
        const QWidget *w = teile.at(i);
        const int noetig = w->hasHeightForWidth() ? w->heightForWidth(w->width()) : w->minimumSizeHint().height();
        if (w->height() + (grob ? 1 : 0) < noetig)
            fund << QStringLiteral("%1 %2 < %3").arg(QLatin1String(w->metaObject()->className())).arg(w->height()).arg(noetig);
        for (qsizetype j = i + 1; !grob && j < teile.size(); ++j)
            if (lage(w).intersects(lage(teile.at(j))))
                fund << QStringLiteral("%1 und %2 überdecken sich").arg(QLatin1String(w->metaObject()->className()), QLatin1String(teile.at(j)->metaObject()->className()));
    }
    return fund;
}

void lizenzTest(const std::function<void(bool, const QString &)> &pruefe)
{
    const QByteArray geheimnis = QByteArray::fromHex("aaa527ced30e4db74f899c46855bc1c8ce51469b0e4d25922095571ec03bb602");
    const QString gueltig = QStringLiteral("AQBNJ-3PPM3-F2S93-Y9WK2-2H6EA");
    const QString abgelaufen = QStringLiteral("D0V0Q-DV8T7-QX9KN-GHTEN-SQXV7");
    const QString name = QStringLiteral("TSC Musterstadt e. V.");
    const GespeicherteLizenz vorher = gespeicherteLizenz(); // die echte Lizenz dieses Rechners
    speichereLizenz({}, {});
    {
        LizenzDialog d(nullptr, {geheimnis});
        pruefe(!d.eintragen()->isEnabled() && d.entfernen()->isHidden() && d.standText().contains(QStringLiteral("DTV: nicht freigeschaltet")),
               QStringLiteral("Lizenz: ohne Eintrag ist kein Modul frei"));
        d.eingabe()->setText(gueltig);
        const bool ohneName = !d.eintragen()->isEnabled();
        d.name()->setText(QStringLiteral("TSC Musterstadt"));
        const bool falscherName = !d.eintragen()->isEnabled();
        d.name()->setText(name);
        QString tipp = gueltig;
        tipp[3] = tipp[3] == QLatin1Char('A') ? QLatin1Char('B') : QLatin1Char('A');
        d.eingabe()->setText(tipp);
        const bool tippfehler = !d.eintragen()->isEnabled();
        d.eingabe()->setText(abgelaufen);
        pruefe(ohneName && falscherName && tippfehler && !d.eintragen()->isEnabled(),
               QStringLiteral("Lizenz: ohne oder mit falschem Namen, Tippfehler und abgelaufene abgelehnt"));
        // Für ein Turnier aus der Laufzeit geht die abgelaufene noch.
        d.setzeTurniertag(pruefeLizenz(name, abgelaufen, {geheimnis}, QDate::currentDate()).lizenz.bis);
        const bool nachtraeglich = d.eintragen()->isEnabled();
        d.setzeTurniertag({});
        pruefe(nachtraeglich && !d.eintragen()->isEnabled(), QStringLiteral("Lizenz: abgelaufene nur für ein Turnier aus der Laufzeit eintragbar"));
        d.name()->setText(QStringLiteral("tsc musterstadt ev"));
        d.eingabe()->setText(gueltig.toLower().remove(QLatin1Char('-')));
        d.eintragen()->click();
        pruefe(d.standText().contains(QStringLiteral("tsc musterstadt ev")) && d.standText().contains(QStringLiteral("DTV: freigeschaltet"))
                   && d.standText().contains(QStringLiteral("WDSF: freigeschaltet")) && !d.entfernen()->isHidden(),
               QStringLiteral("Lizenz: eingetragen (Schreibweise egal), Inhaber und Module angezeigt"));
        pruefe(!eingetrageneLizenz().erlaubt(Lizenzmodul::Dtv), QStringLiteral("Lizenz: fremdes Geheimnis schaltet das Programm nicht frei"));
        d.entfernen()->click();
        pruefe(gespeicherteLizenz().schluessel.isEmpty() && d.eintragen()->isEnabled(),
               QStringLiteral("Lizenz: entfernt, Name und Schlüssel bleiben zum Wiedereintragen in den Feldern"));
    }
    {
        // Im offenen Fenster: Jede Änderung der Anzeige muss Platz bekommen, ohne dass jemand am Fenster zieht.
        LizenzDialog d(nullptr, {geheimnis});
        d.show();
        QStringList fund;
        const auto schritt = [&](const QString &was) {
            for (int i = 0; i < 3; ++i) // Qt reicht eine Änderung Layout für Layout nach außen
                QApplication::processEvents();
            for (const QString &f : gequetscht(d, false))
                fund << was + QStringLiteral(": ") + f;
        };
        schritt(QStringLiteral("leer"));
        d.eingabe()->setText(gueltig);
        d.name()->setText(QStringLiteral("TSC Musterstadt"));
        schritt(QStringLiteral("falscher Name"));
        d.name()->setText(name);
        schritt(QStringLiteral("gültig"));
        d.eintragen()->click();
        schritt(QStringLiteral("eingetragen"));
        d.entfernen()->click();
        schritt(QStringLiteral("entfernt"));
        pruefe(fund.isEmpty(), QStringLiteral("Lizenz: nichts abgeschnitten oder überdeckt, wenn sich die Anzeige ändert %1").arg(fund.join(QStringLiteral("; "))));
    }
    Lizenzpruefung p{Lizenzbefund::Gueltig, {QStringLiteral("x"), {}, QDate(2027, 1, 1), QDate(2027, 12, 31)}};
    pruefe(lizenzablaufHinweis(p, QDate(2027, 11, 30)).isEmpty() && lizenzablaufHinweis(p, QDate(2027, 12, 19)).contains(QStringLiteral("12"))
               && !lizenzablaufHinweis(p, QDate(2027, 12, 31)).isEmpty(),
           QStringLiteral("Lizenz: Hinweis ab 30 Tagen vor dem Ablauf"));
    speichereLizenz(vorher.inhaber, vorher.schluessel);

    LizenzenDialog dritte;
    QString alle;
    for (int i = 0; i < dritte.liste()->count(); ++i) {
        dritte.liste()->setCurrentRow(i);
        alle += dritte.text()->toPlainText();
    }
    pruefe(dritte.liste()->count() >= 8 && dritte.text()->toPlainText().isEmpty() == false
               && alle.contains(QStringLiteral("EUROPEAN UNION PUBLIC LICENCE")) && alle.contains(QStringLiteral("GNU LESSER GENERAL PUBLIC LICENSE"))
               && alle.contains(QStringLiteral("HarfBuzz")) && alle.contains(QStringLiteral("SIL Open Font License")),
           QStringLiteral("Lizenzen Dritter: alle Texte eingebettet (EUPL, LGPL, Qt-Bestandteile, Schrift)"));
}

} // namespace tz
