#include "sicherungsdialog.h"

#include "anzeigenamen.h"
#include "sprache.h"
#include "systemfarben.h"

#include "daten/speicher.h"
#include "systemmeldung.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace tz {

namespace {
enum Spalte { Zeit, Anlass, Groesse, Turniere, Runden, Zustand };
}

SicherungsDialog::SicherungsDialog(Sicherungsdienst *dienst, std::function<const Veranstaltung *()> stand,
                                   std::function<QString()> pfad,
                                   std::function<void(const Veranstaltung &)> uebernehmen, QWidget *parent)
    : QDialog(parent)
    , m_dienst(dienst)
    , m_stand(std::move(stand))
    , m_pfad(std::move(pfad))
    , m_uebernehmen(std::move(uebernehmen))
{
    setWindowTitle(tr("Sicherungen"));
    resize(760, 560);
    auto *lay = new QVBoxLayout(this);

    m_ordner = new QLabel;
    m_ordner->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_ordner->setWordWrap(true);
    lay->addWidget(m_ordner);

    m_liste = new QTreeWidget;
    m_liste->setRootIsDecorated(false);
    m_liste->setHeaderLabels({tr("Zeit"), tr("Anlass"), tr("Größe"), tr("Turniere"), tr("Runden"), tr("Zustand")});
    m_liste->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_liste->setSelectionMode(QAbstractItemView::SingleSelection);
    lay->addWidget(m_liste, 1);

    m_meldung = new QLabel;
    m_meldung->setObjectName(QStringLiteral("sicherungsmeldung"));
    m_meldung->setWordWrap(true);
    lay->addWidget(m_meldung);

    baueKnoepfe(lay);
    verbindeEinstellungen(baueEinstellungen(lay));

    // Beschriftung ausdrücklich deutsch (wie in den übrigen Dialogen), auch wenn
    // die Qt-Übersetzung einmal fehlt.
    auto *box = new QDialogButtonBox;
    box->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(box);

    connect(m_dienst, &Sicherungsdienst::gesichert, this, [this] { aktualisiere(); });
    aktualisiere();
}

void SicherungsDialog::baueKnoepfe(QVBoxLayout *lay)
{
    auto *knoepfe = new QHBoxLayout;
    m_jetzt = new QPushButton(tr("Jetzt sichern"));
    m_wiederherstellen = new QPushButton(tr("Wiederherstellen …"));
    auto *ordner = new QPushButton(tr("Ordner öffnen"));
    knoepfe->addWidget(m_jetzt);
    knoepfe->addWidget(m_wiederherstellen);
    knoepfe->addWidget(ordner);
    // Grund für den gesperrten Knopf direkt daneben (Design-System: deaktivierte
    // Knöpfe erhalten eine sichtbare Begründung in der Nähe).
    m_jetztGrund = new QLabel;
    m_jetztGrund->setObjectName(QStringLiteral("hinweis"));
    m_jetztGrund->setWordWrap(true);
    knoepfe->addWidget(m_jetztGrund, 1);
    lay->addLayout(knoepfe);
    connect(m_jetzt, &QPushButton::clicked, this, [this] { jetztSichern(); });
    connect(m_wiederherstellen, &QPushButton::clicked, this, &SicherungsDialog::wiederherstellenGewaehlt);
    connect(ordner, &QPushButton::clicked, this, [this] {
        const QString o = sicherungsordner(m_pfad());
        if (!m_pfad().isEmpty() && (QDir(o).exists() || QDir().mkpath(o)))
            QDesktopServices::openUrl(QUrl::fromLocalFile(o));
    });
    connect(m_liste, &QTreeWidget::itemSelectionChanged, this, &SicherungsDialog::auswahlGeaendert);
}

