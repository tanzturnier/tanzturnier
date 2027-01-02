#include "startgeld.h"

#include "kern/checkin.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"

#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "druckoptionen.h"
#include "vorschau.h"

#include "druck/druck.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QStyle>
#include <QSysInfo>
#include <QScrollArea>
#include <QTimer>
#include <QFormLayout>
#include <QTableWidget>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }
QString euro(Cent c) { return anzeigeZahl(betragText(c)); }

// Ohne seiten.h (eigene Testbarkeit): Namen wie in den übrigen Listen.
QString paarName(const Starter &s)
{
    const QString name = qs(anzeigename(s));
    return name.isEmpty() ? QObject::tr("(ohne Namen)") : name;
}
QString anzeigeTitel(const Turnier &t, int index)
{
    if (!t.titel.empty())
        return anzeigeBezeichnung(qs(t.titel)).trimmed();
    const QString gebildet = QStringList{qs(artzusatz(t)), qs(t.startgruppe), qs(t.startklasse), qs(artImNamen(t))}.join(QLatin1Char(' ')).simplified();
    return gebildet.isEmpty() ? QObject::tr("Turnier %1").arg(index + 1) : anzeigeBezeichnung(gebildet);
}

QTableWidgetItem *fest(const QString &t, bool rechts = false)
{
    auto *i = new QTableWidgetItem(t);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    if (rechts)
        i->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return i;
}

QString zeitText(const std::string &iso)
{
    const QDateTime d = QDateTime::fromString(qs(iso), Qt::ISODate);
    return d.isValid() ? d.toString(datumsmuster(QStringLiteral("dd.MM. HH:mm"))) : qs(iso);
}

QString gebuehrartText(Gebuehrart a)
{
    switch (a) {
    case Gebuehrart::Vorgabe: return QObject::tr("Vorgabe des Turniers");
    case Gebuehrart::Befreit: return QObject::tr("befreit");
    case Gebuehrart::Abweichend: return QObject::tr("abweichend");
    }
    return {};
}

void zahlartenEintragen(QComboBox *b)
{
    for (Zahlart a : {Zahlart::Bar, Zahlart::Ueberweisung, Zahlart::Sonstige})
        b->addItem(kernText(zahlartText(a)), static_cast<int>(a));
}

QString vermerktext(const Veranstaltung &v, const Zahlung &x, bool zurueckgenommen)
{
    if (!x.ruecknahmeVon.empty()) {
        const Zahlung *o = findeZahlung(v, x.ruecknahmeVon);
        const QString art = o && -x.betrag < o->betrag ? StartgeldBereich::tr("Teilerstattung") : StartgeldBereich::tr("Rücknahme");
        return x.vermerk.empty() ? art : StartgeldBereich::tr("%1: %2").arg(art, qs(x.vermerk));
    }
    if (zurueckgenommen)
        return StartgeldBereich::tr("zurückgenommen");
    return nochRuecknehmbar(v, x.kennung) < x.betrag ? StartgeldBereich::tr("teilweise erstattet") : qs(x.vermerk);
}

QStringList startnummern(const StartgeldStarter &s)
{
    QStringList nr;
    for (const StartgeldMeldung &m : s.meldungen)
        if (m.status != Meldestatus::Abgemeldet && !nr.contains(QString::number(m.startnummer)))
            nr << QString::number(m.startnummer);
    return nr;
}

} // namespace

Kasse Kasse::diesesRechners(const QString &rechnerName)
{
    Kasse k;
    k.rechner = rechnerName.isEmpty() ? QSysInfo::machineHostName() : rechnerName;
    k.benutzer = qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME"));
    return k;
}

bool startgeldGenutzt(const Veranstaltung &v)
{
    if (!v.zahlungen.empty())
        return true;
    for (const Turnier &t : v.turniere) {
        if (t.startgeld > 0 || t.nachmeldezuschlag > 0)
            return true;
        for (const Meldung &m : t.meldungen)
            if (m.gebuehr.art != Gebuehrart::Vorgabe)
                return true;
    }
    return false;
}

Zahlung neueZahlung(int starterId, Cent betrag, Zahlart art, const Kasse &k, const std::string &jetzt)
{
    Zahlung z;
    z.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    z.starterId = starterId;
    z.betrag = betrag;
    z.art = art;
    z.zeitpunkt = jetzt.empty() ? QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() : jetzt;
    z.rechner = k.rechner.toStdString();
    z.benutzer = k.benutzer.toStdString();
    return z;
}

// --- Bereich im Paar-Dialog ------------------------------------------------------

void StartgeldBereich::nimmGewaehlteZurueck()
{
    const QTableWidgetItem *i = m_tabelle->currentRow() >= 0 ? m_tabelle->item(m_tabelle->currentRow(), 0) : nullptr;
    QString f;
    if (!i)
        melde(tr("Bitte zuerst die zurückzunehmende Buchung wählen."));
    else {
        const std::string kennung = i->data(Qt::UserRole).toString().toStdString();
        const Cent rest = nochRuecknehmbar(m_v, kennung);
        const Zahlung *o = findeZahlung(m_v, kennung);
        if (const auto wahl = frageRuecknahme(rest, o ? o->art : Zahlart::Bar); wahl && !nimmZurueck(kennung, &f, wahl->betrag, wahl->grund, wahl->art))
            melde(f);
    }
}

