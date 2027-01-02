#include "netzfenster.h"

#include "anzeigenamen.h"
#include "diagnoseanbindung.h"
#include "hauptfenster.h"
#include "netzanzeige.h"
#include "netzdialoge.h"
#include "server/qr/qrcode.h"
#include "systemfarben.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace tz {

QString hauptrechnerText(const Netzziel &z)
{
    if (z.programm.isEmpty() || z.programm == QCoreApplication::applicationVersion())
        return z.hauptrechnerName;
    return NetzAnbindung::tr("%1 (Version %2)").arg(z.hauptrechnerName, z.programm);
}

QString gruppiert(const QString &fp)
{
    QStringList g;
    for (int i = 0; i < fp.size(); i += 4)
        g << fp.mid(i, 4).toUpper();
    QString s;
    for (int i = 0; i < g.size(); ++i)
        s += g[i] + (i + 1 == g.size() ? QString() : (i % 8 == 7 ? QStringLiteral("\n") : QStringLiteral(" ")));
    return s;
}

// Aufklappbarer Bereich für technische Angaben (Fingerabdruck, Adressen, Port):
// im Normalfall eingeklappt, nur für den Abgleich oder die Fehlersuche.
static QToolButton *erweitertKnopf(QWidget *inhalt, const QString &text)
{
    auto *knopf = new QToolButton;
    knopf->setText(text);
    knopf->setCheckable(true);
    knopf->setChecked(false);
    knopf->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    knopf->setArrowType(Qt::RightArrow);
    knopf->setAutoRaise(true);
    inhalt->setVisible(false);
    QObject::connect(knopf, &QToolButton::toggled, inhalt, [knopf, inhalt](bool an) {
        knopf->setArrowType(an ? Qt::DownArrow : Qt::RightArrow);
        inhalt->setVisible(an);
    });
    return knopf;
}

// --- Hauptrechner ----------------------------------------------------------

Bereitstellungsfenster::Bereitstellungsfenster(NetzAnbindung &n, QWidget *eltern) : QDialog(eltern), m_n(n)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(NetzAnbindung::tr("Bereitstellung im Netz"));
    auto *lay = new QVBoxLayout(this);
    m_kopf = new QLabel;
    m_kopf->setWordWrap(true);
    lay->addWidget(m_kopf);
    m_code = new QLabel;
    m_code->setObjectName(QStringLiteral("kopplungscode"));
    QFont gross = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    gross.setPointSize(34);
    gross.setBold(true);
    m_code->setFont(gross);
    m_code->setAlignment(Qt::AlignCenter);
    m_code->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(m_code);
    m_qrBild = new QLabel;
    m_qrBild->setAlignment(Qt::AlignCenter);
    lay->addWidget(m_qrBild);
    m_daten = new QLabel;
    m_daten->setWordWrap(true);
    m_daten->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(erweitertKnopf(m_daten, NetzAnbindung::tr("Technische Angaben (Abgleich, Adresse von Hand)")));
    lay->addWidget(m_daten);
    m_status = new QLabel;
    m_status->setWordWrap(true);
    lay->addWidget(m_status);
    auto *knoepfe = new QDialogButtonBox;
    m_neu = knoepfe->addButton(NetzAnbindung::tr("Neuen Kopplungscode …"), QDialogButtonBox::ActionRole);
    fuelle();
    auto *ende = knoepfe->addButton(NetzAnbindung::tr("Bereitstellung beenden"), QDialogButtonBox::DestructiveRole);
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::close);
    connect(m_neu, &QPushButton::clicked, this, [this] {
        if (!m_n.frage(NetzAnbindung::tr("Neuer Kopplungscode"),
                   NetzAnbindung::tr("Alle Arbeitsplätze werden getrennt und müssen den neuen Code eingeben. Fortfahren?")))
            return;
        m_n.m_betrieb->neuerKopplungscode();
        m_code->setText(m_n.m_betrieb->kopplungscode());
    });
    connect(ende, &QPushButton::clicked, this, [this] {
        if (m_n.frage(NetzAnbindung::tr("Bereitstellung beenden"),
                  NetzAnbindung::tr("Die Arbeitsplätze verlieren die Verbindung zu dieser Veranstaltung. Beenden?"))) {
            m_n.m_selbst->setzeNichtVonSelbst(m_n.m_betrieb ? m_n.m_betrieb->kennung() : QString()); // nicht sofort neu starten
            m_n.beenden(false);
            close();
        }
    });
}

