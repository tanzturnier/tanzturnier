#include "problemdialog.h"

#include "diagnoseanbindung.h"
#include "daten/speicher.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace tz {

namespace {
constexpr auto kKontakt = "diagnose/kontakt";
}

ProblemDialog::ProblemDialog(DiagnoseAnbindung &a, const QList<QImage> &bilder, bool veranstaltungOffen, QWidget *eltern)
    : QDialog(eltern), m_a(a), m_bilder(bilder)
{
    setObjectName(QStringLiteral("problemdialog"));
    setWindowTitle(tr("Problem melden"));
    resize(620, 480);
    const bool sendbar = !berichtSchluessel().isEmpty();
    auto *l = new QVBoxLayout(this);
    m_seiten = new QStackedWidget;
    l->addWidget(m_seiten, 1);

    baueEingabe(veranstaltungOffen, sendbar);
    baueErgebnis();

    auto *k = new QDialogButtonBox(QDialogButtonBox::Close);
    m_speichern = k->addButton(tr("Als Datei speichern …"), QDialogButtonBox::ActionRole);
    m_senden = k->addButton(tr("Senden"), QDialogButtonBox::AcceptRole);
    m_senden->setVisible(sendbar);
    for (QAbstractButton *b : k->buttons())
        static_cast<QPushButton *>(b)->setAutoDefault(false); // sonst wird der erste zum Vorgabeknopf
    (sendbar ? m_senden : m_speichern)->setDefault(true);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::close);
    connect(m_senden, &QPushButton::clicked, this, &ProblemDialog::sende);
    connect(m_speichern, &QPushButton::clicked, this, [this] { speichere(); });

    connect(&a.sender(), &Berichtsender::gesendet, this, [this](const QString &n) {
        if (n == m_nummer) {
            m_stand->setText(tr("Der Bericht ist angekommen."));
            setzeTextrolle(m_stand, Farbrolle::Erfolg, true);
        }
    });
    connect(&a.sender(), &Berichtsender::verschoben, this, [this](const QString &n, const QString &grund) {
        if (n == m_nummer) {
            m_stand->setText(tr("%1 Der Bericht ist gespeichert und geht von selbst hinaus, sobald es klappt. Sie können dieses Fenster schließen "
                                "und weiterarbeiten.").arg(grund));
            setzeTextrolle(m_stand, Farbrolle::Wartet, true);
        }
    });
    m_text->setFocus();
}