StartgeldBereich::StartgeldBereich(const Veranstaltung &v, int starterId, QWidget *eltern)
    : QGroupBox(tr("Startgeld"), eltern)
    , m_v(v)
    , m_starter(starterId)
    , m_kasse(Kasse::diesesRechners())
{
    auto *l = new QVBoxLayout(this);
    m_stand = new QLabel(this);
    m_stand->setTextFormat(Qt::RichText);
    m_stand->setObjectName(QStringLiteral("startgeldstand"));
    m_anteile = new QLabel(this);
    m_anteile->setTextFormat(Qt::PlainText);
    m_anteile->setWordWrap(true);
    m_anteile->hide();
    auto *zeile = new QHBoxLayout;
    m_betrag = new QLineEdit(this);
    m_betrag->setAccessibleName(tr("Betrag in Euro"));
    m_betrag->setPlaceholderText(tr("Betrag, z. B. 12,50"));
    m_betrag->setMaximumWidth(140);
    m_zahlart = new QComboBox(this);
    m_zahlart->setAccessibleName(tr("Zahlart"));
    zahlartenEintragen(m_zahlart);
    m_buchen = new QPushButton(tr("&Bezahlt buchen"), this);
    m_buchen->setAutoDefault(false); // Eingabetaste im Dialog bleibt „Speichern“
    zeile->addWidget(new QLabel(tr("Betrag"), this));
    zeile->addWidget(m_betrag);
    zeile->addWidget(new QLabel(tr("€"), this));
    zeile->addWidget(m_zahlart);
    zeile->addWidget(m_buchen);
    zeile->addStretch();
    m_tabelle = new QTableWidget(0, 5, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Zeit"), tr("Betrag"), tr("Zahlart"), tr("Kassiert von"), tr("Vermerk")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setStretchLastSection(true);
    m_tabelle->setMaximumHeight(120);
    m_zurueck = new QPushButton(tr("Buchung &zurücknehmen"), this);
    m_zurueck->setAutoDefault(false);
    m_zurueck->setToolTip(tr("Bucht den Betrag als Gegenbuchung zurück; die ursprüngliche Buchung bleibt sichtbar."));
    m_meldung = new QLabel(this);
    m_meldung->setObjectName(QStringLiteral("warnung"));
    m_meldung->setWordWrap(true);
    m_quittung = new QPushButton(tr("&Quittung …"), this);
    setzeDrucksymbol(m_quittung);
    m_quittung->setAutoDefault(false);
    m_quittung->setToolTip(tr("Quittung über alle Buchungen des Paares – öffnet die Vorschau"));
    auto *unten = new QHBoxLayout;
    unten->addWidget(m_meldung, 1);
    unten->addWidget(m_zurueck);
    unten->addWidget(m_quittung);
    l->addWidget(m_stand);
    l->addWidget(m_anteile);
    l->addLayout(zeile);
    l->addWidget(m_tabelle);
    l->addLayout(unten);
    connect(m_buchen, &QPushButton::clicked, this, [this] {
        QString f;
        if (!buche(&f))
            melde(f);
    });
    // Eingabetaste im Betragsfeld bucht und geht NICHT an den Dialog weiter
    // (dort wäre sie „Speichern und Startnummer drucken“).
    m_betrag->installEventFilter(this);
    connect(m_zurueck, &QPushButton::clicked, this, &StartgeldBereich::nimmGewaehlteZurueck);
    connect(m_quittung, &QPushButton::clicked, this, [this] {
        QString f;
        if (!zeigeQuittung(&f))
            melde(f);
    });
    connect(m_tabelle, &QTableWidget::currentCellChanged, this, [this](int z) {
        const QTableWidgetItem *i = z >= 0 ? m_tabelle->item(z, 0) : nullptr;
        m_zurueck->setEnabled(i && i->data(Qt::UserRole + 1).toBool());
    });
    aktualisiere();
}

bool StartgeldBereich::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_betrag && e->type() == QEvent::KeyPress) {
        const int taste = static_cast<QKeyEvent *>(e)->key();
        if (taste == Qt::Key_Return || taste == Qt::Key_Enter) {
            QString f;
            if (m_buchen->isEnabled() && !buche(&f))
                melde(f);
            return true;
        }
    }
    return QGroupBox::eventFilter(o, e);
}

void StartgeldBereich::melde(const QString &text, const char *art)
{
    m_meldung->setText(text);
    m_meldung->setObjectName(QString::fromLatin1(art));
    m_meldung->style()->unpolish(m_meldung);
    m_meldung->style()->polish(m_meldung);
    // Im Paar-Dialog liegt die Meldung sonst unter dem sichtbaren Ausschnitt (R3-FL-2).
    if (!text.isEmpty())
        QTimer::singleShot(0, m_meldung, [this] {
            for (QWidget *p = parentWidget(); p; p = p->parentWidget())
                if (auto *rollen = qobject_cast<QScrollArea *>(p)) {
                    rollen->ensureWidgetVisible(m_meldung);
                    return;
                }
        });
}

void StartgeldBereich::sperreBisBestaetigt(const std::string &kennung)
{
    m_wartetAuf = kennung;
    m_betrag->clear();
    m_buchen->setEnabled(false);
    m_zurueck->setEnabled(false);
}

