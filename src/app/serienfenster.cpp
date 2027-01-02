#include "serienfenster.h"

#include "anzeigenamen.h"
#include "daten/seriendatei.h"
#include "daten/speicher.h"
#include "druckoptionen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "vorschau.h"

#include <QCheckBox>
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
#include <QSpinBox>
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

constexpr int kFesteSpalten = 4; // Platz, Punkte, Paar, Verein

// Die Turniere der Datei, die in die Serie gehören; was fehlt oder stört, geht an `melde`.
std::vector<const Turnier *> serienturniere(const Veranstaltung &v, const QString &name, const std::string &startgruppe, const std::function<void(const QString &)> &melde)
{
    std::vector<const Turnier *> da;
    bool irgendeins = false;
    for (const Turnier &t : v.turniere) {
        if (!serienregelnImTurnier(v, t))
            continue;
        irgendeins = true;
        const QString wie = anzeigeBezeichnung(qs(t.titel));
        // Beide Cups am selben Tag: Das Turnier der anderen Serie gehört nicht hierher und braucht keine Meldung.
        if (!startgruppe.empty() && t.startgruppe != startgruppe) {
            if (v.turniere.size() == 1)
                melde(SerienFenster::tr("%1, %2: gehört zu einer anderen Serie.").arg(name, wie));
            continue;
        }
        if (const std::string h = serienturnierHindernis(v, t); !h.empty()) {
            melde(QStringLiteral("%1, %2: %3").arg(name, wie, kernText(h)));
            continue;
        }
        da.push_back(&t);
    }
    if (!irgendeins)
        melde(SerienFenster::tr("%1: kein Turnier des Senioren Gold Cups oder Senioren Diamond Cups nach TSO 2027 gefunden.").arg(name));
    return da;
}

std::vector<const Turnier *> waehle(const std::vector<const Turnier *> &da, const SerienFenster::Auswahl &wahl)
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
void SerienFenster::baueTurnierliste(QSplitter *teiler)
{
    auto *oben = new QWidget(teiler);
    auto *lo = new QVBoxLayout(oben);
    lo->setContentsMargins(0, 0, 0, 0);
    m_turniere = new QTableWidget(0, 6, oben);
    m_turniere->setAccessibleName(tr("Turniere der Serie"));
    m_turniere->setHorizontalHeaderLabels({tr("Datum"), tr("Ort"), tr("Turnier"), tr("Art"), tr("Paare"), tr("Quelle")});
    m_turniere->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_turniere->setSelectionMode(QAbstractItemView::SingleSelection);
    m_turniere->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_turniere->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    lo->addWidget(m_turniere);
    auto *zo = new QHBoxLayout;
    auto *dateien = new QPushButton(tr("Aus &Dateien hinzufügen …"), oben);
    setzeHauptaktion(dateien, true);
    auto *hand = new QPushButton(tr("Von &Hand ergänzen …"), oben);
    m_abschluss = new QPushButton(tr("Als &Abschlussturnier"), oben);
    m_einlesen = new QPushButton(tr("&Neu einlesen"), oben);
    m_entfernen = new QPushButton(tr("Turnier &entfernen"), oben);
    for (QPushButton *k : {dateien, hand, m_abschluss, m_einlesen, m_entfernen})
        zo->addWidget(k);
    zo->addStretch();
    lo->addLayout(zo);
    connect(dateien, &QPushButton::clicked, this, &SerienFenster::waehleDateien);
    connect(hand, &QPushButton::clicked, this, &SerienFenster::frageHandturnier);
    connect(m_abschluss, &QPushButton::clicked, this, [this] {
        if (const int t = gewaehltesTurnier(); t >= 0) {
            setzeAbschlussturnier(m_z, static_cast<std::size_t>(t), !m_z.turniere[static_cast<std::size_t>(t)].abschluss);
            aendere();
        }
    });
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
                                          tr("%1 aus der Serienwertung nehmen? Von Hand Eingetragenes geht dabei verloren.")
                                              .arg(qs(serienturnierName(m_z.turniere[static_cast<std::size_t>(t)]))),
                                          tr("Entfernen")))
            return;
        entferneSerienturnier(m_z, static_cast<std::size_t>(t));
        aendere();
    });
}

