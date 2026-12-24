#include "wdsfturnier.h"

#include "anzeigenamen.h"
#include "seiten.h" // anzeigeTitel()
#include "flaggen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include "kern/regelfassung.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

QString wdsfUebernahmeText(const WdsfImportbericht &b, const WdsfUebernahme &was, bool mitHinweisen)
{
    QStringList z;
    if (was.offizielle) {
        z << (b.gerichtGesetzt ? WdsfTurnierDialog::tr("Wertungsgericht: wird nach der WDSF zugeteilt, %n Wertungsrichter neu in der Liste.",
                                                       nullptr, b.wertungsrichterNeu)
                               : WdsfTurnierDialog::tr("Wertungsgericht: keine Änderung."));
        if (b.offizielleNeu > 0)
            z << WdsfTurnierDialog::tr("Offizielle: %n neu in der Liste.", nullptr, b.offizielleNeu);
    }
    if (was.startliste) {
        z << WdsfTurnierDialog::tr("Startliste: %1 neue Meldungen, davon %2 neu in der Starterliste.").arg(b.meldungen).arg(b.paare);
        if (b.nummernGeaendert > 0)
            z << WdsfTurnierDialog::tr("Startnummern: %n an die WDSF angeglichen.", nullptr, b.nummernGeaendert);
        if (b.ergaenzt > 0)
            z << WdsfTurnierDialog::tr("Bekannte Starter: bei %n MIN, Kennung der WDSF oder Land nachgetragen.", nullptr, b.ergaenzt);
    }
    if (mitHinweisen && !b.hinweise.isEmpty())
        z << QString() << b.hinweise;
    return z.join(QLatin1Char('\n'));
}

void zeigeWdsfBericht(QWidget *eltern, const QString &titel, const QString &zusammenfassung, const QStringList &hinweise)
{
    if (hinweise.isEmpty()) {
        Systemmeldung::information(eltern, titel, zusammenfassung);
        return;
    }
    QDialog d(eltern);
    d.setWindowTitle(titel);
    auto *layout = new QVBoxLayout(&d);
    auto *kopf = new QLabel(zusammenfassung, &d);
    kopf->setWordWrap(true);
    layout->addWidget(kopf);
    layout->addWidget(new QLabel(WdsfTurnierDialog::tr("Hinweise (%1):").arg(hinweise.size()), &d));
    auto *feld = new QPlainTextEdit(hinweise.join(QStringLiteral("\n\n")), &d);
    feld->setReadOnly(true);
    feld->setMinimumSize(560, 220);
    layout->addWidget(feld, 1);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok, &d);
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    layout->addWidget(knoepfe);
    d.resize(640, 420);
    d.exec();
}

