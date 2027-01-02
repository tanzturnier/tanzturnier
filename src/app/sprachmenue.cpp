#include "sprachmenue.h"

#include "sprache.h"

#include <QActionGroup>
#include <QMenu>
#include <QMessageBox>

namespace tz {

void baueSprachmenue(QMenu *menue, QWidget *fenster, const std::function<bool()> &sofort)
{
    // Beide Sprachen im Namen und Sprachnamen in der eigenen Sprache, damit
    // man auch aus einer fremden Oberfläche zurückfindet.
    QMenu *m = menue->addMenu(QStringLiteral("Sprache / Language"));
    m->setObjectName(QStringLiteral("sprachmenue"));
    auto *gruppe = new QActionGroup(m);
    const auto eintrag = [&](const QString &text, Oberflaechensprache s) {
        QAction *a = m->addAction(text);
        a->setCheckable(true);
        a->setChecked(gewaehlteSprache() == s);
        a->setData(s == Oberflaechensprache::Englisch ? QStringLiteral("en") : QStringLiteral("de"));
        gruppe->addAction(a);
        QObject::connect(a, &QAction::triggered, fenster, [s, fenster, sofort] {
            if (s == gewaehlteSprache())
                return;
            setzeGewaehlteSprache(s);
            if (s == aktiveSprache() || (sofort && sofort()))
                return;
            QMessageBox::information(fenster, QStringLiteral("Sprache / Language"),
                                     QStringLiteral("Die Sprache wechselt beim nächsten Programmstart.\n\n"
                                                    "The language changes the next time the program starts."));
        });
        return a;
    };
    eintrag(QStringLiteral("Deutsch"), Oberflaechensprache::Deutsch);
    eintrag(QStringLiteral("English"), Oberflaechensprache::Englisch)
        ->setEnabled(englischVerfuegbar());
}

} // namespace tz