// Wertungstabelle, Legende und ihre Knöpfe
void SerienFenster::baueWertung(QSplitter *teiler)
{
    auto *mitte = new QWidget(teiler);
    auto *lm = new QVBoxLayout(mitte);
    lm->setContentsMargins(0, 0, 0, 0);
    m_tabelle = new QTableWidget(mitte);
    m_tabelle->setAccessibleName(tr("Serienwertung"));
    m_tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabelle->verticalHeader()->hide();
    lm->addWidget(m_tabelle);
    auto *legende = new QLabel(tr("Je Turnier Platz / Punkte; in Klammern: zählt nicht, weil bessere Wertungen vorliegen. Weiße Felder der von Hand "
                                  "ergänzten Turniere ausfüllen: Platz (bei Platzgleichheit der bessere) oder „D“ für disqualifiziert, leer = nicht dabei."),
                               mitte);
    legende->setWordWrap(true);
    setzeTextrolle(legende, Farbrolle::Gedaempft);
    lm->addWidget(legende);
    auto *zm = new QHBoxLayout;
    auto *paar = new QPushButton(tr("&Paar hinzufügen …"), mitte);
    m_wertung = new QPushButton(tr("Aus der &Wertung nehmen"), mitte);
    m_zuordnung = new QPushButton(tr("&Zuordnung …"), mitte);
    m_zuordnung->setToolTip(tr("Welcher Teilnehmer welches Turniers zu welchem Paar gehört"));
    for (QPushButton *k : {paar, m_wertung, m_zuordnung})
        zm->addWidget(k);
    zm->addStretch();
    lm->addLayout(zm);
    connect(paar, &QPushButton::clicked, this, &SerienFenster::fragePaar);
    connect(m_wertung, &QPushButton::clicked, this, &SerienFenster::wechsleWertung);
    connect(m_zuordnung, &QPushButton::clicked, this, &SerienFenster::zeigeZuordnung);
    connect(m_tabelle, &QTableWidget::cellChanged, this, &SerienFenster::uebernimmZelle);
}

QHBoxLayout *SerienFenster::baueKnopfzeile()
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
    connect(oeffnen, &QPushButton::clicked, this, &SerienFenster::oeffne);
    connect(speichern, &QPushButton::clicked, this, &SerienFenster::speichere);
    connect(unter, &QPushButton::clicked, this, [this] {
        const QString alt = m_pfad;
        m_pfad.clear();
        if (!speichere())
            m_pfad = alt;
    });
    connect(m_drucken, &QPushButton::clicked, this, &SerienFenster::zeigeDruck);
    connect(schliessen, &QPushButton::clicked, this, &SerienFenster::reject);
    return zu;
}

void SerienFenster::zeigeKnoepfe()
{
    const int t = gewaehltesTurnier(), p = gewaehltesPaar();
    const Serienturnier *x = t >= 0 ? &m_z.turniere[static_cast<std::size_t>(t)] : nullptr;
    m_entfernen->setEnabled(x);
    m_einlesen->setEnabled(x && !x->vonHand());
    m_abschluss->setEnabled(x);
    m_abschluss->setText(x && x->abschluss ? tr("Als Qualifik&ation") : tr("Als &Abschlussturnier"));
    m_wertung->setEnabled(p > 0);
    const Serienpaar *q = findeSerienpaar(m_z, p);
    m_wertung->setText(q && q->ausserWertung ? tr("Wieder in die &Wertung nehmen") : tr("Aus der &Wertung nehmen"));
}