WdsfTurnierDialog::WdsfTurnierDialog(const QString &token, const Veranstaltung &v, int turnierId, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnierId(turnierId), m_lader(m_client)
{
    setWindowTitle(tr("WDSF: Offizielle und Startliste übernehmen"));
    m_client.setzeToken(token);
    auto *layout = new QVBoxLayout(this);
    const Turnier *t = turnier();
    const int index = t ? static_cast<int>(t - m_v.turniere.data()) : -1;

    auto *kopf = new QLabel(tr("Turnier: %1").arg(t ? anzeigeTitel(*t, index) : QString()), this);
    setzeTextrolle(kopf, Farbrolle::Keine, true);
    layout->addWidget(kopf);
    auto *erklaerung = new QLabel(tr("Holt Wertungsrichter, Chairperson und gemeldete Paare oder Formationen des Wettbewerbs aus der WDSF-Datenbank. Bekannte "
                                     "Personen, Paare und Teams werden wiedererkannt und ergänzt; niemand wird entfernt oder abgemeldet. Es wird nur "
                                     "gelesen, nichts an die WDSF gesendet."),
                                  this);
    erklaerung->setWordWrap(true);
    layout->addWidget(erklaerung);

    auto *form = new QFormLayout;
    m_nummer = new QLineEdit(this);
    m_nummer->setValidator(new QIntValidator(1, 99999999, this));
    m_nummer->setPlaceholderText(tr("Nummer des Wettbewerbs bei der WDSF"));
    if (t && verbandDesTurniers(*t) == Verband::WDSF && QString::fromStdString(t->turnierNummer).toInt() > 0)
        m_nummer->setText(QString::fromStdString(t->turnierNummer));
    form->addRow(tr("Wettbewerb"), m_nummer);
    m_liste = new QComboBox(this);
    m_liste->setMinimumWidth(460);
    m_liste->addItem(tr("Wettbewerbe am Tag des Turniers werden gesucht …"), 0);
    m_liste->setEnabled(false);
    form->addRow(tr("oder wählen"), m_liste);
    m_offizielle = new QCheckBox(tr("Offizielle (Wertungsgericht, Chairperson)"), this);
    m_startliste = new QCheckBox(tr("Startliste (Paare oder Formationen mit Startnummer)"), this);
    m_offizielle->setChecked(true);
    m_startliste->setChecked(true);
    form->addRow(tr("Übernehmen"), m_offizielle);
    form->addRow(QString(), m_startliste);
    layout->addLayout(form);

    auto *zeile = new QHBoxLayout;
    m_abrufen = new QPushButton(tr("Abrufen und vergleichen"), this);
    zeile->addWidget(m_abrufen);
    m_fortschritt = new QProgressBar(this);
    m_fortschritt->hide();
    zeile->addWidget(m_fortschritt, 1);
    zeile->addStretch();
    layout->addLayout(zeile);

    m_vorschau = new QPlainTextEdit(this);
    m_vorschau->setReadOnly(true);
    m_vorschau->setPlaceholderText(tr("Nach dem Abruf steht hier, was sich im Turnier ändern würde."));
    m_vorschau->setMinimumHeight(180);
    layout->addWidget(m_vorschau, 1);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_uebernehmen = knoepfe->addButton(tr("Übernehmen"), QDialogButtonBox::AcceptRole);
    layout->addWidget(knoepfe);

    const auto veraltet = [this] { // andere Eingabe: die Vorschau gilt nicht mehr
        if (m_laedt)
            return;
        m_geladen = false;
        m_vorschau->clear();
        aktualisiere();
    };
    connect(m_nummer, &QLineEdit::textChanged, this, veraltet);
    connect(m_offizielle, &QCheckBox::toggled, this, veraltet);
    connect(m_startliste, &QCheckBox::toggled, this, veraltet);
    connect(m_liste, &QComboBox::activated, this, [this](int i) {
        if (const int id = m_liste->itemData(i).toInt(); id > 0)
            m_nummer->setText(QString::number(id));
    });
    connect(m_abrufen, &QPushButton::clicked, this, &WdsfTurnierDialog::rufeAb);
    connect(m_uebernehmen, &QPushButton::clicked, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &WdsfTurnierDialog::reject);

    connect(&m_lader, &WdsfVeranstaltungslader::fortschritt, this, [this](int erledigt, int gesamt) {
        m_fortschritt->setRange(0, gesamt);
        m_fortschritt->setValue(erledigt);
    });
    connect(&m_lader, &WdsfVeranstaltungslader::fehlgeschlagen, this, [this](const QString &text) {
        m_laedt = false;
        m_fortschritt->hide();
        zeige(text, true);
        aktualisiere();
    });
    connect(&m_lader, &WdsfVeranstaltungslader::datenGeladen, this, [this](const WdsfVeranstaltungsdaten &daten) {
        m_laedt = false;
        m_fortschritt->hide();
        const Turnier *t = turnier();
        if (daten.wettbewerbe.isEmpty() || !t)
            return;
        m_daten = daten.wettbewerbe.first();
        // Vorschau auf einer Kopie; übernommen wird später in den dann aktuellen Stand.
        Veranstaltung kopie = m_v;
        WdsfImportbericht b;
        Turnier &ziel = kopie.turniere[static_cast<size_t>(t - m_v.turniere.data())];
        uebernimmWdsfWettbewerb(kopie, ziel, m_daten, auswahl(), b, [this](const QString &land) { return kuerzel(land); });
        m_vorschau->setPlainText(wdsfUebernahmeText(b, auswahl()));
        m_geladen = true;
        const WdsfWettbewerb &w = m_daten.wettbewerb;
        zeige(tr("Abgerufen: %1, %2 Offizielle, %3 Teilnehmer.").arg(w.name).arg(m_daten.offizielle.size()).arg(m_daten.teilnehmer.size()));
        aktualisiere();
    });
    aktualisiere();
    QMetaObject::invokeMethod(this, &WdsfTurnierDialog::sucheWettbewerbe, Qt::QueuedConnection);
}

const Turnier *WdsfTurnierDialog::turnier() const
{
    for (const Turnier &t : m_v.turniere)
        if (t.id == m_turnierId)
            return &t;
    return nullptr;
}

WdsfUebernahme WdsfTurnierDialog::auswahl() const
{
    return {m_offizielle->isChecked(), m_startliste->isChecked()};
}

QString WdsfTurnierDialog::kuerzel(const QString &land) const
{
    const QString eigen = laenderkennung(land.toStdString());
    return eigen.isEmpty() ? m_kuerzel.value(land.toLower()) : eigen;
}

void WdsfTurnierDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

void WdsfTurnierDialog::aktualisiere()
{
    const bool wahl = m_offizielle->isChecked() || m_startliste->isChecked();
    m_nummer->setEnabled(!m_laedt);
    m_offizielle->setEnabled(!m_laedt);
    m_startliste->setEnabled(!m_laedt);
    m_abrufen->setEnabled(!m_laedt && wahl && m_nummer->text().toInt() > 0 && turnier());
    m_uebernehmen->setEnabled(!m_laedt && m_geladen);
}

void WdsfTurnierDialog::sucheWettbewerbe()
{
    const Turnier *t = turnier();
    const QDate tag = QDate::fromString(QString::fromStdString(t && !t->datum.empty() ? t->datum : m_v.datumVon).left(10), Qt::ISODate);
    if (!t || !tag.isValid() || !m_client.hatToken()) {
        m_liste->setItemText(0, tr("Kein Datum am Turnier: bitte die Nummer eintragen."));
        return;
    }
    if (m_kuerzel.isEmpty())
        m_client.laender([this](const WdsfErgebnis<QList<WdsfLand>> &e) {
            for (const WdsfLand &l : e.wert)
                if (const QString k = laenderkennung(l.iso2.toStdString()); !k.isEmpty())
                    m_kuerzel.insert(l.name.toLower(), k);
        });
    WdsfWettbewerbFilter f;
    f.von = f.bis = tag;
    const QString wettbewerbsart = QString::fromStdString(t->wettbewerbsart);
    const QString art = QString::fromStdString(t->turnierart), gruppe = QString::fromStdString(t->startgruppe),
                  ort = QString::fromStdString(m_v.turnierstaette.ort);
    m_client.wettbewerbe(f, [this, wettbewerbsart, art, gruppe, ort, tag](const WdsfErgebnis<QList<WdsfWettbewerb>> &e) {
        m_liste->clear();
        if (!e.ok()) {
            m_liste->addItem(tr("Suche fehlgeschlagen: bitte die Nummer eintragen."), 0);
            zeige(e.fehler.text, true);
            return;
        }
        // Passende zuerst: gleiche Turnierart und Startgruppe, dann gleicher Ort.
        QList<WdsfWettbewerb> l;
        for (const WdsfWettbewerb &w : e.wert)
            if (wdsfWettbewerbsart(w.disziplin) == wettbewerbsart && wdsfTurnierart(w.disziplin) == art && wdsfStartgruppe(w.altersgruppe).compare(gruppe, Qt::CaseInsensitive) == 0)
                l << w;
        std::stable_sort(l.begin(), l.end(), [&](const WdsfWettbewerb &a, const WdsfWettbewerb &b) {
            const bool ao = a.ort.compare(ort, Qt::CaseInsensitive) == 0, bo = b.ort.compare(ort, Qt::CaseInsensitive) == 0;
            return ao != bo ? ao : a.ort.compare(b.ort, Qt::CaseInsensitive) < 0;
        });
        m_liste->addItem(l.isEmpty() ? tr("Kein passender Wettbewerb am %1 gefunden").arg(tag.toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))))
                                     : tr("%n passende(r) Wettbewerb(e) – bitte wählen", nullptr, static_cast<int>(l.size())),
                         0);
        for (const WdsfWettbewerb &w : l)
            m_liste->addItem(QStringLiteral("%1 (%2) – %3 – %4").arg(w.ort, w.land, w.name).arg(w.id), w.id);
        m_liste->setEnabled(!l.isEmpty());
        // Eingetragene Nummer zeigen; ohne Nummer einen eindeutigen Treffer am Ort vorschlagen.
        const int nummer = m_nummer->text().toInt();
        int amOrt = 0, treffer = -1;
        for (int i = 0; i < l.size(); ++i) {
            if (l.at(i).id == nummer)
                m_liste->setCurrentIndex(i + 1);
            if (l.at(i).ort.compare(ort, Qt::CaseInsensitive) == 0) {
                ++amOrt;
                treffer = i;
            }
        }
        if (nummer == 0 && (amOrt == 1 || l.size() == 1)) {
            const int i = amOrt == 1 ? treffer : 0;
            m_liste->setCurrentIndex(i + 1);
            m_nummer->setText(QString::number(l.at(i).id));
        }
    });
}

void WdsfTurnierDialog::rufeAb()
{
    const int id = m_nummer->text().toInt();
    if (m_laedt || id <= 0)
        return;
    m_laedt = true;
    m_geladen = false;
    m_vorschau->clear();
    m_fortschritt->setRange(0, 0);
    m_fortschritt->show();
    zeige(m_startliste->isChecked() ? tr("Rufe ab. Jeder Starter wird einzeln abgerufen; bei großen Feldern dauert das etwas.") : tr("Rufe ab …"));
    aktualisiere();
    const int lauf = ++m_lauf;
    const WdsfUebernahme was = auswahl();
    // Erst der Wettbewerb selbst: Name für die Anzeige, und eine falsche Nummer fällt sofort auf.
    m_client.wettbewerb(id, [this, lauf, was](const WdsfErgebnis<WdsfWettbewerb> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok()) {
            m_laedt = false;
            m_fortschritt->hide();
            zeige(e.fehler.text, true);
            aktualisiere();
            return;
        }
        m_lader.ladeDaten({}, {e.wert}, was);
    });
}

void WdsfTurnierDialog::reject()
{
    ++m_lauf;
    m_lader.abbrechen();
    QDialog::reject();
}

} // namespace tz
