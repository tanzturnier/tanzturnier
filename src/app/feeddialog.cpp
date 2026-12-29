#include "feeddialog.h"

#include "anzeigenamen.h"
#include "systemfarben.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

namespace {

// Zum Vergleich: ohne Verweise, soweit es den Ordner schon gibt. Groß und klein
// gilt als gleich, wie auf Windows und dem Mac; im Zweifel lieber ablehnen.
QString vergleichspfad(const QString &ordner)
{
    QDir d(QDir::cleanPath(QDir(ordner).absolutePath()));
    QStringList rest;
    while (!d.exists() && !d.isRoot()) {
        rest.prepend(d.dirName());
        d = QDir(QFileInfo(d.path()).path());
    }
    QString p = d.canonicalPath();
    for (const QString &x : rest)
        p += u'/' + x;
    return p.endsWith(u'/') ? p.toLower() : p.toLower() + u'/';
}

} // namespace

FeedDialog::FeedDialog(const Veranstaltung &v, const QString &datei, FeedAusgabe &oeffentlich, FeedAusgabe &regie, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_datei(datei),
      m_oeffentlich{FeedZugang::Oeffentlich, &oeffentlich, nullptr, nullptr, nullptr},
      m_regie{FeedZugang::Regie, &regie, nullptr, nullptr, nullptr}
{
    setWindowTitle(tr("Ergebnisdaten für Grafik und Medien"));
    auto *layout = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Schreibt Startlisten, Runden und Ergebnisse als JSON-Dateien in einen Ordner und hält sie aktuell, zum Beispiel "
                              "für die Grafik eines Livestreams. Enthalten sind Namen, Verein, Nation, Startnummer und Ausfälle ohne Grund."),
                           this);
    was->setWordWrap(true);
    layout->addWidget(was);

    QWidget *offen = baueTeil(m_oeffentlich, tr("Öffentlich"), tr("Öffentliche Ergebnisdaten schreiben"),
                              tr("Kreuze einer Runde erscheinen, sobald die nächste Runde angelegt ist, das Endergebnis erst mit "
                                 "„Turnier abschließen“."),
                              false);
    m_einzelwertungen = new QCheckBox(tr("Einzelne Wertungen mitschreiben (Buchstabe des Wertungsrichters, kein Name)"), this);
    m_einzelwertungen->setChecked(ladeFeedEinstellung(v, FeedZugang::Oeffentlich).einzelwertungen);
    layout->addWidget(offen);
    layout->addWidget(baueTeil(m_regie, tr("Vorab für die Regie"), tr("Ergebnisse vorab schreiben"),
                               tr("Wer diesen Ordner lesen kann, sieht jede Wertung, jede Stichrunde und das Endergebnis vor dem Saal: Regie, "
                                  "Grafik und alle anderen mit Zugriff auf den Ordner. Nur einschalten, wenn sie bis zur Siegerehrung schweigen."),
                               true));
    layout->addWidget(m_einzelwertungen);
    m_xml = new QCheckBox(tr("Zusätzlich als XML-Nachrichten schreiben (Runden und Ergebnisse in Standard und Latein)"), this);
    m_xml->setChecked(ladeFeedEinstellung(v, FeedZugang::Oeffentlich).xml);
    layout->addWidget(m_xml);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    setzeTextrolle(m_meldung, Farbrolle::Fehler);
    m_meldung->hide();
    layout->addWidget(m_meldung);
    layout->addStretch(1);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &FeedDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(knoepfe);
    for (const Teil *t : {&m_oeffentlich, &m_regie})
        connect(t->ausgabe, &FeedAusgabe::standGeaendert, this, &FeedDialog::zeigeStand);
    zeigeStand();
}

QWidget *FeedDialog::baueTeil(Teil &teil, const QString &titel, const QString &schalter, const QString &erklaerung, bool warnung)
{
    const FeedEinstellung e = ladeFeedEinstellung(m_v, teil.zugang);
    auto *kasten = new QGroupBox(titel, this);
    auto *l = new QVBoxLayout(kasten);
    teil.an = new QCheckBox(schalter, kasten);
    teil.an->setChecked(e.an);
    l->addWidget(teil.an);
    auto *hinweis = new QLabel(erklaerung, kasten);
    hinweis->setWordWrap(true);
    setzeTextrolle(hinweis, warnung ? Farbrolle::Wartet : Farbrolle::Gedaempft);
    l->addWidget(hinweis);
    auto *zeile = new QHBoxLayout;
    teil.ordner = new QLineEdit(QDir::toNativeSeparators(e.ordner), kasten);
    teil.ordner->setMinimumWidth(360);
    teil.ordner->setPlaceholderText(tr("Ordner"));
    teil.ordner->setAccessibleName(titel + QStringLiteral(": ") + tr("Ordner"));
    auto *waehlen = new QPushButton(tr("Auswählen …"), kasten);
    waehlen->setAutoDefault(false);
    zeile->addWidget(teil.ordner, 1);
    zeile->addWidget(waehlen);
    l->addLayout(zeile);
    teil.stand = new QLabel(kasten);
    teil.stand->setWordWrap(true);
    l->addWidget(teil.stand);
    connect(waehlen, &QPushButton::clicked, this, [this, ordner = teil.ordner, an = teil.an] {
        const QString o = QFileDialog::getExistingDirectory(this, tr("Ordner für die Ergebnisdaten"), ordner->text());
        if (o.isEmpty())
            return;
        ordner->setText(QDir::toNativeSeparators(o));
        an->setChecked(true);
    });
    return kasten;
}