void Bereitstellungsfenster::fuelle()
{
    if (!m_n.m_betrieb)
        return;
    const bool mitCode = m_n.m_betrieb->codeVerlangt();
    m_kopf->setText(mitCode ? NetzAnbindung::tr("„%1“ ist im Netz bereitgestellt. Arbeitsplätze wählen "
                               "„Netzwerk → Veranstaltung im Netz suchen …“ und "
                               "geben diesen Kopplungscode ein:")
                                .arg(m_n.m_betrieb->veranstaltungName())
                          : NetzAnbindung::tr("„%1“ ist im Netz bereitgestellt – ohne Kopplungscode. Arbeitsplätze wählen "
                               "„Netzwerk → Veranstaltung im Netz suchen …“ und verbinden per Doppelklick. Jedes Gerät im selben Netz kann die "
                               "Veranstaltung damit lesen (verschlüsselt, aber ohne Zugangsschutz); in offenen "
                               "WLANs „Netzwerk → Kopplungscode verlangen“ einschalten.")
                                .arg(m_n.m_betrieb->veranstaltungName()));
    m_code->setText(m_n.m_betrieb->kopplungscode());
    m_code->setVisible(mitCode);
    for (QWidget *w : std::initializer_list<QWidget *>{m_code, m_qrBild, m_daten})
        schwaerzeImBericht(w);
    m_neu->setVisible(mitCode);
    const QString text = m_n.m_betrieb->verbindungstext();
    const qr::QrCode q = qr::erzeuge(text.toUtf8());
    if (q.gueltig()) {
        QPixmap p;
        p.loadFromData(qr::alsPng(q, 5), "PNG");
        m_qrBild->setPixmap(p);
    } else {
        m_qrBild->setText(NetzAnbindung::tr("(QR-Code: Text zu lang)"));
    }
    m_daten->setText(NetzAnbindung::tr("Adressen dieses Rechners: %1 · Port %2/TCP\n\nErkennungsmerkmal dieses Rechners "
                      "(„Fingerabdruck“). Arbeitsplätze merken es sich bei der ersten Verbindung und warnen, "
                      "wenn es sich ändert – dann hier vergleichen:\n%3\n\nVerbindungstext für "
                      "„Adresse von Hand“:\n%4")
                       .arg(m_n.m_betrieb->eigeneAdressen().join(QStringLiteral(", ")))
                       .arg(m_n.m_betrieb->knoten() && m_n.m_betrieb->knoten()->dienst()
                                ? m_n.m_betrieb->knoten()->dienst()->port()
                                : 0)
                       .arg(gruppiert(m_n.m_betrieb->eigenerFingerabdruck()), text));
}

void Bereitstellungsfenster::setzeStatus(const QString &text)
{
    m_status->setText(text);
}

Freigabefrage::Freigabefrage(const QString &titel, const QString &text, QWidget *eltern)
    : QMessageBox(QMessageBox::Question, titel, text, QMessageBox::NoButton, eltern)
{
    setObjectName(QStringLiteral("freigabeFrage"));
    setTextFormat(Qt::PlainText); // den Namen nennt der andere Rechner
    m_ja = addButton(NetzAnbindung::tr("Darf Turniere führen"), QMessageBox::YesRole);
    QPushButton *nein = addButton(NetzAnbindung::tr("Nicht erlauben"), QMessageBox::NoRole);
    for (QPushButton *b : {m_ja, nein})
        b->setAutoDefault(false);
    setEscapeButton(nein);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setWindowFlag(Qt::WindowStaysOnTopHint); // sonst hinter dem Turnierfenster, in dem gerade gewertet wird
    setWindowModality(Qt::NonModal);
}

