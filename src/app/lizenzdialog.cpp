#include "lizenzdialog.h"

#include "sprache.h"
#include "systemfarben.h"

#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

namespace {

QString tag(const QDate &d)
{
    return anzeigeLocale().toString(d, datumsmuster(QStringLiteral("dd.MM.yyyy")));
}

QString laufzeit(const Lizenz &l)
{
    return l.bis.isValid() ? LizenzDialog::tr("%1 bis %2").arg(tag(l.ab), tag(l.bis))
                           : LizenzDialog::tr("ab %1, unbefristet").arg(tag(l.ab));
}

QString befundtext(const Lizenzpruefung &p)
{
    switch (p.befund) {
    case Lizenzbefund::Gueltig: return LizenzDialog::tr("Die Lizenz ist gültig.");
    case Lizenzbefund::Fehlt: return LizenzDialog::tr("Keine Lizenz eingetragen.");
    case Lizenzbefund::KeinAussteller:
        return LizenzDialog::tr("Dieses Programm nimmt keine Lizenzen an, weil es selbst gebaut ist. Das geht nur mit den offiziellen Paketen.");
    case Lizenzbefund::Unlesbar:
        return LizenzDialog::tr("Das ist kein vollständiger Lizenzschlüssel. Er beginnt mit „TZ1.“ und muss ganz kopiert sein.");
    case Lizenzbefund::NeueresFormat: return LizenzDialog::tr("Diese Lizenz braucht eine neuere Fassung des Programms.");
    case Lizenzbefund::Unterschrift:
        return LizenzDialog::tr("Der Lizenzschlüssel ist nicht echt oder wurde beim Kopieren verändert.");
    case Lizenzbefund::NochNicht: return LizenzDialog::tr("Die Lizenz gilt erst ab %1.").arg(tag(p.lizenz.ab));
    case Lizenzbefund::Abgelaufen: return LizenzDialog::tr("Die Lizenz ist am %1 abgelaufen.").arg(tag(p.lizenz.bis));
    }
    return {};
}

Farbrolle rolle(Lizenzbefund b)
{
    switch (b) {
    case Lizenzbefund::Gueltig: return Farbrolle::Erfolg;
    case Lizenzbefund::Fehlt: return Farbrolle::Gedaempft;
    case Lizenzbefund::NochNicht:
    case Lizenzbefund::Abgelaufen: return Farbrolle::Wartet;
    default: return Farbrolle::Fehler;
    }
}

} // namespace

QString lizenzzeile(const Lizenzpruefung &p)
{
    return p.echt() ? LizenzDialog::tr("Lizenz für %1 (%2)").arg(p.lizenz.inhaber, laufzeit(p.lizenz)) : QString();
}

QString lizenzablaufHinweis(const Lizenzpruefung &p, const QDate &heute)
{
    if (p.befund == Lizenzbefund::Abgelaufen)
        return LizenzDialog::tr("abgelaufen");
    if (p.befund != Lizenzbefund::Gueltig || !p.lizenz.bis.isValid())
        return {};
    const qint64 tage = heute.daysTo(p.lizenz.bis);
    return tage > 30   ? QString()
           : tage == 0 ? LizenzDialog::tr("läuft heute ab")
           : tage == 1 ? LizenzDialog::tr("läuft morgen ab")
                       : LizenzDialog::tr("läuft in %1 Tagen ab").arg(tage);
}

