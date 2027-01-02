#include "auswahl.h"
#include "anzeigenamen.h"
#include "demoturnier.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "esvveranstaltung.h"
#include "esvzugang.h"
#include "importbericht.h"
#include "flaggen.h"
#include "wdsfdialog.h"
#include "wdsfturnier.h" // zeigeWdsfBericht()
#include "wdsfveranstaltung.h"
#include "zugangsdialog.h"

#include "seiten.h" // knopf()

#include "daten/dateisperre.h"
#include "daten/speicher.h"
#include "kern/regelfassung.h"
#include "kern/testmodus.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include "daten/sicherung.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QScopeGuard>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace tz {

namespace {

QString datumText(const QString &iso)
{
    const QDate d = QDate::fromString(iso, Qt::ISODate);
    return d.isValid() ? d.toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))) : QString();
}

QString zeitraum(const Veranstaltungseintrag &e)
{
    const QString von = datumText(e.datumVon), bis = datumText(e.datumBis);
    if (bis.isEmpty() || bis == von)
        return von;
    return von.isEmpty() ? bis : QStringLiteral("%1 – %2").arg(von, bis);
}

QTableWidgetItem *zelle(const QString &text, Qt::Alignment a = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(a);
    return i;
}

constexpr QSize kFlaggengroesse(25, 15); // passend zur Höhe der Systemfelder

// Flagge mit feiner Kontur, damit sich Schwarz und Weiß vom Hintergrund abheben.
QIcon flaggensymbol(const QString &kennung)
{
    QImage bild = flaggenbild(kennung).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (bild.isNull())
        return {};
    QPainter p(&bild);
    const int staerke = std::max(1, bild.width() / kFlaggengroesse.width());
    p.setPen(QPen(QColor(128, 128, 128), staerke, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.drawRect(QRectF(bild.rect()).adjusted(staerke / 2.0, staerke / 2.0, -staerke / 2.0, -staerke / 2.0));
    p.end();
    return QIcon(QPixmap::fromImage(bild));
}

// Auswahlfeld, das nur eine bewusste Wahl ändert: Ein Wechsel baut das
// Hauptfenster neu auf, deshalb blättern weder Mausrad noch Pfeiltasten im geschlossenen Feld.
class Sprachfeld final : public QComboBox {
public:
    using QComboBox::QComboBox;

protected:
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Tab || e->key() == Qt::Key_Backtab || e->key() == Qt::Key_Escape)
            QComboBox::keyPressEvent(e);
        else if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Up || e->key() == Qt::Key_Down || e->key() == Qt::Key_F4)
            showPopup();
        else
            e->ignore();
    }
};

} // namespace

AuswahlSeite::AuswahlSeite(QWidget *eltern)
    : QWidget(eltern)
{
    auto *aussen = new QHBoxLayout(this);
    aussen->setContentsMargins(24, 24, 24, 24);
    auto *spalte = new QWidget(this);
    spalte->setMaximumWidth(1040);
    aussen->addWidget(spalte);
    auto *layout = new QVBoxLayout(spalte);
    layout->setContentsMargins(0, 0, 0, 0);

    QPushButton *ordnerKnopf = baueKopf(spalte, layout);
    baueListe(spalte, layout);
    QPushButton *neu = baueKnoepfe(spalte, layout);
    verbinde(ordnerKnopf, neu);
    baueFortschritt();
    beendeFortschritt();
}

QPushButton *AuswahlSeite::baueKopf(QWidget *spalte, QVBoxLayout *layout)
{
    auto *kopf = new QLabel(tr("Veranstaltung wählen"), spalte);
    kopf->setObjectName(QStringLiteral("ueberschrift"));
    // Die Version steht in der Seite selbst: Der Fenstertitel ist unter macOS nicht zu sehen.
    auto *version = new QLabel(tr("Version %1").arg(QCoreApplication::applicationVersion()), spalte);
    version->setObjectName(QStringLiteral("version"));
    version->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *kopfZeile = new QHBoxLayout;
    kopfZeile->addWidget(kopf, 1);
    kopfZeile->addWidget(version);
    kopfZeile->addSpacing(12);
    m_sprache = baueSprachfeld(spalte);
    kopfZeile->addWidget(m_sprache);
    layout->addLayout(kopfZeile);

    auto *ordnerZeile = new QHBoxLayout;
    m_ordnerText = new Kurztext({}, Qt::ElideMiddle, spalte);
    m_ordnerText->setObjectName(QStringLiteral("hinweis"));
    m_ordnerText->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *ordnerKnopf = knopf(tr("Ordner ändern …"), spalte);
    ordnerZeile->addWidget(m_ordnerText, 1);
    ordnerZeile->addWidget(ordnerKnopf);
    // Wie der Ordner eine Einstellung dieses Rechners, deshalb hier oben.
    m_zugang = knopf(tr("Zugangsdaten DTV/WDSF …"), spalte);
    m_zugang->setToolTip(tr("Zugang zur ESV des DTV und API-Token der WDSF eintragen, prüfen oder entfernen. Gilt für diesen "
                            "Rechner und alle Veranstaltungen."));
    ordnerZeile->addWidget(m_zugang);
    connect(m_zugang, &QPushButton::clicked, this, [this] { ZugangsDialog(ZugangsDialog::Reiter::Esv, this).exec(); });
    layout->addLayout(ordnerZeile);
    layout->addSpacing(4);
    return ordnerKnopf;
}