SerienFenster::SerienFenster(const QString &startordner, QWidget *eltern) : QDialog(eltern), m_ordner(startordner)
{
    setWindowTitle(tr("Serienwertung") + QStringLiteral("[*]"));
    setObjectName(QStringLiteral("serienfenster"));
    resize(1080, 760);
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Punktwertung für Senioren Gold Cup oder Senioren Diamond Cup über die Turniere eines Jahres. Die Turniere "
                              "kommen aus den Veranstaltungsdateien (sie werden nur gelesen) oder werden von Hand ergänzt."),
                           this);
    was->setWordWrap(true);
    l->addWidget(was);
    auto *f = new QFormLayout;
    m_titel = new QLineEdit(this);
    m_titel->setPlaceholderText(tr("z. B. Senioren Gold Cup 2027"));
    f->addRow(tr("Bezeichnung"), m_titel);
    auto *zq = new QHBoxLayout;
    m_zahl = new QSpinBox(this);
    m_zahl->setRange(1, 30);
    m_zahl->setValue(5);
    m_zahl->setToolTip(tr("Die Sportkommission legt die Zahl fest. Fällt ein Turnier aus, hier verringern: Nur die Hälfte der "
                          "durchgeführten Turniere zählt."));
    m_zaehlt = new QLabel(this);
    zq->addWidget(m_zahl);
    zq->addWidget(m_zaehlt, 1);
    f->addRow(tr("Qualifikationsturniere"), zq);
    l->addLayout(f);

    auto *teiler = new QSplitter(Qt::Vertical, this);
    baueTurnierliste(teiler);
    baueWertung(teiler);
    m_befund = new QTextEdit(teiler);
    m_befund->setReadOnly(true);
    m_befund->setAccessibleName(tr("Hinweise"));
    teiler->setStretchFactor(0, 2);
    teiler->setStretchFactor(1, 5);
    teiler->setStretchFactor(2, 1);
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
    connect(m_zahl, &QSpinBox::valueChanged, this, [this](int n) {
        m_z.qualifikationen = n;
        aendere();
    });
    connect(m_turniere, &QTableWidget::itemSelectionChanged, this, &SerienFenster::zeigeKnoepfe);
    connect(m_tabelle, &QTableWidget::itemSelectionChanged, this, &SerienFenster::zeigeKnoepfe);
    m_z.qualifikationen = m_zahl->value();
    aktualisiere();
}

int SerienFenster::gewaehltesTurnier() const
{
    const auto l = m_turniere->selectionModel()->selectedRows();
    return l.isEmpty() ? -1 : l.front().row();
}

int SerienFenster::gewaehltesPaar() const
{
    const QTableWidgetItem *i = m_tabelle->currentRow() >= 0 && !m_tabelle->selectedItems().isEmpty()
                                    ? m_tabelle->item(m_tabelle->currentRow(), 0)
                                    : nullptr;
    return i ? i->data(Qt::UserRole).toInt() : 0;
}

void SerienFenster::aendere()
{
    m_geaendert = true;
    aktualisiere();
}

// Mit dem ersten Turnier kommen die Regeln; die Zahl der Turniere bleibt, wenn sie schon geändert wurde.
void SerienFenster::uebernimmRegeln(const Serienregeln &r, const std::string &regelwerk)
{
    if (!m_z.regeln.vorhanden && !m_geaendert)
        m_z.qualifikationen = r.qualifikationen;
    m_z.regeln = r;
    m_z.regelwerk = regelwerk;
}

void SerienFenster::fuelleTurniere()
{
    m_turniere->setRowCount(static_cast<int>(m_z.turniere.size()));
    for (int i = 0; i < m_turniere->rowCount(); ++i) {
        const Serienturnier &t = m_z.turniere[static_cast<std::size_t>(i)];
        m_turniere->setItem(i, 0, zelle(datumText(t.datum)));
        m_turniere->setItem(i, 1, zelle(qs(t.ort)));
        m_turniere->setItem(i, 2, zelle(anzeigeBezeichnung(qs(t.titel))));
        m_turniere->setItem(i, 3, zelle(t.abschluss ? tr("Abschluss, zählt doppelt") : tr("Qualifikation")));
        m_turniere->setItem(i, 4, zelle(QString::number(t.teilnehmer.size())));
        auto *q = zelle(t.vonHand() ? tr("von Hand") : QFileInfo(qs(t.datei)).fileName());
        q->setToolTip(QDir::toNativeSeparators(qs(t.datei)));
        m_turniere->setItem(i, 5, q);
    }
}

void SerienFenster::fuelleZeile(int zeile, const Serienzeile &x, int gewertet)
{
    const int m = static_cast<int>(m_z.turniere.size());
    const Serienpaar *p = findeSerienpaar(m_z, x.paarId);
    auto *platz = zelle(qs(platzText(x.platz)));
    platz->setData(Qt::UserRole, x.paarId);
    m_tabelle->setItem(zeile, 0, platz);
    auto *s = zelle(QString::number(x.summe));
    s->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_tabelle->setItem(zeile, 1, s);
    m_tabelle->setItem(zeile, 2, zelle(qs(p->name)));
    m_tabelle->setItem(zeile, 3, zelle(qs(p->verein)));
    for (int t = 0; t < m; ++t) {
        const Serienzelle &c = x.zellen[static_cast<std::size_t>(t)];
        const bool hand = m_z.turniere[static_cast<std::size_t>(t)].vonHand();
        auto *i = zelle(qs(serienzellenText(c)), hand);
        i->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (!hand)
            i->setBackground(flaechenfarbe(Farbrolle::Keine));
        if (c.gestrichen) {
            i->setForeground(farbe(Farbrolle::Gedaempft));
            i->setToolTip(tr("Zählt nicht: Es gehen nur die besten %1 Qualifikationsturniere ein.").arg(gewertet));
        }
        m_tabelle->setItem(zeile, kFesteSpalten + t, i);
    }
}

