#include "wdsfveranstaltung.h"
#include "wdsfdialog.h" // richteWdsfEin()

#include "flaggen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QDateEdit>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace tz {

namespace {
QString tag(const QDate &d)
{
    return d.isValid() ? d.toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))) : QString();
}
QString zeitraum(const QDate &von, const QDate &bis)
{
    return !bis.isValid() || von == bis ? tag(von) : QStringLiteral("%1 – %2").arg(tag(von), tag(bis));
}
} // namespace

WdsfVeranstaltungDialog::WdsfVeranstaltungDialog(const QString &token, QWidget *eltern)
    : QDialog(eltern), m_lader(m_client)
{
    setWindowTitle(tr("Veranstaltung aus der WDSF-Datenbank"));
    richteWdsfEin(m_client, token);
    auto *layout = new QVBoxLayout(this);

    auto *erklaerung = new QLabel(tr("Sucht die Veranstaltungen im Kalender der WDSF und legt aus einer davon eine neue Veranstaltung an: "
                                     "Wettbewerbe, Wertungsrichter, gemeldete Paare und Formationen. Es wird nur gelesen, nichts an die WDSF gesendet. "
                                     "Eine Programmlizenz ist dafür nicht nötig."),
                                  this);
    erklaerung->setWordWrap(true);
    layout->addWidget(erklaerung);

    baueSuche(layout);
    baueListen(layout);
    verbinde(baueAngaben(layout));
    aktualisiere();
}

void WdsfVeranstaltungDialog::baueSuche(QVBoxLayout *layout)
{
    auto *suche = new QHBoxLayout;
    const QDate heute = QDate::currentDate();
    m_von = new QDateEdit(heute, this);
    m_bis = new QDateEdit(heute.addDays(30), this);
    for (QDateEdit *d : {m_von, m_bis}) {
        d->setCalendarPopup(true);
        d->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy")));
    }
    m_ort = new QLineEdit(this);
    m_ort->setPlaceholderText(tr("Ort wie im Kalender der WDSF (optional)"));
    m_ort->setToolTip(tr("Die WDSF vergleicht den Ort genau, etwa „Cluj Napoca“. Leer: alle Orte im Zeitraum."));
    m_suchen = new QPushButton(tr("Suchen"), this);
    suche->addWidget(new QLabel(tr("Von"), this));
    suche->addWidget(m_von);
    suche->addWidget(new QLabel(tr("bis"), this));
    suche->addWidget(m_bis);
    suche->addWidget(m_ort, 1);
    suche->addWidget(m_suchen);
    layout->addLayout(suche);
}

void WdsfVeranstaltungDialog::baueListen(QVBoxLayout *layout)
{
    m_gruppen = new QTableWidget(0, 4, this);
    m_gruppen->setHorizontalHeaderLabels({tr("Datum"), tr("Ort"), tr("Land"), tr("Wettbewerbe")});
    m_gruppen->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_gruppen->setSelectionMode(QAbstractItemView::SingleSelection);
    m_gruppen->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_gruppen->verticalHeader()->hide();
    m_gruppen->horizontalHeader()->setStretchLastSection(true);
    m_gruppen->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_gruppen->setMinimumSize(640, 150);
    layout->addWidget(m_gruppen, 1);

    m_wettbewerbe = new QTreeWidget(this);
    m_wettbewerbe->setHeaderLabels({tr("Wettbewerb"), tr("Datum"), tr("Art"), tr("Status")});
    m_wettbewerbe->setRootIsDecorated(false);
    m_wettbewerbe->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_wettbewerbe->header()->setStretchLastSection(false);
    m_wettbewerbe->setMinimumHeight(170);
    layout->addWidget(m_wettbewerbe, 2);
}

QDialogButtonBox *WdsfVeranstaltungDialog::baueAngaben(QVBoxLayout *layout)
{
    auto *form = new QFormLayout;
    m_titel = new QLineEdit(this);
    form->addRow(tr("Titel"), m_titel);
    m_ergebnisse = new QCheckBox(tr("Runden mit Wertungen mit übernehmen, soweit die WDSF sie hat"), this);
    m_ergebnisse->setChecked(true);
    m_ergebnisse->setToolTip(tr("Bei laufenden und abgeschlossenen Wettbewerben: Kreuze, Plätze und absolute Wertung der gemeldeten Runden. "
                                "Bei künftigen Wettbewerben ändert das nichts."));
    form->addRow(tr("Ergebnisse"), m_ergebnisse);
    layout->addLayout(form);

    m_fortschritt = new QProgressBar(this);
    m_fortschritt->hide();
    layout->addWidget(m_fortschritt);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_anlegen = knoepfe->addButton(tr("Anlegen und öffnen"), QDialogButtonBox::AcceptRole);
    layout->addWidget(knoepfe);
    return knoepfe;
}

