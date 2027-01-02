#include "checkinplatz.h"

#include "checkin.h"
#include "gestaltung.h"
#include "hauptfenster.h"
#include "kopfband.h"
#include "netzbetrieb.h"
#include "netzdialoge.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDate>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace tz {

namespace {

QString schluesselVon(const Netzziel &z) { return z.kennung + QLatin1Char('|') + z.hauptrechner; }

} // namespace

CheckinPlatz::CheckinPlatz(Hauptfenster &haupt)
    : m_haupt(haupt)
{
    setWindowTitle(tr("Tanzturnier Check-in"));
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(0);
    // Randlos; das Band mit der Zahl im Check-in-Fenster schließt darunter nahtlos an.
    auto *band = new Kopfband(this);
    auto *kopf = new QHBoxLayout(band);
    kopf->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kKlein);
    kopf->setSpacing(abstand::kKlein);
    m_name = new QLabel(this);
    m_name->setTextFormat(Qt::PlainText);
    m_name->setFont(schrift(m_name->font(), Schriftstufe::Titel, true));
    m_punkt = new QLabel(this);
    m_stand = new QLabel(this);
    m_stand->setTextFormat(Qt::PlainText);
    m_andere = new QPushButton(this);
    m_andere->setAutoDefault(false);
    m_andere->setFocusPolicy(Qt::ClickFocus); // Handscanner: Eingabetaste gehört dem Suchfeld
    kopf->addWidget(m_name, 1);
    kopf->addWidget(m_punkt);
    kopf->addWidget(m_stand);
    kopf->addWidget(m_andere);
    l->addWidget(band);

    m_stapel = new QStackedWidget(this);
    l->addWidget(m_stapel, 1);
    auto *suche = new QWidget;
    auto *s = new QVBoxLayout(suche);
    s->setContentsMargins(abstand::kGruppe, abstand::kGruppe, abstand::kGruppe, abstand::kMittel);
    s->setSpacing(abstand::kMittel);
    m_hinweis = new QLabel(suche);
    m_hinweis->setWordWrap(true);
    s->addWidget(m_hinweis);
    m_liste = new QListWidget(suche);
    m_liste->setAccessibleName(tr("Veranstaltungen im Netz"));
    s->addWidget(m_liste, 1);
    auto *knoepfe = new QHBoxLayout;
    m_adresse = new QPushButton(tr("Adresse von Hand …"), suche);
    m_verbinden = new QPushButton(tr("Verbinden"), suche);
    setzeHauptaktion(m_verbinden, true);
    knoepfe->addWidget(m_adresse);
    knoepfe->addStretch(1);
    knoepfe->addWidget(m_verbinden);
    s->addLayout(knoepfe);
    m_stapel->addWidget(suche);
    m_seiteCheckin = new QWidget;
    m_platz = new QVBoxLayout(m_seiteCheckin);
    m_platz->setContentsMargins(0, 0, 0, 0);
    m_stapel->addWidget(m_seiteCheckin);
    resize(900, 640);

    NetzAnbindung *netz = m_haupt.netz();
    netz->setzeDialogeltern(this);
    connect(m_andere, &QPushButton::clicked, this, [this] {
        if (darfTrennen(false))
            waehleNeu();
    });
    connect(m_verbinden, &QPushButton::clicked, this, &CheckinPlatz::verbindeGewaehlt);
    connect(m_liste, &QListWidget::itemActivated, this, &CheckinPlatz::verbindeGewaehlt);
    connect(m_liste, &QListWidget::currentRowChanged, this, [this](int z) { m_verbinden->setEnabled(z >= 0); });
    connect(m_adresse, &QPushButton::clicked, netz, &NetzAnbindung::adresseVonHand);
    // Abgelehnt (Kopplungscode, anderer Programmstand …): nicht von selbst wieder anklopfen.
    connect(netz->betrieb(), &Netzbetrieb::fehler, this, [this](Netzbetrieb::Fehlerart art, const QString &) {
        if (art != Netzbetrieb::Fehlerart::NichtErreichbar && art != Netzbetrieb::Fehlerart::AndererHauptrechner)
            m_vonSelbst = false;
    });
    connect(netz->betrieb(), &Netzbetrieb::zustandGeaendert, this, &CheckinPlatz::pruefe, Qt::QueuedConnection);
    auto *takt = new QTimer(this);
    connect(takt, &QTimer::timeout, this, &CheckinPlatz::pruefe);
    takt->start(500);
    pruefe();
}

CheckinPlatz::~CheckinPlatz()
{
    delete m_checkin; // vor dem Hauptfenster: es hält den Bezug auf dessen Veranstaltung
}

CheckinPlatz *CheckinPlatz::uebernehme(Hauptfenster &haupt)
{
    auto *p = new CheckinPlatz(haupt);
    p->setAttribute(Qt::WA_DeleteOnClose);
    p->m_zurueck = true;
    p->show(); // zuerst: Ohne sichtbares Fenster endet das Programm
    haupt.hide();
    return p;
}