void StartgeldBereich::zahlungAbgelehnt(const std::string &kennung, const QString &grund, bool unbestaetigt)
{
    if (m_wartetAuf.empty() || kennung != m_wartetAuf)
        return;
    m_wartetAuf.clear();
    m_buchen->setEnabled(true);
    melde(unbestaetigt ? kernText(grund) : tr("Nicht gebucht: %1").arg(kernText(grund)));
    aktualisiere();
    if (unbestaetigt) { // nichts anbieten, was schon gebucht sein kann
        belegeVor(0);
        m_leerNachBuchung = m_unbestaetigt = true;
    } else if (!m_gestellt.isEmpty()) {
        m_betrag->setText(m_gestellt);
        m_betrag->setModified(true); // Eingabe, keine Vorbelegung
    }
}

std::string StartgeldBereich::jetzt() const
{
    return m_uhr ? m_uhr() : QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
}

void StartgeldBereich::aktualisiere()
{
    m_offen.reset(); // eigener Anlass, keine Änderung von außen
    m_leerNachBuchung = m_unbestaetigt = false;
    aktualisiereStand();
    belegeVor(startgeldDesStarters(m_v, m_starter).offen);
}

void StartgeldBereich::belegeVor(Cent offen)
{
    m_vorbelegt = offen > 0 && !wartet() ? betragFuerEingabe(betragText(offen)) : QString();
    m_betrag->setText(m_vorbelegt);
}

bool StartgeldBereich::betragUnberuehrt() const
{
    return !m_betrag->isModified() && m_betrag->text() == m_vorbelegt;
}

void StartgeldBereich::setzeArbeitsbereich(std::vector<int> turnierIds)
{
    m_arbeitsbereich = std::move(turnierIds);
    aktualisiereStand();
}

// Was sich seit dem letzten Blick getan hat: eigene Buchung bestätigt oder offener Betrag anders.
void StartgeldBereich::meldeAenderung(const StartgeldStarter &s)
{
    if (wartet() && findeZahlung(m_v, m_wartetAuf)) {
        m_wartetAuf.clear();
        m_buchen->setEnabled(true);
        // Kassiert ein anderer Rechner im selben Augenblick, bucht der Hauptrechner beides.
        if (s.ueberzahlt > 0 && s.bezahlt > m_bezahltErwartet) // nicht, wenn nur die Gebühr gesunken ist
            melde(tr("Vom Hauptrechner gebucht. Inzwischen hat auch ein anderer Rechner kassiert: %1 überzahlt. Bitte die Buchungen prüfen.").arg(euro(s.ueberzahlt)));
        else
            melde(tr("Vom Hauptrechner gebucht."), "erfolg");
    } else if (m_offen && *m_offen != s.offen && !m_bucht && !wartet()) {
        const QString neu = tr("Der offene Betrag hat sich inzwischen geändert: %1 statt %2.").arg(euro(s.offen), euro(*m_offen));
        if (!betragUnberuehrt()) {
            melde(neu + QLatin1Char(' ') + tr("Der eingetragene Betrag bleibt stehen, bitte prüfen."));
        } else {
            if (!m_leerNachBuchung)
                belegeVor(s.offen);
            melde(neu, "hinweis");
        }
    }
}

void StartgeldBereich::zeigeAnteile(const StartgeldStarter &s)
{
    QStringList anteile;
    bool auchAndere = false;
    for (const StartgeldMeldung &m : s.meldungen) {
        if (m.soll <= 0 || !m_arbeitsbereich)
            continue;
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m.turnier)];
        auchAndere = auchAndere || std::find(m_arbeitsbereich->begin(), m_arbeitsbereich->end(), m_v.turniere[static_cast<std::size_t>(m.gemeldetIn)].id) == m_arbeitsbereich->end();
        const QDate tag = QDate::fromString(qs(t.datum).left(10), Qt::ISODate);
        const QString name = tag.isValid() ? tr("%1, %2").arg(anzeigeTitel(t, m.turnier), anzeigeLocale().toString(tag, datumsmuster(QStringLiteral("ddd dd.MM."))))
                                           : anzeigeTitel(t, m.turnier);
        anteile << tr("%1: Soll %2, offen %3").arg(name, euro(m.soll), euro(m.offen));
    }
    m_anteile->setText(auchAndere ? tr("Enthält auch Turniere außerhalb des Arbeitsbereichs:") + QLatin1Char('\n') + anteile.join(QLatin1Char('\n')) : QString());
    m_anteile->setVisible(auchAndere);
}

void StartgeldBereich::fuelleZahlungen(const std::vector<const Zahlung *> &liste)
{
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(liste.size()));
    for (int z = 0; z < static_cast<int>(liste.size()); ++z) {
        const Zahlung &x = *liste[static_cast<std::size_t>(z)];
        const bool zurueckgenommen = istZurueckgenommen(m_v, x.kennung);
        auto *erste = fest(zeitText(x.zeitpunkt));
        erste->setData(Qt::UserRole, qs(x.kennung));
        erste->setData(Qt::UserRole + 1, x.ruecknahmeVon.empty() && !zurueckgenommen); // zurücknehmbar (auch teilweise erstattet)
        m_tabelle->setItem(z, 0, erste);
        m_tabelle->setItem(z, 1, fest(euro(x.betrag), true));
        m_tabelle->setItem(z, 2, fest(kernText(zahlartText(x.art))));
        QString wer = qs(x.rechner);
        if (!x.benutzer.empty())
            wer += QStringLiteral(" (%1)").arg(qs(x.benutzer));
        m_tabelle->setItem(z, 3, fest(wer));
        m_tabelle->setItem(z, 4, fest(vermerktext(m_v, x, zurueckgenommen)));
    }
}

