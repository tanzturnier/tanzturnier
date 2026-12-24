#include "generatorfenster.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateEdit>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

namespace tz {

namespace {
enum Laufzeit { Monate, Tage, Datum, Unbefristet };

// Kennwort abfragen, beim Anlegen zweimal. Leer = abgebrochen.
QString frageKennwort(QWidget *eltern, const QString &ordner, bool neu, const QString &fehler)
{
    QDialog d(eltern);
    d.setWindowTitle(neu ? QStringLiteral("Geheimnis anlegen") : QStringLiteral("Geheimnis öffnen"));
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(neu ? QStringLiteral("Hier liegt noch kein Geheimnis. Es wird ein neues angelegt in\n%1\n\n"
                                                 "Das Kennwort schützt das Geheimnis und lässt sich nicht wiederherstellen. Sichere "
                                                 "Kennwort und Ordner getrennt voneinander.")
                                      .arg(QDir::toNativeSeparators(ordner))
                                : QStringLiteral("Kennwort des Geheimnisses in\n%1").arg(QDir::toNativeSeparators(ordner)),
                            &d);
    text->setWordWrap(true);
    l->addWidget(text);
    auto *f = new QFormLayout;
    auto *eins = new QLineEdit(&d);
    auto *zwei = new QLineEdit(&d);
    eins->setEchoMode(QLineEdit::Password);
    zwei->setEchoMode(QLineEdit::Password);
    eins->setMinimumWidth(280);
    f->addRow(QStringLiteral("Kennwort"), eins);
    if (neu)
        f->addRow(QStringLiteral("Wiederholen"), zwei);
    zwei->setVisible(neu);
    l->addLayout(f);
    auto *meldung = new QLabel(fehler, &d);
    meldung->setWordWrap(true);
    l->addWidget(meldung);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    l->addWidget(k);
    const auto pruefe = [=] {
        const bool lang = eins->text().size() >= (neu ? Aussteller::kKennwortMindestens : 1);
        const bool gleich = !neu || eins->text() == zwei->text();
        k->button(QDialogButtonBox::Ok)->setEnabled(lang && gleich);
        if (neu)
            meldung->setText(!lang      ? QStringLiteral("Mindestens %1 Zeichen.").arg(Aussteller::kKennwortMindestens)
                             : !gleich ? QStringLiteral("Die Kennwörter sind verschieden.")
                                       : QString());
    };
    QObject::connect(eins, &QLineEdit::textChanged, &d, pruefe);
    QObject::connect(zwei, &QLineEdit::textChanged, &d, pruefe);
    QObject::connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    pruefe();
    return d.exec() == QDialog::Accepted ? eins->text() : QString();
}
} // namespace

Generatorfenster::Generatorfenster(const QString &ordner, QWidget *eltern) : QWidget(eltern), m_ordner(ordner)
{
    setWindowTitle(QStringLiteral("Tanzturnier – Lizenzgenerator"));
    auto *l = new QVBoxLayout(this);

    auto *angaben = new QGroupBox(QStringLiteral("Neue Lizenz"), this);
    auto *f = new QFormLayout(angaben);
    m_inhaber = new QLineEdit(angaben);
    m_inhaber->setPlaceholderText(QStringLiteral("Name oder Verein, so wie der Kunde ihn eintragen soll"));
    m_inhaber->setMinimumWidth(420);
    f->addRow(QStringLiteral("Inhaber"), m_inhaber);
    auto *module = new QHBoxLayout;
    for (const Lizenzmodulinfo &i : lizenzmodule()) {
        auto *c = new QCheckBox(i.name, angaben);
        c->setProperty("kennung", i.kennung);
        connect(c, &QCheckBox::toggled, this, &Generatorfenster::rechneEnde);
        module->addWidget(c);
        m_module << c;
    }
    module->addStretch(1);
    f->addRow(QStringLiteral("Module"), module);
    m_ab = new QDateEdit(QDate::currentDate(), angaben);
    m_bis = new QDateEdit(angaben);
    m_ab->setMinimumDate(lizenzBeginnFruehestens());
    for (QDateEdit *d : {m_ab, m_bis}) {
        d->setCalendarPopup(true);
        d->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    }
    f->addRow(QStringLiteral("Gültig ab"), m_ab);
    auto *zeit = new QHBoxLayout;
    m_zahl = new QSpinBox(angaben);
    m_zahl->setRange(1, 3660);
    m_zahl->setValue(12);
    m_laufzeit = new QComboBox(angaben);
    m_laufzeit->addItem(QStringLiteral("Monate"), Monate);
    m_laufzeit->addItem(QStringLiteral("Tage"), Tage);
    m_laufzeit->addItem(QStringLiteral("bis zum Datum"), Datum);
    m_laufzeit->addItem(QStringLiteral("unbefristet"), Unbefristet);
    zeit->addWidget(m_zahl);
    zeit->addWidget(m_laufzeit);
    zeit->addStretch(1);
    f->addRow(QStringLiteral("Laufzeit"), zeit);
    f->addRow(QStringLiteral("Letzter Tag"), m_bis);
    m_ausstellen = new QPushButton(QStringLiteral("Lizenz ausstellen"), angaben);
    f->addRow(QString(), m_ausstellen);
    l->addWidget(angaben);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->addWidget(m_meldung);
    m_ergebnis = new QLabel(this);
    m_ergebnis->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QFont gross(QStringLiteral("monospace"));
    gross.setStyleHint(QFont::Monospace);
    gross.setPointSizeF(font().pointSizeF() * 1.6);
    m_ergebnis->setFont(gross);
    m_ergebnis->setMinimumHeight(QFontMetrics(gross).height() + 12);
    l->addWidget(m_ergebnis);
    auto *unten = new QHBoxLayout;
    m_kopieren = new QPushButton(QStringLiteral("Name und Schlüssel kopieren"), this);
    auto *zeige = new QPushButton(QStringLiteral("Ordner öffnen"), this);
    unten->addWidget(m_kopieren);
    unten->addStretch(1);
    unten->addWidget(zeige);
    l->addLayout(unten);
    l->addStretch(1);

    auto *bau = new QGroupBox(QStringLiteral("Für den Bau (TANZTURNIER_LIZENZ_GEHEIMNIS)"), this);
    auto *bl = new QHBoxLayout(bau);
    m_pruefzeichen = new QLabel(bau);
    m_pruefzeichen->setWordWrap(true);
    auto *geheim = new QPushButton(QStringLiteral("Geheimnis kopieren"), bau);
    bl->addWidget(m_pruefzeichen, 1);
    bl->addWidget(geheim);
    l->addWidget(bau);

    connect(m_inhaber, &QLineEdit::textChanged, this, &Generatorfenster::rechneEnde);
    connect(m_ab, &QDateEdit::dateChanged, this, &Generatorfenster::rechneEnde);
    connect(m_bis, &QDateEdit::dateChanged, this, &Generatorfenster::rechneEnde);
    connect(m_zahl, &QSpinBox::valueChanged, this, &Generatorfenster::rechneEnde);
    connect(m_laufzeit, &QComboBox::currentIndexChanged, this, &Generatorfenster::rechneEnde);
    connect(m_ausstellen, &QPushButton::clicked, this, &Generatorfenster::stelleAus);
    connect(m_kopieren, &QPushButton::clicked, this, [this] {
        QGuiApplication::clipboard()->setText(QStringLiteral("Inhaber: %1\nLizenzschlüssel: %2\n")
                                                  .arg(m_kopieren->property("inhaber").toString(), m_ergebnis->text()));
    });
    connect(geheim, &QPushButton::clicked, this, [this] {
        QGuiApplication::clipboard()->setText(m_aussteller.geheimnisText());
        m_meldung->setText(QStringLiteral("Geheimnis in der Zwischenablage. Nur als Secret bei GitHub oder in der Umgebung des "
                                          "Baurechners einfügen, nirgends sonst."));
    });
    connect(zeige, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_ordner)); });
    m_kopieren->setEnabled(false);
    rechneEnde();
}