void CheckinPlatz::pruefe()
{
    // Solange ein Dialog offen ist, nichts abbauen und nichts verbinden. Ohne
    // Verbindung nimmt er selbst nichts an.
    NetzAnbindung *netz = m_haupt.netz();
    Netzbetrieb *b = netz->betrieb();
    const bool dialog = QApplication::activeModalWidget() || netz->fragtOderMeldet();
    if (!b->gestartet() && !dialog)
        b->starte();
    const bool teilnahme = b->modus() == Netzbetrieb::Modus::Arbeitsplatz;
    const bool verbunden = teilnahme && b->checkinMoeglich();
    const QString veraltet = b->checkinVeraltet();

    if (!teilnahme && m_haupt.nurAnsicht() && !dialog)
        verlasseVeranstaltung(); // vom Hauptrechner abgelehnt oder beendet
    if (teilnahme && m_haupt.nurAnsicht() && !m_haupt.zeigtAuswahl() && !m_checkin) {
        m_checkin = m_haupt.bettCheckinEin(m_seiteCheckin);
        if (m_checkin) {
            m_platz->addWidget(m_checkin);
            m_checkin->show();
            m_stapel->setCurrentWidget(m_seiteCheckin);
            m_checkin->suchfeld()->setFocus();
            m_vonSelbst = true; // bricht die Teilnahme später ab, darf er es wieder versuchen
        }
    }
    m_haupt.zieheCheckintagNach();
    if (m_checkin)
        m_checkin->setzeVerbunden(verbunden && veraltet.isEmpty(), veraltet);
    else
        m_stapel->setCurrentIndex(0);

    zeigeZustand(teilnahme, verbunden);
    if (teilnahme || m_checkin)
        return;

    fuelleListe();
    if (m_vonSelbst && !dialog && !netz->offenerSuchdialog())
        verbindeVonSelbst();
}

void CheckinPlatz::zeigeZustand(bool teilnahme, bool verbunden)
{
    const QString name = m_checkin ? QString::fromStdString(m_haupt.veranstaltung().titel) : m_haupt.netz()->betrieb()->ziel().name;
    m_name->setText(teilnahme || m_checkin ? name : tr("Check-in"));
    m_stand->setVisible(teilnahme || m_checkin);
    m_punkt->setVisible(teilnahme || m_checkin);
    m_andere->setVisible(teilnahme || m_checkin);
    m_andere->setText(m_checkin ? tr("Andere Veranstaltung …") : tr("Abbrechen"));
    m_stand->setText(verbunden ? tr("Verbunden") : tr("Warten auf Verbindung …"));
    // Helle Zeichen statt der Statusfarben: auf dem dunklen Band wären die kaum zu sehen. Den Zustand nennt der Text daneben.
    m_punkt->setText(verbunden ? QStringLiteral("●") : QStringLiteral("○"));
    m_liste->setEnabled(!teilnahme);
    m_adresse->setEnabled(!teilnahme);
    if (teilnahme && !m_checkin) {
        m_verbinden->setEnabled(false);
        if (!m_verbindetSeit.isValid())
            m_verbindetSeit.start();
        m_hinweis->setText(m_verbindetSeit.elapsed() < 10000
                               ? tr("Verbinde mit „%1“ …").arg(name)
                               : tr("Noch keine Verbindung zu „%1“. Ist der Hauptrechner an und im selben Netz? Das Programm versucht es "
                                    "weiter. Bleibt es dabei, sperrt vermutlich die Firewall des Hauptrechners: bitte die Turnierleitung holen.").arg(name));
    } else {
        m_verbindetSeit.invalidate();
    }
}

// Genau eine Veranstaltung im Netz und das eine Weile lang: gleich verbinden.
void CheckinPlatz::verbindeVonSelbst()
{
    NetzAnbindung *netz = m_haupt.netz();
    QList<Netzziel> gefunden = netz->betrieb()->gefunden();
    gefunden.removeIf([](const Netzziel &z) { return z.nurAnzeige(); });
    const QString allein = gefunden.size() == 1 ? schluesselVon(gefunden.first()) : QString();
    if (allein != m_allein || !m_alleinSeit.isValid()) {
        m_allein = allein;
        m_alleinSeit.start();
    }
    if (!allein.isEmpty() && m_alleinSeit.elapsed() >= kAlleinMs) {
        m_vonSelbst = false; // ein Versuch; danach entscheidet der Helfer
        netz->verbindeMit(gefunden.first());
    }
}

