#include "nuransicht.h"

#include "ansichtssperre.h"
#include "gestaltung.h"
#include "netzbetrieb.h"
#include "systemfarben.h"

#include <QApplication>
#include <QLabel>
#include <QMainWindow>
#include <QToolBar>

#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Nuransicht::Nuransicht(const Fensterzugang &fenster, QMainWindow *hauptfenster) : QObject(hauptfenster), m_f(fenster), m_fenster(hauptfenster) {}

void Nuransicht::schalteEin(QWidget *bereich, std::function<bool(QWidget *, bool)> schlucken)
{
    if (!m_ansichtsSperre) {
        m_ansichtsSperre = new Ansichtssperre(bereich, m_fenster, std::move(schlucken));
        qApp->installEventFilter(m_ansichtsSperre);
    }
    if (!m_netzLeiste) {
        m_netzLeiste = m_fenster->addToolBar(Texte::tr("Netzwerk"));
        m_netzLeiste->setObjectName(QStringLiteral("netzleiste"));
        m_netzLeiste->setMovable(false);
        m_netzHinweis = new QLabel(text());
        m_netzHinweis->setObjectName(QStringLiteral("nurAnsicht"));
        setzeBandrolle(m_netzHinweis, Farbrolle::Wartet, true, 10);
        m_netzLeiste->addWidget(m_netzHinweis);
    }
    m_netzLeiste->show();
}

void Nuransicht::schalteAus()
{
    if (m_ansichtsSperre) {
        qApp->removeEventFilter(m_ansichtsSperre);
        delete m_ansichtsSperre;
        m_ansichtsSperre = nullptr;
    }
    if (m_netzLeiste)
        m_netzLeiste->hide();
}

QString Nuransicht::text() const
{
    const Netzbetrieb *nb = m_f.betrieb();
    const QString name = nb ? nb->hauptrechnerName() : QString();
    return name.isEmpty() ? Texte::tr("Dieses Fenster zeigt nur an; geändert wird am Hauptrechner. Ein Turnier lässt sich hier im Turnierfenster führen.")
                          : Texte::tr("Dieses Fenster zeigt nur an; geändert wird am Hauptrechner „%1“. Ein Turnier lässt sich hier im Turnierfenster führen.").arg(name);
}

void Nuransicht::setzeHinweis(const QString &text)
{
    if (m_netzHinweis && !text.isEmpty())
        m_netzHinweis->setText(text);
}

} // namespace tz