QPushButton *SicherungsDialog::baueEinstellungen(QVBoxLayout *lay)
{
    // Einstellungen (programmweit)
    auto *gruppe = new QGroupBox(tr("Automatische Sicherung"));
    auto *form = new QFormLayout(gruppe);
    m_aktiv = new QCheckBox(tr("Sicherungen automatisch anlegen"));
    form->addRow(m_aktiv);
    m_intervall = new QSpinBox;
    m_intervall->setRange(0, 240);
    m_intervall->setSuffix(tr(" min"));
    m_intervall->setSpecialValueText(tr("aus"));
    m_intervall->setToolTip(tr("Zeitgesteuert, nur wenn sich seit der letzten Sicherung etwas geändert hat"));
    form->addRow(tr("Alle"), m_intervall);
    m_auslosung = new QCheckBox(tr("nach einer Auslosung"));
    m_zettel = new QCheckBox(tr("nach jedem vollständig erfassten Wertungsrichterzettel"));
    m_rundenende = new QCheckBox(tr("am Ende jeder Runde"));
    m_abschluss = new QCheckBox(tr("bei Turnierabschluss"));
    form->addRow(tr("Außerdem"), m_auslosung);
    form->addRow(QString(), m_zettel);
    form->addRow(QString(), m_rundenende);
    form->addRow(QString(), m_abschluss);
    form->addRow(new QLabel(tr("Vor Import, Wiederherstellen und Wechsel der Regelwerksfassung wird immer gesichert.")));
    auto *zielZeile = new QHBoxLayout;
    m_zweitesZiel = new QLineEdit;
    m_zweitesZiel->setPlaceholderText(tr("keins (z. B. Ordner auf einem USB-Stick)"));
    auto *waehle = new QPushButton(tr("Wählen …"));
    zielZeile->addWidget(m_zweitesZiel, 1);
    zielZeile->addWidget(waehle);
    form->addRow(tr("Zweites Ziel"), zielZeile);
    m_obergrenze = new QSpinBox;
    m_obergrenze->setRange(0, 10000);
    m_obergrenze->setSpecialValueText(tr("unbegrenzt"));
    m_obergrenze->setToolTip(tr("Höchstzahl ausdünnbarer Sicherungen. Turnierende und Stände vor Wiederherstellen oder Fassungswechsel bleiben immer, "
                                "Rundenenden zwei Tage lang alle, danach je Stunde das letzte."));
    form->addRow(tr("Höchstens"), m_obergrenze);
    lay->addWidget(gruppe);
    return waehle;
}

void SicherungsDialog::verbindeEinstellungen(const QPushButton *waehle)
{
    const Sicherungseinstellungen &e = m_dienst->einstellungen();
    m_fuelle = true;
    m_aktiv->setChecked(e.aktiv);
    m_intervall->setValue(e.intervallMinuten);
    m_auslosung->setChecked(e.beiAuslosung);
    m_zettel->setChecked(e.beiWertungszettel);
    m_rundenende->setChecked(e.beiRundenende);
    m_abschluss->setChecked(e.beiTurnierabschluss);
    m_zweitesZiel->setText(e.zweitesZiel);
    m_obergrenze->setValue(e.obergrenze);
    m_fuelle = false;
    for (QCheckBox *c : {m_aktiv, m_auslosung, m_zettel, m_rundenende, m_abschluss})
        connect(c, &QCheckBox::toggled, this, &SicherungsDialog::uebernehmeEinstellungen);
    for (QSpinBox *s : {m_intervall, m_obergrenze})
        connect(s, &QSpinBox::valueChanged, this, &SicherungsDialog::uebernehmeEinstellungen);
    connect(m_zweitesZiel, &QLineEdit::editingFinished, this, &SicherungsDialog::uebernehmeEinstellungen);
    connect(waehle, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Zweites Sicherungsziel"), m_zweitesZiel->text());
        if (!d.isEmpty()) {
            m_zweitesZiel->setText(d);
            uebernehmeEinstellungen();
        }
    });
}