// --- Arbeitsplatz ----------------------------------------------------------

Suchfenster::Suchfenster(NetzAnbindung &n, QWidget *eltern) : QDialog(eltern), m_n(n)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(NetzAnbindung::tr("Veranstaltung im Netz suchen"));
    resize(720, 380);
    auto *lay = new QVBoxLayout(this);
    m_tabelle = new QTableWidget(0, 5);
    m_tabelle->setHorizontalHeaderLabels({NetzAnbindung::tr("Veranstaltung"), NetzAnbindung::tr("Datum"), NetzAnbindung::tr("Hauptrechner"), NetzAnbindung::tr("Adresse"),
                                               NetzAnbindung::tr("Stand")});
    m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->verticalHeader()->hide();
    lay->addWidget(m_tabelle, 1);
    m_hinweis = new QLabel;
    m_hinweis->setWordWrap(true);
    lay->addWidget(m_hinweis);
    auto *knoepfe = new QDialogButtonBox;
    auto *hand = knoepfe->addButton(NetzAnbindung::tr("Adresse von Hand …"), QDialogButtonBox::ActionRole);
    auto *verbinden = knoepfe->addButton(NetzAnbindung::tr("Verbinden"), QDialogButtonBox::AcceptRole);
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::close);
    connect(verbinden, &QPushButton::clicked, this, [this] {
        if (const auto z = gewaehlt())
            m_n.verbindeMit(*z);
    });
    connect(m_tabelle, &QTableWidget::cellDoubleClicked, this, [this] {
        if (const auto z = gewaehlt())
            m_n.verbindeMit(*z);
    });
    connect(hand, &QPushButton::clicked, &m_n, &NetzAnbindung::adresseVonHand);
    auto *takt = new QTimer(this);
    takt->setInterval(1000);
    connect(takt, &QTimer::timeout, this, &Suchfenster::fuelle);
    takt->start();
    fuelle();
}

std::optional<Netzziel> Suchfenster::gewaehlt() const
{
    // Über den Schlüssel der Zeile suchen (fuelle), nicht über die Zeilennummer:
    // Die Liste kann sich zwischen Anzeige und Klick geändert haben.
    const int zeile = m_tabelle->currentRow();
    const QTableWidgetItem *item = zeile >= 0 ? m_tabelle->item(zeile, 0) : nullptr;
    if (!item)
        return std::nullopt;
    const QString schluessel = item->data(Qt::UserRole).toString();
    for (const Netzziel &z : m_n.m_betrieb->gefunden())
        if (suchschluessel(z) == schluessel)
            return z;
    return std::nullopt;
}

void Suchfenster::fuelle()
{
    if (!m_n.m_betrieb)
        return;
    // Auswahl über Veranstaltung und Hauptrechner merken, nicht über die Zeile: Die Liste ist nach
    // Namen sortiert, eine neu gefundene Veranstaltung verschiebt sonst die Auswahl auf eine andere.
    const QString vorher = m_tabelle->currentRow() >= 0 && m_tabelle->item(m_tabelle->currentRow(), 0)
                               ? m_tabelle->item(m_tabelle->currentRow(), 0)->data(Qt::UserRole).toString()
                               : QString();
    const QList<Netzziel> l = m_n.m_betrieb->gefunden();
    QStringList unpassend, schluessel;
    m_tabelle->setRowCount(static_cast<int>(l.size()));
    for (int i = 0; i < l.size(); ++i) {
        const Netzziel &z = l.at(i);
        const QStringList werte{z.name, z.datum, hauptrechnerText(z), QStringLiteral("%1:%2").arg(z.adresse).arg(z.port),
                                QString::number(z.stand)};
        for (int s = 0; s < werte.size(); ++s)
            m_tabelle->setItem(i, s, new QTableWidgetItem(werte.at(s)));
        m_tabelle->item(i, 0)->setData(Qt::UserRole, suchschluessel(z));
        if (const QString hinweis = Netzbetrieb::versionshinweis(z); !hinweis.isEmpty()) {
            for (int s = 0; s < werte.size(); ++s) {
                m_tabelle->item(i, s)->setForeground(farbe(Farbrolle::Fehler));
                m_tabelle->item(i, s)->setToolTip(hinweis);
            }
            unpassend << NetzAnbindung::tr("„%1“ ist im Netz, lässt sich hier aber nicht öffnen: %2").arg(z.name, hinweis);
        }
        schluessel << suchschluessel(z);
    }
    if (const int zeile = suchvorwahl(schluessel, vorher); zeile >= 0)
        m_tabelle->selectRow(zeile);
    else
        m_tabelle->setCurrentCell(-1, -1); // gewählte ist verschwunden oder mehrere zur Wahl: nichts vorwählen
    zeigeHinweis(static_cast<int>(l.size()), unpassend);
}

