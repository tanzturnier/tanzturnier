#include "startfolgedialog.h"

#include "anzeigenamen.h"
#include "seiten.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {
void schiebe(QListWidget *liste, int weg)
{
    const int von = liste->currentRow(), nach = von + weg;
    if (von < 0 || nach < 0 || nach >= liste->count())
        return;
    liste->insertItem(nach, liste->takeItem(von));
    liste->setCurrentRow(nach);
}

std::vector<int> nummernDer(const QListWidget *liste)
{
    std::vector<int> l;
    for (int i = 0; i < liste->count(); ++i)
        l.push_back(liste->item(i)->data(Qt::UserRole).toInt());
    return l;
}

std::vector<int> sortierteNummern(const Runde &r)
{
    std::vector<int> l = antretendePaare(r);
    std::sort(l.begin(), l.end());
    return l;
}

QHBoxLayout *reihe(std::initializer_list<QPushButton *> knoepfe)
{
    auto *z = new QHBoxLayout;
    for (QPushButton *k : knoepfe)
        z->addWidget(k);
    z->addStretch();
    return z;
}
} // namespace

StartfolgeDialog::StartfolgeDialog(Ablaufzugriff zugriff, const Turnier &t, int ri, QWidget *eltern) : Ablaufdialog(std::move(zugriff), eltern), m_t(t)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<int> nummern = sortierteNummern(r);
    setWindowTitle(tr("Startfolge festlegen: %1").arg(anzeigeRunde(v(), t, ri)));
    auto *l = new QVBoxLayout(this);
    auto *text = new QLabel(tr("Startnummern in die gewünschte Reihenfolge ziehen oder mit den Knöpfen verschieben:"), this);
    text->setWordWrap(true);
    l->addWidget(text);
    m_liste = new QListWidget(this);
    m_liste->setObjectName(QStringLiteral("startfolge"));
    m_liste->setDragDropMode(QAbstractItemView::InternalMove);
    const std::vector<int> bisher = startfolge(t, r);
    fuelle(bisher.empty() ? nummern : bisher);
    auto *auf = knopf(tr("Aufsteigend"), this), *ab = knopf(tr("Absteigend"), this), *um = knopf(QString(), this);
    // Kleines und Großes Finale kommen beide aus der Vorrunde: beim Namen nennen, welche Runde umgekehrt wird.
    // Nach einer Hoffnungsrunde gilt die Runde davor, die letzte mit allen (umgekehrteStartfolge).
    int aus = r.feldAus.runde >= 0 && r.feldAus.runde < ri ? r.feldAus.runde : ri - 1;
    if (folgtHoffnungsrunde(t, aus - 1))
        --aus;
    um->setText(aus >= 0 ? tr("Umgekehrt zu: %1").arg(anzeigeRunde(v(), t, aus)) : tr("Umgekehrt zur vorigen Runde"));
    const std::vector<int> umgekehrt = umgekehrteStartfolge(t, ri);
    um->setObjectName(QStringLiteral("umgekehrt"));
    um->setEnabled(!umgekehrt.empty());
    connect(auf, &QPushButton::clicked, this, [this, nummern] { fuelle(nummern); });
    connect(ab, &QPushButton::clicked, this, [this, nummern] { fuelle({nummern.rbegin(), nummern.rend()}); });
    connect(um, &QPushButton::clicked, this, [this, umgekehrt] { fuelle(umgekehrt); });
    l->addLayout(reihe({auf, ab, um}));
    l->addWidget(m_liste, 1);
    auto *frueher = knopf(tr("Früher"), this), *spaeter = knopf(tr("Später"), this);
    connect(frueher, &QPushButton::clicked, this, [this] { schiebe(m_liste, -1); });
    connect(spaeter, &QPushButton::clicked, this, [this] { schiebe(m_liste, 1); });
    l->addLayout(reihe({frueher, spaeter}));
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    b->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    for (QPushButton *k : {auf, ab, um, frueher, spaeter})
        k->setAutoDefault(false);
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(b);
    resize(480, 520);
}

void StartfolgeDialog::fuelle(const std::vector<int> &folge)
{
    m_liste->clear();
    for (int nr : folge)
        (new QListWidgetItem(nummerMitName(m_t, nr, 3), m_liste))->setData(Qt::UserRole, nr);
    m_liste->setCurrentRow(0);
}

std::vector<int> StartfolgeDialog::folge() const { return nummernDer(m_liste); }

SolofolgenDialog::SolofolgenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern) : Ablaufdialog(std::move(zugriff), eltern)
{
    setWindowTitle(tr("Startfolge festlegen: %1").arg(anzeigeRunde(v(), t, t.ablauf.runde)));
    auto *l = new QVBoxLayout(this);
    auto *text = new QLabel(tr("Startnummern in die gewünschte Reihenfolge ziehen oder mit den Knöpfen verschieben:"), this);
    text->setWordWrap(true);
    l->addWidget(text);
    auto *gitter = new QGridLayout;
    l->addLayout(gitter, 1);
    for (int i = 0; i < static_cast<int>(effektiveTaenze(t, r).size()); ++i) {
        if (!istSoloauftritt(t, r, i))
            continue;
        const int stelle = static_cast<int>(m_listen.size());
        gitter->addWidget(baueTanz(t, r, i), stelle / 2, stelle % 2);
    }
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    b->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(b);
    resize(m_listen.size() > 1 ? 760 : 480, m_listen.size() > 2 ? 640 : 440);
}

QWidget *SolofolgenDialog::baueTanz(const Turnier &t, const Runde &r, int tanz)
{
    auto *kasten = new QGroupBox(tr("%1 (solo)").arg(anzeigeTanz(effektiveTaenze(t, r)[static_cast<std::size_t>(tanz)])), this);
    auto *l = new QVBoxLayout(kasten);
    auto *liste = new QListWidget(kasten);
    liste->setObjectName(QStringLiteral("solofolge%1").arg(m_listen.size()));
    liste->setDragDropMode(QAbstractItemView::InternalMove);
    std::vector<int> folge = solofolge(t, r, tanz);
    for (int nr : sortierteNummern(r)) // noch nicht gelost, oder das Paar scheidet erst später aus
        if (std::find(folge.begin(), folge.end(), nr) == folge.end())
            folge.push_back(nr);
    for (int nr : folge)
        (new QListWidgetItem(nummerMitName(t, nr, 3), liste))->setData(Qt::UserRole, nr);
    liste->setCurrentRow(0);
    l->addWidget(liste, 1);
    auto *frueher = knopf(tr("Früher"), kasten), *spaeter = knopf(tr("Später"), kasten);
    for (QPushButton *k : {frueher, spaeter})
        k->setAutoDefault(false);
    connect(frueher, &QPushButton::clicked, this, [liste] { schiebe(liste, -1); });
    connect(spaeter, &QPushButton::clicked, this, [liste] { schiebe(liste, 1); });
    l->addLayout(reihe({frueher, spaeter}));
    m_listen.push_back(liste);
    return kasten;
}

std::vector<std::vector<int>> SolofolgenDialog::folgen() const
{
    std::vector<std::vector<int>> l;
    for (const QListWidget *liste : m_listen)
        l.push_back(nummernDer(liste));
    return l;
}

} // namespace tz