void SicherungsDialog::uebernehmeEinstellungen()
{
    if (m_fuelle)
        return;
    Sicherungseinstellungen e;
    e.aktiv = m_aktiv->isChecked();
    e.intervallMinuten = m_intervall->value();
    e.beiAuslosung = m_auslosung->isChecked();
    e.beiWertungszettel = m_zettel->isChecked();
    e.beiRundenende = m_rundenende->isChecked();
    e.beiTurnierabschluss = m_abschluss->isChecked();
    e.zweitesZiel = m_zweitesZiel->text().trimmed();
    e.obergrenze = m_obergrenze->value();
    m_dienst->setzeEinstellungen(e);
    e.speichern();
}

void SicherungsDialog::zeige(QTreeWidgetItem *it, const Sicherungseintrag &s)
{
    it->setText(Turniere, s.lesbar ? QString::number(s.turniere) : QString());
    it->setText(Runden, s.lesbar ? QString::number(s.runden) : QString());
    it->setText(Zustand, !s.geprueft ? tr("wird beim Auswählen geprüft") : s.lesbar ? tr("in Ordnung") : tr("beschädigt: %1").arg(kernText(s.fehler)));
    it->setData(Zustand, Qt::ForegroundRole, s.geprueft && !s.lesbar ? QVariant(QBrush(farbe(Farbrolle::Fehler))) : QVariant());
    it->setData(Zeit, Qt::UserRole + 1, s.lesbar);
}

void SicherungsDialog::auswahlGeaendert()
{
    if (m_fuelle)
        return;
    const QList<QTreeWidgetItem *> gewaehlt = m_liste->selectedItems();
    QTreeWidgetItem *it = gewaehlt.value(0);
    if (it) {
        const QString pfad = it->data(Zeit, Qt::UserRole).toString();
        const QFileInfo fi(pfad);
        auto g = m_geprueft.find(pfad);
        if (g == m_geprueft.end() || g->first != fi.lastModified() || g->second.groesse != fi.size())
            g = m_geprueft.insert(pfad, {fi.lastModified(), pruefeSicherung(pfad)});
        zeige(it, g->second);
    }
    m_wiederherstellen->setEnabled(it && it->data(Zeit, Qt::UserRole + 1).toBool());
}