void Suchfenster::zeigeHinweis(int anzahl, const QStringList &unpassend)
{
    QString h = anzahl == 0
                    ? NetzAnbindung::tr("Suche läuft … Noch keine Veranstaltung gefunden. Am Hauptrechner muss die Veranstaltung "
                         "gespeichert und geöffnet sein (sie wird dann von selbst bereitgestellt; beim ersten Mal "
                         "fragt dort die Firewall – zulassen). Findet sich nach einigen Sekunden nichts (z. B. WLAN "
                         "mit Gerätetrennung, Firewall), hilft „Adresse von Hand …“.")
                    : NetzAnbindung::tr("%n Veranstaltung(en) gefunden. Die Liste läuft live mit.", nullptr, anzahl);
    if (!unpassend.isEmpty())
        h += QLatin1Char('\n') + unpassend.join(QLatin1Char('\n'));
    const bool eingeschraenkt = m_n.m_betrieb->gestartet() && !m_n.m_betrieb->udpMulticast();
    if (eingeschraenkt)
        h += NetzAnbindung::tr(" Hinweis: Die automatische Suche ist in diesem Netz eingeschränkt; findet sie nichts, hilft "
                "„Adresse von Hand …“.");
    m_hinweis->setText(h);
    m_hinweis->setToolTip(eingeschraenkt ? NetzAnbindung::tr("Technisch: Multicast nicht verfügbar, Suche nur über "
                                                   "Broadcast.")
                                              : QString());
}

void Suchfenster::setzeHinweis(const QString &text)
{
    m_hinweis->setText(text);
}

// --- Netzwerkstatus --------------------------------------------------------

