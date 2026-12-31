#include "stichrundendialog.h"

#include "ablaufseite.h"
#include "anzeigenamen.h"

#include "kern/formation.h"
#include "kern/sonderfaelle.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

StichrundenDialog::StichrundenDialog(const Veranstaltung &v, const Turnier &t, const Stichrunde &s, const Regelwerk &regeln,
                                     QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_t(t)
    , m_regeln(regeln)
    , m_s(s)
{
    setWindowTitle(s.zweck == Stichrundenzweck::PlatzEins ? tr("Stichrunde um Platz %1").arg(std::max(1, s.platzVon))
                   : s.zweck == Stichrundenzweck::Qualifikation ? tr("Platzierungsrunde zur Qualifikation")
                   : s.zweck == Stichrundenzweck::Relegation ? tr("Platzierungsrunde zur Relegation")
                   : s.zweck == Stichrundenzweck::Schnitt ? tr("Redance am Schnitt") : tr("Stichrunde zur Meisterschaftsqualifikation"));
    auto *l = new QVBoxLayout(this);
    auto *kopf = new QHBoxLayout;
    m_wr = new QComboBox(this);
    kopf->addWidget(new QLabel(tr("Zettel von"), this));
    kopf->addWidget(m_wr, 1);
    m_ausfall = new QPushButton(tr("Paar fällt aus"), this);
    m_ausfall->setAutoDefault(false);
    m_ausfall->setToolTip(tr("Tritt ein Paar nicht an oder bricht es ab, bekommt es ab diesem Tanz von allen Wertungsrichtern den letzten Platz. "
                             "Fallen mehrere aus, stehen sie gemeinsam dort."));
    m_ausfall->setMenu(new QMenu(m_ausfall));
    connect(m_ausfall->menu(), &QMenu::aboutToShow, this, &StichrundenDialog::fuelleAusfallmenue);
    kopf->addWidget(m_ausfall);
    l->addLayout(kopf);
    m_tabelle = new ZettelTabelle(this);
    m_tabelle->setAccessibleName(tr("Wertungszettel des ausgewählten Wertungsrichters"));
    l->addWidget(m_tabelle, 1);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("hinweis"));
    m_stand->setWordWrap(true);
    l->addWidget(m_stand);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = bb->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Übernehmen"));
    bb->button(QDialogButtonBox::Cancel)->setText(tr("Schließen"));
    bb->button(QDialogButtonBox::Cancel)->setToolTip(tr("Eingetragene Plätze sind schon gespeichert; später geht es hier weiter."));
    m_tabelle->setzeLiftErlaubt(false);
    l->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);

    const auto &ids = richterDerStichrunde(m_t, m_s);
    const auto &taenze = taenzeDerStichrunde(m_t, m_s);
    // Altbestand oder geänderte Besetzung: Wertungsfeld passend anlegen.
    m_s.wertungen.resize(taenze.size());
    for (auto &tanz : m_s.wertungen) {
        tanz.resize(m_s.startnummern.size());
        for (auto &zeile : tanz)
            zeile.resize(ids.size(), 0);
    }
    for (std::size_t d = 0; d < m_s.wertungen.size(); ++d)
        for (int i : gemeinsamLetzte(m_s.wertungen[d]))
            m_aus.try_emplace(i, static_cast<int>(d));
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const Wertungsrichter *w = findeWertungsrichter(m_v, ids[i]);
        const QString kennung = w && !w->kennung.empty() ? qs(w->kennung) : qs(wrKennung(static_cast<int>(i)));
        QString gruppe; // Formation: wer unten, wer oben wertet
        for (const Wrgruppe &g : m_s.wrGruppen)
            if (std::find(g.wertungsrichterIds.begin(), g.wertungsrichterIds.end(), ids[i]) != g.wertungsrichterIds.end())
                gruppe = QStringLiteral(" (%1)").arg(qs(gebieteText(g)));
        m_wr->addItem(kennung + (w ? QStringLiteral(" ") + qs(w->name) : QString()) + gruppe, static_cast<int>(i));
    }
    connect(m_wr, &QComboBox::currentIndexChanged, this, [this] { fuelle(); });
    connect(m_tabelle, &ZettelTabelle::wertGeaendert, this, [this](int zeile, int spalte, int wert) {
        m_geaendert = true;
        setzePlatz(m_wr->currentIndex(), spalte, zeile, wert);
        if (m_speichere)
            m_speichere(m_s);
        m_tabelle->setCurrentCell(zeile, spalte);
    });
    connect(m_tabelle, &ZettelTabelle::ungueltigerPlatz, this, [this](int platz) {
        QApplication::beep();
        m_stand->setText(tr("Platz %1 gibt es in dieser Runde nicht, nur 1 bis %2.").arg(platz).arg(m_tabelle->rowCount()));
    });
    connect(m_tabelle, &ZettelTabelle::amZettelende, this, &StichrundenDialog::zettelEnde);
    connect(m_tabelle, &ZettelTabelle::fertigUndWeiter, this, &StichrundenDialog::zettelEnde);
    connect(m_tabelle, &ZettelTabelle::blaettern, this, [this](int richtung) {
        const int ziel = std::clamp(m_wr->currentIndex() + richtung, 0, m_wr->count() - 1);
        if (ziel == m_wr->currentIndex()) {
            QApplication::beep();
            return;
        }
        m_wr->setCurrentIndex(ziel);
        m_tabelle->setzeAnfang();
    });
    connect(m_wr, &QComboBox::activated, this, [this] { m_tabelle->setzeAnfang(); });
    for (int i = 0; i < m_wr->count(); ++i) // beim ersten offenen Zettel beginnen
        if (!zettelStimmt(i)) {
            m_wr->setCurrentIndex(i);
            break;
        }
    fuelle();
    m_tabelle->setzeAnfang();
}