void StartgeldBereich::aktualisiereStand()
{
    const StartgeldStarter s = startgeldDesStarters(m_v, m_starter);
    meldeAenderung(s);
    m_offen = s.offen;
    QString text = tr("Soll <b>%1</b> · bezahlt %2 · <b>offen %3</b>").arg(euro(s.soll), euro(s.bezahlt), euro(s.offen));
    if (s.ueberzahlt > 0)
        text += tr(" · überzahlt %1").arg(euro(s.ueberzahlt));
    if (wartet())
        text += tr("<br>Buchung übertragen – wartet auf Bestätigung des Hauptrechners …");
    m_stand->setText(text);
    zeigeAnteile(s);
    m_stand->setProperty("zustand", s.offen > 0 ? QStringLiteral("wartet") : QStringLiteral("erledigt"));
    const auto liste = zahlungenDesStarters(m_v, m_starter);
    fuelleZahlungen(liste);
    m_tabelle->setVisible(!liste.empty());
    m_zurueck->setVisible(!liste.empty());
    m_zurueck->setEnabled(false);
    m_quittung->setVisible(!liste.empty());
    m_quittung->setEnabled(!liste.empty() && !wartet());
    if (!liste.empty()) {
        m_tabelle->setCurrentCell(static_cast<int>(liste.size()) - 1, 0);
        // Bleibt dieselbe Zeile gewählt, meldet sich currentCellChanged nicht (R2-CH-3).
        const QTableWidgetItem *i = m_tabelle->item(m_tabelle->currentRow(), 0);
        m_zurueck->setEnabled(!wartet() && i && i->data(Qt::UserRole + 1).toBool());
    }
}

// Warum sich der eingegebene Betrag nicht buchen lässt; leer = geht.
QString StartgeldBereich::buchungshindernis(const std::optional<Cent> &betrag) const
{
    if (m_leerNachBuchung && m_betrag->text().trimmed().isEmpty())
        return m_unbestaetigt ? tr("Ob die letzte Zahlung gebucht ist, ist offen. Bitte am Hauptrechner prüfen; für eine weitere den Betrag eingeben.")
                           : tr("Die Zahlung ist schon gebucht. Für eine weitere bitte den Betrag eingeben.");
    if (!betrag || *betrag <= 0)
        return tr("Bitte einen Betrag größer als 0 eingeben (z. B. 12,50).");
    if (!m_weg)
        return tr("Buchen ist hier nicht möglich.");
    return {};
}

QString StartgeldBereich::frageUeberzahlung(const StartgeldStarter &davor, Cent betrag)
{
    // Überzahlen bleibt möglich (z. B. ein Verein zahlt eine runde Summe), aber nicht aus Versehen.
    const QString frage = tr("Offen sind %1. Trotzdem %2 buchen? Danach sind %3 überzahlt.")
                              .arg(euro(davor.offen), euro(betrag), euro(davor.ueberzahlt + betrag - davor.offen));
    if (!(m_rueckfrage ? m_rueckfrage(frage) : Systemmeldung::bestaetige(this, tr("Mehr als offen"), frage, tr("Trotzdem buchen"))))
        return tr("Nicht gebucht: Der Betrag ist höher als der offene.");
    if (const StartgeldStarter s = startgeldDesStarters(m_v, m_starter); s.offen != davor.offen || s.ueberzahlt != davor.ueberzahlt || wartet())
        return tr("Nicht gebucht: Während der Rückfrage hat sich der Stand geändert. Bitte den Betrag prüfen.");
    return {};
}

bool StartgeldBereich::buche(QString *fehler)
{
    const auto betrag = leseBetrag(m_betrag->text().toStdString());
    const StartgeldStarter davor = startgeldDesStarters(m_v, m_starter);
    QString f = buchungshindernis(betrag);
    if (f.isEmpty() && *betrag > davor.offen)
        f = frageUeberzahlung(davor, *betrag);
    if (f.isEmpty()) {
        const QScopedValueRollback<bool> eigene(m_bucht, true); // m_weg zieht den Stand schon nach
        const Zahlung z = neueZahlung(m_starter, *betrag, static_cast<Zahlart>(m_zahlart->currentData().toInt()), m_kasse, jetzt());
        if (m_weg(z, &f)) {
            melde(m_ueberNetz ? tr("%1 an den Hauptrechner übertragen.").arg(euro(z.betrag)) : tr("%1 gebucht.").arg(euro(z.betrag)),
                  m_ueberNetz ? "hinweis" : "erfolg");
            m_bezahltErwartet = davor.bezahlt + z.betrag;
            m_gestellt = m_betrag->text();
            if (m_ueberNetz)
                sperreBisBestaetigt(z.kennung); // kein zweites Kassieren, bevor der Stand zurück ist
            aktualisiereStand();
            belegeVor(0);
            m_leerNachBuchung = true;
            m_unbestaetigt = false;
            emit gebucht();
            return true;
        }
    }
    if (fehler)
        *fehler = f;
    return false;
}

