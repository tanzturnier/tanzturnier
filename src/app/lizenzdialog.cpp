#include "lizenzdialog.h"

#include "diagnoseanbindung.h"

#include "sprache.h"
#include "systemfarben.h"

#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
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
    case Lizenzbefund::KeinGeheimnis:
        return LizenzDialog::tr("Dieses Programm nimmt keine Lizenzen an, weil es selbst gebaut ist. Das geht nur mit den offiziellen Paketen.");
    case Lizenzbefund::Unlesbar:
        return LizenzDialog::tr("Ein Lizenzschlüssel hat 25 Zeichen in fünf Gruppen, zum Beispiel K7Q2M-9XH4T-….");
    case Lizenzbefund::Tippfehler: return LizenzDialog::tr("Im Lizenzschlüssel ist ein Tippfehler.");
    case Lizenzbefund::NameFehlt: return LizenzDialog::tr("Bitte den Namen eintragen, auf den die Lizenz ausgestellt ist.");
    case Lizenzbefund::NeueresFormat: return LizenzDialog::tr("Diese Lizenz braucht eine neuere Fassung des Programms.");
    case Lizenzbefund::PasstNicht:
        return LizenzDialog::tr("Name und Lizenzschlüssel passen nicht zusammen. Den Namen genau so eintragen, wie er in der "
                                "Lizenz-E-Mail steht.");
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

QString lizenzmangel(const Lizenzpruefung &p, Lizenzmodul modul)
{
    if (p.erlaubt(modul))
        return {};
    if (p.befund != Lizenzbefund::Gueltig)
        return befundtext(p);
    for (const Lizenzmodulinfo &i : lizenzmodule())
        if (i.modul == modul)
            return LizenzDialog::tr("Die eingetragene Lizenz enthält das Modul %1 nicht.").arg(i.name);
    return befundtext(p);
}

LizenzDialog::LizenzDialog(QWidget *eltern, const QList<QByteArray> &geheimnisse) : QDialog(eltern), m_geheimnisse(geheimnisse)
{
    setWindowTitle(tr("Programmlizenz"));
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Turniere vorbereiten, auswerten und drucken geht ohne Lizenz, ebenso das Herunterladen von der ESV und "
                              "der WDSF. Eine Lizenz mit dem Modul DTV schaltet das Senden an die ESV frei; das Senden an die WDSF "
                              "(Modul WDSF) ist in Vorbereitung. Dazu gibt sie Anspruch auf Unterstützung. Geprüft wird ohne Internet."),
                           this);
    was->setWordWrap(true);
    l->addWidget(was);

    auto *kasten = new QGroupBox(tr("Eingetragen"), this);
    auto *kl = new QVBoxLayout(kasten);
    m_stand = new QLabel(kasten);
    m_module = new QLabel(kasten);
    // Der Name kommt aus der Lizenz: nie als HTML deuten.
    for (QLabel *w : {m_stand, m_module}) {
        w->setTextFormat(Qt::PlainText); // kurze Zeilen; ohne Umbruch rechnet Qt die Höhe richtig
        w->setTextInteractionFlags(Qt::TextSelectableByMouse);
        kl->addWidget(w);
    }
    m_entfernen = new QPushButton(tr("Lizenz entfernen"), kasten);
    m_entfernen->setAutoDefault(false);
    kl->addWidget(m_entfernen, 0, Qt::AlignLeft);
    l->addWidget(kasten);

    auto *neu = new QGroupBox(tr("Lizenz eintragen"), this);
    auto *nl = new QVBoxLayout(neu);
    auto *felder = new QFormLayout;
    m_name = new QLineEdit(neu);
    m_name->setPlaceholderText(tr("wie in der Lizenz-E-Mail"));
    m_name->setMinimumWidth(320);
    m_eingabe = new QLineEdit(neu);
    m_eingabe->setPlaceholderText(QStringLiteral("XXXXX-XXXXX-XXXXX-XXXXX-XXXXX"));
    m_eingabe->setMaxLength(60);
    schwaerzeImBericht(m_eingabe);
    QFont fest = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    fest.setPointSizeF(m_eingabe->font().pointSizeF());
    m_eingabe->setFont(fest);
    felder->addRow(tr("Name / Verein"), m_name);
    felder->addRow(tr("Lizenzschlüssel"), m_eingabe);
    nl->addLayout(felder);
    m_meldung = new QLabel(neu);
    m_meldung->setTextFormat(Qt::PlainText);
    m_meldung->setWordWrap(true);
    nl->addWidget(m_meldung);
    m_eintragen = new QPushButton(tr("Eintragen"), neu);
    nl->addWidget(m_eintragen, 0, Qt::AlignLeft);
    l->addWidget(neu);

    auto *k = new QDialogButtonBox(QDialogButtonBox::Close, this);
    k->button(QDialogButtonBox::Close)->setAutoDefault(false);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(k);

    connect(m_name, &QLineEdit::textChanged, this, &LizenzDialog::pruefeEingabe);
    connect(m_eingabe, &QLineEdit::textChanged, this, [this](const QString &t) {
        if (t != t.toUpper()) { // groß anzeigen, ohne den Cursor zu versetzen
            const int pos = m_eingabe->cursorPosition();
            m_eingabe->setText(t.toUpper());
            m_eingabe->setCursorPosition(pos);
        }
        pruefeEingabe();
    });
    connect(m_eintragen, &QPushButton::clicked, this, [this] {
        speichereLizenz(m_name->text(), m_eingabe->text());
        m_name->clear();
        m_eingabe->clear();
        zeigeStand();
    });
    connect(m_entfernen, &QPushButton::clicked, this, [this] {
        // Zurück in die Felder statt fragen: Wer sich verklickt, trägt sie gleich wieder ein.
        const GespeicherteLizenz alt = gespeicherteLizenz();
        speichereLizenz({}, {});
        m_name->setText(alt.inhaber);
        m_eingabe->setText(alt.schluessel);
        zeigeStand();
    });
    zeigeStand();
    pruefeEingabe();
}

