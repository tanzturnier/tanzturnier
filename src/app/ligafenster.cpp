#include "ligafenster.h"

#include "anzeigenamen.h"
#include "daten/ligadatei.h"
#include "daten/speicher.h"
#include "druckoptionen.h"
#include "kern/formation.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "vorschau.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableWidget>
#include <QTextEdit>
#include <QVBoxLayout>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QTableWidgetItem *zelle(const QString &text, bool aenderbar = false)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | (aenderbar ? Qt::ItemIsEditable : Qt::NoItemFlags));
    return i;
}

QString datumText(const std::string &iso)
{
    const QDate d = QDate::fromString(qs(iso), Qt::ISODate);
    return d.isValid() ? anzeigeLocale().toString(d, datumsmuster(QStringLiteral("dd.MM.yyyy"))) : qs(iso);
}

// Platzziffern mit Dezimalkomma bzw. -punkt.
QString ziffer(const std::string &s) { return anzeigeZahl(s); }

constexpr int kFesteSpalten = 3; // Platz, Formation, Verein

QString befundHtml(const Ligatabelle &e)
{
    QString html;
    for (const std::string &h : e.hinweise)
        html += QStringLiteral("<p>%1</p>").arg(kernText(h).toHtmlEscaped());
    for (const Ligagleichstand &g : e.gleichstaende) {
        html += QStringLiteral("<p><b>%1</b>").arg(kernText(g.titel).toHtmlEscaped());
        for (const std::string &s : g.schritte)
            html += QStringLiteral("<br>") + kernText(s).toHtmlEscaped();
        html += QStringLiteral("</p>");
    }
    return html;
}

// Die Turniere der Datei, die in die Tabelle gehören; was fehlt oder stört, geht an `melde`.
std::vector<const Turnier *> ligaturniere(const Veranstaltung &v, const QString &name, const std::function<void(const QString &)> &melde)
{
    std::vector<const Turnier *> da;
    bool irgendeins = false;
    for (const Turnier &t : v.turniere) {
        if (!ligaregelnImTurnier(v, t))
            continue;
        irgendeins = true;
        const QString wie = anzeigeBezeichnung(qs(t.titel));
        if (const std::string h = ligaturnierHindernis(v, t); !h.empty()) {
            melde(QStringLiteral("%1, %2: %3").arg(name, wie, kernText(h)));
            continue;
        }
        da.push_back(&t);
    }
    if (!irgendeins)
        melde(LigaFenster::tr("%1: kein JMC-Ligaturnier mit Rangliste nach TSO 2027 gefunden.").arg(name));
    return da;
}

std::vector<const Turnier *> waehle(const std::vector<const Turnier *> &da, const LigaFenster::Auswahl &wahl)
{
    if (da.size() <= 1 || !wahl)
        return da;
    QStringList titel;
    for (const Turnier *t : da)
        titel << anzeigeBezeichnung(qs(t->titel));
    std::vector<const Turnier *> l;
    for (int i : wahl(titel))
        l.push_back(da[static_cast<std::size_t>(i)]);
    return l;
}

} // namespace

// --- Fenster ------------------------------------------------------------------------