bool StartgeldBereich::zeigeQuittung(QString *fehler)
{
    QString f;
    if (wartet())
        f = tr("Die Buchung ist noch nicht vom Hauptrechner bestätigt.");
    else if (zahlungenDesStarters(m_v, m_starter).empty())
        f = tr("Noch keine Buchung – eine Quittung gibt es erst nach dem Buchen.");
    if (f.isEmpty()) {
        const Dokument d = startgeldquittung(m_v, m_starter, druckSprache());
        if (d.fehler.isEmpty()) {
            zeigeVorschau({d}, this);
            return true;
        }
        f = d.fehler;
    }
    if (fehler)
        *fehler = f;
    return false;
}

std::optional<StartgeldBereich::Ruecknahmewahl> StartgeldBereich::frageRuecknahme(Cent hoechstens, Zahlart gezahlt)
{
    if (m_ruecknahmefrage) {
        const auto w = m_ruecknahmefrage(hoechstens);
        return w ? std::optional<Ruecknahmewahl>({w->first, w->second, gezahlt}) : std::nullopt;
    }
    QDialog d(this);
    d.setWindowTitle(tr("Buchung zurücknehmen"));
    auto *f = new QFormLayout(&d);
    auto *betrag = new QLineEdit(betragFuerEingabe(betragText(hoechstens)), &d);
    auto *art = new QComboBox(&d); // eine Überweisung wird am Platz oft bar erstattet (R4-KW-2)
    zahlartenEintragen(art);
    art->setCurrentIndex(art->findData(static_cast<int>(gezahlt)));
    auto *grund = new QLineEdit(&d);
    grund->setMinimumWidth(320);
    grund->setPlaceholderText(tr("z. B. Turnier abgesagt"));
    auto *fehlt = new QLabel(&d);
    fehlt->setObjectName(QStringLiteral("warnung"));
    fehlt->setWordWrap(true);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Zurücknehmen"));
    f->addRow(tr("Betrag (€)"), betrag);
    f->addRow(tr("Ausgezahlt als"), art);
    f->addRow(tr("Grund"), grund);
    f->addRow(fehlt);
    f->addRow(knoepfe);
    std::optional<Ruecknahmewahl> r;
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, [&] {
        const auto c = leseBetrag(betrag->text().toStdString());
        if (!c || *c <= 0 || *c > hoechstens)
            fehlt->setText(tr("Bitte einen Betrag größer als 0 und höchstens %1 eintragen.").arg(euro(hoechstens)));
        else if (grund->text().trimmed().isEmpty())
            fehlt->setText(tr("Bitte den Grund eintragen."));
        else {
            r = Ruecknahmewahl{*c, grund->text().trimmed(), static_cast<Zahlart>(art->currentData().toInt())};
            d.accept();
        }
    });
    grund->setFocus();
    d.exec();
    return r;
}

bool StartgeldBereich::nimmZurueck(const std::string &kennung, QString *fehler, Cent betrag, const QString &grund, std::optional<Zahlart> art)
{
    const Zahlung *o = findeZahlung(m_v, kennung);
    QString f;
    if (!o || o->starterId != m_starter)
        f = tr("Die Buchung ist nicht vorhanden.");
    else if (!m_weg)
        f = tr("Buchen ist hier nicht möglich.");
    if (f.isEmpty()) {
        const QScopedValueRollback<bool> eigene(m_bucht, true);
        const StartgeldStarter davor = startgeldDesStarters(m_v, m_starter);
        Zahlung r = ruecknahmeVon(*o, neueZahlung(m_starter, 0, o->art, m_kasse).kennung, jetzt(),
                                        m_kasse.rechner.toStdString(), m_kasse.benutzer.toStdString());
        const Cent rest = nochRuecknehmbar(m_v, kennung);
        r.betrag = -(betrag > 0 ? betrag : rest > 0 ? rest : o->betrag); // 0 übrig: der Kern lehnt ab
        r.vermerk = grund.toStdString();
        r.art = art.value_or(o->art);
        if (m_weg(r, &f)) {
            melde(m_ueberNetz ? tr("Rücknahme an den Hauptrechner übertragen.") : tr("Buchung zurückgenommen."),
                  m_ueberNetz ? "hinweis" : "erfolg");
            m_bezahltErwartet = davor.bezahlt + r.betrag;
            m_gestellt.clear();
            if (m_ueberNetz)
                sperreBisBestaetigt(r.kennung);
            aktualisiere();
            emit gebucht();
            return true;
        }
    }
    if (fehler)
        *fehler = f;
    return false;
}

// --- Starter: Gebühren je Meldung ----------------------------------------------

