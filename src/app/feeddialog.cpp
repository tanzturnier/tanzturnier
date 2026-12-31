#include "feeddialog.h"

#include "anzeigenamen.h"
#include "systemfarben.h"
#include "upload/zugangsdaten.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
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
      m_oeffentlich{FeedZugang::Oeffentlich, &oeffentlich},
      m_regie{FeedZugang::Regie, &regie}
{
    setWindowTitle(tr("Ergebnisdaten für Grafik und Medien"));
    auto *inhalt = new QWidget; // rollt auf kleinen Bildschirmen, Meldung und Knöpfe bleiben stehen
    auto *layout = new QVBoxLayout(inhalt);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *was = new QLabel(tr("Gibt Startlisten, Runden und Ergebnisse laufend weiter, als Dateien in einem Ordner oder an einen Empfänger im Netz, "
                              "zum Beispiel für die Grafik eines Livestreams. Enthalten sind Namen, Verein, Nation, Startnummer und Ausfälle ohne Grund."),
                           this);
    was->setWordWrap(true);
    layout->addWidget(was);

    m_reiter = new QTabWidget(this);
    layout->addWidget(m_reiter);
    baueTeil(m_oeffentlich, tr("Öffentlich"), tr("Öffentliche Ergebnisdaten schreiben"),
             tr("Kreuze einer Runde erscheinen, sobald die nächste Runde angelegt ist, das Endergebnis erst mit "
                "„Turnier abschließen“."),
             false);
    m_einzelwertungen = new QCheckBox(tr("Einzelne Wertungen mitschreiben (Buchstabe des Wertungsrichters, kein Name)"), this);
    m_einzelwertungen->setChecked(ladeFeedEinstellung(v, FeedZugang::Oeffentlich).einzelwertungen);
    baueTeil(m_regie, tr("Vorab für die Regie"), tr("Ergebnisse vorab schreiben"),
             tr("Wer diesen Ordner lesen kann oder die Daten empfängt, sieht jede Wertung, jede Stichrunde und das Endergebnis vor dem "
                "Saal: Regie, Grafik und alle anderen mit Zugriff. Nur einschalten, wenn sie bis zur Siegerehrung schweigen."),
             true);
    layout->addWidget(m_einzelwertungen);
    m_xml = new QCheckBox(tr("Zusätzlich als XML-Nachrichten schreiben (Runden und Ergebnisse in Standard und Latein)"), this);
    m_xml->setChecked(ladeFeedEinstellung(v, FeedZugang::Oeffentlich).xml);
    layout->addWidget(m_xml);
    auto *format = new QFormLayout;
    m_format = new QComboBox(this);
    m_format->addItem(QStringLiteral("JSON"));
    m_format->addItem(tr("XML-Nachrichten (nur Standard und Latein)"));
    m_format->setToolTip(tr("Für den Betreiber des Empfängers: Bei JSON steht der Schlüssel im Kopf „Authorization: Bearer“, bei XML in „X-API-KEY“."));
    m_format->setCurrentIndex(ladeFeedEinstellung(v, FeedZugang::Oeffentlich).sendenXml);
    format->addRow(tr("Format beim Senden"), m_format);
    layout->addLayout(format);
    const Geheimspeicher &g = geheimspeicher();
    m_merken = new QCheckBox(g.dauerhaftMoeglich() ? tr("Schlüssel im %1 speichern").arg(kernText(g.name()))
                                                   : tr("Schlüssel gilt nur, bis das Programm endet (kein Schlüsselspeicher vorhanden)"), this);
    m_merken->setChecked(g.dauerhaftMoeglich());
    m_merken->setEnabled(g.dauerhaftMoeglich());
    layout->addWidget(m_merken);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addStretch(1);
    auto *aussen = new QVBoxLayout(this);
    aussen->addWidget(rollbar(inhalt, true), 1);
    aussen->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &FeedDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    aussen->addWidget(knoepfe);
    for (const Teil *t : {&m_oeffentlich, &m_regie})
        connect(t->ausgabe, &FeedAusgabe::standGeaendert, this, &FeedDialog::zeigeStand);
    zeigeStand();
    zeigeSchluessel();
}

