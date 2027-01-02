#include "ajsfestlegungsseite.h"

#include "ajstexte.h"
#include "anzeigenamen.h"

#include "kern/ajs.h"
#include "kern/ajsskating.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <utility>

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QTableWidgetItem *festesItem(const QString &text)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(i->flags() & ~Qt::ItemIsEditable);
    return i;
}

} // namespace

AjsFestlegungsseite::AjsFestlegungsseite(Wege wege, QWidget *eltern) : QWidget(eltern), m_wege(std::move(wege))
{
    auto *fl = new QVBoxLayout(this);
    m_geltung = new QLabel(this);
    m_geltung->setObjectName(QStringLiteral("hinweis"));
    m_geltung->setWordWrap(true);
    auto *form = new QFormLayout;
    m_toleranz = new QComboBox(this);
    m_festForm = form;
    m_fassung = new QComboBox(this);
    m_fassung->setObjectName(QStringLiteral("ajsFassung"));
    form->addRow(tr("Verfahren"), m_fassung);
    form->addRow(tr("Toleranz (Pflicht)"), m_toleranz);
    m_kriterien = new QComboBox(this);
    m_kriterien->setObjectName(QStringLiteral("ajsKriterien"));
    form->addRow(tr("Werte je Gruppentanz"), m_kriterien);
    m_kreuze = new QSpinBox(this);
    m_kreuze->setObjectName(QStringLiteral("ajsKreuze"));
    m_kreuze->setRange(1, 999);
    m_kreuze->setToolTip(tr("So viele Kreuze werden aus den höchsten Werten jedes Wertungsrichters, je Tanz und Wert."));
    form->addRow(tr("Kreuze (kommen weiter)"), m_kreuze);
    m_gruppen = new QTableWidget(this);
    m_gruppen->setColumnCount(3);
    m_gruppen->setHorizontalHeaderLabels({tr("Wertungsrichter"), tr("Gruppe"), tr("Für diese Runde ausgefallen")});
    m_gruppen->verticalHeader()->hide();
    m_gruppen->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    auto *vorschlag = new QPushButton(tr("Abwechselnd vorschlagen"), this);
    m_vorschlag = vorschlag;
    m_festStand = new QLabel(this);
    m_festStand->setObjectName(QStringLiteral("hinweis"));
    m_festStand->setWordWrap(true);
    fl->addWidget(m_geltung);
    fl->addLayout(form);
    fl->addWidget(m_gruppen, 1);
    fl->addWidget(vorschlag, 0, Qt::AlignLeft);
    fl->addWidget(m_festStand);

    connect(m_toleranz, &QComboBox::activated, this, [this] { m_wege.toleranz(m_toleranz->currentData().toInt()); });
    connect(m_fassung, &QComboBox::activated, this, [this] { m_wege.fassung(m_fassung->currentData().toString().toStdString()); });
    connect(m_kriterien, &QComboBox::activated, this, [this] { m_wege.kriterien(m_kriterien->currentData().toInt()); });
    connect(m_kreuze, &QSpinBox::valueChanged, this, [this](int n) {
        if (!m_fuellt)
            m_wege.kreuze(n);
    });
    connect(vorschlag, &QPushButton::clicked, this, [this] { m_wege.vorschlag(); });
}

void AjsFestlegungsseite::zeige(const AjsFestlegung &f, const Turnier &t, const Runde &r)
{
    m_fuellt = true;
    m_geltung->setText(f.geltung());
    fuelleVerfahren(f, r);
    fuelleKriterien(f, r);
    if (f.auswahl())
        m_kreuze->setValue(r.zuQualifizieren);
    m_kreuze->setEnabled(istAjsRunde(r));
    m_festForm->setRowVisible(m_kreuze, f.auswahl());
    m_gruppen->setColumnHidden(1, f.eineGruppe());
    m_vorschlag->setVisible(f.vorschlagSinnvoll());
    fuelleGruppen(f.regeln(), t, r);
    m_festStand->setText(f.stand());
    m_fuellt = false;
}

// Toleranz und Fassung
void AjsFestlegungsseite::fuelleVerfahren(const AjsFestlegung &f, const Runde &r)
{
    const bool ajs = istAjsRunde(r);
    const AjsRegeln &regeln = f.regeln();
    m_toleranz->clear();
    m_toleranz->addItem(f.ohneToleranz(), 0);
    for (int x : regeln.toleranzen)
        m_toleranz->addItem(f.toleranz(x), x);
    m_toleranz->setCurrentIndex(std::max(0, m_toleranz->findData(ajs ? r.ajs.toleranz : 0)));
    m_toleranz->setEnabled(ajs);
    m_festForm->setRowVisible(m_toleranz, !f.skating() && !ajsOhneToleranz(regeln));
    m_fassung->clear();
    const std::vector<std::string> fassungen = f.fassungen();
    for (const std::string &x : fassungen)
        m_fassung->addItem(ajsOhneToleranz(regeln) ? qs(x) : QStringLiteral("AJS ") + anzeigeZahl(x), qs(x));
    m_fassung->setCurrentIndex(std::max(0, m_fassung->findData(qs(regeln.fassung))));
    m_festForm->setRowVisible(m_fassung, fassungen.size() > 1);
    m_fassung->setEnabled(ajs && r.ajs.wertungen.empty());
}

void AjsFestlegungsseite::fuelleKriterien(const AjsFestlegung &f, const Runde &r)
{
    m_kriterien->clear();
    for (int n : ajsKriterienwahl(f.regeln()))
        m_kriterien->addItem(f.kriterien(n), n);
    m_kriterien->setCurrentIndex(m_kriterien->findData(r.ajs.kriterien));
    m_kriterien->setEnabled(istAjsRunde(r) && r.ajs.wertungen.empty());
    m_festForm->setRowVisible(m_kriterien, f.skating());
}

void AjsFestlegungsseite::fuelleGruppen(const AjsRegeln &regeln, const Turnier &t, const Runde &r)
{
    const bool ajs = istAjsRunde(r);
    const auto &wr = effektiveWertungsrichter(t, r);
    m_gruppen->setRowCount(static_cast<int>(wr.size()));
    for (int z = 0; z < static_cast<int>(wr.size()); ++z) {
        const int id = wr[static_cast<std::size_t>(z)];
        m_gruppen->setItem(z, 0, festesItem(m_wege.wrName(id)));
        auto *box = new QComboBox(m_gruppen);
        box->addItem(tr("–"), -1);
        for (int i = 0; i < static_cast<int>(regeln.gruppen.size()); ++i)
            box->addItem(qs(regeln.gruppen[static_cast<std::size_t>(i)]), i);
        box->setCurrentIndex(std::max(0, box->findData(ajs ? ajsGruppeVon(r.ajs, id) : -1)));
        box->setEnabled(ajs);
        connect(box, &QComboBox::activated, this, [this, id, box] { m_wege.gruppe(id, box->currentData().toInt()); });
        m_gruppen->setCellWidget(z, 1, box);
        auto *aus = new QCheckBox(m_gruppen);
        aus->setChecked(ajs && ajsAusgefallen(r.ajs, id));
        aus->setEnabled(ajs);
        connect(aus, &QCheckBox::toggled, this, [this, id](bool an) { m_wege.ausgefallen(id, an); });
        m_gruppen->setCellWidget(z, 2, aus);
    }
}

} // namespace tz