void WdsfVeranstaltungDialog::verbinde(QDialogButtonBox *knoepfe)
{
    connect(m_suchen, &QPushButton::clicked, this, &WdsfVeranstaltungDialog::suche);
    connect(m_ort, &QLineEdit::returnPressed, this, &WdsfVeranstaltungDialog::suche);
    connect(m_gruppen, &QTableWidget::itemSelectionChanged, this, &WdsfVeranstaltungDialog::gruppeGewaehlt);
    connect(m_wettbewerbe, &QTreeWidget::itemChanged, this, &WdsfVeranstaltungDialog::aktualisiere);
    connect(m_titel, &QLineEdit::textChanged, this, &WdsfVeranstaltungDialog::aktualisiere);
    connect(m_anlegen, &QPushButton::clicked, this, &WdsfVeranstaltungDialog::lade);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &WdsfVeranstaltungDialog::reject);

    connect(&m_lader, &WdsfVeranstaltungslader::wettbewerbeGeladen, this, &WdsfVeranstaltungDialog::zeigeWettbewerbe);
    connect(&m_lader, &WdsfVeranstaltungslader::fortschritt, this, [this](int erledigt, int gesamt) {
        m_fortschritt->setRange(0, gesamt);
        m_fortschritt->setValue(erledigt);
    });
    connect(&m_lader, &WdsfVeranstaltungslader::fehlgeschlagen, this, [this](const QString &text) {
        m_laedt = false;
        m_fortschritt->hide();
        zeige(text, true);
        aktualisiere();
    });
    connect(&m_lader, &WdsfVeranstaltungslader::datenGeladen, this, [this](const WdsfVeranstaltungsdaten &daten) {
        m_laedt = false;
        m_veranstaltung = veranstaltungAusWdsf(daten, m_titel->text(), &m_bericht, [this](const QString &land) {
            // Die WDSF nennt das Land mit englischem Namen; das Programm führt Kürzel.
            const QString eigen = laenderkennung(land.toStdString());
            return eigen.isEmpty() ? m_kuerzel.value(land.toLower()) : eigen;
        }, true); // bestätigt in lade()
        accept();
    });
}

void WdsfVeranstaltungDialog::zeigeWettbewerbe(const QList<WdsfWettbewerb> &l)
{
    m_liste = l;
    m_wettbewerbe->clear();
    int moeglich = 0;
    for (const WdsfWettbewerb &w : l) {
        QString grund;
        const bool ok = wdsfWettbewerbUebernehmbar(w, &grund, true); // Deutschland: mit Hinweis und Rückfrage
        auto *z = new QTreeWidgetItem(m_wettbewerbe, {w.name, tag(w.datum), wdsfTurnierform(w.art), ok ? w.status : grund});
        z->setFlags(ok ? z->flags() | Qt::ItemIsUserCheckable : z->flags() & ~Qt::ItemIsEnabled);
        z->setCheckState(0, ok ? Qt::Checked : Qt::Unchecked);
        moeglich += ok;
    }
    const bool erstEsv = ohneEsv(l);
    zeige(l.isEmpty() ? tr("Zu dieser Veranstaltung führt die WDSF keine Wettbewerbe.")
          : erstEsv   ? tr("Diese Veranstaltung findet in Deutschland statt. Vorgesehen ist: zuerst mit „Aus der ESV …“ anlegen, danach in der "
                           "geöffneten Veranstaltung „WDSF aktualisieren“ wählen. Direkt aus der WDSF geht es nur nach Rückfrage.")
                      : tr("%1 von %2 Wettbewerben lassen sich übernehmen.").arg(moeglich).arg(l.size()),
          erstEsv);
    aktualisiere();
}

void WdsfVeranstaltungDialog::setzeZeitraum(const QDate &von, const QDate &bis) const
{
    m_von->setDate(von);
    m_bis->setDate(bis);
}

void WdsfVeranstaltungDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

QList<WdsfWettbewerb> WdsfVeranstaltungDialog::gewaehlt() const
{
    QList<WdsfWettbewerb> l;
    for (int i = 0; i < m_wettbewerbe->topLevelItemCount() && i < m_liste.size(); ++i)
        if (m_wettbewerbe->topLevelItem(i)->checkState(0) == Qt::Checked)
            l << m_liste.at(i);
    return l;
}

bool WdsfVeranstaltungDialog::ohneEsv(const QList<WdsfWettbewerb> &l)
{
    return std::any_of(l.begin(), l.end(), [](const WdsfWettbewerb &w) { return !wdsfErstEsvGrund(w, Turnier{}).isEmpty(); });
}

void WdsfVeranstaltungDialog::aktualisiere()
{
    m_suchen->setEnabled(!m_laedt);
    m_gruppen->setEnabled(!m_laedt);
    m_wettbewerbe->setEnabled(!m_laedt);
    m_titel->setEnabled(!m_laedt);
    m_anlegen->setEnabled(!m_laedt && !gewaehlt().isEmpty() && !m_titel->text().trimmed().isEmpty());
}