void SerienFenster::fuelleOhneWertung(int zeile, const Serienpaar &p)
{
    for (int s = 0; s < m_tabelle->columnCount(); ++s) {
        auto *i = zelle(s == 1 ? tr("außer Wertung") : s == 2 ? qs(p.name) : s == 3 ? qs(p.verein) : QString());
        i->setForeground(farbe(Farbrolle::Gedaempft));
        m_tabelle->setItem(zeile, s, i);
    }
    m_tabelle->item(zeile, 0)->setData(Qt::UserRole, p.id);
}

void SerienFenster::fuelleTabelle(const Serienwertung &e)
{
    QStringList kopf{tr("Platz"), tr("Punkte"), tr("Paar"), tr("Verein")};
    for (const Serienturnier &t : m_z.turniere)
        kopf << qs(serienturnierName(t)) + QLatin1Char('\n') + (t.abschluss ? tr("Abschluss") : datumText(t.datum));
    m_tabelle->clear();
    m_tabelle->setColumnCount(static_cast<int>(kopf.size()));
    m_tabelle->setHorizontalHeaderLabels(kopf);
    std::vector<const Serienpaar *> ausser;
    for (const Serienpaar &p : m_z.paare)
        if (p.ausserWertung)
            ausser.push_back(&p);
    m_tabelle->setRowCount(static_cast<int>(e.zeilen.size() + ausser.size()));
    int z = 0;
    for (const Serienzeile &x : e.zeilen)
        fuelleZeile(z++, x, e.gewertet);
    for (const Serienpaar *p : ausser)
        fuelleOhneWertung(z++, *p);
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
}

void SerienFenster::aktualisiere()
{
    m_fuellt = true;
    setWindowModified(m_geaendert);
    if (m_titel->text().trimmed().toStdString() != m_z.titel)
        m_titel->setText(qs(m_z.titel));
    {
        const QSignalBlocker still(m_zahl);
        m_zahl->setValue(m_z.qualifikationen);
    }
    const int turnierVorher = gewaehltesTurnier(), zeileVorher = m_tabelle->currentRow(), spalteVorher = m_tabelle->currentColumn();
    fuelleTurniere();

    const int m = static_cast<int>(m_z.turniere.size());
    const Serienwertung e = werteSerie(m_z);
    m_zaehlt->setText(m_z.regeln.vorhanden ? tr("Davon zählen die besten %1.").arg(e.gewertet) : QString());
    fuelleTabelle(e);
    if (zeileVorher >= 0 && zeileVorher < m_tabelle->rowCount())
        m_tabelle->setCurrentCell(zeileVorher, qBound(0, spalteVorher, m_tabelle->columnCount() - 1));
    if (turnierVorher >= 0 && turnierVorher < m_turniere->rowCount())
        m_turniere->selectRow(turnierVorher);

    QString html;
    for (const std::string &h : e.hinweise)
        html += QStringLiteral("<p>%1</p>").arg(kernText(h).toHtmlEscaped());
    m_befund->setHtml(html);
    m_zuordnung->setEnabled(m > 0);
    m_drucken->setEnabled(m > 0 && !e.zeilen.empty());
    m_fuellt = false;
    emit m_turniere->itemSelectionChanged(); // Knöpfe nachziehen
}

void SerienFenster::uebernimmZelle(int zeile, int spalte)
{
    const int t = spalte - kFesteSpalten;
    if (m_fuellt || t < 0 || t >= static_cast<int>(m_z.turniere.size()))
        return;
    const int p = m_tabelle->item(zeile, 0)->data(Qt::UserRole).toInt();
    const std::string grund = setzeSerienplatz(m_z, static_cast<std::size_t>(t), p, m_tabelle->item(zeile, spalte)->text().toStdString());
    // Nicht mitten im Schreiben der Zelle neu aufbauen.
    QMetaObject::invokeMethod(this, [this, grund] {
        if (grund.empty())
            return aendere();
        aktualisiere();
        m_befund->setHtml(QStringLiteral("<p style=\"color:%1\">%2</p>").arg(htmlFarbe(Farbrolle::Fehler), kernText(grund).toHtmlEscaped())
                          + m_befund->toHtml());
    }, Qt::QueuedConnection);
}