void FeedDialog::baueTeil(Teil &teil, const QString &titel, const QString &schalter, const QString &erklaerung, bool warnung)
{
    const FeedEinstellung e = ladeFeedEinstellung(m_v, teil.zugang);
    teil.seite = new QWidget(m_reiter);
    auto *seite = new QVBoxLayout(teil.seite);
    m_reiter->addTab(teil.seite, titel);
    auto *hinweis = new QLabel(erklaerung, teil.seite);
    hinweis->setWordWrap(true);
    setzeTextrolle(hinweis, warnung ? Farbrolle::Wartet : Farbrolle::Gedaempft);
    seite->addWidget(hinweis);
    auto *kasten = new QGroupBox(tr("Ordner"), teil.seite);
    seite->addWidget(kasten);
    auto *l = new QVBoxLayout(kasten);
    teil.an = new QCheckBox(schalter, kasten);
    teil.an->setChecked(e.an);
    l->addWidget(teil.an);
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
    baueEmpfaenger(teil, titel);
}

void FeedDialog::baueEmpfaenger(Teil &teil, const QString &titel)
{
    const FeedEinstellung e = ladeFeedEinstellung(m_v, teil.zugang);
    auto *kasten = new QGroupBox(tr("Empfänger im Netz"), teil.seite);
    teil.seite->layout()->addWidget(kasten);
    auto *f = new QFormLayout(kasten);
    teil.senden = new QCheckBox(tr("An diese Adresse senden"), kasten);
    teil.senden->setChecked(e.senden);
    teil.adresse = new QLineEdit(e.adresse, kasten);
    teil.adresse->setPlaceholderText(QStringLiteral("https://grafik.example.org/ergebnisse"));
    teil.adresse->setAccessibleName(titel + QStringLiteral(": ") + tr("Adresse"));
    teil.schluessel = new QLineEdit(kasten);
    teil.schluessel->setEchoMode(QLineEdit::Password);
    teil.schluessel->setInputMethodHints(Qt::ImhHiddenText | Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);
    teil.schluessel->setAccessibleName(titel + QStringLiteral(": ") + tr("Schlüssel"));
    teil.pruefen = new QPushButton(tr("Verbindung prüfen"), kasten);
    teil.pruefen->setAutoDefault(false);
    teil.sendestand = new QLabel(kasten);
    teil.sendestand->setWordWrap(true);
    f->addRow(teil.senden);
    f->addRow(tr("Adresse"), teil.adresse);
    f->addRow(tr("Schlüssel"), teil.schluessel);
    f->addRow(QString(), teil.pruefen);
    f->addRow(teil.sendestand);
    connect(teil.adresse, &QLineEdit::textChanged, this, &FeedDialog::zeigeSchluessel);
    connect(teil.pruefen, &QPushButton::clicked, this, [this, t = &teil] {
        t->pruefen->setEnabled(false);
        t->ausgabe->pruefeEmpfaenger({t->adresse->text().trimmed(), schluessel(*t, true), m_format->currentIndex() == 1});
    });
    connect(&teil.ausgabe->sender(), &FeedSender::geprueft, this, [this, t = &teil](bool ok, const QString &text) {
        t->pruefen->setEnabled(true);
        zeigeMeldung(text, !ok);
    });
}

void FeedDialog::zeigeMeldung(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Erfolg);
    m_meldung->show();
}

QString FeedDialog::schluessel(const Teil &t, bool rueckfrage) const
{
    const QString neu = t.schluessel->text().trimmed(), konto = feedKonto(m_v, t.zugang, t.adresse->text());
    return neu.isEmpty() && !konto.isEmpty() ? geheimspeicher().lies(konto, rueckfrage).value_or(QString()) : neu;
}

void FeedDialog::zeigeSchluessel()
{
    for (const Teil *t : {&m_oeffentlich, &m_regie}) {
        const QString konto = feedKonto(m_v, t->zugang, t->adresse->text());
        const bool da = !konto.isEmpty() && geheimspeicher().lies(konto, false).has_value();
        t->schluessel->setPlaceholderText(da ? tr("gespeichert, leer lassen, um ihn zu behalten") : QString());
    }
}