void CheckinPlatz::fuelleListe()
{
    Netzbetrieb *b = m_haupt.netz()->betrieb();
    const QList<Netzziel> gefunden = b->gefunden();
    QStringList neu, alt;
    for (const Netzziel &z : gefunden)
        neu << schluesselVon(z) + Netzbetrieb::versionshinweis(z);
    for (int i = 0; i < m_liste->count(); ++i)
        alt << m_liste->item(i)->data(Qt::UserRole).toString() + m_liste->item(i)->toolTip();
    if (neu != alt) {
        const QString gewaehlt = m_liste->currentItem() ? m_liste->currentItem()->data(Qt::UserRole).toString() : QString();
        m_liste->clear();
        for (const Netzziel &z : gefunden) {
            const QDate d = QDate::fromString(z.datum, Qt::ISODate);
            QStringList teile{z.name};
            if (d.isValid())
                teile << QLocale().toString(d, QLocale::ShortFormat);
            teile << tr("Hauptrechner „%1“").arg(z.hauptrechnerName);
            const QString hinweis = Netzbetrieb::versionshinweis(z);
            if (!hinweis.isEmpty())
                teile << tr("Version passt nicht");
            auto *item = new QListWidgetItem(teile.join(QStringLiteral(" · ")), m_liste);
            item->setData(Qt::UserRole, schluesselVon(z));
            item->setToolTip(hinweis);
            if (schluesselVon(z) == gewaehlt || gefunden.size() == 1)
                m_liste->setCurrentItem(item);
        }
    }
    m_verbinden->setEnabled(m_liste->currentRow() >= 0);
    if (!b->udpBereit())
        m_hinweis->setText(tr("Die Suche im Netz ist nicht möglich (Programm zweimal gestartet? Firewall?). Mit „Adresse von Hand …“ geht es weiter."));
    else if (gefunden.isEmpty())
        m_hinweis->setText(tr("Suche im Netz … Noch keine Veranstaltung gefunden. Am Hauptrechner muss die Veranstaltung geöffnet sein, beide Rechner müssen im selben Netz sein."));
    else if (gefunden.size() == 1 && gefunden.first().nurAnzeige())
        m_hinweis->setText(Netzbetrieb::versionshinweis(gefunden.first()));
    else if (gefunden.size() == 1)
        m_hinweis->setText(m_vonSelbst ? tr("Eine Veranstaltung gefunden, die Verbindung beginnt gleich von selbst.") : tr("Zum Einchecken mit der Veranstaltung verbinden."));
    else
        m_hinweis->setText(tr("Mehrere Veranstaltungen gefunden. Bitte die richtige wählen."));
}

void CheckinPlatz::verbindeGewaehlt()
{
    const QListWidgetItem *item = m_liste->currentItem();
    if (!item)
        return;
    NetzAnbindung *netz = m_haupt.netz();
    for (const Netzziel &z : netz->betrieb()->gefunden())
        if (schluesselVon(z) == item->data(Qt::UserRole).toString()) {
            netz->verbindeMit(z);
            break;
        }
    pruefe();
}

void CheckinPlatz::verlasseVeranstaltung()
{
    delete m_checkin;
    m_haupt.netz()->beenden(); // zurück auf die Auswahl, die Kopie im Speicher fällt weg
    m_allein.clear();
    m_alleinSeit.invalidate();
}

void CheckinPlatz::waehleNeu()
{
    m_vonSelbst = false;
    verlasseVeranstaltung();
    pruefe();
}

bool CheckinPlatz::darfTrennen(bool beenden)
{
    const Netzbetrieb *b = m_haupt.netz()->betrieb();
    if (b->checkinsUnterwegs() > 0 || b->zahlungenUnterwegs() > 0)
        return Systemmeldung::question(this, tr("Noch nicht gespeichert"),
                                       tr("Der Hauptrechner hat noch nicht alles bestätigt, was hier eingegeben wurde. Wer jetzt trennt, "
                                          "muss dort nachsehen, ob es angekommen ist.\n\nTrotzdem trennen?"),
                                       QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
               == QMessageBox::Yes;
    if (beenden || !m_checkin)
        return true;
    return Systemmeldung::question(this, tr("Andere Veranstaltung"),
                                   tr("Verbindung zu „%1“ trennen und eine andere Veranstaltung wählen?").arg(m_name->text()),
                                   QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
           == QMessageBox::Yes;
}

void CheckinPlatz::closeEvent(QCloseEvent *e)
{
    // Abmelden oder Beenden von außen bei offenem Paar-Fenster: Es ist Kind von
    // m_checkin und liegt auf dem Stapel, also hier noch nichts löschen.
    if (m_checkin && m_checkin->dialogOffen()) {
        if (m_zurueck)
            e->ignore();
        else
            e->accept(); // aufgeräumt wird im Destruktor
        return;
    }
    if (!darfTrennen(true)) {
        e->ignore();
        return;
    }
    verlasseVeranstaltung();
    if (m_zurueck) {
        m_haupt.netz()->setzeDialogeltern(nullptr);
        m_haupt.show();
        m_haupt.activateWindow();
    }
    e->accept();
}

} // namespace tz