void AuswahlSeite::baueListe(QWidget *spalte, QVBoxLayout *layout)
{
    m_inhalt = new QStackedWidget(spalte);
    m_tabelle = new QTableWidget(0, 5, spalte);
    m_tabelle->setHorizontalHeaderLabels(
        {tr("Veranstaltung"), tr("Datum"), tr("Ort"), tr("Turniere"), tr("Zuletzt geändert")});
    QHeaderView *h = m_tabelle->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::ResizeToContents);
    h->setSectionResizeMode(0, QHeaderView::Stretch);
    h->setSectionResizeMode(2, QHeaderView::Stretch);
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setAlternatingRowColors(true);
    m_tabelle->setShowGrid(false);
    m_tabelle->verticalHeader()->setDefaultSectionSize(30);
    m_inhalt->addWidget(m_tabelle);
    m_leer = new QLabel(spalte);
    m_leer->setAlignment(Qt::AlignCenter);
    m_leer->setWordWrap(true);
    m_leer->setObjectName(QStringLiteral("hinweis"));
    m_inhalt->addWidget(m_leer);
    layout->addWidget(m_inhalt, 1);
    m_netzHinweis = new QLabel(spalte);
    m_netzHinweis->setObjectName(QStringLiteral("hinweis"));
    m_netzHinweis->setWordWrap(true);
    m_netzHinweis->hide();
    layout->addWidget(m_netzHinweis);
}

QPushButton *AuswahlSeite::baueKnoepfe(QWidget *spalte, QVBoxLayout *layout)
{
    // Zwei Zeilen: neun Knöpfe nebeneinander passen nicht in die Spalte und würden
    // abgeschnitten. Oben, direkt unter der Liste, was die gewählte Veranstaltung
    // betrifft; darunter das Anlegen, Importieren und Suchen.
    auto *auswahlZeile = new QHBoxLayout;
    auto *knoepfe = new QHBoxLayout;
    auto *neu = knopf(tr("Neue Veranstaltung …"), spalte);
    m_umbenennen = knopf(tr("Umbenennen …"), spalte);
    m_umbenennen->setToolTip(tr("Ändert den Titel der gewählten Veranstaltung und macht sie auf Wunsch zur Testveranstaltung (F2)."));
    m_duplizieren = knopf(tr("Duplizieren"), spalte);
    m_export = knopf(tr("Exportieren …"), spalte);
    m_export->setToolTip(tr("Speichert die gewählte Veranstaltung als einzelne Datei, zum Beispiel zum Verschicken per E-Mail. "
                            "Auf dem anderen Rechner übernimmt „Importieren …“ sie."));
    m_loeschen = knopf(tr("In den Papierkorb …"), spalte);
    m_wiederherstellen = knopf(tr("Wiederherstellen …"), spalte); // nur bei einer unlesbaren Datei mit Sicherungen
    m_wiederherstellen->setToolTip(tr("Ersetzt die beschädigte Datei durch ihre neueste lesbare Sicherung."));
    m_wiederherstellen->hide();
    m_oeffnen = knopf(tr("Öffnen"), spalte);
    m_oeffnen->setDefault(true);
    knoepfe->addWidget(neu);
    m_import = knopf(tr("Importieren …"), spalte);
    m_import->setToolTip(tr("Übernimmt eine Veranstaltung, die jemand mit „Exportieren …“ als Datei weitergegeben hat."));
    knoepfe->addWidget(m_import);
    auto *wdsf = knopf(tr("Aus WDSF-Datenbank …"), spalte);
    wdsf->setToolTip(tr("Legt eine Veranstaltung aus dem Kalender der WDSF an: Wettbewerbe, Wertungsrichter, gemeldete "
                        "Paare und Formationen. Braucht das API-Token der WDSF."));
    knoepfe->addWidget(wdsf);
    connect(wdsf, &QPushButton::clicked, this, &AuswahlSeite::wdsfAnlegen);
    auto *esv = knopf(tr("Aus der ESV …"), spalte);
    esv->setToolTip(tr("Legt eine Veranstaltung aus der ESV des DTV an: Turniere, Wertungsrichter, Turnierleitung und gemeldete Paare."));
    knoepfe->addWidget(esv);
    connect(esv, &QPushButton::clicked, this, &AuswahlSeite::esvAnlegen);
    m_demo = knopf(tr("Demo-Veranstaltung anlegen"), spalte);
    m_demo->setToolTip(tr("Legt eine erfundene Veranstaltung mitten im Turniertag an und öffnet sie: zwei Flächen, "
                          "laufender Zeitplan, Turniere nach TSO und WDSF (auch absolute Wertung, kombinierte Turniere, "
                          "Formation, 10 Tänze). Zum Ausprobieren; der Testmodus ist eingeschaltet."));
    knoepfe->addWidget(m_demo);
    auto *netz = knopf(tr("Netz / Adresse …"), spalte);
    netz->setToolTip(tr("Veranstaltungen im Netz erscheinen von selbst in der Liste. Hier: Suchfenster und "
                        "„Adresse von Hand …“, falls die Liste leer bleibt."));
    knoepfe->addWidget(netz);
    connect(netz, &QPushButton::clicked, this, &AuswahlSeite::netzSuchen);
    knoepfe->addStretch();
    auswahlZeile->addStretch();
    auswahlZeile->addWidget(m_umbenennen);
    auswahlZeile->addWidget(m_duplizieren);
    auswahlZeile->addWidget(m_export);
    auswahlZeile->addWidget(m_loeschen);
    auswahlZeile->addSpacing(12);
    auswahlZeile->addWidget(m_wiederherstellen);
    auswahlZeile->addWidget(m_oeffnen);
    layout->addLayout(auswahlZeile);
    layout->addLayout(knoepfe);
    return neu;
}