Netzstatusfenster::Netzstatusfenster(NetzAnbindung &n, Netzbetrieb &b, QWidget *eltern) : QDialog(eltern), m_n(n), m_b(b)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(NetzAnbindung::tr("Netzwerkstatus"));
    resize(640, 320);
    auto *lay = new QVBoxLayout(this);
    m_kopf = new QLabel;
    m_kopf->setWordWrap(true);
    lay->addWidget(m_kopf);
    // Eigene IP-Adresse(n) immer sichtbar: wird am Turniertag am häufigsten
    // gebraucht (Adresse von Hand, Tablets, Fehlersuche mit dem Hallennetz).
    m_adressen = new QLabel;
    m_adressen->setObjectName(QStringLiteral("eigeneadressen"));
    m_adressen->setWordWrap(true);
    m_adressen->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(m_adressen);
    m_sperren = new QLabel;
    m_sperren->setObjectName(QStringLiteral("sperrenstatus"));
    m_sperren->setWordWrap(true);
    setzeTextrolle(m_sperren, Farbrolle::Keine, true);
    lay->addWidget(m_sperren);
    m_tabelle = new QTableWidget(0, 5);
    m_tabelle->setHorizontalHeaderLabels({NetzAnbindung::tr("Rechner"), NetzAnbindung::tr("Rolle"), NetzAnbindung::tr("Zustand"), NetzAnbindung::tr("Stand"), NetzAnbindung::tr("Version")});
    m_tabelle->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->verticalHeader()->hide();
    lay->addWidget(m_tabelle, 1);
    m_konflikt = new QLabel;
    m_konflikt->setWordWrap(true);
    setzeTextrolle(m_konflikt, Farbrolle::Fehler, true);
    lay->addWidget(m_konflikt);
    m_technik = new QLabel;
    m_technik->setWordWrap(true);
    m_technik->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_technikKnopf = erweitertKnopf(m_technik, NetzAnbindung::tr("Technische Angaben"));
    lay->addWidget(m_technikKnopf);
    lay->addWidget(m_technik);
    auto *knoepfe = new QDialogButtonBox;
    m_ende = knoepfe->addButton(NetzAnbindung::tr("Bereitstellung an diesem Rechner beenden"), QDialogButtonBox::DestructiveRole);
    m_aufheben = knoepfe->addButton(NetzAnbindung::tr("Bearbeitung freigeben …"), QDialogButtonBox::ActionRole);
    m_aufheben->setObjectName(QStringLiteral("sperreAufheben"));
    auto *duerfen = knoepfe->addButton(NetzAnbindung::tr("Wer darf Turniere führen? …"), QDialogButtonBox::ActionRole);
    duerfen->setObjectName(QStringLiteral("turnierRechner"));
    duerfen->setVisible(m_n.m_betrieb && m_n.m_betrieb->modus() == Netzbetrieb::Modus::Hauptrechner);
    connect(duerfen, &QPushButton::clicked, this, [this] { freigaben(); });
    // Prüfliste der nicht übertragenen Eingaben (2026-12-21, prueflistedialog.cpp).
    m_pruef = knoepfe->addButton(NetzAnbindung::tr("Nicht übertragene Eingaben …"), QDialogButtonBox::ActionRole);
    m_pruef->setObjectName(QStringLiteral("prueflisteOeffnen"));
    connect(m_pruef, &QPushButton::clicked, this, [this] { m_n.prueflisteDialog(); });
    connect(m_aufheben, &QPushButton::clicked, this, &Netzstatusfenster::hebeSperreAuf);
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::close);
    connect(m_ende, &QPushButton::clicked, this, &Netzstatusfenster::beende);
    fuelle();
    auto *takt = new QTimer(this);
    takt->setInterval(1000);
    connect(takt, &QTimer::timeout, this, &Netzstatusfenster::fuelle);
    takt->start();
}

// Hauptrechner: Sperre eines (hängenden) Arbeitsplatzes von Hand aufheben (2026-12-21).
void Netzstatusfenster::hebeSperreAuf()
{
    if (!m_n.m_betrieb || m_n.m_betrieb->modus() != Netzbetrieb::Modus::Hauptrechner)
        return;
    QStringList namen, bereiche;
    for (const netz::Sperre &s : m_n.m_betrieb->sperren()) {
        if (s.inhaber == m_n.m_betrieb->einstellungen().rechnerKennung)
            continue;
        namen << NetzAnbindung::tr("%1 – Rechner „%2“%3")
                     .arg(sperrbereichName(m_n.m_fenster->veranstaltung(), s.bereich),
                          s.inhaberName.isEmpty() ? s.inhaber : s.inhaberName,
                          s.haengend ? NetzAnbindung::tr(" (hängt)") : QString());
        bereiche << s.bereich;
    }
    if (namen.isEmpty()) {
        m_n.melde(NetzAnbindung::tr("Bearbeitung freigeben"), NetzAnbindung::tr("Kein anderer Rechner bearbeitet gerade etwas."));
        return;
    }
    bool ok = false;
    const QString wahl = QInputDialog::getItem(this, NetzAnbindung::tr("Bearbeitung freigeben"),
                                               NetzAnbindung::tr("Danach kann ein anderer Rechner weiterarbeiten. Was der bisherige noch nicht übertragen "
                                                  "hat, kommt nicht mehr von selbst an: Es liegt dann dort unter „Nicht übertragene "
                                                  "Eingaben“.\n\nWelche Bearbeitung freigeben?"),
                                               namen, 0, false, &ok);
    if (!ok || !m_n.frage(NetzAnbindung::tr("Bearbeitung freigeben"), NetzAnbindung::tr("%1\n\nWirklich freigeben? Bitte vorher dort nachfragen, ob noch gewertet wird.").arg(wahl)))
        return;
    const QString bereich = bereiche.value(namen.indexOf(wahl));
    if (!m_n.m_betrieb->bereichAufheben(bereich))
        m_n.melde(NetzAnbindung::tr("Bearbeitung freigeben"), NetzAnbindung::tr("Die Bearbeitung konnte nicht freigegeben werden."));
    m_n.zustandAnzeigen();
}