void FeedDialog::setzeEingaben(FeedZugang z, bool an, const QString &ordner)
{
    const Teil &t = z == FeedZugang::Regie ? m_regie : m_oeffentlich;
    t.an->setChecked(an);
    t.ordner->setText(ordner);
}

void FeedDialog::zeigeStand()
{
    for (const Teil *t : {&m_oeffentlich, &m_regie}) {
        QString text;
        Farbrolle rolle = Farbrolle::Gedaempft;
        if (!ladeFeedEinstellung(m_v, t->zugang).an) {
            const QString alt = ladeFeedEinstellung(m_v, t->zugang).ordner;
            text = !alt.isEmpty() && QFileInfo::exists(alt + u'/' + QLatin1String(kFeedIndex)) ? tr("Ausgeschaltet. Die bisherigen Dateien liegen noch im Ordner.")
                                                                                             : tr("Ausgeschaltet.");
        } else if (t->ausgabe->andereDatei()) {
            text = tr("Diese Datei ist eine Kopie, geschrieben wird nur aus dem Original. Mit „OK“ übernimmt sie das Schreiben.");
            rolle = Farbrolle::Wartet;
        } else if (!t->ausgabe->fehler().isEmpty()) {
            text = kernText(t->ausgabe->fehler());
            rolle = Farbrolle::Fehler;
        } else if (t->ausgabe->zuletzt().isValid()) {
            text = tr("Zuletzt geschrieben um %1 Uhr.").arg(t->ausgabe->zuletzt().toString(QStringLiteral("HH:mm")));
        } else {
            text = tr("Eingeschaltet, geschrieben wird mit der nächsten Änderung.");
        }
        t->stand->setText(text);
        setzeTextrolle(t->stand, rolle);
    }
}

QString FeedDialog::mangel(QLineEdit **feld) const
{
    const QString kennung = QString::fromStdString(m_v.kennung);
    for (const Teil *t : {&m_oeffentlich, &m_regie}) {
        const QString o = t->ordner->text().trimmed();
        *feld = t->ordner;
        if (!t->an->isChecked())
            continue;
        if (o.isEmpty())
            return tr("Bitte einen Ordner angeben.");
        if (QDir::isRelativePath(o))
            return tr("Bitte den vollständigen Pfad des Ordners angeben.");
        if (const QString x = feedOrdnerBelegt(o, kennung, feedZugangName(t->zugang)); !x.isEmpty())
            return kernText(x);
    }
    // Auch wenn einer der beiden aus ist: Der öffentliche Ordner ist vielleicht noch
    // freigegeben, im Ordner der Regie liegen vielleicht noch Dateien.
    const QString offen = m_oeffentlich.ordner->text().trimmed(), regie = m_regie.ordner->text().trimmed();
    if ((m_regie.an->isChecked() || m_oeffentlich.an->isChecked()) && !offen.isEmpty() && !regie.isEmpty()) {
        const QString a = vergleichspfad(offen), b = vergleichspfad(regie);
        if (a.startsWith(b) || b.startsWith(a))
            return tr("Der Ordner für die Regie darf nicht im öffentlichen Ordner liegen und nicht umgekehrt. Sonst wäre das Ergebnis "
                      "vorab öffentlich.");
    }
    return {};
}

void FeedDialog::accept()
{
    QLineEdit *feld = nullptr;
    if (const QString m = mangel(&feld); !m.isEmpty()) {
        m_meldung->setText(m);
        m_meldung->show();
        feld->setFocus();
        return;
    }
    for (const Teil *t : {&m_oeffentlich, &m_regie}) {
        speichereFeedEinstellung(m_v, t->zugang,
                                 {t->an->isChecked(), QDir::fromNativeSeparators(t->ordner->text().trimmed()), m_einzelwertungen->isChecked(), m_xml->isChecked()}, m_datei);
        t->ausgabe->vonVorn();
        if (t->an->isChecked())
            t->ausgabe->ausloesen();
        else
            t->ausgabe->aenderung(); // hält einen wartenden Schreibvorgang an
    }
    QDialog::accept();
}

} // namespace tz