StartgeldStarterDialog::StartgeldStarterDialog(Veranstaltung &v, int starterId, std::function<void()> geaendert,
                                               bool nurKasse, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_starter(starterId)
    , m_geaendert(std::move(geaendert))
    , m_nurKasse(nurKasse)
{
    const Starter *s = findeStarter(v, starterId);
    setWindowTitle(tr("Startgeld – %1").arg(s ? paarName(*s) : QString()));
    auto *l = new QVBoxLayout(this);
    auto *kopf = new QLabel(s ? QStringLiteral("<b>%1</b><br>%2").arg(paarName(*s).toHtmlEscaped(), qs(s->verein.name).toHtmlEscaped())
                              : QString(),
                            this);
    m_tabelle = new QTableWidget(0, 6, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Turnier"), tr("Nr."), tr("Gebühr"), tr("Betrag"), tr("Soll"), tr("bezahlt")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_kasse = new StartgeldBereich(v, starterId, this);
    auto *hinweis = new QLabel(nurKasse ? tr("Gebühren werden am Hauptrechner festgelegt.")
                                        : tr("„Vorgabe“: Gebühr des Turniers, bei Nachmeldung mit Zuschlag. „Abweichend“ "
                                             "ersetzt beides durch den eingetragenen Betrag."),
                               this);
    hinweis->setObjectName(QStringLiteral("hinweis"));
    hinweis->setWordWrap(true);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    l->addWidget(kopf);
    l->addWidget(m_tabelle, 1);
    l->addWidget(hinweis);
    l->addWidget(m_kasse);
    l->addWidget(knoepfe);
    resize(680, 520);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::accept);
    fuelle();
}

StartgeldStarterDialog::~StartgeldStarterDialog()
{
    // Das Betragsfeld meldet seine Änderung, wenn es den Fokus abgibt: solange m_geaendert noch lebt.
    hide();
}

void StartgeldStarterDialog::fuelle()
{
    const StartgeldStarter s = startgeldDesStarters(m_v, m_starter);
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(s.meldungen.size()));
    for (int z = 0; z < static_cast<int>(s.meldungen.size()); ++z) {
        const StartgeldMeldung &m = s.meldungen[static_cast<std::size_t>(z)];
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m.turnier)];
        QString name = anzeigeTitel(t, m.turnier);
        if (m.status == Meldestatus::Nachgemeldet)
            name += tr(" (nachgemeldet)");
        else if (m.status == Meldestatus::Abgemeldet)
            name += tr(" (abgemeldet)");
        m_tabelle->setItem(z, 0, fest(name));
        m_tabelle->setItem(z, 1, fest(QString::number(m.startnummer)));
        auto *art = new QComboBox(m_tabelle);
        for (Gebuehrart a : {Gebuehrart::Vorgabe, Gebuehrart::Befreit, Gebuehrart::Abweichend})
            art->addItem(gebuehrartText(a), static_cast<int>(a));
        art->setCurrentIndex(art->findData(static_cast<int>(m.art)));
        art->setEnabled(!m_nurKasse);
        m_tabelle->setCellWidget(z, 2, art);
        const Meldung *md = meldungVon(m_v.turniere[static_cast<std::size_t>(m.gemeldetIn)], m_starter);
        auto *betrag = new QLineEdit(m_tabelle);
        betrag->setText(m.art == Gebuehrart::Abweichend && md ? betragFuerEingabe(betragText(md->gebuehr.betrag)) : QString());
        betrag->setEnabled(!m_nurKasse && m.art == Gebuehrart::Abweichend);
        m_tabelle->setCellWidget(z, 3, betrag);
        m_tabelle->setItem(z, 4, fest(euro(m.soll), true));
        m_tabelle->setItem(z, 5, fest(euro(m.bezahlt), true));
        auto uebernehmen = [this, z, art, betrag] {
            const auto a = static_cast<Gebuehrart>(art->currentData().toInt());
            const auto b = leseBetrag(betrag->text().toStdString());
            QString f;
            betrag->setEnabled(!m_nurKasse && a == Gebuehrart::Abweichend);
            // Ohne eingetragenen Betrag gilt noch nichts: Ein leeres Feld hieße sonst 0,00 € (R2-KW-10).
            if (a == Gebuehrart::Abweichend && betrag->text().trimmed().isEmpty()) {
                betrag->setFocus();
                m_kasse->meldung()->setText(tr("Bitte den Betrag eintragen (0 = nichts zu zahlen)."));
                return;
            }
            if (a == Gebuehrart::Abweichend && !b) {
                m_kasse->meldung()->setText(tr("Bitte einen gültigen Betrag eintragen (z. B. 8,00)."));
                return;
            }
            if (!setzeGebuehr(z, a, b.value_or(0), &f))
                m_kasse->meldung()->setText(f);
        };
        connect(art, &QComboBox::activated, this, uebernehmen);
        connect(betrag, &QLineEdit::editingFinished, this, uebernehmen);
    }
    m_kasse->aktualisiere();
}