void WdsfVeranstaltungDialog::suche()
{
    if (m_laedt)
        return;
    if (m_bis->date() < m_von->date())
        m_bis->setDate(m_von->date());
    m_lader.abbrechen();
    m_treffer.clear();
    m_gruppen->setRowCount(0);
    m_wettbewerbe->clear();
    m_liste.clear();
    zeige(tr("Suche im Kalender der WDSF …"));
    aktualisiere();
    const int lauf = ++m_suchlauf;
    // Kürzel der Länder, falls ein Name dem Programm fremd ist; ein Fehler hier stört die Suche nicht.
    if (m_kuerzel.isEmpty())
        m_client.laender([this](const WdsfErgebnis<QList<WdsfLand>> &e) {
            for (const WdsfLand &l : e.wert)
                if (const QString k = laenderkennung(l.iso2.toStdString()); !k.isEmpty())
                    m_kuerzel.insert(l.name.toLower(), k);
        });
    m_client.gruppen(m_ort->text().trimmed(), m_von->date(), m_bis->date(), [this, lauf](const WdsfErgebnis<QList<WdsfGruppe>> &e) {
        if (lauf != m_suchlauf)
            return;
        if (!e.ok())
            return zeige(e.fehler.text, true);
        zeigeTreffer(e.wert);
    });
}

void WdsfVeranstaltungDialog::zeigeTreffer(const QList<WdsfGruppe> &treffer)
{
    m_treffer = treffer;
    std::stable_sort(m_treffer.begin(), m_treffer.end(), [](const WdsfGruppe &a, const WdsfGruppe &b) { return a.von < b.von; });
    m_gruppen->setRowCount(static_cast<int>(m_treffer.size()));
    for (int z = 0; z < m_treffer.size(); ++z) {
        const WdsfGruppe &g = m_treffer.at(z);
        const QStringList zellen{zeitraum(g.von, g.bis), g.ort, g.land,
                                 g.wettbewerbe.isEmpty() ? QString() : QString::number(g.wettbewerbe.size())};
        for (int s = 0; s < zellen.size(); ++s)
            m_gruppen->setItem(z, s, new QTableWidgetItem(zellen.at(s)));
    }
    m_gruppen->resizeColumnToContents(0);
    zeige(m_treffer.isEmpty() ? tr("Keine Veranstaltung gefunden. Der Ort muss so geschrieben sein wie im Kalender der WDSF.")
                              : tr("%n Veranstaltung(en) gefunden. Eine auswählen, um ihre Wettbewerbe zu sehen.", nullptr,
                                   static_cast<int>(m_treffer.size())));
    if (m_treffer.size() == 1)
        m_gruppen->selectRow(0);
}

void WdsfVeranstaltungDialog::gruppeGewaehlt()
{
    const int z = m_gruppen->currentRow();
    if (m_laedt || z < 0 || z >= m_treffer.size() || m_gruppen->selectedItems().isEmpty())
        return;
    const WdsfGruppe &g = m_treffer.at(z);
    m_wettbewerbe->clear();
    m_liste.clear();
    m_titel->setText(QStringLiteral("WDSF %1 %2").arg(g.ort).arg(g.von.year()));
    zeige(tr("Lade die Wettbewerbe …"));
    aktualisiere();
    m_lader.ladeWettbewerbe(g);
}

void WdsfVeranstaltungDialog::lade()
{
    const int z = m_gruppen->currentRow();
    const QList<WdsfWettbewerb> wahl = gewaehlt();
    if (m_laedt || z < 0 || z >= m_treffer.size() || wahl.isEmpty())
        return;
    if (ohneEsv(wahl)
        && !Systemmeldung::bestaetige(this, tr("Ohne die ESV anlegen?"),
                                      tr("Diese Veranstaltung findet in Deutschland statt und gehört zuerst aus der ESV angelegt.\n\n"
                                         "Direkt aus der WDSF angelegt, bekommen ihre Turniere keine Startliste aus der ESV, und ihre "
                                         "Ergebnisse lassen sich nicht an die ESV senden. Das lässt sich "
                                         "später nicht nachholen, nur durch neues Anlegen über „Aus der ESV …“.\n\n"
                                         "Trotzdem aus der WDSF herunterladen?"),
                                      tr("Trotzdem herunterladen"), QMessageBox::Warning))
        return;
    m_laedt = true;
    m_fortschritt->setRange(0, 0);
    m_fortschritt->show();
    zeige(tr("Lade Wertungsrichter und Starter. Jeder Starter wird einzeln abgerufen; bei großen Feldern dauert das etwas."));
    aktualisiere();
    WdsfUebernahme was;
    was.ergebnisse = m_ergebnisse->isChecked();
    m_lader.ladeDaten(m_treffer.at(z), wahl, was);
}

void WdsfVeranstaltungDialog::reject()
{
    m_lader.abbrechen();
    QDialog::reject();
}

} // namespace tz