void SicherungsDialog::aktualisiere()
{
    const QString pfad = m_pfad();
    // Läuft auch nach jeder neuen Sicherung: Die gewählte Zeile bleibt gewählt.
    const QString gewaehlt = m_liste->selectedItems().isEmpty() ? QString() : m_liste->selectedItems().first()->data(Zeit, Qt::UserRole).toString();
    m_fuelle = true;
    m_liste->clear();
    m_fuelle = false;
    const bool gespeichert = !pfad.isEmpty();
    m_jetzt->setEnabled(gespeichert);
    const QString grund = gespeichert ? QString() : mitMenuenamen(tr("Erst möglich, wenn die Veranstaltung gespeichert ist (Datei → Jetzt speichern)."));
    m_jetztGrund->setText(kernText(grund));
    m_jetzt->setToolTip(grund);
    if (!gespeichert) {
        m_ordner->setText(tr("Die Veranstaltung ist noch nicht gespeichert; Sicherungen gibt es erst nach dem "
                             "ersten Speichern."));
        m_wiederherstellen->setEnabled(false);
        return;
    }
    m_ordner->setText(tr("Sicherungsordner: %1").arg(QDir::toNativeSeparators(sicherungsordner(pfad))));
    const QLocale gebiet = anzeigeLocale();
    QTreeWidgetItem *wieder = nullptr;
    for (const Sicherungseintrag &s : sicherungsliste(pfad)) {
        auto *it = new QTreeWidgetItem(m_liste);
        it->setText(Zeit, gebiet.toString(s.zeit, datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm:ss"))));
        it->setText(Anlass, kernText(anlassText(s.anlass)));
        it->setText(Groesse, gebiet.formattedDataSize(s.groesse));
        it->setData(Zeit, Qt::UserRole, s.pfad);
        it->setToolTip(Zeit, QDir::toNativeSeparators(s.pfad));
        const auto g = m_geprueft.constFind(s.pfad);
        const bool bekannt = g != m_geprueft.cend() && g->second.groesse == s.groesse && g->first == QFileInfo(s.pfad).lastModified();
        zeige(it, bekannt ? g->second : s);
        if (s.pfad == gewaehlt)
            wieder = it;
    }
    if (wieder)
        m_liste->setCurrentItem(wieder); // prüft und schaltet den Knopf
    else
        m_wiederherstellen->setEnabled(false);
}

Sicherungsergebnis SicherungsDialog::jetztSichern()
{
    const Sicherungsergebnis r = m_dienst->jetztSichern();
    if (!r.ok)
        m_meldung->setText(tr("Sicherung fehlgeschlagen: %1").arg(kernText(r.fehler)));
    else if (!r.zweitFehler.isEmpty())
        m_meldung->setText(tr("Gesichert, aber: %1").arg(kernText(r.zweitFehler)));
    else
        m_meldung->setText(tr("Gesichert: %1").arg(QFileInfo(r.pfad).fileName()));
    const bool gut = r.ok && r.zweitFehler.isEmpty();
    setzeTextrolle(m_meldung, gut ? Farbrolle::Keine : Farbrolle::Fehler, !gut);
    aktualisiere();
    return r;
}

bool SicherungsDialog::wiederherstellen(const QString &sicherungsPfad, const Rueckfrage &frage, QString *meldung)
{
    auto melde = [&](const QString &m, bool fehler) {
        m_meldung->setText(m);
        setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine, fehler);
        if (meldung)
            *meldung = m;
    };
    const Veranstaltung *aktuell = m_stand();
    const QString pfad = m_pfad();
    if (!aktuell || pfad.isEmpty()) {
        melde(tr("Keine gespeicherte Veranstaltung geöffnet."), true);
        return false;
    }
    Veranstaltung gesichert;
    QString f;
    if (!lade(sicherungsPfad, gesichert, &f)) {
        melde(tr("Die Sicherung ist beschädigt oder nicht lesbar: %1").arg(f), true);
        return false;
    }
    const Sicherungseintrag s = pruefeSicherung(sicherungsPfad);
    QStringList unterschiede = standUnterschiede(*aktuell, gesichert);
    if (unterschiede.isEmpty())
        unterschiede << tr("Turniere, Runden und Zettel stimmen überein; Unterschiede in Einzelheiten sind möglich.");
    const QLocale gebiet = anzeigeLocale();
    const QString text =
        tr("Sicherung vom %1 (%2) wiederherstellen?\n\nDer aktuelle Stand wird dabei ersetzt. Er wird vorher als "
           "eigene Sicherung abgelegt und lässt sich von dort zurückholen.\n\nUnterschiede:\n• %3")
            .arg(gebiet.toString(s.zeit, datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm:ss"))), kernText(anlassText(s.anlass)),
                 unterschiede.join(QStringLiteral("\n• ")));
    if (!frage(text)) {
        melde(tr("Nicht wiederhergestellt."), false);
        return false;
    }
    if (const QString grund = m_dateipruefung ? m_dateipruefung() : QString(); !grund.isEmpty()) {
        melde(grund, true);
        return false;
    }
    Veranstaltung neu;
    QString vor;
    if (!stelleSicherungWiederHer(sicherungsPfad, pfad, *aktuell, m_dienst->einstellungen(), &neu, &vor, &f)) {
        melde(f, true);
        aktualisiere();
        return false;
    }
    m_uebernehmen(neu);
    melde(tr("Wiederhergestellt. Der vorige Stand liegt in „%1“.").arg(QFileInfo(vor).fileName()), false);
    aktualisiere();
    return true;
}

void SicherungsDialog::wiederherstellenGewaehlt()
{
    const auto *it = m_liste->currentItem();
    if (!it)
        return;
    wiederherstellen(it->data(Zeit, Qt::UserRole).toString(), [this](const QString &text) {
        return Systemmeldung::question(this, tr("Sicherung wiederherstellen"), text, QMessageBox::Yes | QMessageBox::No,
                                     QMessageBox::No)
               == QMessageBox::Yes;
    });
}

} // namespace tz