// Turnierliste mit ihren Knöpfen
void LigaFenster::baueTurnierliste(QSplitter *teiler)
{
    auto *oben = new QWidget(teiler);
    auto *lo = new QVBoxLayout(oben);
    lo->setContentsMargins(0, 0, 0, 0);
    m_turniere = new QTableWidget(0, 5, oben);
    m_turniere->setAccessibleName(tr("Ligaturniere"));
    m_turniere->setHorizontalHeaderLabels({tr("Datum"), tr("Ort"), tr("Turnier"), tr("Formationen"), tr("Quelle")});
    m_turniere->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_turniere->setSelectionMode(QAbstractItemView::SingleSelection);
    m_turniere->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_turniere->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    lo->addWidget(m_turniere);
    auto *zo = new QHBoxLayout;
    auto *dateien = new QPushButton(tr("Aus &Dateien hinzufügen …"), oben);
    setzeHauptaktion(dateien, true);
    auto *hand = new QPushButton(tr("Von &Hand ergänzen …"), oben);
    m_einlesen = new QPushButton(tr("&Neu einlesen"), oben);
    m_entfernen = new QPushButton(tr("Turnier &entfernen"), oben);
    for (QPushButton *k : {dateien, hand, m_einlesen, m_entfernen})
        zo->addWidget(k);
    zo->addStretch();
    lo->addLayout(zo);
    connect(dateien, &QPushButton::clicked, this, &LigaFenster::waehleDateien);
    connect(hand, &QPushButton::clicked, this, &LigaFenster::frageHandturnier);
    connect(m_einlesen, &QPushButton::clicked, this, [this] {
        QString meldung;
        leseNeuEin(gewaehltesTurnier(), &meldung);
        if (!meldung.isEmpty())
            Systemmeldung::warning(this, tr("Neu einlesen"), meldung);
    });
    connect(m_entfernen, &QPushButton::clicked, this, [this] {
        const int t = gewaehltesTurnier();
        if (t < 0
            || !Systemmeldung::bestaetige(this, tr("Turnier entfernen"),
                                          tr("%1 aus der Ligatabelle nehmen? Von Hand Eingetragenes geht dabei verloren.")
                                              .arg(qs(ligaturnierName(m_z.turniere[static_cast<std::size_t>(t)]))),
                                          tr("Entfernen")))
            return;
        entferneLigaturnier(m_z, static_cast<std::size_t>(t));
        aendere();
    });
}

// Wertungstabelle, Legende und ihre Knöpfe
void LigaFenster::baueWertung(QSplitter *teiler)
{
    auto *mitte = new QWidget(teiler);
    auto *lm = new QVBoxLayout(mitte);
    lm->setContentsMargins(0, 0, 0, 0);
    m_tabelle = new QTableWidget(mitte);
    m_tabelle->setAccessibleName(tr("Rangliste"));
    m_tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabelle->verticalHeader()->hide();
    lm->addWidget(m_tabelle);
    auto *legende = new QLabel(tr("Weiße Felder der von Hand ergänzten Turniere ausfüllen: Platzziffer (3 oder 3,5) oder „n“ für nicht angetreten. "
                                  "D = disqualifiziert, A = abgebrochen, ? = Reihenfolge offen."),
                               mitte);
    legende->setWordWrap(true);
    setzeTextrolle(legende, Farbrolle::Gedaempft);
    lm->addWidget(legende);
    auto *zm = new QHBoxLayout;
    auto *formation = new QPushButton(tr("Forma&tion hinzufügen …"), mitte);
    m_wertung = new QPushButton(tr("Aus der &Wertung nehmen"), mitte);
    m_zuordnung = new QPushButton(tr("&Zuordnung …"), mitte);
    m_zuordnung->setToolTip(tr("Welcher Teilnehmer welches Turniers zu welcher Formation gehört"));
    for (QPushButton *k : {formation, m_wertung, m_zuordnung})
        zm->addWidget(k);
    zm->addStretch();
    lm->addLayout(zm);
    connect(formation, &QPushButton::clicked, this, &LigaFenster::frageFormation);
    connect(m_wertung, &QPushButton::clicked, this, &LigaFenster::wechsleWertung);
    connect(m_zuordnung, &QPushButton::clicked, this, &LigaFenster::zeigeZuordnung);
    connect(m_tabelle, &QTableWidget::cellChanged, this, &LigaFenster::uebernimmZelle);
}

QHBoxLayout *LigaFenster::baueKnopfzeile()
{
    auto *zu = new QHBoxLayout;
    auto *oeffnen = new QPushButton(tr("Ö&ffnen …"), this);
    auto *speichern = new QPushButton(tr("&Speichern"), this);
    auto *unter = new QPushButton(tr("Speichern &unter …"), this);
    m_drucken = new QPushButton(tr("D&rucken …"), this);
    setzeDrucksymbol(m_drucken);
    auto *schliessen = new QPushButton(tr("S&chließen"), this);
    for (QPushButton *k : {oeffnen, speichern, unter, m_drucken})
        zu->addWidget(k);
    zu->addStretch();
    zu->addWidget(schliessen);
    connect(oeffnen, &QPushButton::clicked, this, &LigaFenster::oeffne);
    connect(speichern, &QPushButton::clicked, this, &LigaFenster::speichere);
    connect(unter, &QPushButton::clicked, this, [this] {
        const QString alt = m_pfad;
        m_pfad.clear();
        if (!speichere())
            m_pfad = alt;
    });
    connect(m_drucken, &QPushButton::clicked, this, &LigaFenster::zeigeDruck);
    connect(schliessen, &QPushButton::clicked, this, &LigaFenster::reject);
    return zu;
}

