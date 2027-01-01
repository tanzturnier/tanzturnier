// Selbsttest-Schritt „Übersicht der Abläufe“, allein: TANZTURNIER_SELBSTTEST_TEIL=ablaufuebersicht.
// Anlass: Rückmeldung eines Anwenders vom 2027-01-01. Senioren Gold Cup und Senioren Diamond Cup waren in der Übersicht
// nicht zu finden, und hinter „Turnierleitung entscheidet“ war die nächste Runde abgeschnitten.
#include "ablaufplanansicht.h"
#include "anzeigenamen.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QStyle>
#include <QTabWidget>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <functional>

namespace tz {

void ablaufuebersichtTest(const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    const auto warte = [] {
        for (int i = 0; i < 6; ++i)
            QApplication::processEvents();
    };
    AblaufplanAnsicht u("DTV", "2027", nullptr);
    u.show();
    QTreeWidget *b = u.uebersicht();
    const QString gold = AblaufplanAnsicht::tr("%1 Cup").arg(kernText("Senioren Gold")), diamond = AblaufplanAnsicht::tr("%1 Cup").arg(kernText("Senioren Diamond"));
    const auto goldZeile = b->findItems(gold, Qt::MatchEndsWith | Qt::MatchRecursive), diamondZeile = b->findItems(diamond, Qt::MatchEndsWith | Qt::MatchRecursive);
    pruefe(goldZeile.size() == 1 && diamondZeile.size() == 1 && !goldZeile.front()->text(3).isEmpty() && diamondZeile.front()->text(3).isEmpty(),
           QStringLiteral("Ablaufübersicht: Senioren Gold Cup und Senioren Diamond Cup stehen unter ihrem Namen"));
    if (goldZeile.size() == 1) {
        u.oeffnePlan(goldZeile.front());
        pruefe(u.artauswahl()->currentText().endsWith(gold) && u.plan().fehler.empty(), QStringLiteral("Ablaufübersicht: Gold Cup öffnet seinen Plan"));
    }
    if (diamondZeile.size() == 1)
        pruefe(diamondZeile.front()->child(1)->text(3).section(u'\n', 0, 0).contains(anzeigeRundenname(QStringLiteral("2. Zwischenrunde"))),
               QStringLiteral("Ablaufübersicht: nächste Runde steht vor dem Sonderfall"));
    u.findChild<QTabWidget *>()->setCurrentIndex(0);
    b->expandAll();
    for (const int breite : {1000, 760}) {
        u.resize(breite, 760);
        warte();
        QStringList knapp;
        for (QTreeWidgetItemIterator it(b); *it; ++it) {
            const int hoehe = b->visualItemRect(*it).height();
            const QRect platz(0, 0, b->columnWidth(3) - 2 * (b->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, b) + 1), 10000);
            if (b->fontMetrics().boundingRect(platz, Qt::TextWordWrap, (*it)->text(3)).height() > hoehe)
                knapp << (*it)->text(0);
        }
        pruefe(knapp.isEmpty(), QStringLiteral("Ablaufübersicht: Spalte „Danach“ ist bei Breite %1 ganz zu lesen (%2)").arg(breite).arg(knapp.join(QStringLiteral(", "))));
    }
    if (!bildPfad.isEmpty()) {
        u.resize(1000, 760);
        warte();
        const QString pfad = QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablaufuebersicht.png"));
        pruefe(u.grab().save(pfad), QStringLiteral("Bildschirmfoto %1").arg(pfad));
    }
}

} // namespace tz