void Netzstatusfenster::beende()
{
    const bool ap = m_n.m_betrieb && m_n.m_betrieb->modus() == Netzbetrieb::Modus::Arbeitsplatz;
    if (m_n.frage(ap ? NetzAnbindung::tr("Verbindung trennen") : NetzAnbindung::tr("Bereitstellung beenden"),
              ap ? NetzAnbindung::tr("Verbindung zum Hauptrechner trennen?") : NetzAnbindung::tr("Bereitstellung an diesem Rechner beenden?"))) {
        m_n.beenden();
        close();
    }
}

void Netzstatusfenster::freigaben()
{
    if (!m_n.m_betrieb || m_n.m_betrieb->modus() != Netzbetrieb::Modus::Hauptrechner)
        return;
    const QString titel = NetzAnbindung::tr("Wer darf Turniere führen?");
    if (m_n.m_betrieb->codeVerlangt()) {
        m_n.melde(titel, NetzAnbindung::tr("Mit Kopplungscode darf jeder verbundene Rechner Turniere führen: Wer den Code hat, ist eingeladen."));
        return;
    }
    const auto rechner = m_n.m_betrieb->verbundeneRechner();
    if (rechner.isEmpty()) {
        m_n.melde(titel, NetzAnbindung::tr("Es ist kein anderer Rechner verbunden."));
        return;
    }
    QDialog d(this);
    d.setWindowTitle(titel);
    auto *l = new QVBoxLayout(&d);
    auto *hinweis = new QLabel(NetzAnbindung::tr("Verbundene Rechner. Ohne Haken gehen dort weiter Ansehen, Check-in und die Vorbereitung (Veranstaltungsdaten, Flächen, Turnierliste). Ein Turnier, das der Rechner gerade "
                                  "führt, behält er, bis es dort geschlossen oder hier freigegeben wird."), &d);
    hinweis->setWordWrap(true);
    l->addWidget(hinweis);
    QHash<QString, QCheckBox *> haken;
    for (auto it = rechner.constBegin(); it != rechner.constEnd(); ++it) {
        auto *h = new QCheckBox(it.value(), &d);
        h->setChecked(m_n.m_betrieb->darfTurniereFuehren(it.key()));
        l->addWidget(h);
        haken.insert(it.key(), h);
    }
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted || !m_n.m_betrieb)
        return;
    for (auto it = haken.constBegin(); it != haken.constEnd(); ++it)
        if (it.value()->isChecked() != m_n.m_betrieb->darfTurniereFuehren(it.key()))
            m_n.m_betrieb->entscheideFreigabe(it.key(), it.value()->isChecked());
}

void Netzstatusfenster::fuelle()
{
    const int offen = m_n.prueflisteAnzahl();
    m_pruef->setText(offen > 0 ? NetzAnbindung::tr("Nicht übertragene Eingaben (%1) …").arg(offen) : NetzAnbindung::tr("Nicht übertragene Eingaben …"));
    fuelleKopf();
    fuelleAdressen();
    const QString sperrtext = m_n.sperrenText();
    m_sperren->setText(sperrtext.isEmpty() ? NetzAnbindung::tr("Zurzeit bearbeitet kein Rechner etwas für sich.")
                                         : sperrtext);
    m_aufheben->setVisible(m_b.modus() == Netzbetrieb::Modus::Hauptrechner);
    m_sperren->setVisible(m_b.modus() != Netzbetrieb::Modus::Aus);
    fuelleRechner();
    m_konflikt->setText(m_b.konfliktText());
    m_konflikt->setVisible(!m_b.konfliktText().isEmpty());
    m_ende->setVisible(m_b.modus() != Netzbetrieb::Modus::Aus);
    m_ende->setText(m_b.modus() == Netzbetrieb::Modus::Arbeitsplatz ? NetzAnbindung::tr("Verbindung trennen")
                                                                  : NetzAnbindung::tr("Bereitstellung an diesem Rechner beenden"));
}