void LigaFenster::zeigeKnoepfe()
{
    const int t = gewaehltesTurnier(), f = gewaehlteFormation();
    m_entfernen->setEnabled(t >= 0);
    m_einlesen->setEnabled(t >= 0 && !m_z.turniere[static_cast<std::size_t>(t)].vonHand());
    m_wertung->setEnabled(f > 0);
    const Ligaformation *x = findeLigaformation(m_z, f);
    m_wertung->setText(x && x->ausserWertung ? tr("Wieder in die &Wertung nehmen") : tr("Aus der &Wertung nehmen"));
}

LigaFenster::LigaFenster(const QString &startordner, QWidget *eltern) : QDialog(eltern), m_ordner(startordner)
{
    setWindowTitle(tr("Ligatabelle") + QStringLiteral("[*]"));
    setObjectName(QStringLiteral("ligafenster"));
    resize(1080, 760);
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Rangliste der JMC-Formationen über die Ligaturniere einer Saison. Die Turniere kommen aus den "
                              "Veranstaltungsdateien (sie werden nur gelesen) oder werden von Hand ergänzt."),
                           this);
    was->setWordWrap(true);
    l->addWidget(was);
    auto *f = new QFormLayout;
    m_titel = new QLineEdit(this);
    m_titel->setPlaceholderText(tr("z. B. Regionalliga Süd 2027"));
    f->addRow(tr("Bezeichnung"), m_titel);
    l->addLayout(f);

    auto *teiler = new QSplitter(Qt::Vertical, this);
    baueTurnierliste(teiler);
    baueWertung(teiler);
    m_befund = new QTextEdit(teiler);
    m_befund->setReadOnly(true);
    m_befund->setAccessibleName(tr("Hinweise und Gleichstände"));
    teiler->setStretchFactor(0, 2);
    teiler->setStretchFactor(1, 4);
    teiler->setStretchFactor(2, 2);
    teiler->setChildrenCollapsible(false);
    l->addWidget(teiler, 1);
    l->addLayout(baueKnopfzeile());
    for (QPushButton *k : findChildren<QPushButton *>())
        k->setAutoDefault(false); // Eingabetaste gehört den Zellen

    connect(m_titel, &QLineEdit::textEdited, this, [this](const QString &t) {
        m_z.titel = t.trimmed().toStdString();
        m_geaendert = true;
        setWindowModified(true);
    });
    connect(m_turniere, &QTableWidget::itemSelectionChanged, this, &LigaFenster::zeigeKnoepfe);
    connect(m_tabelle, &QTableWidget::itemSelectionChanged, this, &LigaFenster::zeigeKnoepfe);
    aktualisiere();
}

int LigaFenster::gewaehltesTurnier() const
{
    const auto l = m_turniere->selectionModel()->selectedRows();
    return l.isEmpty() ? -1 : l.front().row();
}

int LigaFenster::gewaehlteFormation() const
{
    const QTableWidgetItem *i = m_tabelle->currentRow() >= 0 && !m_tabelle->selectedItems().isEmpty()
                                    ? m_tabelle->item(m_tabelle->currentRow(), 0)
                                    : nullptr;
    return i ? i->data(Qt::UserRole).toInt() : 0;
}

void LigaFenster::aendere()
{
    m_geaendert = true;
    aktualisiere();
}