bool StartgeldStarterDialog::setzeGebuehr(int zeile, Gebuehrart art, Cent betrag, QString *fehler)
{
    const StartgeldStarter s = startgeldDesStarters(m_v, m_starter);
    QString f;
    if (m_nurKasse)
        f = tr("Gebühren werden am Hauptrechner festgelegt.");
    else if (zeile < 0 || zeile >= static_cast<int>(s.meldungen.size()))
        f = tr("Keine solche Meldung.");
    else if (art == Gebuehrart::Abweichend && betrag < 0)
        f = tr("Der Betrag darf nicht negativ sein.");
    Meldung *m = f.isEmpty() ? meldungVon(m_v.turniere[static_cast<std::size_t>(s.meldungen[static_cast<std::size_t>(zeile)].gemeldetIn)], m_starter)
                             : nullptr;
    if (f.isEmpty() && !m)
        f = tr("Keine solche Meldung.");
    if (!f.isEmpty()) {
        if (fehler)
            *fehler = f;
        return false;
    }
    const Meldungsgebuehr neu{art, art == Gebuehrart::Abweichend ? betrag : 0};
    if (m->gebuehr.art != neu.art || m->gebuehr.betrag != neu.betrag) {
        m->gebuehr = neu;
        m_kasse->aktualisiere(); // vor dem Weitermelden: keine Änderung von außen
        if (m_geaendert)
            m_geaendert();
    }
    // Nur Werte nachziehen: die Bedienelemente der Zeile bleiben (sie können
    // gerade das Signal ausgelöst haben).
    if (auto *box = qobject_cast<QComboBox *>(m_tabelle->cellWidget(zeile, 2)))
        box->setCurrentIndex(box->findData(static_cast<int>(art)));
    if (auto *feld = qobject_cast<QLineEdit *>(m_tabelle->cellWidget(zeile, 3))) {
        feld->setEnabled(art == Gebuehrart::Abweichend);
        if (art != Gebuehrart::Abweichend)
            feld->clear();
    }
    const StartgeldStarter neuStand = startgeldDesStarters(m_v, m_starter);
    for (int z = 0; z < static_cast<int>(neuStand.meldungen.size()) && z < m_tabelle->rowCount(); ++z) {
        m_tabelle->item(z, 4)->setText(euro(neuStand.meldungen[static_cast<std::size_t>(z)].soll));
        m_tabelle->item(z, 5)->setText(euro(neuStand.meldungen[static_cast<std::size_t>(z)].bezahlt));
    }
    return true;
}

// --- Übersicht -------------------------------------------------------------------