bool StichrundenDialog::zettelStimmt(int richter, int *tanz) const
{
    for (std::size_t d = 0; d < m_s.wertungen.size(); ++d)
        if (!stichrundenplaetzeStimmen(m_s.wertungen[d], static_cast<std::size_t>(richter))) {
            if (tanz)
                *tanz = static_cast<int>(d);
            return false;
        }
    return true;
}

void StichrundenDialog::zettelEnde()
{
    const int w = m_wr->currentIndex();
    int tanz = 0;
    if (!zettelStimmt(w, &tanz)) {
        QApplication::beep();
        int zeile = 0;
        for (int z = m_tabelle->rowCount() - 1; z >= 0; --z)
            if (m_tabelle->item(z, tanz)->text().isEmpty())
                zeile = z;
        m_tabelle->setCurrentCell(zeile, tanz);
        m_stand->setText(tr("⚠ %1: Jeder Platz von 1 bis %2 muss genau einmal vorkommen.")
                             .arg(m_tabelle->horizontalHeaderItem(tanz)->toolTip())
                             .arg(m_tabelle->rowCount() - static_cast<int>(gemeinsamLetzte(m_s.wertungen[static_cast<std::size_t>(tanz)]).size())));
        return;
    }
    for (int i = 1; i < m_wr->count(); ++i)
        if (const int k = (w + i) % m_wr->count(); !zettelStimmt(k)) {
            m_wr->setCurrentIndex(k);
            m_tabelle->setzeAnfang();
            return;
        }
    m_ok->setFocus(); // alle Zettel da
}

void StichrundenDialog::fuelleAusfallmenue()
{
    QMenu *menue = m_ausfall->menu();
    menue->clear();
    const auto &taenze = taenzeDerStichrunde(m_t, m_s);
    const int spalte = m_tabelle->currentColumn(); // Abbruch: ab dem Tanz, in dem die Marke steht
    for (int i = 0; i < static_cast<int>(m_s.startnummern.size()); ++i) {
        const int nr = m_s.startnummern[static_cast<std::size_t>(i)];
        if (m_aus.contains(i)) {
            menue->addAction(tr("Nr. %1: Ausfall zurücknehmen").arg(nr), this, [this, i] { nimmAusfallZurueck(i); });
            continue;
        }
        menue->addAction(tr("Nr. %1 tritt nicht an").arg(nr), this, [this, i] { setzeAusfall(i, 0); });
        if (spalte > 0 && spalte < static_cast<int>(taenze.size()))
            menue->addAction(tr("Nr. %1 bricht ab, letzter Platz ab %2").arg(nr).arg(anzeigeTanz(taenze[static_cast<std::size_t>(spalte)])), this,
                             [this, i, spalte] { setzeAusfall(i, spalte); });
    }
}

void StichrundenDialog::setzeAusfall(int paar, int abTanz)
{
    if (paar < 0 || paar >= static_cast<int>(m_s.startnummern.size()) || abTanz < 0 || abTanz >= static_cast<int>(m_s.wertungen.size()))
        return;
    trageAusfallInEndrundeEin(m_s.wertungen, paar, abTanz);
    m_aus[paar] = abTanz;
    ausfallGeaendert();
}