void LigaFenster::fuelleTurniere()
{
    m_turniere->setRowCount(static_cast<int>(m_z.turniere.size()));
    for (int i = 0; i < m_turniere->rowCount(); ++i) {
        const Ligaturnier &t = m_z.turniere[static_cast<std::size_t>(i)];
        m_turniere->setItem(i, 0, zelle(datumText(t.datum)));
        m_turniere->setItem(i, 1, zelle(qs(t.ort)));
        m_turniere->setItem(i, 2, zelle(anzeigeBezeichnung(qs(t.titel))));
        m_turniere->setItem(i, 3, zelle(QString::number(t.teilnehmer.size())));
        auto *q = zelle(t.vonHand() ? tr("von Hand") : QFileInfo(qs(t.datei)).fileName());
        q->setToolTip(QDir::toNativeSeparators(qs(t.datei)));
        m_turniere->setItem(i, 4, q);
    }
}

void LigaFenster::fuelleZeile(int zeile, const Ligazeile &x)
{
    const int m = static_cast<int>(m_z.turniere.size());
    const Ligaformation *f = findeLigaformation(m_z, x.formationId);
    auto *p = zelle(qs(platzText(x.platz)) + (x.offen ? QStringLiteral(" ?") : QString()));
    p->setData(Qt::UserRole, x.formationId);
    m_tabelle->setItem(zeile, 0, p);
    m_tabelle->setItem(zeile, 1, zelle(qs(f->name)));
    m_tabelle->setItem(zeile, 2, zelle(qs(f->verein)));
    for (int t = 0; t < m; ++t) {
        const Ligazelle &c = x.zellen[static_cast<std::size_t>(t)];
        const bool hand = m_z.turniere[static_cast<std::size_t>(t)].vonHand();
        auto *i = zelle(c.status == Ligastatus::Offen && hand ? QString() : ziffer(ligazellenText(c)), hand);
        i->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (!hand)
            i->setBackground(flaechenfarbe(Farbrolle::Keine));
        if (c.nichtGemeldet)
            i->setToolTip(tr("Nicht gemeldet, zählt als nicht angetreten"));
        m_tabelle->setItem(zeile, kFesteSpalten + t, i);
    }
    auto *s = zelle(ziffer(platzzifferText(x.summe)));
    s->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_tabelle->setItem(zeile, kFesteSpalten + m, s);
    auto *b = zelle(kernText(x.begruendung));
    if (x.offen)
        b->setForeground(farbe(Farbrolle::Fehler));
    m_tabelle->setItem(zeile, kFesteSpalten + m + 1, b);
}

void LigaFenster::fuelleOhneWertung(int zeile, const Ligaformation &f)
{
    for (int s = 0; s < m_tabelle->columnCount(); ++s) {
        auto *i = zelle(s == 1 ? qs(f.name) : s == 2 ? qs(f.verein) : s == m_tabelle->columnCount() - 1 ? tr("außer Wertung") : QString());
        i->setForeground(farbe(Farbrolle::Gedaempft));
        m_tabelle->setItem(zeile, s, i);
    }
    m_tabelle->item(zeile, 0)->setData(Qt::UserRole, f.id);
}

void LigaFenster::fuelleTabelle(const Ligatabelle &e)
{
    QStringList kopf{tr("Platz"), tr("Formation"), tr("Verein")};
    for (const Ligaturnier &t : m_z.turniere)
        kopf << qs(ligaturnierName(t)) + QLatin1Char('\n') + datumText(t.datum);
    kopf << tr("Summe") << tr("Begründung bei Gleichstand");
    m_tabelle->clear();
    m_tabelle->setColumnCount(static_cast<int>(kopf.size()));
    m_tabelle->setHorizontalHeaderLabels(kopf);
    std::vector<const Ligaformation *> ausser;
    for (const Ligaformation &f : m_z.formationen)
        if (f.ausserWertung)
            ausser.push_back(&f);
    m_tabelle->setRowCount(static_cast<int>(e.zeilen.size() + ausser.size()));
    int z = 0;
    for (const Ligazeile &x : e.zeilen)
        fuelleZeile(z++, x);
    for (const Ligaformation *f : ausser)
        fuelleOhneWertung(z++, *f);
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setStretchLastSection(true);
}