void Netzstatusfenster::fuelleKopf()
{
    QString k = m_b.modus() == Netzbetrieb::Modus::Aus
                    ? NetzAnbindung::tr("Dieser Rechner nimmt an keiner Veranstaltung im Netz teil. Rechner „%1“.")
                          .arg(m_b.einstellungen().rechnerName)
                    : m_b.statusText();
    QString t;
    if (m_b.modus() == Netzbetrieb::Modus::Arbeitsplatz && m_b.istAngeheftet(m_b.ziel().hauptrechner))
        t = NetzAnbindung::tr("Erkennungsmerkmal des Hauptrechners („Fingerabdruck“, bei der ersten Verbindung gemerkt): %1")
                .arg(gruppiert(m_b.angehefteter(m_b.ziel().hauptrechner)).replace(QLatin1Char('\n'), QLatin1Char(' ')));
    else if (m_b.modus() == Netzbetrieb::Modus::Hauptrechner) {
        k += QStringLiteral(" · ") + (m_b.codeVerlangt() ? NetzAnbindung::tr("mit Kopplungscode") : NetzAnbindung::tr("ohne Kopplungscode"));
        t = NetzAnbindung::tr("Erkennungsmerkmal dieses Rechners („Fingerabdruck“): %1")
                .arg(gruppiert(m_b.eigenerFingerabdruck()).replace(QLatin1Char('\n'), QLatin1Char(' ')));
    }
    m_kopf->setText(k);
    m_technik->setText(t);
    m_technikKnopf->setVisible(!t.isEmpty());
    if (t.isEmpty())
        m_technik->setVisible(false);
    else
        m_technik->setVisible(m_technikKnopf->isChecked());
}

void Netzstatusfenster::fuelleAdressen()
{
    const QStringList ips = m_b.eigeneAdressen();
    if (ips.isEmpty()) {
        m_adressen->setText(NetzAnbindung::tr("IP-Adresse dieses Rechners: keine – der Rechner ist mit keinem Netz verbunden."));
    } else {
        QString a = (ips.size() == 1 ? NetzAnbindung::tr("IP-Adresse dieses Rechners: %1") : NetzAnbindung::tr("IP-Adressen dieses Rechners: %1"))
                        .arg(ips.join(QStringLiteral(", ")));
        if (m_b.modus() == Netzbetrieb::Modus::Hauptrechner && m_b.knoten() && m_b.knoten()->dienst())
            a += NetzAnbindung::tr(" · Port %1/TCP").arg(m_b.knoten()->dienst()->port());
        m_adressen->setText(a);
    }
}

void Netzstatusfenster::fuelleRechner()
{
    const auto l = m_b.rechnerliste();
    m_tabelle->setRowCount(static_cast<int>(l.size()));
    for (int i = 0; i < l.size(); ++i) {
        const QStringList w{l[i].name, l[i].rolle, kernText(l[i].zustand), l[i].stand,
                            l[i].programm.isEmpty() ? NetzAnbindung::tr("–") : l[i].programm};
        for (int s = 0; s < w.size(); ++s) {
            auto *it = new QTableWidgetItem(w[s]);
            if (l[i].konflikt || (s == 4 && l[i].andereVersion))
                it->setForeground(farbe(Farbrolle::Fehler));
            m_tabelle->setItem(i, s, it);
        }
    }
}

} // namespace tz
