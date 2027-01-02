#include "kombinationsdialog.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"
#include "druckoptionen.h"
#include "systemmeldung.h"

#include "kern/errechnetekombination.h"
#include "kern/stammdaten.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QString turnierText(const Veranstaltung &v, int id)
{
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        if (v.turniere[i].id == id)
            return anzeigeTitel(v.turniere[i], static_cast<int>(i));
    return {};
}

QString nummern(int standard, int latein)
{
    return standard == latein ? QString::number(standard) : QStringLiteral("%1 / %2").arg(standard).arg(latein);
}

} // namespace

KombinationsDialog::KombinationsDialog(Kontext &k, QWidget *eltern)
    : QDialog(eltern)
    , m_k(k)
{
    setWindowTitle(tr("Errechnete Kombination"));
    resize(980, 680);
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Aus einem Standard- und einem Lateinturnier entsteht das Ergebnis der Kombination, ohne dass sie getanzt "
                              "wird. Gewertet werden nur Paare, die in beiden gestartet sind. Das Ergebnis folgt jeder Korrektur der "
                              "beiden Turniere."),
                           this);
    was->setWordWrap(true);
    l->addWidget(was);

    baueNeu(l);
    baueErgebnis(l);
    const QPushButton *zu = baueKnoepfe(l);
    for (QPushButton *b : findChildren<QPushButton *>())
        b->setAutoDefault(false); // Eingabe im Titel soll nichts auslösen

    verbinde(zu);
    fuelleAuswahl();
    fuelleListe(0);
}

void KombinationsDialog::baueNeu(QVBoxLayout *l)
{
    auto *neu = new QGroupBox(tr("Neue Kombination"), this);
    auto *form = new QFormLayout(neu);
    m_vorschlag = new QComboBox(neu);
    m_standard = new QComboBox(neu);
    m_latein = new QComboBox(neu);
    for (QComboBox *c : {m_vorschlag, m_standard, m_latein})
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    form->addRow(tr("Vorschlag"), m_vorschlag);
    form->addRow(tr("Standard"), m_standard);
    form->addRow(tr("Latein"), m_latein);
    auto *zeile = new QHBoxLayout;
    m_anlegen = knopf(tr("Anlegen"), neu);
    m_anlegenHinweis = new QLabel(neu);
    m_anlegenHinweis->setObjectName(QStringLiteral("hinweis"));
    m_anlegenHinweis->setWordWrap(true);
    zeile->addWidget(m_anlegen);
    zeile->addWidget(m_anlegenHinweis, 1);
    form->addRow(QString(), zeile);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    l->addWidget(neu);
}

void KombinationsDialog::baueErgebnis(QVBoxLayout *l)
{
    auto *mitte = new QHBoxLayout;
    auto *links = new QVBoxLayout;
    m_liste = new QListWidget(this);
    m_liste->setAccessibleName(tr("Angelegte Kombinationen"));
    m_liste->setMaximumWidth(280);
    m_entfernen = knopf(tr("Entfernen …"), this);
    links->addWidget(new QLabel(tr("Angelegt"), this));
    links->addWidget(m_liste, 1);
    links->addWidget(m_entfernen, 0, Qt::AlignLeft);
    mitte->addLayout(links);
    auto *rechts = new QVBoxLayout;
    auto *kopf = new QHBoxLayout;
    m_titelText = new QLabel(tr("Bezeichnung"), this);
    m_titel = new QLineEdit(this);
    m_titelText->setBuddy(m_titel);
    kopf->addWidget(m_titelText);
    kopf->addWidget(m_titel, 1);
    rechts->addLayout(kopf);
    m_tabelle = new QTableWidget(0, 8, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Platz"), tr("Nr."), tr("Paar"), tr("Standard"), tr("bereinigt"), tr("Latein"),
                                          tr("bereinigt"), tr("Summe")});
    m_tabelle->setAccessibleName(tr("Ergebnis der Kombination"));
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->verticalHeader()->hide();
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    rechts->addWidget(m_tabelle, 1);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("hinweis"));
    m_stand->setWordWrap(true);
    m_stand->setTextFormat(Qt::PlainText);
    m_stand->setTextInteractionFlags(Qt::TextSelectableByMouse);
    rechts->addWidget(m_stand);
    mitte->addLayout(rechts, 1);
    l->addLayout(mitte, 1);
}