void LigaFenster::aktualisiere()
{
    m_fuellt = true;
    setWindowModified(m_geaendert);
    if (m_titel->text().trimmed().toStdString() != m_z.titel)
        m_titel->setText(qs(m_z.titel));
    const int turnierVorher = gewaehltesTurnier(), zeileVorher = m_tabelle->currentRow(), spalteVorher = m_tabelle->currentColumn();
    fuelleTurniere();

    const int m = static_cast<int>(m_z.turniere.size());
    const Ligatabelle e = werteLiga(m_z);
    fuelleTabelle(e);
    if (zeileVorher >= 0 && zeileVorher < m_tabelle->rowCount())
        m_tabelle->setCurrentCell(zeileVorher, qBound(0, spalteVorher, m_tabelle->columnCount() - 1));
    if (turnierVorher >= 0 && turnierVorher < m_turniere->rowCount())
        m_turniere->selectRow(turnierVorher);

    const QString html = befundHtml(e);
    m_befund->setHtml(html.isEmpty() && m ? QStringLiteral("<p>%1</p>").arg(tr("Keine Hinweise, keine Gleichstände.").toHtmlEscaped()) : html);
    m_zuordnung->setEnabled(m > 0);
    m_drucken->setEnabled(m > 0 && !e.zeilen.empty());
    m_fuellt = false;
    emit m_turniere->itemSelectionChanged(); // Knöpfe nachziehen
}

void LigaFenster::uebernimmZelle(int zeile, int spalte)
{
    const int t = spalte - kFesteSpalten;
    if (m_fuellt || t < 0 || t >= static_cast<int>(m_z.turniere.size()))
        return;
    const int f = m_tabelle->item(zeile, 0)->data(Qt::UserRole).toInt();
    // Die Anzeige „4,5 n“ unverändert bestätigt heißt weiter „nicht angetreten“.
    QString text = m_tabelle->item(zeile, spalte)->text().trimmed();
    if (text.endsWith(QLatin1String(" n")))
        text = QStringLiteral("n");
    const std::string grund = setzeLigaplatzziffer(m_z, static_cast<std::size_t>(t), f, text.toStdString());
    // Nicht mitten im Schreiben der Zelle neu aufbauen.
    QMetaObject::invokeMethod(this, [this, grund] {
        if (grund.empty())
            aendere();
        else
            aktualisiere();
        if (!grund.empty())
            m_befund->setHtml(QStringLiteral("<p style=\"color:%1\">%2</p>").arg(htmlFarbe(Farbrolle::Fehler), kernText(grund).toHtmlEscaped())
                              + m_befund->toHtml());
    }, Qt::QueuedConnection);
}

// --- Turniere -----------------------------------------------------------------------

int LigaFenster::nimmDatei(const QString &pfad, const Auswahl &wahl, QString *meldung)
{
    const QString name = QFileInfo(pfad).fileName();
    const auto melde = [&](const QString &s) {
        if (meldung)
            *meldung += (meldung->isEmpty() ? QString() : QStringLiteral("\n")) + s;
    };
    Veranstaltung v;
    QString fehler;
    if (!lade(pfad, v, &fehler)) {
        melde(tr("%1: lässt sich nicht lesen (%2)").arg(name, kernText(fehler)));
        return 0;
    }
    const std::vector<const Turnier *> da = ligaturniere(v, name, melde);
    int zahl = 0;
    for (const Turnier *gewaehlt : waehle(da, wahl)) {
        const Turnier &t = *gewaehlt;
        const auto regeln = ligaregelnImTurnier(v, t);
        if (const std::string g = fuegeLigaturnierHinzu(m_z, leseLigaturnier(v, t, QFileInfo(pfad).absoluteFilePath().toStdString())); !g.empty()) {
            melde(kernText(g));
            continue;
        }
        m_z.regeln = *regeln;
        if (m_z.titel.empty())
            m_z.titel = t.startgruppe + (t.startgruppe.empty() || t.startklasse.empty() ? "" : " ") + t.startklasse
                        + (t.datum.size() >= 4 ? " " + t.datum.substr(0, 4) : "");
        ++zahl;
    }
    if (zahl)
        aendere();
    return zahl;
}