// --- Turniere -----------------------------------------------------------------------

int SerienFenster::nimmDatei(const QString &pfad, const Auswahl &wahl, QString *meldung)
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
    const std::vector<const Turnier *> da = serienturniere(v, name, m_z.startgruppe, melde);
    int zahl = 0;
    for (const Turnier *gewaehlt : waehle(da, wahl)) {
        const Turnier &t = *gewaehlt;
        const auto regeln = serienregelnImTurnier(v, t);
        const Serienturnier s = leseSerienturnier(v, t, QFileInfo(pfad).absoluteFilePath().toStdString());
        if (const std::string g = fuegeSerienturnierHinzu(m_z, s); !g.empty()) {
            melde(kernText(g));
            continue;
        }
        uebernimmRegeln(*regeln, s.regelwerk);
        if (m_z.titel.empty())
            m_z.titel = t.startgruppe + " Cup" + (t.datum.size() >= 4 ? " " + t.datum.substr(0, 4) : "");
        ++zahl;
    }
    if (zahl)
        aendere();
    return zahl;
}

void SerienFenster::waehleDateien()
{
    const QStringList l = QFileDialog::getOpenFileNames(this, tr("Veranstaltungen mit Turnieren der Serie wählen"), m_ordner,
                                                        tr("Tanzturnier (*.json);;Alle Dateien (*)"));
    if (l.isEmpty())
        return;
    QString meldung;
    for (const QString &pfad : l)
        nimmDatei(pfad, [this, &pfad](const QStringList &titel) {
            QDialog d(this);
            d.setWindowTitle(tr("Turnier der Serie wählen"));
            auto *v = new QVBoxLayout(&d);
            auto *t = new QLabel(tr("%1 enthält mehrere Turniere der Serien. Welche gehören zu dieser Wertung?").arg(QFileInfo(pfad).fileName()), &d);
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

bool SerienFenster::nimmHandturnier(const QString &ort, const QString &datum, bool abschluss, QString *meldung)
{
    std::string regelwerk;
    const auto r = serienregelnAm(datum.toStdString(), &regelwerk);
    if (!r) {
        if (meldung)
            *meldung = tr("Für dieses Datum gibt es keine Regeln zur Serienwertung. Sie gelten ab der TSO 2027.");
        return false;
    }
    Serienturnier t;
    t.ort = ort.trimmed().toStdString();
    t.datum = datum.toStdString();
    t.abschluss = abschluss;
    if (const std::string g = fuegeSerienturnierHinzu(m_z, t); !g.empty()) {
        if (meldung)
            *meldung = kernText(g);
        return false;
    }
    if (!m_z.regeln.vorhanden)
        uebernimmRegeln(*r, regelwerk);
    aendere();
    return true;
}

void SerienFenster::frageHandturnier()
{
    QDialog d(this);
    d.setWindowTitle(tr("Turnier von Hand ergänzen"));
    auto *v = new QVBoxLayout(&d);
    auto *t = new QLabel(tr("Die Plätze trägst du danach in der Tabelle ein. Paare, die noch fehlen, kommen mit „Paar hinzufügen …“ dazu."), &d);
    t->setWordWrap(true);
    v->addWidget(t);
    auto *f = new QFormLayout;
    auto *ort = new QLineEdit(&d);
    auto *datum = new QDateEdit(m_z.turniere.empty() ? QDate::currentDate() : QDate::fromString(qs(m_z.turniere.back().datum), Qt::ISODate), &d);
    datum->setCalendarPopup(true);
    datum->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy")));
    auto *abschluss = new QCheckBox(tr("Abschlussturnier, zählt doppelt"), &d);
    f->addRow(tr("Ort"), ort);
    f->addRow(tr("Datum"), datum);
    f->addRow(QString(), abschluss);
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
    if (!nimmHandturnier(ort->text(), datum->date().toString(Qt::ISODate), abschluss->isChecked(), &meldung))
        Systemmeldung::warning(this, tr("Turnier von Hand ergänzen"), meldung);
}

void SerienFenster::leseNeuEin(int turnier, QString *meldung)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_z.turniere.size()))
        return;
    const Serienturnier alt = m_z.turniere[static_cast<std::size_t>(turnier)];
    Veranstaltung v;
    QString fehler;
    const auto melde = [&](const QString &s) {
        if (meldung)
            *meldung = s + QLatin1Char('\n') + tr("Der bisherige Stand bleibt stehen.");
    };
    if (!lade(qs(alt.datei), v, &fehler))
        return melde(tr("%1: lässt sich nicht lesen (%2)").arg(QDir::toNativeSeparators(qs(alt.datei)), kernText(fehler)));
    for (const Turnier &t : v.turniere)
        if (t.id == alt.turnierId && t.startgruppe == alt.startgruppe && serienregelnImTurnier(v, t)) {
            if (const std::string h = serienturnierHindernis(v, t); !h.empty())
                return melde(kernText(h));
            aktualisiereSerienturnier(m_z, static_cast<std::size_t>(turnier), leseSerienturnier(v, t, alt.datei));
            return aendere();
        }
    melde(tr("Das Turnier steht nicht mehr in der Datei."));
}

