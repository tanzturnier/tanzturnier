#include "kreuzeumsetzendialog.h"

#include "anzeigenamen.h"
#include "systemfarben.h"

#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <set>
#include <tuple>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

KreuzeUmsetzenDialog::KreuzeUmsetzenDialog(Ablaufzugriff zugriff, const Turnier &t, const Runde &r, QWidget *eltern) : Ablaufdialog(std::move(zugriff), eltern)
{
    setObjectName(QStringLiteral("kreuzeUmsetzenDialog"));
    setWindowTitle(tr("Kreuze umsetzen: %1").arg(anzeigeRunde(v(), t, t.ablauf.runde)));
    auto *l = new QVBoxLayout(this);
    auto *text = new QLabel(tr("Diese Kreuze stehen bei Paaren, die nicht getanzt haben, und zählen nicht. Die Chairperson fragt den Wertungsrichter, welches "
                               "Paar das Kreuz stattdessen bekommt. Die Änderung steht im Turnierbericht."), this);
    text->setWordWrap(true);
    l->addWidget(text);
    QWidget *innen = baueZeilen(t, r);
    auto *rolle = new QScrollArea(this);
    rolle->setWidgetResizable(true);
    rolle->setFrameShape(QFrame::NoFrame);
    rolle->setWidget(innen);
    l->addWidget(rolle, 1);
    auto *unten = new QFormLayout;
    m_von = new QLineEdit(this);
    m_von->setObjectName(QStringLiteral("umsetzenVon"));
    m_von->setPlaceholderText(tr("Name der Chairperson"));
    if (const Funktionaer *cp = t.rollen.chairmanId ? findeFunktionaer(v(), t.rollen.chairmanId) : nullptr)
        m_von->setText(qs(cp->name));
    unten->addRow(tr("Angeordnet von"), m_von);
    l->addLayout(unten);
    auto *hinweis = new QLabel(tr("Das Chairperson's Handbook (3.6, Stand 2023) sieht nach der Abgabe keine Änderung mehr vor, auch nicht in diesem Fall. "
                                  "Die Chairperson entscheidet."), this);
    hinweis->setObjectName(QStringLiteral("umsetzenHinweis"));
    hinweis->setWordWrap(true);
    l->addWidget(hinweis);
    m_doppelt = new QLabel(tr("⚠ Ein Wertungsrichter kann einem Paar je Tanz nur ein Kreuz geben."), this);
    m_doppelt->setWordWrap(true);
    setzeTextrolle(m_doppelt, Farbrolle::Fehler);
    l->addWidget(m_doppelt);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = b->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Umsetzen"));
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(b);
    for (const Zeile &z : m_zeilen)
        connect(z.wahl, &QComboBox::currentIndexChanged, this, [this] { pruefe(); });
    connect(m_von, &QLineEdit::textChanged, this, [this] { pruefe(); });
    pruefe();
    resize(520, std::min(620, 300 + 36 * static_cast<int>(m_zeilen.size())));
}

QWidget *KreuzeUmsetzenDialog::baueZeilen(const Turnier &t, const Runde &r)
{
    const auto &taenze = effektiveTaenze(t, r);
    const auto &ids = effektiveWertungsrichter(t, r);
    auto *innen = new QWidget;
    auto *form = new QFormLayout(innen);
    for (std::size_t j = 0; j < ids.size(); ++j) {
        const Wertungsrichter *w = findeWertungsrichter(v(), ids[j]);
        const QString kennung = qs(w && !w->kennung.empty() ? w->kennung : wrKennung(static_cast<int>(j)));
        for (const Ausfallkreuz &x : umsetzbareKreuze(t, r, ids[j])) {
            const int von = r.startnummern[static_cast<std::size_t>(x.starter)];
            auto *wahl = new QComboBox(innen);
            wahl->setObjectName(QStringLiteral("umsetzen_%1_%2_%3").arg(kennung).arg(x.tanz).arg(von));
            wahl->addItem(tr("bleibt stehen, zählt nicht"), 0);
            for (int nr : kreuzempfaenger(t, r, ids[j], x.tanz))
                wahl->addItem(tr("Nr. %1").arg(nr), nr);
            form->addRow(tr("%1, %2: statt Nr. %3").arg(kennung, anzeigeTanz(taenze[static_cast<std::size_t>(x.tanz)])).arg(von), wahl);
            m_zeilen.push_back({ids[j], x.tanz, von, wahl});
        }
    }
    return innen;
}

void KreuzeUmsetzenDialog::pruefe()
{
    std::set<std::tuple<int, int, int>> ziele;
    int gewaehlt = 0;
    for (const Zeile &z : m_zeilen)
        if (const int nach = z.wahl->currentData().toInt()) {
            ++gewaehlt;
            ziele.insert({z.wrId, z.tanz, nach});
        }
    const bool zweimal = static_cast<int>(ziele.size()) < gewaehlt;
    m_doppelt->setVisible(zweimal);
    m_ok->setEnabled(gewaehlt > 0 && !zweimal && !angeordnetVon().isEmpty());
}

std::map<int, std::vector<Kreuztausch>> KreuzeUmsetzenDialog::tausch() const
{
    std::map<int, std::vector<Kreuztausch>> jeWr;
    for (const Zeile &z : m_zeilen)
        if (const int nach = z.wahl->currentData().toInt())
            jeWr[z.wrId].push_back({z.tanz, z.von, nach});
    return jeWr;
}

QString KreuzeUmsetzenDialog::angeordnetVon() const { return m_von->text().trimmed(); }

} // namespace tz