LizenzDialog::LizenzDialog(QWidget *eltern, const QList<QByteArray> &aussteller) : QDialog(eltern), m_aussteller(aussteller)
{
    setWindowTitle(tr("Lizenz"));
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Turniere vorbereiten, auswerten und drucken geht ohne Lizenz. Eine Lizenz schaltet die Anbindung an "
                              "Verbände frei (in Vorbereitung) und gibt Anspruch auf Unterstützung. Geprüft wird ohne Internet."),
                           this);
    was->setWordWrap(true);
    l->addWidget(was);

    auto *kasten = new QGroupBox(tr("Eingetragen"), this);
    auto *kl = new QVBoxLayout(kasten);
    m_stand = new QLabel(kasten);
    m_module = new QLabel(kasten);
    // Der Name kommt aus der Lizenz: nie als HTML deuten.
    for (QLabel *w : {m_stand, m_module}) {
        w->setTextFormat(Qt::PlainText);
        w->setWordWrap(true);
        w->setTextInteractionFlags(Qt::TextSelectableByMouse);
        kl->addWidget(w);
    }
    m_entfernen = new QPushButton(tr("Lizenz entfernen"), kasten);
    m_entfernen->setAutoDefault(false);
    kl->addWidget(m_entfernen, 0, Qt::AlignLeft);
    l->addWidget(kasten);

    auto *neu = new QGroupBox(tr("Neuer Lizenzschlüssel"), this);
    auto *nl = new QVBoxLayout(neu);
    m_eingabe = new QPlainTextEdit(neu);
    m_eingabe->setPlaceholderText(tr("Schlüssel aus der E-Mail hier einfügen"));
    m_eingabe->setWordWrapMode(QTextOption::WrapAnywhere);
    m_eingabe->setTabChangesFocus(true);
    m_eingabe->setMinimumSize(460, 90);
    nl->addWidget(m_eingabe);
    m_meldung = new QLabel(neu);
    m_meldung->setTextFormat(Qt::PlainText);
    m_meldung->setWordWrap(true);
    nl->addWidget(m_meldung);
    auto *zeile = new QHBoxLayout;
    m_eintragen = new QPushButton(tr("Eintragen"), neu);
    auto *datei = new QPushButton(tr("Aus Datei …"), neu);
    datei->setAutoDefault(false);
    zeile->addWidget(m_eintragen);
    zeile->addWidget(datei);
    zeile->addStretch(1);
    nl->addLayout(zeile);
    l->addWidget(neu, 1);

    auto *k = new QDialogButtonBox(QDialogButtonBox::Close, this);
    k->button(QDialogButtonBox::Close)->setAutoDefault(false);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(k);

    connect(m_eingabe, &QPlainTextEdit::textChanged, this, &LizenzDialog::pruefeEingabe);
    connect(datei, &QPushButton::clicked, this, &LizenzDialog::ausDatei);
    connect(m_eintragen, &QPushButton::clicked, this, [this] {
        speichereLizenz(m_eingabe->toPlainText());
        m_eingabe->clear();
        zeigeStand();
    });
    connect(m_entfernen, &QPushButton::clicked, this, [this] {
        // Zurück ins Feld statt fragen: Wer sich vertippt, trägt sie gleich wieder ein.
        const QString alt = gespeicherteLizenz();
        speichereLizenz({});
        m_eingabe->setPlainText(alt);
        zeigeStand();
    });
    zeigeStand();
    pruefeEingabe();
}

QString LizenzDialog::standText() const
{
    return m_stand->text() + QLatin1Char('\n') + m_module->text();
}

void LizenzDialog::zeigeStand()
{
    const QString text = gespeicherteLizenz();
    const Lizenzpruefung p = pruefeLizenz(text, m_aussteller, QDate::currentDate());
    QStringList z{befundtext(p)};
    if (p.echt()) {
        z << tr("Inhaber: %1").arg(p.lizenz.inhaber) << tr("Laufzeit: %1").arg(laufzeit(p.lizenz));
        if (!p.lizenz.nummer.isEmpty())
            z << tr("Nummer: %1").arg(p.lizenz.nummer);
    }
    m_stand->setText(z.join(QLatin1Char('\n')));
    setzeTextrolle(m_stand, p.befund == Lizenzbefund::Gueltig ? Farbrolle::Keine : rolle(p.befund));

    QStringList m;
    QStringList unbekannt = p.lizenz.module;
    for (const Lizenzmodulinfo &i : lizenzmodule()) {
        m << (p.erlaubt(i.modul) ? tr("%1: freigeschaltet") : tr("%1: nicht freigeschaltet")).arg(i.name);
        unbekannt.removeAll(i.kennung);
    }
    for (const QString &u : std::as_const(unbekannt))
        m << tr("%1: in dieser Fassung des Programms noch nicht enthalten").arg(u);
    m_module->setText(m.join(QLatin1Char('\n')));
    m_entfernen->setVisible(!text.isEmpty());
}

void LizenzDialog::pruefeEingabe()
{
    const Lizenzpruefung p = pruefeLizenz(m_eingabe->toPlainText(), m_aussteller, QDate::currentDate());
    const bool brauchbar = p.befund == Lizenzbefund::Gueltig || p.befund == Lizenzbefund::NochNicht;
    m_eintragen->setEnabled(brauchbar);
    m_meldung->setVisible(p.befund != Lizenzbefund::Fehlt);
    m_meldung->setText(p.echt() ? befundtext(p) + QLatin1Char('\n') + lizenzzeile(p) : befundtext(p));
    setzeTextrolle(m_meldung, rolle(p.befund));
}

void LizenzDialog::ausDatei()
{
    const QString pfad = QFileDialog::getOpenFileName(this, tr("Lizenz öffnen"), QString(),
                                                      tr("Lizenz (*.tzlizenz *.txt);;Alle Dateien (*)"));
    if (pfad.isEmpty())
        return;
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Lizenz"), tr("Die Datei lässt sich nicht lesen: %1").arg(f.errorString()));
        return;
    }
    m_eingabe->setPlainText(QString::fromUtf8(f.read(100'000)));
}

} // namespace tz