QPushButton *KombinationsDialog::baueKnoepfe(QVBoxLayout *l)
{
    auto *unten = new QHBoxLayout;
    m_drucken = knopf(tr("Liste drucken …"), this);
    m_siegerehrung = knopf(tr("Siegerehrungsliste …"), this);
    m_urkunden = knopf(tr("Urkunden …"), this);
    auto *zu = knopf(tr("Schließen"), this);
    for (QPushButton *b : {m_drucken, m_siegerehrung, m_urkunden})
        unten->addWidget(b);
    unten->addStretch();
    unten->addWidget(zu);
    l->addLayout(unten);
    return zu;
}

void KombinationsDialog::verbinde(const QPushButton *zu)
{
    connect(m_vorschlag, &QComboBox::activated, this, [this] {
        const QPoint p = m_vorschlag->currentData().toPoint();
        m_standard->setCurrentIndex(m_standard->findData(p.x()));
        m_latein->setCurrentIndex(m_latein->findData(p.y()));
    });
    for (QComboBox *c : {m_standard, m_latein})
        connect(c, &QComboBox::currentIndexChanged, this, &KombinationsDialog::aktualisiereAnlegen);
    connect(m_anlegen, &QPushButton::clicked, this, [this] { legeAn(); });
    connect(m_entfernen, &QPushButton::clicked, this, [this] {
        const ErrechneteKombination *e = findeErrechneteKombination(*m_k.v, gewaehlt());
        if (e && Systemmeldung::question(this, tr("Kombination entfernen"),
                                         tr("„%1“ entfernen? Die beiden Turniere und ihre Ergebnisse bleiben.").arg(qs(kombinationstitel(*m_k.v, *e))),
                                         QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                     == QMessageBox::Yes)
            entferne();
    });
    connect(m_liste, &QListWidget::currentRowChanged, this, &KombinationsDialog::zeige);
    connect(m_titel, &QLineEdit::editingFinished, this, [this] {
        for (ErrechneteKombination &e : m_k.v->errechneteKombinationen)
            if (const std::string neu = m_titel->text().trimmed().toStdString(); e.id == gewaehlt() && e.titel != neu) {
                e.titel = neu;
                if (QListWidgetItem *i = m_liste->currentItem())
                    i->setText(qs(kombinationstitel(*m_k.v, e)));
                m_k.geaendert();
            }
    });
    connect(m_drucken, &QPushButton::clicked, this, [this] { druckeListe(false); });
    connect(m_siegerehrung, &QPushButton::clicked, this, [this] { druckeListe(true); });
    connect(m_urkunden, &QPushButton::clicked, this, &KombinationsDialog::druckeUrkunden);
    connect(zu, &QPushButton::clicked, this, &QDialog::accept);
}

int KombinationsDialog::gewaehlt() const
{
    const QListWidgetItem *i = m_liste->currentItem();
    return i ? i->data(Qt::UserRole).toInt() : 0;
}

void KombinationsDialog::fuelleAuswahl()
{
    const Veranstaltung &v = *m_k.v;
    for (QComboBox *c : {m_standard, m_latein}) {
        const QSignalBlocker b(c);
        c->clear();
        const char *art = c == m_standard ? "Standard" : "Latein";
        for (const Turnier &t : v.turniere)
            if (t.turnierart == art)
                c->addItem(turnierText(v, t.id), t.id);
        c->setCurrentIndex(-1);
    }
    m_vorschlag->clear();
    for (const Kombinationsvorschlag &x : kombinationsvorschlaege(v)) {
        const QString text = tr("%1 + %2").arg(turnierText(v, x.standardId), turnierText(v, x.lateinId));
        m_vorschlag->addItem(x.meisterschaft ? tr("%1 (DM laut TSO errechnet)").arg(text) : text, QPoint(x.standardId, x.lateinId));
    }
    m_vorschlag->setEnabled(m_vorschlag->count() > 0);
    if (m_vorschlag->count() > 0) {
        m_vorschlag->setCurrentIndex(0);
        const QPoint p = m_vorschlag->currentData().toPoint();
        m_standard->setCurrentIndex(m_standard->findData(p.x()));
        m_latein->setCurrentIndex(m_latein->findData(p.y()));
    } else {
        m_vorschlag->setPlaceholderText(tr("keine passende Paarung gefunden"));
        m_vorschlag->setCurrentIndex(-1);
    }
    aktualisiereAnlegen();
}

void KombinationsDialog::aktualisiereAnlegen()
{
    // Probelauf: dieselbe Prüfung wie beim Anlegen, der Grund steht daneben.
    std::string fehler;
    Veranstaltung probe;
    probe.turniere = m_k.v->turniere;
    probe.errechneteKombinationen = m_k.v->errechneteKombinationen;
    const bool gewaehlt = m_standard->currentIndex() >= 0 && m_latein->currentIndex() >= 0;
    const bool ok = gewaehlt
                    && legeErrechneteKombinationAn(probe, m_standard->currentData().toInt(), m_latein->currentData().toInt(), &fehler) != 0;
    m_anlegen->setEnabled(ok);
    m_anlegenHinweis->setText(gewaehlt ? kernText(qs(fehler))
                              : m_standard->count() == 0 || m_latein->count() == 0
                                  ? tr("Dafür braucht die Veranstaltung ein Standard- und ein Lateinturnier.")
                                  : tr("Standard- und Lateinturnier wählen."));
}

void KombinationsDialog::fuelleListe(int auswahl)
{
    {
        const QSignalBlocker b(m_liste);
        m_liste->clear();
        for (const ErrechneteKombination &e : m_k.v->errechneteKombinationen) {
            auto *i = new QListWidgetItem(qs(kombinationstitel(*m_k.v, e)), m_liste);
            i->setData(Qt::UserRole, e.id);
            if (e.id == auswahl)
                m_liste->setCurrentItem(i);
        }
        if (!m_liste->currentItem() && m_liste->count() > 0)
            m_liste->setCurrentRow(0);
    }
    zeige();
}

void KombinationsDialog::zeige()
{
    const Veranstaltung &v = *m_k.v;
    const ErrechneteKombination *e = findeErrechneteKombination(v, gewaehlt());
    m_tabelle->setRowCount(0);
    m_titel->setText(e ? qs(e->titel) : QString());
    ErrechneteKombination ohneTitel = e ? *e : ErrechneteKombination{};
    ohneTitel.titel.clear();
    m_titel->setPlaceholderText(e ? qs(kombinationstitel(v, ohneTitel)) : QString());
    for (QWidget *w : std::initializer_list<QWidget *>{m_titel, m_titelText, m_entfernen})
        w->setEnabled(e != nullptr);
    const Kombinationsergebnis r = e ? errechneteKombination(v, *e) : Kombinationsergebnis{};
    const bool ergebnis = e && r.hindernis.empty();
    for (QPushButton *b : {m_drucken, m_siegerehrung, m_urkunden})
        b->setEnabled(ergebnis);
    if (!e) {
        m_stand->setText(tr("Noch keine Kombination angelegt."));
        return;
    }
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(r.zeilen.size()));
    for (int z = 0; z < m_tabelle->rowCount(); ++z) {
        const Kombinationszeile &x = r.zeilen[static_cast<std::size_t>(z)];
        const Starter *s = findeStarter(v, x.starterId);
        const QStringList werte{qs(platzText(x.p.platz)), nummern(x.nummerStandard, x.nummerLatein), s ? paarName(*s) : QString(),
                                qs(platzText(x.p.platzStandard)), qs(platzText(x.p.bereinigtStandard)), qs(platzText(x.p.platzLatein)),
                                qs(platzText(x.p.bereinigtLatein)), locale().toString(x.p.summe(), 'f', x.p.doppelteSumme % 2)};
        for (int sp = 0; sp < werte.size(); ++sp) {
            auto *i = new QTableWidgetItem(werte[sp]);
            i->setTextAlignment(sp == 2 ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
            m_tabelle->setItem(z, sp, i);
        }
    }
    m_tabelle->resizeRowsToContents(); // lange Namen brechen um
    QStringList text;
    text << tr("%1 + %2").arg(turnierText(v, e->standardId), turnierText(v, e->lateinId));
    if (ergebnis)
        text << tr("Errechnet nach %1: bereinigt = Reihenfolge nur der Paare, die in beiden gestartet sind; kleinste Summe gewinnt, "
                   "gleiche Summe = geteilter Platz.").arg(qs(r.fundstelle));
    else
        text << tr("Noch kein Ergebnis: %1").arg(kernText(qs(r.hindernis)));
    if (r.mitMittelwert)
        text << tr("Geteilte bereinigte Plätze gehen mit ihrem Mittelwert in die Summe ein.");
    for (const KombinationOhnePlatz &o : r.ohnePlatz) {
        QStringList gruende;
        for (const std::string &g : o.gruende)
            gruende << kernText(qs(g));
        const Starter *s = findeStarter(v, o.starterId);
        text << tr("Nicht gewertet: Nr. %1 %2 (%3)")
                    .arg(nummern(o.nummerStandard, o.nummerLatein), s ? paarName(*s) : QString(), gruende.join(QStringLiteral("; ")));
    }
    for (const std::string &h : r.hinweise)
        text << kernText(qs(h));
    m_stand->setText(text.join(QLatin1Char('\n')));
}

bool KombinationsDialog::legeAn()
{
    std::string fehler;
    const int id = legeErrechneteKombinationAn(*m_k.v, m_standard->currentData().toInt(), m_latein->currentData().toInt(), &fehler);
    if (!id) {
        m_anlegenHinweis->setText(kernText(qs(fehler)));
        return false;
    }
    m_k.geaendert();
    fuelleAuswahl();
    fuelleListe(id);
    return true;
}

void KombinationsDialog::entferne()
{
    if (!gewaehlt())
        return;
    entferneErrechneteKombination(*m_k.v, gewaehlt());
    m_k.geaendert();
    fuelleAuswahl();
    fuelleListe(0);
}

void KombinationsDialog::druckeListe(bool siegerehrung)
{
    zeige(); // Anzeige und Ausdruck auf demselben Stand (Netzbetrieb)
    const Dokument d = errechneteKombinationsliste(*m_k.v, gewaehlt(), siegerehrung, druckSprache());
    if (d.fehler.isEmpty() && gewaehlt())
        m_k.vorschau({d});
}

void KombinationsDialog::druckeUrkunden()
{
    zeige();
    if (!m_urkunden->isEnabled())
        return;
    UrkundenDialog dlg(*m_k.v, -1, this, gewaehlt());
    const bool ok = fuehreAus(dlg);
    if (dlg.uebernimm(*m_k.v, ok)) // Darstellung, Layouts, gewähltes Layout
        m_k.geaendert();
    if (!ok)
        return;
    const Dokument d = tz::urkunden(*m_k.v, dlg.auftrag());
    if (d.fehler.isEmpty())
        m_k.vorschau({d});
    else
        Systemmeldung::information(this, tr("Urkunden – nicht möglich"), kernText(d.fehler));
}

} // namespace tz
