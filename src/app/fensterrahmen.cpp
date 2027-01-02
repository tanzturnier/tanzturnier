#include "fensterrahmen.h"

#include "gestaltung.h"
#include "nativ/nativrahmen.h"
#include "seitenleiste.h"
#include "systemfarben.h"
#include "umbruchzeile.h"

#include <QMainWindow>
#include <QSplitter>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <initializer_list>
#include <utility>

namespace tz {

Fensterrahmen::Fensterrahmen(QMainWindow *fenster, Seitenleiste *leiste) : QObject(fenster), m_fenster(fenster), m_leiste(leiste) {}

void Fensterrahmen::baueArbeitsteiler(QWidget *seitenRahmen, std::function<void(const QString &)> aktion)
{
    QWidget *leiste = m_leiste->widget();
    auto *split = new QSplitter;
    m_rahmen = NativRahmen::erzeuge(m_fenster);
    if (m_rahmen) {
        // Die Qt-Leiste bleibt als Modell bestehen, sichtbar ist die native.
        leiste->setParent(m_fenster);
        leiste->hide();
        split->addWidget(m_rahmen->seitenleiste());
        split->setHandleWidth(1);
        m_leiste->verbindeRahmen(m_rahmen);
        connect(m_rahmen, &NativRahmen::aktion, this, std::move(aktion));
    } else {
        split->addWidget(leiste);
    }
    split->addWidget(seitenRahmen);
    split->setStretchFactor(1, 1);
    split->setChildrenCollapsible(false);
    split->setSizes({m_rahmen ? 270 : 260, 1000});
    split->setObjectName(QStringLiteral("arbeitsteiler"));
    m_arbeit = split;
    m_leiste->setzeTeiler(split);
}

void Fensterrahmen::baueZentral(QWidget *seitenRahmen, QWidget *auswahl)
{
    m_zentral = new Seitenstapel; // die Startseite ist niedriger als die Arbeitsseiten
    m_zentral->addWidget(m_arbeit);
    m_zentral->addWidget(auswahl);
    auto *zentralRahmen = new QWidget;
    auto *zentralLayout = new QVBoxLayout(zentralRahmen);
    zentralLayout->setContentsMargins(0, 0, 0, 0);
    zentralLayout->setSpacing(0);
    zentralLayout->addWidget(m_zentral, 1);
    m_fenster->setCentralWidget(zentralRahmen);
    if (m_rahmen)
        baueNativeStatuszeile(static_cast<QVBoxLayout *>(seitenRahmen->layout()), zentralLayout);
#if defined(Q_OS_MACOS) && QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if (m_rahmen) {
        // Seitenleiste bis unter die Titelleiste; nur die Arbeitsseiten halten
        // den Abstand zur Werkzeugleiste ein.
        m_fenster->setWindowFlags(m_fenster->windowFlags() | Qt::ExpandedClientAreaHint | Qt::NoTitleBarBackgroundHint);
        for (QWidget *w : std::initializer_list<QWidget *>{m_fenster, zentralRahmen, m_zentral, m_arbeit, seitenRahmen, auswahl})
            w->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    }
#endif
}

void Fensterrahmen::baueNativeStatuszeile(QVBoxLayout *seitenLayout, QVBoxLayout *zentralLayout)
{
    // Die Seitenleiste reicht bis zum unteren Rand; die Statuszeile steht nur
    // unter der Arbeitsseite, auf der Startseite unter der Auswahl.
    m_statuszeile = new QStatusBar;
    m_statuszeile->setSizeGripEnabled(false);
    m_statuszeile->setObjectName(QStringLiteral("statuszeileNativ"));
    // Ohne Trennlinie und Kästchen des Qt-Stils, Text gedämpft wie in Systemprogrammen.
    auto stil = [this] {
        m_statuszeile->setStyleSheet(QStringLiteral("QStatusBar { background: transparent; border: none; }"
                                                    "QStatusBar::item { border: none; }"
                                                    "QStatusBar, QStatusBar QLabel { font-size: %2; color: %1; }")
                                         .arg(farbe(Farbrolle::Gedaempft).name(), schriftmass(Schriftstufe::Klein)));
    };
    stil();
    connect(Farbschema::instanz(), &Farbschema::geaendert, m_statuszeile, stil);
    seitenLayout->addWidget(m_statuszeile);
    connect(m_zentral, &QStackedWidget::currentChanged, this, [this, seitenLayout, zentralLayout] {
        (m_zentral->currentWidget() != m_arbeit ? zentralLayout : seitenLayout)->addWidget(m_statuszeile);
    });
}

void Fensterrahmen::richteEin(QWidget *seitenkopf, QWidget *auswahl)
{
    if (!m_rahmen)
        return;
    m_rahmen->richteFensterEin();
    // Die Leisten bekommen ihre Höhe erst nach dem nächsten Layout.
    QTimer::singleShot(0, this, [this, seitenkopf, auswahl] {
        const int oben = m_rahmen->obererRand();
        if (oben <= 0)
            return;
        seitenkopf->setContentsMargins(0, oben, 0, 0);
        auswahl->setContentsMargins(0, oben, 0, 0);
    });
}

bool Fensterrahmen::zeigt(const QWidget *seite) const { return m_zentral && m_zentral->currentWidget() == seite; }
void Fensterrahmen::zeigeArbeit() { zeige(m_arbeit); }
void Fensterrahmen::zeige(QWidget *seite) { m_zentral->setCurrentWidget(seite); }

void Fensterrahmen::zeigeAktionen(bool offen)
{
    if (!m_rahmen)
        return;
    QStringList aktionen;
    if (offen) // „Neues Turnier“ steht bewusst nur im Menü und auf der Seite „Turniere“
        aktionen << QStringLiteral("digis") << QStringLiteral("checkin") << QStringLiteral("drucken") << QStringLiteral("suche");
    m_rahmen->zeigeAktionen(aktionen);
}

} // namespace tz