void AuswahlSeite::verbinde(const QPushButton *ordnerKnopf, const QPushButton *neu)
{
    connect(ordnerKnopf, &QPushButton::clicked, this, &AuswahlSeite::ordnerDialog);
    connect(neu, &QPushButton::clicked, this, &AuswahlSeite::neuDialog);
    connect(m_demo, &QPushButton::clicked, this, &AuswahlSeite::demoAnlegen);
    connect(m_umbenennen, &QPushButton::clicked, this, &AuswahlSeite::umbenennenGewaehlt);
    connect(m_duplizieren, &QPushButton::clicked, this, &AuswahlSeite::duplizierenGewaehlt);
    connect(m_export, &QPushButton::clicked, this, &AuswahlSeite::exportierenGewaehlt);
    connect(m_import, &QPushButton::clicked, this, &AuswahlSeite::importDialog);
    connect(m_loeschen, &QPushButton::clicked, this, &AuswahlSeite::loeschenGewaehlt);
    connect(m_wiederherstellen, &QPushButton::clicked, this, &AuswahlSeite::wiederherstellenGewaehlt);
    connect(m_oeffnen, &QPushButton::clicked, this, &AuswahlSeite::oeffnenGewaehlt);
    connect(m_tabelle, &QTableWidget::cellDoubleClicked, this, &AuswahlSeite::oeffnenGewaehlt);
    connect(m_tabelle, &QTableWidget::itemSelectionChanged, this, &AuswahlSeite::auswahlGeaendert);
    for (int taste : {int(Qt::Key_Return), int(Qt::Key_Enter)}) {
        auto *k = new QShortcut(QKeySequence(taste), m_tabelle, nullptr, nullptr, Qt::WidgetShortcut);
        connect(k, &QShortcut::activated, this, &AuswahlSeite::oeffnenGewaehlt);
    }

    auto *f2 = new QShortcut(QKeySequence(Qt::Key_F2), m_tabelle, nullptr, nullptr, Qt::WidgetShortcut);
    connect(f2, &QShortcut::activated, m_umbenennen, &QPushButton::click); // gesperrter Knopf: ohne Wirkung
}

void AuswahlSeite::baueFortschritt()
{
    m_fortschrittsfeld = new QFrame(this); // schwebt über der Liste, nicht im Layout
    m_fortschrittsfeld->setObjectName(QStringLiteral("fortschrittsfeld"));
    m_fortschrittsfeld->setFrameShape(QFrame::StyledPanel);
    m_fortschrittsfeld->setAutoFillBackground(true);
    auto *feld = new QVBoxLayout(m_fortschrittsfeld);
    feld->setContentsMargins(24, 20, 24, 20);
    feld->setSpacing(10);
    m_fortschrittstext = new QLabel(m_fortschrittsfeld);
    m_fortschritt = new QProgressBar(m_fortschrittsfeld);
    m_fortschritt->setTextVisible(false);
    m_fortschritt->setMinimumWidth(340);
    feld->addWidget(m_fortschrittstext);
    feld->addWidget(m_fortschritt);
}

void AuswahlSeite::beginneFortschritt(int schritte)
{
    if (m_fortschritt->maximum() > 0)
        return;
    m_fortschritt->setRange(0, schritte + 1); // schon der erste Schritt zeigt Füllung, der letzte noch nicht voll
    m_fortschritt->setValue(0);
}