void LizenzDialog::setzeTurniertag(const QDate &tag)
{
    m_turniertag = tag;
    pruefeEingabe();
}

QString LizenzDialog::standText() const
{
    return m_stand->text() + QLatin1Char('\n') + m_module->text();
}

void LizenzDialog::zeigeStand()
{
    const GespeicherteLizenz g = gespeicherteLizenz();
    const Lizenzpruefung p = pruefeLizenz(g.inhaber, g.schluessel, m_geheimnisse, QDate::currentDate());
    QStringList z{befundtext(p)};
    if (p.echt()) {
        z << tr("Inhaber: %1").arg(p.lizenz.inhaber) << tr("Laufzeit: %1").arg(laufzeit(p.lizenz));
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
    m_entfernen->setVisible(!g.schluessel.isEmpty());
}

void LizenzDialog::pruefeEingabe()
{
    const Lizenzpruefung p = pruefeLizenz(m_name->text(), m_eingabe->text(), m_geheimnisse, QDate::currentDate());
    const bool brauchbar = p.befund == Lizenzbefund::Gueltig || p.befund == Lizenzbefund::NochNicht
                           || (m_turniertag.isValid()
                               && pruefeLizenz(m_name->text(), m_eingabe->text(), m_geheimnisse, m_turniertag).befund == Lizenzbefund::Gueltig);
    m_eintragen->setEnabled(brauchbar);
    // Noch beim Tippen des Schlüssels nicht meckern
    const QString roh = QString(m_eingabe->text()).remove(QRegularExpression(QStringLiteral("[\\s\\-]")));
    m_meldung->setVisible(p.befund != Lizenzbefund::Fehlt && !(p.befund == Lizenzbefund::Unlesbar && roh.size() < 25));
    m_meldung->setText(p.echt() ? befundtext(p) + QLatin1Char('\n') + lizenzzeile(p) : befundtext(p));
    setzeTextrolle(m_meldung, rolle(p.befund));
}

} // namespace tz