// --- Paare ------------------------------------------------------------------------------

void SerienFenster::fragePaar()
{
    QDialog d(this);
    d.setWindowTitle(tr("Paar hinzufügen"));
    auto *f = new QFormLayout(&d);
    auto *name = new QLineEdit(&d);
    auto *verein = new QLineEdit(&d);
    f->addRow(tr("Paar"), name);
    f->addRow(tr("Verein"), verein);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    f->addRow(k);
    k->button(QDialogButtonBox::Ok)->setEnabled(false);
    connect(name, &QLineEdit::textChanged, &d, [k](const QString &s) { k->button(QDialogButtonBox::Ok)->setEnabled(!s.trimmed().isEmpty()); });
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    neuesSerienpaar(m_z, name->text().trimmed().toStdString(), verein->text().trimmed().toStdString());
    aendere();
}

void SerienFenster::wechsleWertung()
{
    const int id = gewaehltesPaar();
    for (Serienpaar &p : m_z.paare)
        if (p.id == id)
            p.ausserWertung = !p.ausserWertung;
    aendere();
}

void SerienFenster::zeigeZuordnung()
{
    SerienzuordnungDialog d(m_z, this);
    if (d.exec() != QDialog::Accepted)
        return;
    m_z = d.ergebnis();
    aendere();
}