void ProblemDialog::baueEingabe(bool veranstaltungOffen, bool sendbar)
{
    auto *eingabe = new QWidget;
    auto *e = new QVBoxLayout(eingabe);
    e->setContentsMargins(0, 0, 0, 0);
    auto *frage = new QLabel(tr("Was ist passiert? Ein Satz genügt."));
    e->addWidget(frage);
    m_text = new QPlainTextEdit;
    m_text->setTabChangesFocus(true);
    m_text->setPlaceholderText(tr("Zum Beispiel: Tablet 3 zeigt „keine Verbindung“, die anderen gehen."));
    frage->setBuddy(m_text);
    e->addWidget(m_text, 1);
    auto *wer = new QLabel(tr("Name und Telefon für Rückfragen (freiwillig)"));
    e->addWidget(wer);
    m_kontakt = new QLineEdit(QSettings().value(QLatin1String(kKontakt)).toString());
    wer->setBuddy(m_kontakt);
    e->addWidget(m_kontakt);
    m_mitBild = new QCheckBox(tr("Bild dieses Programms mitschicken (PINs sind geschwärzt)"));
    m_mitBild->setChecked(!m_bilder.isEmpty());
    m_mitBild->setEnabled(!m_bilder.isEmpty());
    if (!m_bilder.isEmpty()) {
        auto *zeile = new QHBoxLayout;
        auto *bild = new QLabel;
        bild->setPixmap(QPixmap::fromImage(m_bilder.first().scaled(160, 100, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        zeile->addWidget(bild);
        zeile->addWidget(m_mitBild, 1);
        e->addLayout(zeile);
        connect(m_mitBild, &QCheckBox::toggled, bild, &QWidget::setEnabled);
    } else {
        e->addWidget(m_mitBild);
    }
    m_mitDatei = new QCheckBox(tr("Veranstaltungsdatei mitschicken (enthält Namen, Startlisten und Wertungen)"));
    m_mitDatei->setVisible(veranstaltungOffen);
    e->addWidget(m_mitDatei);
    m_lage = new QLabel(sendbar ? tr("Der Bericht enthält außerdem die Protokolle dieses Rechners und der verbundenen Rechner und Digis. Er wird "
                                     "verschlüsselt; lesen kann ihn nur der Hersteller, gelöscht wird er nach 90 Tagen.")
                                : tr("Diese Programmversion kann Berichte nicht selbst senden. Speichern Sie den Bericht als Datei und geben Sie ihn "
                                     "weiter. Die Datei ist nicht verschlüsselt."));
    m_lage->setWordWrap(true);
    setzeTextrolle(m_lage, sendbar ? Farbrolle::Gedaempft : Farbrolle::Wartet);
    e->addWidget(m_lage);
    m_seiten->addWidget(eingabe);
}

void ProblemDialog::baueErgebnis()
{
    auto *ergebnis = new QWidget;
    auto *g = new QVBoxLayout(ergebnis);
    g->addStretch();
    auto *sagen = new QLabel(tr("Berichtsnummer, bitte am Telefon durchgeben:"));
    sagen->setAlignment(Qt::AlignCenter);
    g->addWidget(sagen);
    m_grosseNummer = new QLabel;
    m_grosseNummer->setObjectName(QStringLiteral("berichtsnummer"));
    QFont f = m_grosseNummer->font();
    f.setPointSizeF(f.pointSizeF() * 3);
    f.setBold(true);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 3);
    m_grosseNummer->setFont(f);
    m_grosseNummer->setAlignment(Qt::AlignCenter);
    m_grosseNummer->setTextInteractionFlags(Qt::TextSelectableByMouse);
    g->addWidget(m_grosseNummer);
    m_stand = new QLabel;
    m_stand->setObjectName(QStringLiteral("berichtsstand"));
    m_stand->setAlignment(Qt::AlignCenter);
    m_stand->setWordWrap(true);
    g->addWidget(m_stand);
    g->addStretch();
    m_seiten->addWidget(ergebnis);
}

void ProblemDialog::stelleZusammen(std::function<void(const Bericht &)> weiter)
{
    QSettings().setValue(QLatin1String(kKontakt), m_kontakt->text().trimmed());
    m_seiten->currentWidget()->setEnabled(false);
    m_senden->setEnabled(false);
    m_speichern->setEnabled(false);
    m_lage->setText(tr("Sammelt Protokolle, einen Moment …"));
    DiagnoseAnbindung::Angaben a;
    a.text = m_text->toPlainText().trimmed();
    a.kontakt = m_kontakt->text().trimmed();
    a.veranstaltung = m_mitDatei->isChecked();
    if (m_mitBild->isChecked())
        a.bilder = m_bilder;
    // Wer das Fenster inzwischen schließt, bekommt den Bericht trotzdem gesendet.
    m_a.stelleZusammen(a, std::move(weiter));
}

void ProblemDialog::sende()
{
    stelleZusammen([ich = QPointer(this), anbindung = &m_a](const Bericht &b) {
        QString fehler;
        const bool ok = legeInAusgang(b, DiagnoseAnbindung::basis(), &fehler);
        if (ich)
            ich->zeigeErgebnis(b.nummer, ok ? (Berichtsender::netzErlaubt() ? tr("Wird gesendet …") : tr("Der Bericht ist gespeichert. Das Senden ist an diesem Rechner abgeschaltet."))
                                            : tr("Der Bericht ließ sich nicht speichern: %1").arg(fehler));
        if (ok)
            anbindung->sender().sende();
    });
}

void ProblemDialog::zeigeErgebnis(const QString &nummer, const QString &stand)
{
    m_nummer = nummer;
    m_grosseNummer->setText(nummer);
    m_stand->setText(stand);
    m_senden->hide();
    m_speichern->hide();
    m_seiten->setCurrentIndex(1);
}

void ProblemDialog::speichere(QString pfad)
{
    // Vor dem Sammeln fragen: Danach kann der USB-Stick schon wieder weg sein.
    const bool zu = !berichtSchluessel().isEmpty();
    const QString endung = zu ? berichtsendung() : QStringLiteral(".zip");
    if (pfad.isEmpty()) {
        const QString ort = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        pfad = QFileDialog::getSaveFileName(this, tr("Bericht speichern"), QDir(ort).filePath(tr("Tanzturnier-Fehlerbericht") + endung),
                                            tr("Fehlerbericht (*%1)").arg(endung));
        if (pfad.isEmpty())
            return;
        if (QFileInfo(pfad).suffix().isEmpty())
            pfad += endung;
    }
    stelleZusammen([ich = QPointer(this), pfad, zu](const Bericht &b) {
        const QByteArray d = zu ? verschlossen(b) : b.zip();
        QSaveFile f(pfad);
        bool ok = f.open(QIODevice::WriteOnly);
        if (ok)
            nurFuerBesitzer(f); // ohne Schlüssel liegt er offen da (R4-DS-1)
        ok = ok && f.write(d) == d.size() && f.commit();
        if (ich)
            ich->zeigeErgebnis(b.nummer, ok ? tr("Gespeichert: %1").arg(QDir::toNativeSeparators(pfad)) : tr("Der Bericht ließ sich nicht speichern: %1").arg(f.errorString()));
    });
}

} // namespace tz