void AuswahlSeite::naechsterSchritt(const QString &text)
{
    if (m_fortschritt->maximum() <= 0)
        return;
    m_fortschritt->setValue(m_fortschritt->value() + 1);
    m_fortschrittstext->setText(text);
    m_fortschrittsfeld->adjustSize();
    m_fortschrittsfeld->move((width() - m_fortschrittsfeld->width()) / 2, (height() - m_fortschrittsfeld->height()) / 2);
    m_fortschrittsfeld->show();
    m_fortschrittsfeld->raise();
    if (isVisible()) // ein Durchlauf, damit der Schritt vor der Arbeit auf dem Bildschirm steht
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

void AuswahlSeite::verbergeFortschritt()
{
    m_fortschrittsfeld->hide();
}

void AuswahlSeite::beendeFortschritt()
{
    m_fortschrittsfeld->hide();
    m_fortschritt->setRange(0, 0);
}

// Sprachwahl über Flaggen, für alle, die kein Deutsch lesen. Jede Sprache steht
// in ihrer eigenen Schreibweise, deshalb nichts davon in tr().
QComboBox *AuswahlSeite::baueSprachfeld(QWidget *eltern)
{
    auto *feld = new Sprachfeld(eltern);
    feld->setObjectName(QStringLiteral("sprachfeld"));
    feld->setIconSize(kFlaggengroesse);
    feld->setToolTip(QStringLiteral("Sprache / Language"));
    feld->setAccessibleName(QStringLiteral("Sprache / Language"));
    const auto eintrag = [feld](const QString &name, const QString &flagge, Oberflaechensprache s) {
        feld->addItem(flaggensymbol(flagge), name, static_cast<int>(s));
        if (s == aktiveSprache())
            feld->setCurrentIndex(feld->count() - 1);
    };
    eintrag(QStringLiteral("Deutsch"), QStringLiteral("land/GER"), Oberflaechensprache::Deutsch);
    eintrag(QStringLiteral("English"), QStringLiteral("land/GBR"), Oberflaechensprache::Englisch);
    if (auto *modell = qobject_cast<QStandardItemModel *>(feld->model()); modell && !englischVerfuegbar())
        modell->item(1)->setEnabled(false);
    connect(feld, &QComboBox::activated, this, [this, feld](int i) {
        const auto s = static_cast<Oberflaechensprache>(feld->itemData(i).toInt());
        setzeGewaehlteSprache(s);
        if (s != aktiveSprache())
            emit spracheGewechselt();
    });
    return feld;
}

void AuswahlSeite::setzeOrdner(const QString &pfad, bool merken)
{
    m_ordner = pfad;
    if (merken)
        ordner::merkeOrdner(pfad);
    aktualisiere();
}

void AuswahlSeite::aktualisiere()
{
    const QString vorher = gewaehlterPfad();
    m_ordnerText->setzeText(tr("Veranstaltungen auf diesem Rechner in %1").arg(QDir::toNativeSeparators(m_ordner)));
    m_eintraege = ordner::liste(m_ordner);
    fuelleTabelle();
    markiere(vorher);
    if (m_tabelle->currentRow() < 0 && m_tabelle->rowCount() > 0)
        m_tabelle->selectRow(0);
    auswahlGeaendert();
}

QString AuswahlSeite::raeumeEin(const QString &pfad)
{
    const ordner::Einordnung e = ordner::raeumeEin(m_ordner);
    aktualisiere();
    QStringList meldung;
    if (!e.umgezogen.isEmpty())
        meldung << tr("In eigene Ordner einsortierte Veranstaltungen: %1.").arg(e.umgezogen.size());
    meldung += e.fehler;
    if (!meldung.isEmpty())
        emit eingeordnet(meldung.join(QLatin1Char(' ')));
    return e.umgezogen.value(pfad, pfad);
}

void AuswahlSeite::fuelleZeile(int z, const Veranstaltungseintrag &e)
{
    auto *titel = zelle(e.lesbar ? e.titel : tr("%1 (nicht lesbar)").arg(e.titel));
    titel->setData(Qt::UserRole, e.pfad);
    titel->setToolTip(e.lesbar ? QDir::toNativeSeparators(e.pfad) : kernText(e.fehler));
    if (!e.lesbar)
        titel->setForeground(farbe(Farbrolle::Fehler));
    m_tabelle->setItem(z, 0, titel);
    m_tabelle->setItem(z, 1, zelle(zeitraum(e)));
    QString ort = e.ort;
    for (const AuswahlNetzeintrag &n : std::as_const(m_netz))
        if (!e.kennung.isEmpty() && n.kennung == e.kennung) {
            ort += (ort.isEmpty() ? QString() : QStringLiteral(" · ")) + tr("läuft auf „%1“").arg(n.hauptrechner);
            break;
        }
    m_tabelle->setItem(z, 2, zelle(ort));
    m_tabelle->setItem(z, 3, zelle(e.lesbar ? QString::number(e.turniere) : QString(), Qt::AlignCenter));
    m_tabelle->setItem(z, 4, zelle(QLocale().toString(e.geaendert, datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm")))));
}

void AuswahlSeite::fuelleNetzzeile(int z, const AuswahlNetzeintrag &n)
{
    auto *titel = zelle(QStringLiteral("⇄ ") + n.titel);
    titel->setData(Qt::UserRole + 1, n.schluessel);
    const bool passt = n.hinweis.isEmpty();
    const QColor zeilenfarbe = farbe(passt ? Farbrolle::Aktiv : Farbrolle::Fehler);
    titel->setToolTip(passt ? tr("Im Netz: läuft auf „%1“ (%2). Öffnen verbindet als Arbeitsplatz (nur Ansicht).")
                                  .arg(n.hauptrechner, n.adresse)
                            : n.hinweis);
    titel->setForeground(zeilenfarbe);
    m_tabelle->setItem(z, 0, titel);
    const QDate d = QDate::fromString(n.datum, Qt::ISODate);
    m_tabelle->setItem(z, 1, zelle(d.isValid() ? QLocale().toString(d, QLocale::ShortFormat) : n.datum));
    auto *ort = zelle((passt ? tr("Im Netz · Hauptrechner „%1“") : tr("Im Netz · Version passt nicht · Hauptrechner „%1“")).arg(n.hauptrechner));
    ort->setToolTip(n.hinweis);
    ort->setForeground(zeilenfarbe);
    m_tabelle->setItem(z, 2, ort);
    m_tabelle->setItem(z, 3, zelle(QString()));
    m_tabelle->setItem(z, 4, zelle(tr("Stand %1").arg(n.stand)));
}

void AuswahlSeite::fuelleTabelle()
{
    // Zeilen 0..n-1: dieser Rechner; danach: im Netz gefunden (Mehrplatz).
    const int lokal = static_cast<int>(m_eintraege.size());
    m_tabelle->setRowCount(lokal + static_cast<int>(m_netz.size()));
    for (int z = 0; z < lokal; ++z)
        fuelleZeile(z, m_eintraege[z]);
    for (int i = 0; i < m_netz.size(); ++i)
        fuelleNetzzeile(lokal + i, m_netz[i]);
    const QString hindernis = m_tabelle->rowCount() ? QString() : ordner::hindernis(m_ordner);
    m_leer->setText(!hindernis.isEmpty()
                        ? tr("Der Ordner für die Veranstaltungen lässt sich nicht nutzen.\n%1\n\nMit „Ordner ändern …“ oben einen anderen Ordner wählen.").arg(hindernis)
                        : tr("In diesem Ordner liegen noch keine Veranstaltungen.\n\n"
                       "„Neue Veranstaltung …“ legt eine an, „Demo-Veranstaltung anlegen“ eine erfundene mitten im "
                       "Turniertag zum Ausprobieren, „Importieren …“ übernimmt eine zugeschickte Datei. Veranstaltungen anderer Rechner im Netz erscheinen hier von selbst."));
    m_inhalt->setCurrentWidget(m_tabelle->rowCount() == 0 ? static_cast<QWidget *>(m_leer) : m_tabelle);
}

void AuswahlSeite::setzeNetzeintraege(const QList<AuswahlNetzeintrag> &l)
{
    bool gleich = l.size() == m_netz.size();
    for (int i = 0; gleich && i < l.size(); ++i)
        gleich = l[i].schluessel == m_netz[i].schluessel && l[i].titel == m_netz[i].titel
                 && l[i].stand == m_netz[i].stand && l[i].hauptrechner == m_netz[i].hauptrechner && l[i].hinweis == m_netz[i].hinweis;
    if (gleich)
        return;
    const QString pfad = gewaehlterPfad();
    const QString netz = gewaehlterNetzschluessel();
    const bool fokus = m_tabelle->hasFocus();
    m_netz = l;
    m_tabelle->blockSignals(true);
    fuelleTabelle();
    m_tabelle->clearSelection();
    m_tabelle->blockSignals(false);
    if (!pfad.isEmpty())
        markiere(pfad);
    else if (!netz.isEmpty())
        markiereNetz(netz);
    if (m_tabelle->selectedItems().isEmpty() && m_tabelle->rowCount() > 0)
        m_tabelle->selectRow(0);
    if (fokus)
        m_tabelle->setFocus();
    auswahlGeaendert();
}

void AuswahlSeite::setzeNetzhinweis(const QString &text)
{
    m_netzHinweis->setText(text);
    m_netzHinweis->setVisible(!text.isEmpty());
}

QString AuswahlSeite::gewaehlterNetzschluessel() const
{
    const int z = m_tabelle->currentRow();
    return z >= 0 && m_tabelle->item(z, 0) && !m_tabelle->selectedItems().isEmpty()
               ? m_tabelle->item(z, 0)->data(Qt::UserRole + 1).toString()
               : QString();
}

void AuswahlSeite::markiereNetz(const QString &schluessel)
{
    for (int z = 0; z < m_tabelle->rowCount(); ++z)
        if (m_tabelle->item(z, 0) && m_tabelle->item(z, 0)->data(Qt::UserRole + 1).toString() == schluessel) {
            m_tabelle->selectRow(z);
            return;
        }
}

void AuswahlSeite::markiere(const QString &pfad)
{
    for (int z = 0; z < m_tabelle->rowCount(); ++z)
        if (m_tabelle->item(z, 0) && !pfad.isEmpty() && m_tabelle->item(z, 0)->data(Qt::UserRole).toString() == pfad) {
            m_tabelle->selectRow(z);
            return;
        }
}

QString AuswahlSeite::gewaehlterPfad() const
{
    const int z = m_tabelle->currentRow();
    return z >= 0 && m_tabelle->item(z, 0) && !m_tabelle->selectedItems().isEmpty()
               ? m_tabelle->item(z, 0)->data(Qt::UserRole).toString()
               : QString();
}

void AuswahlSeite::auswahlGeaendert()
{
    const bool da = !gewaehlterPfad().isEmpty();
    const int z = m_tabelle->currentRow();
    const bool lesbar = da && z < m_eintraege.size() && m_eintraege[z].lesbar;
    // Netzeinträge: nur Öffnen (= verbinden); Umbenennen/Duplizieren/Exportieren/Papierkorb gesperrt.
    m_oeffnen->setEnabled(lesbar || !gewaehlterNetzschluessel().isEmpty());
    m_umbenennen->setEnabled(lesbar);
    m_duplizieren->setEnabled(lesbar);
    m_export->setEnabled(lesbar);
    m_loeschen->setEnabled(da);
    m_wiederherstellen->setVisible(da && !lesbar && z < m_eintraege.size() && !m_eintraege[z].neueresFormat
                                   && !QDir(sicherungsordner(m_eintraege[z].pfad)).entryList({QStringLiteral("*.json")}, QDir::Files).isEmpty());
}

QString AuswahlSeite::neueVeranstaltung(const QString &titel, const QString &datumIso, const QString &ort,
                                        QString *fehler)
{
    const QString pfad = ordner::neu(m_ordner, titel, datumIso, ort, fehler);
    if (!pfad.isEmpty()) {
        aktualisiere();
        markiere(pfad);
    }
    return pfad;
}

QString AuswahlSeite::dupliziere(const QString &pfad, QString *fehler)
{
    const QString neu = ordner::dupliziere(pfad, fehler);
    if (!neu.isEmpty()) {
        aktualisiere();
        markiere(neu);
    }
    return neu;
}

bool AuswahlSeite::benenneUm(const QString &pfad, const QString &titel, QString *fehler)
{
    if (!ordner::benenneUm(pfad, titel, fehler))
        return false;
    aktualisiere();
    markiere(pfad);
    return true;
}

bool AuswahlSeite::exportiere(const QString &pfad, const QString &ziel, QString *fehler, QString *fremdesBild)
{
    return ordner::exportiere(m_ordner, pfad, ziel, fehler, fremdesBild);
}

QString AuswahlSeite::importiere(const QString &quelle, bool alsKopie, QString *fehler)
{
    const QString neu = ordner::importiere(m_ordner, quelle, alsKopie, fehler);
    if (!neu.isEmpty()) {
        aktualisiere();
        markiere(neu);
    }
    return neu;
}

QString AuswahlSeite::demoVeranstaltung(const QDateTime &jetzt, QString *fehler)
{
    const Veranstaltung v = laufendeDemoVeranstaltung(jetzt);
    const QString pfad = ordner::freierPfad(m_ordner, QString::fromStdString(v.titel), QString::fromStdString(v.datumVon));
    if (!ordner::speichereNeu(v, pfad, fehler))
        return {};
    aktualisiere();
    markiere(pfad);
    return pfad;
}

QString AuswahlSeite::uebernimmVeranstaltung(Veranstaltung v, QString *fehler)
{
    v.kennung = ordner::neueVeranstaltungskennung().toStdString();
    v.checkin.codeSchluessel = ordner::neuerCodeschluessel();
    belegeRegelwerkVor(v); // das Datum bestimmt die Vorgabe der Regelwerksfassung
    const QString pfad = ordner::freierPfad(m_ordner, QString::fromStdString(v.titel), QString::fromStdString(v.datumVon));
    naechsterSchritt(tr("Speichere die Veranstaltung …"));
    if (!ordner::speichereNeu(v, pfad, fehler))
        return {};
    naechsterSchritt(tr("Lese die Liste der Veranstaltungen …"));
    aktualisiere();
    markiere(pfad);
    return pfad;
}

void AuswahlSeite::warneNachbartage(const QString &pfad)
{
    const auto e = std::find_if(m_eintraege.cbegin(), m_eintraege.cend(), [&](const Veranstaltungseintrag &x) { return x.pfad == pfad; });
    if (e == m_eintraege.cend())
        return;
    const QStringList andere = ordner::anNachbartagen(m_eintraege, QDate::fromString(e->datumVon, Qt::ISODate),
                                                      QDate::fromString(e->datumBis, Qt::ISODate), pfad);
    if (!andere.isEmpty())
        Systemmeldung::warning(this, tr("Andere Veranstaltung am Vor- oder Folgetag"),
                               tr("Am Tag davor oder danach ist schon eine andere Veranstaltung erfasst: %1.\n\nEine mehrtägige Veranstaltung "
                                  "gehört in eine gemeinsame Datei, sonst gehen Startbuchdaten nicht von einem Tag auf den nächsten über.")
                                   .arg(andere.join(QStringLiteral(", "))));
}

void AuswahlSeite::esvAnlegen()
{
    // Ohne Zugang erst der Zugangsdialog; wer dort abbricht, bleibt in der Auswahl.
    if (esvAdresse().isEmpty() || !ladeEsvZugang(true).vollstaendig()) {
        Systemmeldung::information(this, tr("ESV-Zugang fehlt"),
                                   tr("Für den Abruf braucht das Programm die Adresse der ESV, die Zugangsdaten des Vereinsportals und "
                                      "den Kennschlüssel des Programms. Sie werden im nächsten Schritt eingetragen und lassen sich "
                                      "später über „Zugangsdaten DTV/WDSF …“ ändern."));
        ZugangsDialog zugang(ZugangsDialog::Reiter::Esv, this);
        if (zugang.exec() != QDialog::Accepted || esvAdresse().isEmpty() || !ladeEsvZugang(false).vollstaendig())
            return;
    }
    EsvVeranstaltungDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QString fehler;
    beginneFortschritt(4); // zwei hier, zwei beim Öffnen
    const auto ende = qScopeGuard([this] { beendeFortschritt(); });
    const QString pfad = uebernimmVeranstaltung(dialog.veranstaltung(), &fehler);
    verbergeFortschritt();
    if (pfad.isEmpty()) {
        Systemmeldung::critical(this, tr("Anlegen fehlgeschlagen"), kernText(fehler));
        return;
    }
    const EsvImportbericht &b = dialog.bericht();
    QString text = tr("%1 Turniere, %2 Starter, %3 Meldungen.").arg(b.turniere).arg(b.starter).arg(b.meldungen);
    text += QLatin1Char(' ') + (b.wertungsrichter > 0 ? tr("Wertungsrichter: %1.").arg(b.wertungsrichter) : tr("Wertungsrichter nennt die ESV noch keine."));
    zeigeImportbericht(this, tr("Veranstaltung angelegt"), text, b.punkte);
    warneNachbartage(pfad);
    emit oeffnen(pfad);
}

void AuswahlSeite::wdsfAnlegen()
{
    // Ohne Token erst der Zugang; wer dort abbricht, bleibt in der Auswahl.
    QString token = ladeWdsfToken(true);
    if (token.isEmpty()) {
        Systemmeldung::information(this, tr("WDSF-Zugang fehlt"),
                                   tr("Für den Abruf braucht das Programm das API-Token der WDSF. Es wird im nächsten Schritt "
                                      "eingetragen und lässt sich später über „Zugangsdaten DTV/WDSF …“ ändern."));
        ZugangsDialog zugang(ZugangsDialog::Reiter::Wdsf, this);
        if (zugang.exec() != QDialog::Accepted)
            return;
        token = ladeWdsfToken(false);
        if (token.isEmpty())
            return;
    }
    WdsfVeranstaltungDialog dialog(token, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QString fehler;
    beginneFortschritt(4); // zwei hier, zwei beim Öffnen
    const auto ende = qScopeGuard([this] { beendeFortschritt(); });
    const QString pfad = uebernimmVeranstaltung(dialog.veranstaltung(), &fehler);
    verbergeFortschritt();
    if (pfad.isEmpty()) {
        Systemmeldung::critical(this, tr("Anlegen fehlgeschlagen"), kernText(fehler));
        return;
    }
    const WdsfImportbericht &b = dialog.bericht();
    const QString text = tr("Übernommen: %1 Turniere, %2 Starter mit %3 Meldungen, %4 Wertungsrichter. Tänze, Turnierform und "
                      "Wertungsgericht bitte je Turnier prüfen.")
                       .arg(b.turniere).arg(b.paare).arg(b.meldungen).arg(b.wertungsrichter)
                       + (b.runden > 0 ? QStringLiteral("\n\n") + wdsfErgebnisText(b) : QString());
    zeigeWdsfBericht(this, tr("Veranstaltung angelegt"), text, b.hinweise);
    emit oeffnen(pfad);
    emit ausWdsfAngelegt();
}

void AuswahlSeite::demoAnlegen()
{
    // Der Turniertag wird durchgespielt; das dauert einen Augenblick.
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    QString fehler;
    const QString pfad = demoVeranstaltung(QDateTime::currentDateTime(), &fehler);
    QGuiApplication::restoreOverrideCursor();
    if (pfad.isEmpty()) {
        Systemmeldung::critical(this, tr("Anlegen fehlgeschlagen"), kernText(fehler));
        return;
    }
    emit oeffnen(pfad);
}

void AuswahlSeite::oeffnenGewaehlt()
{
    const QString pfad = gewaehlterPfad();
    if (!pfad.isEmpty() && m_oeffnen->isEnabled())
        emit oeffnen(pfad);
    else if (const QString n = gewaehlterNetzschluessel(); !n.isEmpty())
        emit netzOeffnen(n);
    else if (m_wiederherstellen->isVisibleTo(this))
        wiederherstellenGewaehlt();
}

bool AuswahlSeite::stelleWiederHer(const QString &pfad, QString *fehler, QString *aufgehoben)
{
    const auto scheitere = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return false;
    };
    if (Dateisperre::belegt(pfad))
        return scheitere(tr("„%1“ ist noch in einem anderen Programmfenster oder auf einem anderen Rechner geöffnet.").arg(QFileInfo(pfad).completeBaseName()));
    const Sicherungseintrag s = letzteLesbareSicherung(pfad);
    if (!s.lesbar)
        return scheitere(tr("Keine der Sicherungen lässt sich lesen."));
    if (!ersetzeBeschaedigteDatei(s.pfad, pfad, aufgehoben, fehler))
        return false;
    aktualisiere();
    markiere(pfad);
    return true;
}

void AuswahlSeite::wiederherstellenGewaehlt()
{
    const QString pfad = gewaehlterPfad();
    const int z = m_tabelle->currentRow();
    if (pfad.isEmpty() || z < 0 || z >= m_eintraege.size())
        return;
    const QString titel = tr("Aus Sicherung wiederherstellen");
    const Sicherungseintrag s = letzteLesbareSicherung(pfad);
    if (!s.lesbar) {
        Systemmeldung::warning(this, titel, tr("Keine der Sicherungen lässt sich lesen."));
        return;
    }
    QString frage = tr("%1\n\nNeueste lesbare Sicherung: „%2“ vom %3 (%4), %5 Turniere. Was danach eingegeben wurde, fehlt darin.\n\n"
                             "Die beschädigte Datei bleibt im Ordner der Sicherungen erhalten.")
                              .arg(kernText(m_eintraege[z].fehler), s.titel, anzeigeLocale().toString(s.zeit, datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm:ss"))),
                                   kernText(anlassText(s.anlass)))
                              .arg(s.turniere);
    if (s.zeit > QDateTime::currentDateTime())
        frage += QStringLiteral("\n\n") + tr("Ihr Zeitpunkt liegt in der Zukunft: Die Uhr dieses Rechners ging beim Sichern vermutlich vor. Andere lesbare Sicherungen gibt es nicht.");
    if (!Systemmeldung::bestaetige(this, titel, frage, tr("Wiederherstellen")))
        return;
    QString fehler;
    if (!stelleWiederHer(pfad, &fehler))
        Systemmeldung::critical(this, tr("Wiederherstellen fehlgeschlagen"), kernText(fehler));
}

void AuswahlSeite::neuDialog()
{
    QDialog dialog(this);
    alsSheet(&dialog); // macOS: Sheet am Hauptfenster
    dialog.setWindowTitle(tr("Neue Veranstaltung"));
    auto *form = new QFormLayout(&dialog);
    auto *titel = new QLineEdit(&dialog);
    titel->setPlaceholderText(tr("z. B. Herbstpokal 2026"));
    titel->setMinimumWidth(320);
    auto *datum = new QDateEdit(QDate::currentDate(), &dialog);
    datum->setCalendarPopup(true);
    datum->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy")));
    auto *ort = new QLineEdit(&dialog);
    form->addRow(tr("Titel"), titel);
    form->addRow(tr("Datum"), datum);
    form->addRow(tr("Ort"), ort);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Anlegen und öffnen"));
    knoepfe->button(QDialogButtonBox::Ok)->setEnabled(false);
    connect(titel, &QLineEdit::textChanged, &dialog,
            [knoepfe](const QString &t) { knoepfe->button(QDialogButtonBox::Ok)->setEnabled(!t.trimmed().isEmpty()); });
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(knoepfe);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QString fehler;
    const QString pfad = neueVeranstaltung(titel->text(), datum->date().toString(Qt::ISODate), ort->text(), &fehler);
    if (pfad.isEmpty()) {
        Systemmeldung::critical(this, tr("Anlegen fehlgeschlagen"), kernText(fehler));
        return;
    }
    warneNachbartage(pfad);
    emit oeffnen(pfad);
}

void AuswahlSeite::ordnerDialog()
{
    const QString pfad = QFileDialog::getExistingDirectory(this, tr("Veranstaltungsordner wählen"), m_ordner);
    if (pfad.isEmpty())
        return;
    setzeOrdner(pfad, true);
    raeumeEin();
}

void AuswahlSeite::umbenennenGewaehlt()
{
    const QString pfad = gewaehlterPfad();
    const int z = m_tabelle->currentRow();
    if (pfad.isEmpty() || z < 0 || z >= m_eintraege.size())
        return;
    const QString bisher = m_eintraege[z].titel;
    QDialog dialog(this);
    alsSheet(&dialog); // macOS: Sheet am Hauptfenster
    dialog.setObjectName(QStringLiteral("umbenennen"));
    dialog.setWindowTitle(tr("Veranstaltung umbenennen"));
    auto *form = new QFormLayout(&dialog);
    auto *titel = new QLineEdit(bisher, &dialog);
    titel->setMinimumWidth(420);
    titel->selectAll();
    auto *test = new QCheckBox(tr("Testveranstaltung (Titel beginnt mit „Test:“)"), &dialog);
    test->setChecked(istTesttitel(bisher.toStdString()));
    auto *hinweis = new QLabel(tr("Eine Testveranstaltung bietet Testpaare und zufällige Wertungen an. Umbenannt wird diese Veranstaltung "
                                  "selbst. Soll das Original erhalten bleiben, vorher „Duplizieren“ und die Kopie umbenennen.\n\n"
                                  "An ESV und WDSF sendet das Programm aus einer Testveranstaltung nichts. Ein eingeschalteter Export als "
                                  "Webseiten bleibt bestehen: Dort können auch Testergebnisse erscheinen."),
                               &dialog);
    hinweis->setObjectName(QStringLiteral("hinweis"));
    hinweis->setWordWrap(true);
    form->addRow(tr("Titel"), titel);
    form->addRow(QString(), test);
    form->addRow(hinweis);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(tr("Umbenennen"));
    ok->setEnabled(false);
    // Titel und Häkchen sagen dasselbe: Wer das eine ändert, sieht es am anderen.
    connect(titel, &QLineEdit::textChanged, &dialog, [=](const QString &t) {
        const QSignalBlocker still(test);
        test->setChecked(istTesttitel(t.toStdString()));
        ok->setEnabled(!titelOhneTest(t.toStdString()).empty() && t.trimmed() != bisher);
    });
    connect(test, &QCheckBox::toggled, &dialog, [titel](bool an) {
        const std::string t = titel->text().toStdString();
        titel->setText(QString::fromStdString(an ? titelMitTest(t) : titelOhneTest(t)));
    });
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(knoepfe);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QString fehler;
    if (!benenneUm(pfad, titel->text(), &fehler))
        Systemmeldung::critical(this, tr("Umbenennen fehlgeschlagen"), kernText(fehler));
    m_tabelle->setFocus();
}

void AuswahlSeite::duplizierenGewaehlt()
{
    const QString pfad = gewaehlterPfad();
    if (pfad.isEmpty())
        return;
    QString fehler;
    if (dupliziere(pfad, &fehler).isEmpty())
        Systemmeldung::critical(this, tr("Duplizieren fehlgeschlagen"), kernText(fehler));
}

void AuswahlSeite::exportierenGewaehlt()
{
    const QString pfad = gewaehlterPfad();
    if (pfad.isEmpty())
        return;
    const QDir start(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    QString ziel = QFileDialog::getSaveFileName(this, tr("Veranstaltung exportieren"), start.filePath(QFileInfo(pfad).fileName()),
                                                tr("Tanzturnier (*.json)"));
    if (ziel.isEmpty())
        return;
    if (!ziel.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
        ziel += QStringLiteral(".json"); // danach hat der Dateidialog nicht gefragt
        if (QFileInfo::exists(ziel)
            && !Systemmeldung::bestaetige(this, tr("Datei ersetzen"), tr("„%1“ gibt es schon.").arg(QFileInfo(ziel).fileName()), tr("Ersetzen")))
            return;
    }
    QString fehler, bild;
    if (!exportiere(pfad, ziel, &fehler, &bild)) {
        Systemmeldung::critical(this, tr("Exportieren fehlgeschlagen"), kernText(fehler));
        return;
    }
    QString text = tr("Die Veranstaltung liegt jetzt als einzelne Datei hier:\n%1\n\nDer Empfänger übernimmt sie auf seiner Startseite mit "
                      "„Importieren …“. Die Datei enthält alle Daten der Veranstaltung, auch Namen, Wertungen und Startgelder. PINs und "
                      "noch nicht übernommene Eingaben der digitalen Wertung sowie die Sicherungen gehen nicht mit.")
                       .arg(QDir::toNativeSeparators(ziel));
    if (!bild.isEmpty())
        text += tr("\n\nDas Hintergrundbild der Urkunden ist eine eigene Datei und muss getrennt verschickt werden:\n%1")
                    .arg(QDir::toNativeSeparators(bild));
    Systemmeldung::information(this, tr("Veranstaltung exportiert"), text);
}

void AuswahlSeite::importDialog()
{
    const QString quelle = QFileDialog::getOpenFileName(this, tr("Veranstaltung importieren"),
                                                        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                        tr("Tanzturnier (*.json);;Alle Dateien (*)"));
    if (quelle.isEmpty())
        return;
    QString fehler;
    Veranstaltung v;
    if (!lade(quelle, v, &fehler)) {
        Systemmeldung::critical(this, tr("Importieren fehlgeschlagen"),
                                tr("„%1“ lässt sich nicht als Veranstaltung lesen: %2").arg(QFileInfo(quelle).fileName(), kernText(fehler)));
        return;
    }
    // Kommt eine weitergegebene Veranstaltung zurück, wird die hiesige nie überschrieben.
    aktualisiere();
    const QString kennung = QString::fromStdString(v.kennung);
    const auto da = std::find_if(m_eintraege.cbegin(), m_eintraege.cend(),
                                 [&](const Veranstaltungseintrag &e) { return !kennung.isEmpty() && e.kennung == kennung; });
    const bool alsKopie = da != m_eintraege.cend();
    if (alsKopie
        && !Systemmeldung::bestaetige(this, tr("Veranstaltung ist schon vorhanden"),
                                      tr("„%1“ liegt schon auf diesem Rechner, zuletzt geändert am %2.\n\nDie Datei wird als eigene "
                                         "Veranstaltung mit dem Zusatz „(importiert)“ daneben angelegt. Die vorhandene bleibt unverändert.")
                                          .arg(da->titel, QLocale().toString(da->geaendert, datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm")))),
                                      tr("Importieren")))
        return;
    const QString pfad = importiere(quelle, alsKopie, &fehler);
    if (pfad.isEmpty()) {
        Systemmeldung::critical(this, tr("Importieren fehlgeschlagen"), kernText(fehler));
        return;
    }
    m_tabelle->setFocus();
    if (!alsKopie)
        warneNachbartage(pfad);
}

void AuswahlSeite::loeschenGewaehlt()
{
    const QString pfad = gewaehlterPfad();
    const int z = m_tabelle->currentRow();
    if (pfad.isEmpty() || z < 0 || z >= m_eintraege.size())
        return;
    const Veranstaltungseintrag &e = m_eintraege[z];
    // Die Sicherungen neben der Datei gehen mit; die im zweiten Ziel (z. B. USB-Stick) bleiben.
    auto anzahl = [](const QString &ordner) {
        return static_cast<int>(QDir(ordner).entryList({QStringLiteral("*.json")}, QDir::Files).size());
    };
    QString zusatz;
    if (ordner::ordnerGehtMit(pfad))
        zusatz += tr("\n\nDer ganze Ordner der Veranstaltung geht mit, auch darin abgelegte Ausdrucke und andere Dateien.");
    if (const int n = anzahl(sicherungsordner(pfad)); n > 0)
        zusatz += tr("\n\nDie %1 Sicherungen dieser Veranstaltung gehen mit in den Papierkorb.").arg(n);
    if (const QString ziel = Sicherungseinstellungen::laden().zweitesZiel; !ziel.isEmpty())
        if (const QString dort = sicherungsordnerIn(ziel, pfad); anzahl(dort) > 0)
            zusatz += tr("\n\nIm zweiten Sicherungsziel bleiben %1 Sicherungen liegen:\n%2")
                          .arg(anzahl(dort))
                          .arg(QDir::toNativeSeparators(dort));
    if (Systemmeldung::question(this, tr("Veranstaltung löschen"),
                              tr("„%1“ (%2 Turniere) in den Papierkorb legen?\n\nDie Datei %3 lässt sich aus dem "
                                 "Papierkorb wiederherstellen.")
                                      .arg(e.titel)
                                      .arg(e.turniere)
                                      .arg(QFileInfo(pfad).fileName())
                                  + zusatz,
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;
    QString fehler;
    if (!ordner::inPapierkorb(pfad, &fehler))
        Systemmeldung::critical(this, tr("Löschen fehlgeschlagen"), kernText(fehler));
    aktualisiere();
}

} // namespace tz