void LigaFenster::waehleDateien()
{
    const QStringList l = QFileDialog::getOpenFileNames(this, tr("Veranstaltungen mit Ligaturnieren wählen"), m_ordner,
                                                        tr("Tanzturnier (*.json);;Alle Dateien (*)"));
    if (l.isEmpty())
        return;
    QString meldung;
    for (const QString &pfad : l)
        nimmDatei(pfad, [this, &pfad](const QStringList &titel) {
            QDialog d(this);
            d.setWindowTitle(tr("Ligaturnier wählen"));
            auto *v = new QVBoxLayout(&d);
            auto *t = new QLabel(tr("%1 enthält mehrere Ligaturniere. Welche gehören zu dieser Tabelle?").arg(QFileInfo(pfad).fileName()), &d);
            t->setWordWrap(true);
            v->addWidget(t);
            auto *w = new QListWidget(&d);
            for (const QString &x : titel) {
                auto *i = new QListWidgetItem(x, w);
                i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
                i->setCheckState(Qt::Unchecked);
            }
            v->addWidget(w);
            auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
            v->addWidget(k);
            connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
            connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
            QList<int> r;
            if (d.exec() == QDialog::Accepted)
                for (int i = 0; i < w->count(); ++i)
                    if (w->item(i)->checkState() == Qt::Checked)
                        r << i;
            return r;
        }, &meldung);
    m_ordner = QFileInfo(l.front()).absolutePath();
    if (!meldung.isEmpty())
        Systemmeldung::information(this, tr("Nicht aufgenommen"), meldung);
}

bool LigaFenster::nimmHandturnier(const QString &ort, const QString &datum, QString *meldung)
{
    if (m_z.turniere.empty() || !m_z.regeln.turniereVon) {
        const auto r = ligaregelnJmc(datum.toStdString());
        if (!r) {
            if (meldung)
                *meldung = tr("Für dieses Datum gibt es keine Regeln zur Ligatabelle. Sie gelten ab der TSO 2027.");
            return false;
        }
        m_z.regeln = *r;
    }
    Ligaturnier t;
    t.ort = ort.trimmed().toStdString();
    t.datum = datum.toStdString();
    fuegeLigaturnierHinzu(m_z, t);
    aendere();
    return true;
}

void LigaFenster::frageHandturnier()
{
    QDialog d(this);
    d.setWindowTitle(tr("Turnier von Hand ergänzen"));
    auto *v = new QVBoxLayout(&d);
    auto *t = new QLabel(tr("Die Platzziffern trägst du danach in der Tabelle ein. Einzelwertungen gibt es für dieses Turnier nicht: "
                            "Entscheidet erst Regel 11, bleibt die Reihenfolge offen."),
                         &d);
    t->setWordWrap(true);
    v->addWidget(t);
    auto *f = new QFormLayout;
    auto *ort = new QLineEdit(&d);
    auto *datum = new QDateEdit(m_z.turniere.empty() ? QDate::currentDate() : QDate::fromString(qs(m_z.turniere.back().datum), Qt::ISODate), &d);
    datum->setCalendarPopup(true);
    datum->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy")));
    f->addRow(tr("Ort"), ort);
    f->addRow(tr("Datum"), datum);
    v->addLayout(f);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    v->addWidget(k);
    k->button(QDialogButtonBox::Ok)->setEnabled(false);
    connect(ort, &QLineEdit::textChanged, &d, [k](const QString &s) { k->button(QDialogButtonBox::Ok)->setEnabled(!s.trimmed().isEmpty()); });
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    QString meldung;
    if (!nimmHandturnier(ort->text(), datum->date().toString(Qt::ISODate), &meldung))
        Systemmeldung::warning(this, tr("Turnier von Hand ergänzen"), meldung);
}

void LigaFenster::leseNeuEin(int turnier, QString *meldung)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_z.turniere.size()))
        return;
    const Ligaturnier &alt = m_z.turniere[static_cast<std::size_t>(turnier)];
    Veranstaltung v;
    QString fehler;
    const auto melde = [&](const QString &s) {
        if (meldung)
            *meldung = s + QLatin1Char('\n') + tr("Der bisherige Stand bleibt stehen.");
    };
    if (!lade(qs(alt.datei), v, &fehler))
        return melde(tr("%1: lässt sich nicht lesen (%2)").arg(QDir::toNativeSeparators(qs(alt.datei)), kernText(fehler)));
    for (const Turnier &t : v.turniere)
        if (t.id == alt.turnierId && ligaregelnImTurnier(v, t)) {
            if (const std::string h = ligaturnierHindernis(v, t); !h.empty())
                return melde(kernText(h));
            aktualisiereLigaturnier(m_z, static_cast<std::size_t>(turnier), leseLigaturnier(v, t, alt.datei));
            return aendere();
        }
    melde(tr("Das Turnier steht nicht mehr in der Datei."));
}