void FeedDialog::setzeEmpfaenger(FeedZugang z, bool an, const QString &adresse, const QString &schluessel, bool xml)
{
    const Teil &t = z == FeedZugang::Regie ? m_regie : m_oeffentlich;
    t.senden->setChecked(an);
    t.adresse->setText(adresse);
    t.schluessel->setText(schluessel);
    m_format->setCurrentIndex(xml);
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

        const FeedSender &s = t->ausgabe->sender();
        QString senden = tr("Ausgeschaltet.");
        rolle = Farbrolle::Gedaempft;
        if (ladeFeedEinstellung(m_v, t->zugang).senden) {
            if (t->ausgabe->andereDatei()) {
                senden = tr("Diese Datei ist eine Kopie, gesendet wird nur aus dem Original. Mit „OK“ übernimmt sie das Senden.");
                rolle = Farbrolle::Wartet;
            } else if (s.stand() == FeedSender::Stand::Aus) {
                senden = tr("Eingeschaltet, gesendet wird mit der nächsten Änderung.");
            } else {
                senden = s.text();
                if (s.zuletzt().isValid())
                    senden += u' ' + tr("Zuletzt bestätigt um %1 Uhr.").arg(s.zuletzt().toString(QStringLiteral("HH:mm")));
                if (s.stand() == FeedSender::Stand::Fehler)
                    rolle = Farbrolle::Fehler;
            }
        }
        t->sendestand->setText(senden);
        setzeTextrolle(t->sendestand, rolle);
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
    for (const Teil *t : {&m_oeffentlich, &m_regie}) {
        *feld = t->adresse;
        QString grund;
        if (!t->senden->isChecked())
            continue;
        if (!feedAdresse(t->adresse->text(), &grund).isValid())
            return grund;
        *feld = t->schluessel;
        if (schluessel(*t, true).isEmpty())
            return tr("Bitte den Schlüssel des Empfängers eintragen.");
    }
    // Wie bei den Ordnern auch, wenn einer aus ist: Beim Empfänger liegen vielleicht noch Vorabdaten.
    if (const QUrl a = feedAdresse(m_oeffentlich.adresse->text());
        (m_oeffentlich.senden->isChecked() || m_regie.senden->isChecked()) && a.isValid() && a == feedAdresse(m_regie.adresse->text())) {
        *feld = m_regie.adresse;
        return tr("Öffentliche Daten und Vorabdaten für die Regie dürfen nicht an dieselbe Adresse gehen.");
    }
    return {};
}

void FeedDialog::accept()
{
    QLineEdit *feld = nullptr;
    if (const QString m = mangel(&feld); !m.isEmpty()) {
        zeigeMeldung(m, true);
        for (const Teil *t : {&m_oeffentlich, &m_regie})
            if (t->seite->isAncestorOf(feld))
                m_reiter->setCurrentWidget(t->seite);
        feld->setFocus();
        return;
    }
    for (const Teil *t : {&m_oeffentlich, &m_regie}) {
        const QString konto = feedKonto(m_v, t->zugang, t->adresse->text()), neu = t->schluessel->text().trimmed();
        QString fehler;
        if (!konto.isEmpty() && !neu.isEmpty() && !geheimspeicher().schreibe(konto, neu, m_merken->isChecked(), &fehler)) {
            // Er gilt trotzdem für diese Sitzung; ein zweites OK schließt.
            zeigeMeldung(tr("Der Schlüssel ließ sich nicht im %1 speichern (%2). Er gilt nur, bis das Programm endet.")
                             .arg(kernText(geheimspeicher().name()), kernText(fehler)), true);
            m_merken->setChecked(false);
            return;
        }
    }
    for (const Teil *t : {&m_oeffentlich, &m_regie}) {
        speichereFeedEinstellung(m_v, t->zugang,
                                 {t->an->isChecked(), QDir::fromNativeSeparators(t->ordner->text().trimmed()), m_einzelwertungen->isChecked(), m_xml->isChecked(),
                                  t->senden->isChecked(), feedAdresse(t->adresse->text()).isValid() ? t->adresse->text().trimmed() : QString(), // sonst stehen vielleicht Zugangsdaten darin
                                  m_format->currentIndex() == 1}, m_datei);
        t->ausgabe->vonVorn();
        if (t->an->isChecked() || t->senden->isChecked())
            t->ausgabe->ausloesen();
        else
            t->ausgabe->aenderung(); // hält einen wartenden Schreibvorgang an
    }
    QDialog::accept();
}

} // namespace tz