StartgeldFenster::StartgeldFenster(Veranstaltung &v, std::function<void()> geaendert, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_geaendert(std::move(geaendert))
    , m_kasse(Kasse::diesesRechners())
{
    setWindowTitle(tr("Startgeld"));
    auto *l = new QVBoxLayout(this);
    auto *kopf = new QHBoxLayout;
    m_suche = new QLineEdit(this);
    m_suche->setPlaceholderText(tr("Name, Verein oder Startnummer"));
    m_suche->setClearButtonEnabled(true);
    m_suche->setAccessibleName(tr("Startgeld-Suche"));
    m_nurOffene = new QCheckBox(tr("Nur &offene"), this);
    kopf->addWidget(m_suche, 1);
    kopf->addWidget(m_nurOffene);
    m_tabelle = new QTableWidget(0, 7, this);
    m_tabelle->setHorizontalHeaderLabels(
        {tr("Nr."), tr("Paar"), tr("Verein"), tr("Soll"), tr("bezahlt"), tr("offen"), tr("überzahlt")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tabelle->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_tabelle->setToolTip(tr("Doppelklick oder Eingabe: Gebühren und Buchungen des Paares"));
    m_summe = new QLabel(this);
    m_summe->setTextFormat(Qt::RichText);
    m_summe->setWordWrap(true);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    // Belege: immer über die Vorschau (gedruckt wird dort).
    m_quittung = knoepfe->addButton(tr("&Quittung …"), QDialogButtonBox::ActionRole);
    m_quittung->setToolTip(tr("Quittung des gewählten Paares – öffnet die Vorschau"));
    m_abrechnung = knoepfe->addButton(tr("&Abrechnung …"), QDialogButtonBox::ActionRole);
    m_abrechnung->setToolTip(tr("Startgeld-Abrechnung der Veranstaltung – öffnet die Vorschau"));
    m_mitJournal = new QCheckBox(tr("Abrechnung mit &Buchungsjournal"), this);
    m_mitJournal->setChecked(true);
    for (QPushButton *k : {m_quittung, m_abrechnung}) {
        k->setAutoDefault(false);
        setzeDrucksymbol(k);
    }
    auto *belege = new QHBoxLayout;
    belege->addWidget(m_mitJournal);
    belege->addStretch();
    l->addLayout(kopf);
    l->addWidget(m_tabelle, 1);
    l->addWidget(m_summe);
    l->addLayout(belege);
    l->addWidget(knoepfe);
    resize(820, 560);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_quittung, &QPushButton::clicked, this, [this] {
        const QTableWidgetItem *i = m_tabelle->currentRow() >= 0 ? m_tabelle->item(m_tabelle->currentRow(), 0) : nullptr;
        QString f = tr("Bitte zuerst ein Paar in der Liste wählen.");
        if (!i || !zeigeQuittung(i->data(Qt::UserRole).toInt(), &f)) {
            aktualisiere(); // Summenzeile neu, Hinweis nur einmal
            m_summe->setText(m_summe->text() + QStringLiteral("<br><b>%1</b>").arg(f.toHtmlEscaped()));
        }
    });
    connect(m_abrechnung, &QPushButton::clicked, this, [this] { zeigeAbrechnung(); });
    connect(m_suche, &QLineEdit::textChanged, this, &StartgeldFenster::aktualisiere);
    connect(m_nurOffene, &QCheckBox::toggled, this, &StartgeldFenster::aktualisiere);
    connect(m_tabelle, &QTableWidget::cellActivated, this, [this](int z, int) {
        if (const QTableWidgetItem *i = m_tabelle->item(z, 0))
            oeffneStarter(i->data(Qt::UserRole).toInt());
    });
    aktualisiere();
}

void StartgeldFenster::zahlungAbgelehnt(const std::string &kennung, const QString &grund, bool unbestaetigt)
{
    if (m_starterDialog)
        m_starterDialog->kasse()->zahlungAbgelehnt(kennung, grund, unbestaetigt);
}

void StartgeldFenster::aktualisiere()
{
    if (m_starterDialog)
        m_starterDialog->kasse()->aktualisiereStand();
    const Startgeldabrechnung a = berechneStartgeld(m_v);
    const QString such = m_suche->text().trimmed();
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(0);
    Cent soll = 0, bezahlt = 0, offen = 0; // nur die gezeigten Zeilen
    for (const StartgeldStarter &s : a.starter) {
        if (m_nurOffene->isChecked() && s.offen == 0)
            continue;
        const Starter *st = findeStarter(m_v, s.starterId);
        const QStringList nr = startnummern(s);
        const QString name = st ? paarName(*st) : QString();
        const QString verein = st ? qs(vereinOderNation(st->verein)) : QString();
        if (!such.isEmpty() && !name.contains(such, Qt::CaseInsensitive) && !verein.contains(such, Qt::CaseInsensitive)
            && !nr.contains(such))
            continue;
        soll += s.soll;
        bezahlt += s.bezahlt;
        offen += s.offen;
        const int z = m_tabelle->rowCount();
        m_tabelle->insertRow(z);
        auto *erste = fest(nr.join(QStringLiteral(", ")));
        erste->setData(Qt::UserRole, s.starterId);
        m_tabelle->setItem(z, 0, erste);
        m_tabelle->setItem(z, 1, fest(name));
        m_tabelle->setItem(z, 2, fest(verein));
        m_tabelle->setItem(z, 3, fest(euro(s.soll), true));
        m_tabelle->setItem(z, 4, fest(euro(s.bezahlt), true));
        m_tabelle->setItem(z, 5, fest(s.offen ? euro(s.offen) : QString(), true));
        m_tabelle->setItem(z, 6, fest(s.ueberzahlt ? euro(s.ueberzahlt) : QString(), true));
    }
    const StartgeldSumme &g = a.gesamt;
    m_summe->setText(tr("<b>Soll %1 · bezahlt %2 · offen %3</b> (%4 Starter offen)%5<br>Kasse: bar %6 · Überweisung %7 · "
                        "sonstige %8")
                         .arg(euro(g.soll), euro(g.bezahlt), euro(g.offen))
                         .arg(g.starterMitOffen)
                         .arg(g.ueberzahlt ? tr(" · überzahlt %1").arg(euro(g.ueberzahlt)) : QString())
                         .arg(euro(g.bar), euro(g.ueberweisung), euro(g.sonstige)));
    // Gesucht oder gefiltert: zuerst die Summe der gezeigten Zeilen, darunter die der Veranstaltung (R2-KW-8).
    if (!such.isEmpty() || m_nurOffene->isChecked())
        m_summe->setText(tr("<b>Angezeigt: Soll %1 · bezahlt %2 · offen %3</b> (%4 Starter)<br>Gesamt: ")
                             .arg(euro(soll), euro(bezahlt), euro(offen))
                             .arg(m_tabelle->rowCount())
                         + m_summe->text());
    if (a.starter.empty() && !startgeldGenutzt(m_v))
        m_summe->setText(m_summe->text()
                         + tr("<br>Noch keine Gebühren festgelegt: Menü Turnier → Startgelder festlegen."));
    for (const Turnier &t : m_v.turniere)
        if (const std::string x = startgeldluecke(gemeinsamGetanzt(m_v, t)); !x.empty())
            m_summe->setText(m_summe->text() + QStringLiteral("<br><b>%1</b>").arg(kernText(x).toHtmlEscaped()));
}

bool StartgeldFenster::zeigeQuittung(int starterId, QString *fehler)
{
    const Dokument d = startgeldquittung(m_v, starterId, druckSprache());
    if (!d.fehler.isEmpty()) {
        if (fehler)
            *fehler = d.fehler;
        return false;
    }
    zeigeVorschau({d}, this);
    return true;
}

bool StartgeldFenster::zeigeAbrechnung(QString *fehler)
{
    const Dokument d = startgeldabrechnung(m_v, m_mitJournal->isChecked(), druckSprache());
    if (!d.fehler.isEmpty()) {
        if (fehler)
            *fehler = d.fehler;
        return false;
    }
    zeigeVorschau({d}, this);
    return true;
}

void StartgeldFenster::oeffneStarter(int starterId)
{
    if (!findeStarter(m_v, starterId))
        return;
    StartgeldStarterDialog d(m_v, starterId, m_geaendert, m_nurKasse, this);
    d.kasse()->setzeZahlungsweg(m_weg);
    d.kasse()->setzeKasse(m_kasse);
    d.kasse()->setzeUeberNetz(m_nurKasse);
    m_starterDialog = &d;
    if (m_ersatz)
        m_ersatz(d);
    else
        d.exec();
    aktualisiere();
}

} // namespace tz
