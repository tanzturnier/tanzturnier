#include "seitenbereiche.h"

#include "netz/protokoll.h"
#include "netzbetrieb.h"
#include "seiten.h"
#include "stammseiten.h"
#include "systemfarben.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>

#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Seitenbereiche::Seitenbereiche(const Fensterzugang &fenster, const Seiten &seiten, std::function<int()> turnierInLeiste)
    : QObject(fenster.fenster), m_f(fenster), m_s(seiten), m_turnierInLeiste(std::move(turnierInLeiste)), m_sperre(sperrwege())
{
    // Startliste in der Starterseite („nach Turnieren“): Turnierwechsel gibt die Sperre zurück.
    connect(m_s.starter->turnierWahl(), &QComboBox::currentIndexChanged, this, &Seitenbereiche::seiteGewechselt, Qt::QueuedConnection);
    connect(m_s.starter->knopfAlle(), &QPushButton::clicked, this, &Seitenbereiche::seiteGewechselt, Qt::QueuedConnection);
    connect(m_s.starter->knopfTurniere(), &QPushButton::clicked, this, &Seitenbereiche::seiteGewechselt, Qt::QueuedConnection);
}

QLabel *Seitenbereiche::baueHinweis()
{
    m_hinweis = new QLabel;
    m_hinweis->setObjectName(QStringLiteral("seitenSperre"));
    m_hinweis->setWordWrap(true);
    m_hinweis->hide();
    return m_hinweis;
}

Netzbetrieb *Seitenbereiche::betrieb() const
{
    Netzbetrieb *nb = m_f.betrieb();
    return nb && nb->modus() != Netzbetrieb::Modus::Aus ? nb : nullptr;
}

bool Seitenbereiche::haelt() const
{
    const Netzbetrieb *nb = betrieb();
    return nb && bearbeitbar(gehalten()) && nb->haeltBereich(gehalten());
}

void Seitenbereiche::seiteGewechselt()
{
    m_sperre.verlasse(gezeigt());
    aktualisiereHinweis();
}

// Am Arbeitsplatz mit Sperre bearbeitbar: Stammdaten, Flächen, Turnierliste,
// Turnierseite und Startliste (nicht Runden/Ergebnis, nicht das Turnierfenster).
bool Seitenbereiche::bearbeitbar(const QString &bereich) const
{
    if (bereich.isEmpty())
        return false;
    if (!netz::turnierAusBereich(bereich))
        return true;
    if (bereich != gezeigt())
        return m_sperre.bereich() == bereich; // gehaltene Seite (z. B. beim Seitenwechsel)
    QWidget *s = m_s.stapel->currentWidget();
    return s == m_s.turnier || s == m_s.startliste || (s == m_s.starter && m_s.starter->nachTurnieren());
}

QString Seitenbereiche::gezeigt() const
{
    if (m_f.zeigtAuswahl())
        return {};
    QWidget *s = m_s.stapel->currentWidget();
    if (s == m_s.veranstaltung)
        return kSperreVeranstaltung;
    if (s == m_s.flaechen)
        return kSperreFlaechen;
    if (s == m_s.turniere)
        return kSperreTurniere;
    if (s == m_s.starter && m_s.starter->nachTurnieren()) { // eingebettete Startliste
        const int i = m_s.starter->turnierWahl()->currentIndex();
        if (i >= 0 && i < static_cast<int>(m_f.v.turniere.size()))
            return netz::turnierSperrbereich(m_f.v.turniere[static_cast<size_t>(i)].id);
        return {};
    }
    if (s == m_s.turnier || s == m_s.startliste || s == m_s.runden || s == m_s.ergebnis) {
        const int i = m_turnierInLeiste();
        if (i >= 0 && i < static_cast<int>(m_f.v.turniere.size()))
            return netz::turnierSperrbereich(m_f.v.turniere[static_cast<size_t>(i)].id);
    }
    return {}; // Starter, Wertungsrichter, Offizielle, Panels, Zusatzansichten: ohne Sperre
}

bool Seitenbereiche::eingabe(QWidget *w, bool anfordern)
{
    Netzbetrieb *nb = betrieb();
    QString b = nb ? gezeigt() : QString();
    if (m_s.stapel->currentWidget() == m_s.starter) {
        // Starterseite: Ansicht umschalten, Suche und Auswahl sind frei; gesperrt wird nur die
        // eingebettete Startliste („nach Turnieren“), der Rest bleibt ohne Sperre.
        auto in = [w](QWidget *x) { return x && w && (w == x || x->isAncestorOf(w)); };
        if (in(m_s.starter->turnierWahl()) || in(m_s.starter->knopfAlle()) || in(m_s.starter->knopfTurniere())
            || in(m_s.starter->filterleiste()))
            return false;
        if (!in(m_s.starter->startliste()))
            b.clear();
    }
    if (m_s.stapel->currentWidget() == m_s.uebersicht)
        return false; // nur Anzeige und Wege zu anderen Seiten
    if (nb && nb->abgeloest()) { // Ein anderer Rechner ist jetzt Hauptrechner: zwei Fassungen liefen auseinander
        if (anfordern)
            m_f.melde(Texte::tr("Nur Ansicht: Ein anderer Rechner ist jetzt Hauptrechner."), 8000);
        return true;
    }
    return m_sperre.eingabe(lage(nb, b), anfordern);
}

Seitenlage Seitenbereiche::lage(const Netzbetrieb *nb, const QString &bereich) const
{
    return {.bereich = bereich,
            .nurAnsicht = m_f.nurAnsicht(),
            .arbeitsplatz = nb && nb->modus() == Netzbetrieb::Modus::Arbeitsplatz,
            .bearbeitbar = bearbeitbar(bereich),
            .abgeloest = nb && nb->abgeloest()};
}

Seitensperre::Wege Seitenbereiche::sperrwege()
{
    return {
        .haelt = [this](const QString &b) {
            const Netzbetrieb *nb = betrieb();
            return nb && nb->haeltBereich(b);
        },
        .anfordern = [this](const QString &b) {
            if (Netzbetrieb *nb = betrieb())
                nb->bereichAnfordern(b); // Antwort über beantwortet (am Hauptrechner sofort)
        },
        .freigeben = [this](const QString &b) {
            if (Netzbetrieb *nb = betrieb())
                nb->bereichFreigeben(b);
        },
        .hinweisGeaendert = [this] { aktualisiereHinweis(); },
    };
}

void Seitenbereiche::beantwortet(const QString &bereich, bool erteilt, const QString &bei, bool melden)
{
    if (!m_sperre.beantwortet(bereich, erteilt))
        return;
    if (!erteilt && melden)
        m_f.melde(Seitensperre::ablehnung(sperrbereichName(m_f.v, bereich), bei), 8000);
    aktualisiereHinweis();
}

void Seitenbereiche::aktualisiereHinweis()
{
    if (!m_hinweis)
        return;
    const Netzbetrieb *nb = betrieb();
    const QString b = nb ? gezeigt() : QString();
    const Seitenhinweis h = m_sperre.hinweis(lage(nb, b), b.isEmpty() ? QString() : sperrbereichName(m_f.v, b),
                                                   b.isEmpty() ? QString() : nb->bereichBei(b));
    m_hinweis->setText(h.text);
    setzeBandrolle(m_hinweis, h.fremd ? Farbrolle::Wartet : Farbrolle::Hinweis, h.fremd, 20);
    m_hinweis->setVisible(!h.text.isEmpty());
}

} // namespace tz