// --- Formationen ----------------------------------------------------------------------

void LigaFenster::frageFormation()
{
    QDialog d(this);
    d.setWindowTitle(tr("Formation hinzufügen"));
    auto *f = new QFormLayout(&d);
    auto *name = new QLineEdit(&d);
    auto *verein = new QLineEdit(&d);
    f->addRow(tr("Formation"), name);
    f->addRow(tr("Verein"), verein);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    f->addRow(k);
    k->button(QDialogButtonBox::Ok)->setEnabled(false);
    connect(name, &QLineEdit::textChanged, &d, [k](const QString &s) { k->button(QDialogButtonBox::Ok)->setEnabled(!s.trimmed().isEmpty()); });
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    neueLigaformation(m_z, name->text().trimmed().toStdString(), verein->text().trimmed().toStdString());
    aendere();
}

void LigaFenster::wechsleWertung()
{
    const int id = gewaehlteFormation();
    for (Ligaformation &f : m_z.formationen)
        if (f.id == id)
            f.ausserWertung = !f.ausserWertung;
    aendere();
}

void LigaFenster::zeigeZuordnung()
{
    LigazuordnungDialog d(m_z, this);
    if (d.exec() != QDialog::Accepted)
        return;
    m_z = d.ergebnis();
    aendere();
}