bool Generatorfenster::oeffne()
{
    QString fehler;
    while (!m_aussteller.offen()) {
        const bool neu = !Aussteller::vorhanden(m_ordner);
        const QString k = frageKennwort(this, m_ordner, neu, fehler);
        if (k.isEmpty())
            return false;
        if (neu && !Aussteller::erzeuge(m_ordner, k, &fehler)) {
            QMessageBox::warning(this, windowTitle(), fehler);
            continue;
        }
        m_aussteller.oeffne(m_ordner, k, &fehler);
    }
    m_pruefzeichen->setText(QStringLiteral("Prüfzeichen %1. Dasselbe zeigt CMake beim Konfigurieren, wenn das Geheimnis stimmt.")
                                .arg(m_aussteller.pruefzeichen()));
    return true;
}

void Generatorfenster::rechneEnde()
{
    const int art = m_laufzeit->currentData().toInt();
    m_zahl->setEnabled(art == Monate || art == Tage);
    m_bis->setEnabled(art == Datum);
    if (art == Monate || art == Tage) {
        const QSignalBlocker still(m_bis);
        m_bis->setDate(art == Monate ? lizenzendeNachMonaten(m_ab->date(), m_zahl->value())
                                     : lizenzendeNachTagen(m_ab->date(), m_zahl->value()));
    }
    const bool modul = std::any_of(m_module.begin(), m_module.end(), [](const QCheckBox *c) { return c->isChecked(); });
    m_ausstellen->setEnabled(!m_inhaber->text().trimmed().isEmpty() && modul
                             && (art == Unbefristet || m_bis->date() >= m_ab->date()));
}

void Generatorfenster::stelleAus()
{
    Lizenz z;
    z.inhaber = m_inhaber->text();
    for (const QCheckBox *c : std::as_const(m_module))
        if (c->isChecked())
            z.module << c->property("kennung").toString();
    z.ab = m_ab->date();
    if (m_laufzeit->currentData().toInt() != Unbefristet)
        z.bis = m_bis->date();
    QString nummer, fehler;
    const QString s = m_aussteller.stelleAus(z, &nummer, &fehler);
    m_meldung->setText(s.isEmpty() ? fehler
                                   : QStringLiteral("Lizenz %1 für „%2“ ausgestellt und in lizenzen.csv eingetragen. Der Kunde trägt "
                                                    "den Namen genau so ein; Groß- und Kleinschreibung, Leer- und Satzzeichen zählen nicht.")
                                         .arg(nummer, z.inhaber.simplified()));
    m_ergebnis->setText(s);
    m_kopieren->setProperty("inhaber", z.inhaber.simplified());
    m_kopieren->setEnabled(!s.isEmpty());
}

} // namespace tz