SerienzuordnungDialog::SerienzuordnungDialog(const Serienzusammenstellung &z, QWidget *eltern) : QDialog(eltern), m_z(z)
{
    setWindowTitle(tr("Zuordnung der Paare"));
    resize(900, 560);
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Zugeordnet wird nach der Starter-ID der ESV, sonst nach Name und Verein. Rechts lässt sich das ändern."), this);
    was->setWordWrap(true);
    l->addWidget(was);
    m_tabelle = new QTableWidget(0, 6, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Turnier"), tr("Nr."), tr("Name im Turnier"), tr("Verein"), tr("Starter-ID"), tr("Paar der Wertung")});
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

void SerienzuordnungDialog::fuelle()
{
    int zeilen = 0;
    for (const Serienturnier &t : m_z.turniere)
        zeilen += t.vonHand() ? 0 : static_cast<int>(t.teilnehmer.size());
    m_tabelle->setRowCount(zeilen);
    int z = 0;
    for (std::size_t t = 0; t < m_z.turniere.size(); ++t) {
        const Serienturnier &st = m_z.turniere[t];
        if (st.vonHand()) // dort trägt man den Platz gleich beim Paar ein
            continue;
        for (std::size_t i = 0; i < st.teilnehmer.size(); ++i, ++z) {
            const Serienteilnehmer &x = st.teilnehmer[i];
            auto *erste = zelle(qs(serienturnierName(st)));
            erste->setData(Qt::UserRole, static_cast<int>(t));
            erste->setData(Qt::UserRole + 1, static_cast<int>(i));
            m_tabelle->setItem(z, 0, erste);
            m_tabelle->setItem(z, 1, zelle(QString::number(x.startnummer)));
            m_tabelle->setItem(z, 2, zelle(qs(x.name)));
            m_tabelle->setItem(z, 3, zelle(qs(x.verein)));
            m_tabelle->setItem(z, 4, zelle(qs(x.starterId)));
            auto *w = new QComboBox;
            w->setAccessibleName(tr("Paar der Wertung"));
            for (const Serienpaar &p : m_z.paare)
                w->addItem(p.verein.empty() ? qs(p.name) : QStringLiteral("%1 (%2)").arg(qs(p.name), qs(p.verein)), p.id);
            w->insertSeparator(w->count());
            w->addItem(tr("eigene Zeile"), kNeuesSerienpaar);
            w->addItem(tr("zählt nicht mit"), 0);
            w->setCurrentIndex(w->findData(x.paarId));
            connect(w, &QComboBox::activated, this, [this, z, w] {
                // Die Auswahl wird beim Neuaufbau gelöscht, also erst danach.
                const int id = w->currentData().toInt();
                QMetaObject::invokeMethod(this, [this, z, id] { ordneZu(z, id); }, Qt::QueuedConnection);
            });
            m_tabelle->setCellWidget(z, 5, w);
        }
    }
}

bool SerienzuordnungDialog::ordneZu(int zeile, int paarId)
{
    const QTableWidgetItem *i = m_tabelle->item(zeile, 0);
    if (!i)
        return false;
    const std::string g = setzeSerienzuordnung(m_z, static_cast<std::size_t>(i->data(Qt::UserRole).toInt()),
                                               static_cast<std::size_t>(i->data(Qt::UserRole + 1).toInt()), paarId);
    m_meldung->setText(kernText(g));
    fuelle();
    return g.empty();
}

// --- Datei und Druck ------------------------------------------------------------------

bool SerienFenster::speichereUnter(const QString &pfad)
{
    QString fehler;
    if (!speichereSerie(m_z, pfad, &fehler)) {
        Systemmeldung::critical(this, tr("Speichern fehlgeschlagen"), kernText(fehler));
        return false;
    }
    m_pfad = pfad;
    m_geaendert = false;
    setWindowModified(false);
    return true;
}

bool SerienFenster::speichere()
{
    QString pfad = m_pfad;
    if (pfad.isEmpty()) {
        QString name = m_z.titel.empty() ? tr("Serienwertung") : qs(m_z.titel);
        for (QChar &c : name)
            if (QStringLiteral("/\\:*?\"<>|").contains(c))
                c = u'-';
        pfad = QFileDialog::getSaveFileName(this, tr("Serienwertung speichern"), QDir(m_ordner).filePath(name + QStringLiteral(".serie")),
                                            tr("Serienwertung (*.serie)"));
        if (pfad.isEmpty())
            return false;
        if (QFileInfo(pfad).suffix().isEmpty())
            pfad += QStringLiteral(".serie");
    }
    return speichereUnter(pfad);
}

bool SerienFenster::ladeVon(const QString &pfad)
{
    QString fehler;
    Serienzusammenstellung neu;
    if (!ladeSerie(pfad, neu, &fehler)) {
        Systemmeldung::critical(this, tr("Öffnen fehlgeschlagen"), kernText(fehler));
        return false;
    }
    m_z = std::move(neu);
    m_pfad = pfad;
    m_geaendert = false;
    aktualisiere();
    return true;
}

void SerienFenster::oeffne()
{
    if (!darfVerwerfen())
        return;
    const QString pfad = QFileDialog::getOpenFileName(this, tr("Serienwertung öffnen"), m_ordner, tr("Serienwertung (*.serie);;Alle Dateien (*)"));
    if (!pfad.isEmpty())
        ladeVon(pfad);
}

void SerienFenster::zeigeDruck()
{
    const Dokument d = serienwertung(m_z, druckSprache());
    if (!d.fehler.isEmpty())
        Systemmeldung::information(this, tr("Serienwertung"), d.fehler);
    else
        zeigeVorschau({d}, this, d.veranstaltung);
}

bool SerienFenster::darfVerwerfen()
{
    if (!m_geaendert)
        return true;
    const auto k = Systemmeldung::question(this, tr("Serienwertung"), tr("Änderungen an der Serienwertung speichern?"),
                                           QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return k == QMessageBox::Discard || (k == QMessageBox::Save && speichere());
}

void SerienFenster::reject()
{
    if (!darfVerwerfen())
        return;
    m_geaendert = false;
    QDialog::reject();
}

void SerienFenster::closeEvent(QCloseEvent *e)
{
    if (darfVerwerfen()) {
        m_geaendert = false;
        QDialog::closeEvent(e);
    } else {
        e->ignore();
    }
}

} // namespace tz