LigazuordnungDialog::LigazuordnungDialog(const Ligazusammenstellung &z, QWidget *eltern) : QDialog(eltern), m_z(z)
{
    setWindowTitle(tr("Zuordnung der Formationen"));
    resize(900, 560);
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Zugeordnet wird nach der Mannschafts-ID der ESV, sonst nach Name und Verein. Rechts lässt sich das ändern."), this);
    was->setWordWrap(true);
    l->addWidget(was);
    m_tabelle = new QTableWidget(0, 6, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Turnier"), tr("Nr."), tr("Name im Turnier"), tr("Verein"), tr("Mannschafts-ID"), tr("Formation der Tabelle")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setStretchLastSection(true);
    l->addWidget(m_tabelle, 1);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    setzeTextrolle(m_meldung, Farbrolle::Fehler);
    l->addWidget(m_meldung);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    fuelle();
}

void LigazuordnungDialog::fuelle()
{
    int zeilen = 0;
    for (const Ligaturnier &t : m_z.turniere)
        zeilen += t.vonHand() ? 0 : static_cast<int>(t.teilnehmer.size());
    m_tabelle->setRowCount(zeilen);
    int z = 0;
    for (std::size_t t = 0; t < m_z.turniere.size(); ++t) {
        const Ligaturnier &lt = m_z.turniere[t];
        if (lt.vonHand()) // dort trägt man die Platzziffer gleich bei der Formation ein
            continue;
        for (std::size_t i = 0; i < lt.teilnehmer.size(); ++i, ++z) {
            const Ligateilnehmer &x = lt.teilnehmer[i];
            auto *erste = zelle(qs(ligaturnierName(lt)));
            erste->setData(Qt::UserRole, static_cast<int>(t));
            erste->setData(Qt::UserRole + 1, static_cast<int>(i));
            m_tabelle->setItem(z, 0, erste);
            m_tabelle->setItem(z, 1, zelle(QString::number(x.startnummer)));
            m_tabelle->setItem(z, 2, zelle(qs(x.name)));
            m_tabelle->setItem(z, 3, zelle(qs(x.verein)));
            m_tabelle->setItem(z, 4, zelle(qs(x.teamId)));
            auto *w = new QComboBox;
            w->setAccessibleName(tr("Formation der Tabelle"));
            for (const Ligaformation &f : m_z.formationen)
                w->addItem(f.verein.empty() ? qs(f.name) : QStringLiteral("%1 (%2)").arg(qs(f.name), qs(f.verein)), f.id);
            w->insertSeparator(w->count());
            w->addItem(tr("eigene Zeile"), kNeueFormation);
            w->addItem(tr("zählt nicht mit"), 0);
            w->setCurrentIndex(w->findData(x.formationId));
            connect(w, &QComboBox::activated, this, [this, z, w] {
                // Die Auswahl wird beim Neuaufbau gelöscht, also erst danach.
                const int id = w->currentData().toInt();
                QMetaObject::invokeMethod(this, [this, z, id] { ordneZu(z, id); }, Qt::QueuedConnection);
            });
            m_tabelle->setCellWidget(z, 5, w);
        }
    }
}

bool LigazuordnungDialog::ordneZu(int zeile, int formationId)
{
    const QTableWidgetItem *i = m_tabelle->item(zeile, 0);
    if (!i)
        return false;
    const std::string g = setzeLigazuordnung(m_z, static_cast<std::size_t>(i->data(Qt::UserRole).toInt()),
                                             static_cast<std::size_t>(i->data(Qt::UserRole + 1).toInt()), formationId);
    m_meldung->setText(kernText(g));
    fuelle();
    return g.empty();
}

// --- Datei und Druck ------------------------------------------------------------------

bool LigaFenster::speichereUnter(const QString &pfad)
{
    QString fehler;
    if (!speichereLiga(m_z, pfad, &fehler)) {
        Systemmeldung::critical(this, tr("Speichern fehlgeschlagen"), kernText(fehler));
        return false;
    }
    m_pfad = pfad;
    m_geaendert = false;
    setWindowModified(false);
    return true;
}

bool LigaFenster::speichere()
{
    QString pfad = m_pfad;
    if (pfad.isEmpty()) {
        QString name = m_z.titel.empty() ? tr("Ligatabelle") : qs(m_z.titel);
        for (QChar &c : name)
            if (QStringLiteral("/\\:*?\"<>|").contains(c))
                c = u'-';
        pfad = QFileDialog::getSaveFileName(this, tr("Ligatabelle speichern"), QDir(m_ordner).filePath(name + QStringLiteral(".liga")),
                                            tr("Ligatabelle (*.liga)"));
        if (pfad.isEmpty())
            return false;
        if (QFileInfo(pfad).suffix().isEmpty())
            pfad += QStringLiteral(".liga");
    }
    return speichereUnter(pfad);
}

bool LigaFenster::ladeVon(const QString &pfad)
{
    QString fehler;
    Ligazusammenstellung neu;
    if (!ladeLiga(pfad, neu, &fehler)) {
        Systemmeldung::critical(this, tr("Öffnen fehlgeschlagen"), kernText(fehler));
        return false;
    }
    m_z = std::move(neu);
    m_pfad = pfad;
    m_geaendert = false;
    aktualisiere();
    return true;
}

void LigaFenster::oeffne()
{
    if (!darfVerwerfen())
        return;
    const QString pfad = QFileDialog::getOpenFileName(this, tr("Ligatabelle öffnen"), m_ordner, tr("Ligatabelle (*.liga);;Alle Dateien (*)"));
    if (!pfad.isEmpty())
        ladeVon(pfad);
}

void LigaFenster::zeigeDruck()
{
    const Dokument d = ligatabelle(m_z, druckSprache());
    if (!d.fehler.isEmpty())
        Systemmeldung::information(this, tr("Ligatabelle"), d.fehler);
    else
        zeigeVorschau({d}, this, d.veranstaltung);
}

bool LigaFenster::darfVerwerfen()
{
    if (!m_geaendert)
        return true;
    const auto k = Systemmeldung::question(this, tr("Ligatabelle"), tr("Änderungen an der Ligatabelle speichern?"),
                                           QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return k == QMessageBox::Discard || (k == QMessageBox::Save && speichere());
}

void LigaFenster::reject()
{
    if (!darfVerwerfen())
        return;
    m_geaendert = false;
    QDialog::reject();
}

void LigaFenster::closeEvent(QCloseEvent *e)
{
    if (darfVerwerfen()) {
        m_geaendert = false;
        QDialog::closeEvent(e);
    } else {
        e->ignore();
    }
}

} // namespace tz