void StichrundenDialog::nimmAusfallZurueck(int paar)
{
    const auto it = m_aus.find(paar);
    if (it == m_aus.end())
        return;
    for (std::size_t d = static_cast<std::size_t>(it->second); d < m_s.wertungen.size(); ++d)
        for (int &p : m_s.wertungen[d][static_cast<std::size_t>(paar)])
            p = 0;
    m_aus.erase(it);
    ausfallGeaendert();
}

void StichrundenDialog::ausfallGeaendert()
{
    m_geaendert = true;
    zaehleZettel();
    fuelle();
    if (m_speichere)
        m_speichere(m_s);
    m_tabelle->setzeAnfang();
}

// Ein Zettel gilt als erfasst, sobald er vollständig ist.
void StichrundenDialog::zaehleZettel()
{
    m_s.erfassteZettel.clear();
    const auto &ids = richterDerStichrunde(m_t, m_s);
    for (std::size_t w = 0; w < ids.size(); ++w) {
        bool voll = true;
        for (const auto &t : m_s.wertungen)
            for (const auto &z : t)
                voll = voll && z[w] > 0;
        if (voll)
            m_s.erfassteZettel.push_back(ids[w]);
    }
}

int StichrundenDialog::richterZahl() const { return static_cast<int>(richterDerStichrunde(m_t, m_s).size()); }

void StichrundenDialog::setzePlatz(int richter, int tanz, int paar, int platz)
{
    if (tanz < 0 || tanz >= static_cast<int>(m_s.wertungen.size()) || paar < 0
        || paar >= static_cast<int>(m_s.startnummern.size()) || richter < 0 || richter >= richterZahl())
        return;
    const int n = static_cast<int>(m_s.startnummern.size());
    m_s.wertungen[static_cast<std::size_t>(tanz)][static_cast<std::size_t>(paar)][static_cast<std::size_t>(richter)] =
        platz >= 1 && platz <= n ? platz : 0;
    zaehleZettel();
    if (richter == m_wr->currentIndex())
        fuelle();
    else
        zeigeStand();
}

void StichrundenDialog::fuelle()
{
    m_fuellt = true;
    const auto &taenze = taenzeDerStichrunde(m_t, m_s);
    const int w = std::max(0, m_wr->currentIndex());
    m_tabelle->setzeModus(true, static_cast<int>(m_s.startnummern.size()));
    m_tabelle->setRowCount(static_cast<int>(m_s.startnummern.size()));
    m_tabelle->setColumnCount(static_cast<int>(taenze.size()));
    QStringList kopf, zeilen;
    for (const auto &x : taenze)
        kopf << anzeigeTanzspalte(x);
    for (int nr : m_s.startnummern)
        zeilen << QString::number(nr);
    m_tabelle->setHorizontalHeaderLabels(kopf);
    for (int d = 0; d < static_cast<int>(taenze.size()); ++d)
        m_tabelle->horizontalHeaderItem(d)->setToolTip(anzeigeTanz(taenze[static_cast<std::size_t>(d)]));
    m_tabelle->setVerticalHeaderLabels(zeilen);
    for (int d = 0; d < static_cast<int>(taenze.size()); ++d)
        for (int i = 0; i < static_cast<int>(m_s.startnummern.size()); ++i) {
            const int p = w < richterZahl() ? m_s.wertungen[static_cast<std::size_t>(d)][static_cast<std::size_t>(i)][static_cast<std::size_t>(w)] : 0;
            auto *it = new QTableWidgetItem(p > 0 ? QString::number(p) : QString());
            it->setTextAlignment(Qt::AlignCenter);
            it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            m_tabelle->setItem(i, d, it);
        }
    m_fuellt = false;
    zeigeStand();
}

void StichrundenDialog::zeigeStand()
{
    int fertig = 0;
    for (int i = 0; i < m_wr->count(); ++i) {
        const bool da = zettelStimmt(i);
        fertig += da;
        m_wr->setItemText(i, m_wr->itemText(i).remove(QStringLiteral(" ✓")) + (da ? QStringLiteral(" ✓") : QString()));
    }
    m_ok->setEnabled(fertig == m_wr->count()); // eine halbe Stichrunde entscheidet nichts
    const std::string fehlt = stichrundeUnvollstaendig(m_t, m_s, m_regeln);
    const std::string aus = stichrundenausfallText(m_t, m_s);
    m_stand->setText(fehlt.empty() ? kernText(stichrundenText(m_t, m_s, m_regeln)) + (aus.empty() ? QString() : QLatin1Char(' ') + kernText(aus))
                                   : tr("Plätze 1 bis %1 je Tanz und Wertungsrichter. %2")
                                         .arg(m_s.startnummern.size())
                                         .arg(qs(fehlt)));
}

} // namespace tz
