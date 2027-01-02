#include "netzdialoge.h"

#include "diagnoseanbindung.h"

#include "anzeigenamen.h"
#include "systemfarben.h"

#include "kern/startgeld.h"
#include "checkin.h"
#include "checkinplatz.h"

#include "auswahl.h"
#include "hauptfenster.h"
#include "server/qr/qrcode.h"
#include "systemmeldung.h"
#include "updateanbindung.h"

#include <QCheckBox>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace tz {

namespace {

// Ampel -> Rolle der Farbtabelle (systemfarben.h).
Farbrolle rolle(netz::Ampelfarbe a)
{
    switch (a) {
    case netz::Ampelfarbe::Gruen: return Farbrolle::Erfolg;
    case netz::Ampelfarbe::Gelb: return Farbrolle::Wartet;
    case netz::Ampelfarbe::Rot: return Farbrolle::Fehler;
    }
    return Farbrolle::Gedaempft;
}

// Ampel in der Statusleiste: farbiger Punkt als Symbol, Text in Systemfarbe,
// Fettdruck über die Schrift – kein Stylesheet am Knopf (natives Zeichnen bleibt).
void setzeAmpel(QToolButton *k, Farbrolle r, bool hohl, bool fett)
{
    k->setIcon(farbpunkt(r, hohl));
    k->setProperty("ampelrolle", static_cast<int>(r));
    k->setProperty("ampelhohl", hohl);
    QFont f = k->font();
    f.setBold(fett);
    k->setFont(f);
}

// Hauptrechner in den Listen; seine Version nur, wenn sie von der eigenen abweicht.
QString hauptrechnerText(const Netzziel &z)
{
    if (z.programm.isEmpty() || z.programm == QCoreApplication::applicationVersion())
        return z.hauptrechnerName;
    return NetzAnbindung::tr("%1 (Version %2)").arg(z.hauptrechnerName, z.programm);
}

// Fingerabdruck in Vierergruppen, zum Vorlesen und Vergleichen.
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

// Turniername statt der internen Turnier-ID (Sperren laufen über die ID).
QString turnierName(const Veranstaltung &v, int id)
{
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i)
        if (v.turniere[static_cast<size_t>(i)].id == id)
            return QCoreApplication::translate("tz::NetzAnbindung", "„%1“").arg(anzeigeTitel(v.turniere[static_cast<size_t>(i)], i));
    return QCoreApplication::translate("tz::NetzAnbindung", "Turnier %1").arg(id);
}

// Aufklappbarer Bereich für technische Angaben (Fingerabdruck, Adressen, Port):
// im Normalfall eingeklappt, nur für den Abgleich oder die Fehlersuche.
QToolButton *erweitertKnopf(QWidget *inhalt, const QString &text)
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

QString wert(const QStringList &args, const char *name)
{
    const qsizetype i = args.indexOf(QString::fromLatin1(name));
    return i >= 0 && i + 1 < args.size() ? args.at(i + 1) : QString();
}

} // namespace

NetzAnbindung::NetzAnbindung(Hauptfenster *fenster) : QObject(fenster), m_fenster(fenster)
{
    baueMenue();
    baueStatusleiste();
    verbindeFenster();

    // Von selbst bereitstellen: Takt prüft Öffnen, Speichern, Wechsel und
    // Schließen der Veranstaltung (ohne weitere Eingriffe ins Hauptfenster).
    const QStringList args = QCoreApplication::arguments();
    m_automatik = !args.contains(QStringLiteral("--selbsttest")) && qEnvironmentVariableIntValue("TANZTURNIER_KEIN_NETZ") == 0;
    // Netzsuche ist unabhängig davon, ob dieser Rechner eigene
    // Veranstaltungen automatisch bereitstellt. Auf der Auswahlseite sollen
    // laufende Veranstaltungen anderer Rechner immer sichtbar sein.
    m_netzsuche = !args.contains(QStringLiteral("--selbsttest"))
                  && qEnvironmentVariableIntValue("TANZTURNIER_KEIN_NETZ") == 0;
    auto *takt = new QTimer(this);
    takt->setInterval(500);
    connect(takt, &QTimer::timeout, this, &NetzAnbindung::pruefeAutomatik);
    connect(takt, &QTimer::timeout, this, &NetzAnbindung::pruefeNetzsuche);
    takt->start();
}

void NetzAnbindung::baueMenue()
{
    QMenu *menue = m_fenster->menuBar()->addMenu(tr("&Netzwerk"));
    m_bereitstellen = menue->addAction(tr("&Bereitstellung im Netz …"), this, &NetzAnbindung::bereitstellenDialog);
    m_suchen = menue->addAction(tr("Veranstaltung im Netz &suchen …"), this, &NetzAnbindung::suchenDialog);
    menue->addSeparator();
    m_nurCheckin = menue->addAction(tr("Diesen Rechner nur für den &Check-in nutzen …"), this, [this] {
        if (m_fenster->zeigtAuswahl())
            CheckinPlatz::uebernehme(*m_fenster);
    });
    menue->addSeparator();
    m_status = menue->addAction(tr("Netzwerk&status …"), this, &NetzAnbindung::statusDialog);
    m_beenden = menue->addAction(tr("Bereitstellung beenden"), this, [this] { beenden(); });
    m_beenden->setEnabled(false);
    menue->addSeparator();
    m_vonSelbstAktion = menue->addAction(tr("Veranstaltungen von selbst im Netz bereitstellen"));
    m_vonSelbstAktion->setCheckable(true);
    m_codeAktion = menue->addAction(tr("Kopplungscode verlangen"));
    m_codeAktion->setCheckable(true);
    m_codeAktion->setToolTip(tr("Nur wer den Code kennt, kann sich verbinden. Empfohlen in offenen Hallen-WLANs."));
    connect(menue, &QMenu::aboutToShow, this, [this] {
        // Einstellungen erst beim Öffnen lesen (legt keinen Netzbetrieb an).
        const Netzeinstellungen &e = betrieb()->einstellungen();
        m_vonSelbstAktion->setChecked(e.vonSelbstBereitstellen);
        m_codeAktion->setChecked(e.kopplungscodeVerlangen);
        // Nur ohne offene Veranstaltung: Der Check-in-Platz sucht sich seine im Netz.
        m_nurCheckin->setEnabled(m_fenster->zeigtAuswahl() && !m_fenster->nurAnsicht());
    });
    connect(m_vonSelbstAktion, &QAction::triggered, this, [this](bool an) {
        betrieb()->setzeVonSelbstBereitstellen(an);
        m_nichtVonSelbst.clear();
        pruefeAutomatik();
    });
    connect(m_codeAktion, &QAction::triggered, this, [this](bool an) {
        betrieb()->setzeKopplungscodeVerlangen(an);
        zustandAnzeigen();
    });
}

void NetzAnbindung::baueStatusleiste()
{
    m_anzeige = new QToolButton;
    m_anzeige->setAutoRaise(true);
    m_anzeige->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    // Hell/Dunkel gewechselt: Punkt der Ampel neu zeichnen.
    connect(Farbschema::instanz(), &Farbschema::geaendert, m_anzeige, [k = m_anzeige] {
        if (k->property("ampelrolle").isValid())
            k->setIcon(farbpunkt(static_cast<Farbrolle>(k->property("ampelrolle").toInt()),
                                 k->property("ampelhohl").toBool()));
    });
    m_anzeige->setObjectName(QStringLiteral("netzampel"));
    m_anzeige->setToolTip(tr("Netzwerkstatus öffnen"));
    m_anzeige->hide();
    connect(m_anzeige, &QToolButton::clicked, this, &NetzAnbindung::statusDialog);
    m_fenster->statusBar()->addPermanentWidget(m_anzeige);
    m_sperrenStatus = new Kurztext;
    m_sperrenStatus->setObjectName(QStringLiteral("netzsperren"));
    setzeTextrolle(m_sperrenStatus, Farbrolle::Keine, true);
    m_sperrenStatus->setVisible(false);
    m_fenster->statusBar()->addPermanentWidget(m_sperrenStatus);
}

void NetzAnbindung::verbindeFenster()
{
    connect(m_fenster->auswahlSeite(), &AuswahlSeite::netzSuchen, this, &NetzAnbindung::suchenDialog);
    connect(m_fenster->auswahlSeite(), &AuswahlSeite::netzOeffnen, this, [this](const QString &schluessel) {
        for (const Netzziel &z : betrieb()->gefunden())
            if (z.kennung + QLatin1Char('|') + z.hauptrechner == schluessel) {
                verbindeMit(z);
                return;
            }
        melde(tr("Im Netz"), tr("Diese Veranstaltung ist nicht mehr im Netz zu sehen (Hauptrechner beendet oder "
                                "nicht erreichbar)."));
        pruefeNetzsuche();
    });
    connect(m_fenster, &Hauptfenster::standErsetzt, this, [this] {
        if (m_betrieb)
            m_betrieb->standErsetzt();
    });
    connect(m_fenster, &Hauptfenster::standGeaendert, this, [this] {
        if (m_betrieb)
            m_betrieb->standGeaendert();
        pruefeAutomatik();
    });
}

void NetzAnbindung::setzeNetzsuche(bool an)
{
    m_netzsuche = an;
    pruefeNetzsuche();
}

void NetzAnbindung::pruefeNetzsuche()
{
    AuswahlSeite *a = m_fenster->auswahlSeite();
    if (!m_netzsuche || !m_fenster->zeigtAuswahl() || m_fenster->nurAnsicht()) {
        if (!a->netzeintraege().isEmpty())
            a->setzeNetzeintraege({});
        a->setzeNetzhinweis(QString());
        return;
    }
    Netzbetrieb *b = betrieb();
    if (!b->gestartet())
        b->starte(); // nur lauschen; bereitgestellt wird hier nichts
    QList<AuswahlNetzeintrag> l;
    QStringList unpassend;
    for (const Netzziel &z : b->gefunden()) {
        const QString hinweis = Netzbetrieb::versionshinweis(z);
        l.append({z.kennung + QLatin1Char('|') + z.hauptrechner, z.kennung, z.name, z.datum, hauptrechnerText(z),
                  QStringLiteral("%1:%2").arg(z.adresse).arg(z.port), z.stand, hinweis});
        if (!hinweis.isEmpty())
            unpassend << tr("„%1“ ist im Netz, lässt sich hier aber nicht öffnen: %2").arg(z.name, hinweis);
    }
    a->setzeNetzeintraege(l);
    if (!b->udpBereit())
        a->setzeNetzhinweis(tr("Netzsuche nicht möglich: UDP-Port %1 ist belegt oder gesperrt (Programm zweimal "
                               "gestartet? Firewall?). Über „Netz / Adresse …“ → „Adresse von Hand …“ geht es weiter.")
                                .arg(b->einstellungen().ankuendigungsPort));
    else if (l.isEmpty())
        a->setzeNetzhinweis(tr("Im Netz: noch keine Veranstaltung gefunden – die Suche läuft von selbst."));
    else
        a->setzeNetzhinweis(unpassend.join(QLatin1Char('\n')));
}

void NetzAnbindung::setzeAutomatik(bool an)
{
    m_automatik = an;
    m_nichtVonSelbst.clear();
    pruefeAutomatik();
}

void NetzAnbindung::pruefeAutomatik()
{
    // Während der Suche nicht selbst bereitstellen (sonst „nimmt schon teil“).
    if (!m_automatik || m_fragtGerade || m_fenster->nurAnsicht() || m_suche)
        return;
    const Netzbetrieb::Modus modus = m_betrieb ? m_betrieb->modus() : Netzbetrieb::Modus::Aus;
    if (modus == Netzbetrieb::Modus::Arbeitsplatz)
        return;
    QString ruhe;
    auto fertig = [this, &ruhe] {
        if (ruhe != m_ruheText) {
            m_ruheText = ruhe;
            zustandAnzeigen();
        }
    };
    if (m_fenster->zeigtAuswahl()) {
        // Veranstaltung geschlossen: Bereitstellung endet; beim nächsten Öffnen wieder von selbst.
        if (modus == Netzbetrieb::Modus::Hauptrechner)
            m_betrieb->beenden();
        m_nichtVonSelbst.clear();
        return fertig();
    }
    const bool vonSelbst = !m_betrieb || m_betrieb->einstellungen().vonSelbstBereitstellen;
    if (!vonSelbst)
        return fertig();
    QString kennung = QString::fromStdString(m_fenster->veranstaltung().kennung);
    if (!m_fenster->pfad().isEmpty() && kennung.isEmpty() && m_kennungGesichert != m_fenster->pfad()) {
        // Gespeicherte Datei aus der Zeit vor der Kennung: einmal speichern
        // (vergibt die Kennung), dann bereitstellen.
        m_kennungGesichert = m_fenster->pfad();
        if (m_fenster->speichereJetzt())
            kennung = QString::fromStdString(m_fenster->veranstaltung().kennung);
    }
    if (!m_nichtVonSelbst.isEmpty() && kennung != m_nichtVonSelbst)
        m_nichtVonSelbst.clear(); // andere Veranstaltung offen
    if (m_fenster->pfad().isEmpty() || kennung.isEmpty()) {
        if (modus == Netzbetrieb::Modus::Hauptrechner)
            m_betrieb->beenden();
        ruhe = tr("nicht im Netz – erst speichern");
        return fertig();
    }
    if (kennung == m_nichtVonSelbst) {
        if (modus != Netzbetrieb::Modus::Hauptrechner)
            ruhe = m_betrieb && !m_betrieb->laeuftSchonBei().hauptrechnerName.isEmpty()
                       && m_betrieb->laeuftSchonBei().kennung == kennung
                       ? tr("nicht im Netz – läuft auf „%1“").arg(m_betrieb->laeuftSchonBei().hauptrechnerName)
                       : tr("nicht im Netz bereitgestellt");
        return fertig();
    }
    Hauptfenster *f = m_fenster;
    switch (betrieb()->automatischBereitstellen([f] { return &f->veranstaltung(); })) {
    case Netzbetrieb::Automatik::Bereitgestellt:
    case Netzbetrieb::Automatik::Abgeschaltet:
        break;
    case Netzbetrieb::Automatik::Wartet:
        ruhe = tr("Netz: suche andere Rechner …");
        break;
    case Netzbetrieb::Automatik::NichtGespeichert:
        ruhe = tr("nicht im Netz – erst speichern");
        break;
    case Netzbetrieb::Automatik::LaeuftSchon: {
        m_nichtVonSelbst = kennung;
        const Netzziel z = m_betrieb->laeuftSchonBei();
        ruhe = tr("nicht im Netz – läuft auf „%1“").arg(z.hauptrechnerName);
        fertig();
        if (z.adresse.isEmpty())
            return;
        // Zwei Hauptrechner durch bloßes Öffnen einer Kopie verhindern.
        QTimer::singleShot(0, this, [this, z] {
            m_fragtGerade = true;
            const bool ja = frage(tr("Veranstaltung läuft schon"),
                                  tr("„%1“ läuft schon auf dem Rechner „%2“ (%3).\n\nDieser Rechner stellt sie deshalb "
                                     "nicht selbst bereit. Als Arbeitsplatz verbinden (nur Ansicht)?")
                                      .arg(z.name, z.hauptrechnerName, z.adresse));
            m_fragtGerade = false;
            if (ja)
                verbindeMit(z);
        });
        return;
    }
    case Netzbetrieb::Automatik::Fehler:
        m_nichtVonSelbst = kennung;
        ruhe = tr("nicht im Netz – Netzdienst nicht gestartet");
        melde(tr("Netzwerk"),
              tr("Die Veranstaltung ließ sich nicht im Netz bereitstellen (Port %1/TCP belegt? Läuft das Programm "
                 "zweimal?). Einzelplatzbetrieb geht weiter; Details im Netzprotokoll.")
                  .arg(m_betrieb->einstellungen().dienstPort),
              false);
        break;
    }
    fertig();
}

Netzbetrieb *NetzAnbindung::betrieb()
{
    if (!m_betrieb) {
        const QStringList args = QCoreApplication::arguments();
        auto *b = new Netzbetrieb(Netzeinstellungen::ausArgumenten(args), this);
        if (const QString p = wert(args, "--netzprotokoll"); !p.isEmpty())
            b->setzeProtokolldatei(p);
        setzeBetrieb(b);
    }
    return m_betrieb;
}

void NetzAnbindung::setzeBetrieb(Netzbetrieb *b)
{
    m_betrieb = b;
    if (DiagnoseAnbindung *d = m_fenster->diagnose())
        d->verbindeNetz(b);
    if (b) // Arbeitsstand = Modell des Hauptfensters (lebt so lange wie die Anbindung)
        b->setzeArbeitsquelle([f = QPointer<Hauptfenster>(m_fenster)]() -> const Veranstaltung * {
            return f ? &f->veranstaltung() : nullptr;
        });
    verknuepfen();
    zustandAnzeigen();
    if (b && m_fenster)
        for (TurnierFenster *f : m_fenster->findChildren<TurnierFenster *>())
            f->verbindeNetz();
}

void NetzAnbindung::verknuepfen()
{
    if (!m_betrieb)
        return;
    // Reihenfolge wesentlich: Die Empfänger desselben Signals laufen in der Reihenfolge der Verbindungen.
    verknuepfeStand();
    verknuepfeFehlendes();
    verknuepfeUnterbrochenes();
    verknuepfeSperren();
    verknuepfeUebernahme();
    verknuepfeStartgeld();
    verknuepfeCheckin();
    verknuepfeVerbindung();
}

void NetzAnbindung::verknuepfeStand()
{
    m_betrieb->setzeFreigabePflicht(true);
    m_betrieb->setzeSpeicherpruefung([this] { return m_fenster->speicherfehler(); });
    connect(m_betrieb, &Netzbetrieb::freigabeErbeten, this, &NetzAnbindung::frageFreigabe, Qt::QueuedConnection);
    // Ein Dialog aus einem Turnierfenster arbeitet noch mit dem Turnier im alten Stand: erst danach übernehmen.
    m_betrieb->setzeAufschub([] {
        for (const QWidget *w = QApplication::activeModalWidget(); w; w = w->parentWidget())
            if (qobject_cast<const TurnierFenster *>(w))
                return true;
        return false;
    });
    connect(m_betrieb, &Netzbetrieb::starterEmpfangen, this, [this](const Starter &s) { m_fenster->uebernehmeStarter(s); });
    connect(m_betrieb, &Netzbetrieb::teamEmpfangen, this, [this](const Starter &team, const Teamaenderung &a) {
        if (const QStringList offen = m_fenster->uebernehmeTeam(team, a); !offen.isEmpty())
            melde(tr("Aufstellung nicht vollständig übernommen"),
                  tr("%1: An einem Arbeitsplatz geändert, hier nicht möglich: %2. Bitte die Aufstellung prüfen.")
                      .arg(QString::fromStdString(anzeigename(team)), offen.join(QStringLiteral("; "))),
                  false);
    });
    connect(m_betrieb, &Netzbetrieb::teamAbgelehnt, this,
            [this](int turnier, const QString &teams, const QString &gesichert) {
                melde(tr("Aufstellung nicht vollständig übernommen"),
                      tr("%1: Die hier geänderte Aufstellung von %2 ist am Hauptrechner nicht oder nur zum Teil eingetragen; dort wurde das Team "
                         "inzwischen auch geändert. Angezeigt wird wieder der Stand des Hauptrechners. Bitte die Aufstellung prüfen.%3")
                          .arg(turnierName(m_fenster->veranstaltung(), turnier), teams,
                               gesichert.isEmpty() ? QString() : tr("\n\nIhre Eingaben wurden gesichert unter: %1").arg(gesichert)),
                      false);
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::netzstandGeaendert, this, [this](const Netzstand &n) { m_fenster->setzeNetzstand(n); });
    connect(m_betrieb, &Netzbetrieb::nummernkonflikt, this,
            [this](int turnier, const QString &text) {
                melde(tr("Startnummer doppelt vergeben"),
                      tr("%1: Vom Arbeitsplatz kam ein nachgemeldeter Starter, dessen Nummer inzwischen anderweitig vergeben ist. Seine "
                         "Eingaben sind übernommen, bitte eine der beiden Nummern ändern.\n\n%2")
                          .arg(turnierName(m_fenster->veranstaltung(), turnier), text),
                      false);
            },
            Qt::QueuedConnection);
}

// Fehlt etwas, das dieser Rechner schon hatte. `was` nennt es, wenn er inzwischen selbst Hauptrechner ist: Dann ist nicht
// „dort“, sondern hier die ältere Fassung geöffnet.
void NetzAnbindung::meldeAelter(const QString &text, const QString &was)
{
    melde(tr("Hauptrechner mit älterem Stand"),
          m_betrieb->modus() == Netzbetrieb::Modus::Hauptrechner
              ? tr("Dieser Rechner ist jetzt selbst Hauptrechner. Die hier geöffnete Fassung der Veranstaltung ist älter als das, was er "
                   "zuletzt hatte. Älter oder nicht vorhanden:\n%1\n\nBitte prüfen, ob es eine neuere Datei oder Sicherung gibt, bevor weitergewertet oder "
                   "kassiert wird. Was fehlt, liegt unter „Nicht übertragene Eingaben“ (Netzwerkstatus) und lässt sich dort vergleichen und "
                   "übernehmen.").arg(was)
              : text,
          false);
}

// Der Hauptrechner hat weniger, als dieser Rechner schon hatte.
void NetzAnbindung::verknuepfeFehlendes()
{
    connect(m_betrieb, &Netzbetrieb::bestaetigtesFehlt, this,
            [this](const QList<int> &turniere) {
                QStringList namen;
                for (int id : turniere)
                    namen << turnierName(m_fenster->veranstaltung(), id);
                meldeAelter(tr("Am Hauptrechner fehlen Eingaben, die an diesem Rechner gemacht und schon bestätigt waren:\n%1\n\nVermutlich ist dort "
                               "eine ältere Fassung der Veranstaltung geöffnet. Bitte dort prüfen. Der letzte Stand liegt hier unter „Nicht "
                               "übertragene Eingaben“ (Netzwerkstatus) und lässt sich dort vergleichen und übernehmen.")
                                .arg(namen.join(u'\n')),
                            namen.join(u'\n'));
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::aeltererStandEmpfangen, this,
            [this](const QStringList &titel) {
                meldeAelter(tr("Der Hauptrechner zeigt diese Turniere in einem älteren Stand, als dieser Rechner sie zuletzt empfangen hatte:\n%1\n\n"
                               "Vermutlich ist dort eine ältere Fassung der Veranstaltung geöffnet. Bitte dort prüfen, bevor weitergewertet wird. Der "
                               "neuere Stand liegt hier unter „Nicht übertragene Eingaben“ (Netzwerkstatus) und lässt sich dort vergleichen und "
                               "übernehmen. Wurde am Hauptrechner absichtlich etwas zurückgenommen, verwerfen Sie ihn dort.")
                                .arg(titel.join(u'\n')),
                            titel.join(u'\n'));
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::aeltereKopfteileEmpfangen, this,
            [this](const QStringList &bereiche) {
                QStringList namen;
                for (const QString &b : bereiche)
                    namen << sperrbereichName(m_fenster->veranstaltung(), b);
                meldeAelter(tr("Der Hauptrechner zeigt diese Angaben in einem älteren Stand, als dieser Rechner sie zuletzt hatte:\n%1\n\nVermutlich "
                               "ist dort eine ältere Fassung der Veranstaltung geöffnet. Bitte dort prüfen. Der neuere Stand liegt hier unter „Nicht "
                               "übertragene Eingaben“ (Netzwerkstatus) und lässt sich dort vergleichen und übernehmen. Wurde am Hauptrechner "
                               "absichtlich etwas zurückgenommen, verwerfen Sie ihn dort.")
                                .arg(namen.join(u'\n')),
                            namen.join(u'\n'));
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::checkinsFehlen, this,
            [this](int anzahl) {
                meldeAelter(tr("Am Hauptrechner fehlen %n Check-in(s), die an diesem Rechner gemacht und schon bestätigt waren.\n\nVermutlich ist dort "
                               "eine ältere Fassung der Veranstaltung geöffnet. Bitte dort prüfen. Die Buchungen liegen hier unter „Nicht "
                               "übertragene Eingaben“ (Netzwerkstatus) und lassen sich dort nachtragen.", nullptr, anzahl),
                            tr("%n Check-in(s)", nullptr, anzahl));
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::zahlungenFehlen, this,
            [this](int anzahl) {
                meldeAelter(tr("Am Hauptrechner fehlen %n Startgeldbuchung(en), die an diesem Rechner gemacht und schon bestätigt waren.\n\nVermutlich ist "
                               "dort eine ältere Fassung der Veranstaltung geöffnet. Bitte dort prüfen, bevor noch einmal kassiert wird. Die Buchungen liegen "
                               "hier unter „Nicht übertragene Eingaben“ (Netzwerkstatus) und lassen sich dort nachtragen.", nullptr, anzahl),
                            tr("%n Startgeldbuchung(en)", nullptr, anzahl));
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::empfangeneZahlungenFehlen, this,
            [this](int anzahl) {
                meldeAelter(tr("Am Hauptrechner fehlen %n Startgeldbuchung(en), die an einem anderen Rechner gebucht wurden und die dieser Rechner "
                               "schon empfangen hatte.\n\nVermutlich ist dort eine ältere Fassung der Veranstaltung geöffnet. Bitte dort prüfen, bevor "
                               "noch einmal kassiert wird. Die Buchungen liegen hier unter „Nicht übertragene Eingaben“ (Netzwerkstatus) und lassen "
                               "sich dort nachtragen. Trägt sie ein anderer Rechner nach, werden sie nicht doppelt gebucht.", nullptr, anzahl),
                            tr("%n Startgeldbuchung(en)", nullptr, anzahl));
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::angelegteTurniereFehlen, this,
            [this](const QStringList &titel) {
                meldeAelter(tr("Am Hauptrechner fehlen Turniere, die an diesem Rechner angelegt und schon bestätigt waren:\n%1\n\nVermutlich ist dort eine "
                               "ältere Fassung der Veranstaltung geöffnet. Bitte dort prüfen. Sie liegen hier unter „Nicht übertragene Eingaben“ "
                               "(Netzwerkstatus) und lassen sich dort wieder anlegen.").arg(titel.join(u'\n')),
                            titel.join(u'\n'));
            },
            Qt::QueuedConnection);
}

// Was vor einer Unterbrechung an diesem Rechner eingegeben war.
void NetzAnbindung::verknuepfeUnterbrochenes()
{
    connect(m_betrieb, &Netzbetrieb::kopfteileGesichert, this,
            [this](const QStringList &bereiche) {
                QStringList namen;
                for (const QString &b : bereiche)
                    namen << sperrbereichName(m_fenster->veranstaltung(), b);
                melde(tr("Eingaben nicht übertragen"),
                      tr("Das Programm wurde an diesem Rechner beendet, bevor der Hauptrechner diese Änderungen bestätigt hat:\n%1\n\nSie liegen unter "
                         "„Nicht übertragene Eingaben“ (Netzwerkstatus) und lassen sich dort vergleichen und übernehmen.").arg(namen.join(u'\n')),
                      false);
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::prueflisteOffen, this,
            [this](int anzahl) {
                melde(tr("Nicht übertragene Eingaben"),
                      tr("An diesem Rechner sind %n Eingabe(n) für diese Veranstaltung noch nicht übertragen. Sie liegen unter „Nicht übertragene "
                         "Eingaben“ (Netzwerkstatus) und lassen sich dort vergleichen, übernehmen oder verwerfen.", nullptr, anzahl),
                      false);
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::laufenderStand, this,
            [this](const Turnier &t, const QList<Starter> &neu) { m_fenster->uebernehmeLaufenden(t, neu); });
    connect(m_betrieb, &Netzbetrieb::laufendErledigt, this,
            [this](int turnier, const QString &gesichert) {
                const QString name = turnierName(m_fenster->veranstaltung(), turnier);
                if (gesichert.isEmpty())
                    m_fenster->statusBar()->showMessage(tr("%1: Eingaben von vor der Unterbrechung übernommen.").arg(name), 15000);
                else
                    melde(tr("Eingaben nicht übertragen"),
                          tr("%1: Am Hauptrechner gilt inzwischen ein anderer Stand. Er wurde an einem anderen Rechner bearbeitet, oder am "
                             "Hauptrechner ist eine ältere Fassung geöffnet. Was an diesem Rechner noch nicht übertragen war, liegt unter "
                             "„Nicht übertragene Eingaben“ (Netzwerkstatus) und lässt sich dort vergleichen und übernehmen.").arg(name),
                          false);
            },
            Qt::QueuedConnection);
}

void NetzAnbindung::verknuepfeSperren()
{
    connect(m_betrieb, &Netzbetrieb::zustandGeaendert, this, [this] { m_fenster->gleicheDigiSperrenAb(); });
    connect(m_betrieb, &Netzbetrieb::zustandGeaendert, this, &NetzAnbindung::zustandAnzeigen);
    connect(m_betrieb, &Netzbetrieb::sperrenGeaendert, this, &NetzAnbindung::zustandAnzeigen);
    connect(m_betrieb, &Netzbetrieb::sperreErgebnis, this,
            [this](int, bool, const QString &) { zustandAnzeigen(); });
    connect(m_betrieb, &Netzbetrieb::sperreVerloren, this,
            [this](int turnier, const QString &grund, const QString &gesichert) {
                zustandAnzeigen();
                const QString zusatz = gesichert.isEmpty()
                                           ? QString()
                                           : tr(" Die nicht übertragene Eingabe wurde gesichert unter: %1").arg(gesichert);
                if (m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Aus) { // die ganze Teilnahme ist zu Ende
                    melde(tr("Bearbeiten nicht mehr möglich"), turnierName(m_fenster->veranstaltung(), turnier) + QStringLiteral(": ") + kernText(grund) + zusatz, false);
                    return;
                }
                melde(tr("Bearbeiten nicht mehr möglich"),
                      tr("Turnier %1 kann an diesem Rechner nicht mehr bearbeitet werden. %2%3\n\n"
                         "Das Turnier wird jetzt nur angezeigt. Zum Weiterarbeiten erneut in die Seite klicken, das Turnier erneut öffnen oder "
                         "im Turnierfenster „Bearbeiten übernehmen“ wählen.")
                          .arg(turnierName(m_fenster->veranstaltung(), turnier), kernText(grund), zusatz),
                      false);
            },
            Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::veranstaltungEmpfangen, this, &NetzAnbindung::empfangen);
    connect(m_betrieb, &Netzbetrieb::programmVorgabe, this, [this](const QString &version, bool vereinbar, bool schonVerbunden) {
        if (UpdateAnbindung *u = m_fenster->update())
            u->vorgabe(version, vereinbar, schonVerbunden);
    });
    connect(m_betrieb, &Netzbetrieb::hinweis, this,
            [this](const QString &text) { melde(tr("Änderung nicht verteilt"), text, false); }, Qt::QueuedConnection);
    // Sperrbereiche der Seiten (2026-12-21): Hinweis live nachziehen.
    connect(m_betrieb, &Netzbetrieb::sperrenGeaendert, this, [this] { m_fenster->aktualisiereSeitenHinweis(); });
    connect(m_betrieb, &Netzbetrieb::bereichErgebnis, this,
            [this](const QString &bereich, bool erteilt, const QString &bei) {
                m_fenster->seitenBereichBeantwortet(bereich, erteilt, bei);
                zustandAnzeigen();
            });
    connect(m_betrieb, &Netzbetrieb::bereichVerloren, this,
            [this](const QString &bereich, const QString &grund, const QString &gesichert) {
                m_fenster->seitenBereichBeantwortet(bereich, false, QString(), false);
                zustandAnzeigen();
                // Arbeitsplatz: nicht übernommene Eingaben vom Bildschirm nehmen
                // (gesichert sind sie schon unter nicht-uebertragen/).
                if (m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Arbeitsplatz && m_fenster->nurAnsicht()
                    && m_betrieb->empfangen())
                    m_betrieb->zeigeEmpfangenes(); // wartet auf einen offenen Dialog, der noch im alten Stand arbeitet
                if (netz::turnierAusBereich(bereich))
                    return; // Turnier: eigene Meldung über sperreVerloren
                const QString zusatz = gesichert.isEmpty()
                                           ? QString()
                                           : tr(" Die nicht übertragene Eingabe wurde gesichert unter: %1").arg(gesichert);
                melde(tr("Bearbeiten nicht mehr möglich"),
                      tr("%1 kann an diesem Rechner nicht mehr bearbeitet werden. %2%3")
                          .arg(sperrbereichName(m_fenster->veranstaltung(), bereich), kernText(grund), zusatz),
                      false);
            },
            Qt::QueuedConnection);
}

void NetzAnbindung::verknuepfeUebernahme()
{
    // Hauptrechner: Turnier eines Sperrinhabers (Turnierseite/Startliste am Arbeitsplatz).
    connect(m_betrieb, &Netzbetrieb::turnierEmpfangen, this, [this](const Turnier &t, const QString &von) {
        if (m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Hauptrechner)
            m_fenster->uebernehmeTurnier(t, von);
    });
    // Hauptrechner: Kopf-Ausschnitt eines Sperrinhabers übernehmen, speichern, verteilen.
    connect(m_betrieb, &Netzbetrieb::kopfteilEmpfangen, this,
            [this](const QString &bereich, const QJsonObject &teil, const QString &von, const QString &kennung) {
                if (m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Hauptrechner)
                    m_fenster->uebernehmeKopfteil(bereich, teil, von, kennung);
            });
    // Prüfliste (2026-12-21): Übernahme einer gesicherten Eingabe abgeschlossen.
    connect(m_betrieb, &Netzbetrieb::pruefeintragErledigt, this,
            [this](const QString &, bool uebernommen, const QString &text) {
                zustandAnzeigen();
                if (uebernommen)
                    m_fenster->statusBar()->showMessage(tr("Gesicherte Eingabe: %1").arg(kernText(text)), 8000);
                else
                    melde(tr("Gesicherte Eingabe nicht übernommen"),
                          tr("Der Hauptrechner hat die gesicherte Eingabe nicht übernommen: %1\n\nSie bleibt in der Liste "
                             "„Nicht übertragene Eingaben“ (Netzwerkstatus).")
                              .arg(kernText(text)),
                          false);
            },
            Qt::QueuedConnection);
    // Arbeitsplatz: Turnier-Auftrag abgelehnt (veraltet, Turnier weg, Sperre weg).
    connect(m_betrieb, &Netzbetrieb::eingabeAbgelehnt, this,
            [this](int turnier, const QString &grund, const QString &gesichert) {
                melde(tr("Änderung nicht übernommen"),
                      tr("Der Hauptrechner hat die Änderung an %1 nicht übernommen: %2%3\n\nAngezeigt wird wieder der "
                         "Stand des Hauptrechners.")
                          .arg(turnierName(m_fenster->veranstaltung(), turnier), kernText(grund),
                               gesichert.isEmpty() ? QString()
                                                   : tr("\n\nIhre Eingaben wurden gesichert unter: %1").arg(gesichert)),
                      false);
            },
            Qt::QueuedConnection);
}

void NetzAnbindung::verknuepfeStartgeld()
{
    // Startgeld (2026-12-20). Hauptrechner: Buchung eines Check-in-Arbeitsplatzes
    // ins Modell, sofort speichern, Kopf verteilen (Hauptfenster::bucheStartgeld,
    // Ergebnis im Netzprotokoll). Arbeitsplatz: Ablehnung melden.
    connect(m_betrieb, &Netzbetrieb::zahlungEmpfangen, this, [this](const Zahlung &z, const QString &von) {
        if (!m_betrieb || m_betrieb->modus() != Netzbetrieb::Modus::Hauptrechner)
            return;
        QString f;
        if (!m_fenster->bucheStartgeld(z, &f))
            melde(tr("Startgeld nicht gebucht"),
                  tr("Eine Buchung von „%1“ über %2 wurde nicht übernommen: %3")
                      .arg(von, anzeigeZahl(betragText(z.betrag)), f),
                  false);
    });
    connect(m_betrieb, &Netzbetrieb::zahlungAbgelehnt, this, [this](const Zahlung &z, const QString &grund) {
        melde(tr("Startgeld nicht gebucht"),
              tr("Der Hauptrechner hat die Buchung über %1 nicht angenommen: %2\n\nBitte erneut buchen, sobald die "
                 "Verbindung steht.")
                  .arg(anzeigeZahl(betragText(z.betrag)), kernText(grund)),
              false);
        if (CheckinFenster *c = m_fenster ? m_fenster->checkinFenster() : nullptr)
            c->zahlungNichtGebucht(z.kennung, kernText(grund));
    }, Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::zahlungUnbestaetigt, this, [this](const Zahlung &z) {
        melde(tr("Startgeld unbestätigt"),
              tr("Die Verbindung wurde beendet, bevor der Hauptrechner die Buchung über %1 bestätigt hat. Bitte am "
                 "Hauptrechner prüfen, ob sie gebucht ist, bevor erneut kassiert wird.")
                  .arg(anzeigeZahl(betragText(z.betrag))),
              false);
        if (CheckinFenster *c = m_fenster ? m_fenster->checkinFenster() : nullptr)
            c->zahlungNichtGebucht(z.kennung, tr("Verbindung beendet, Buchung unbestätigt – am Hauptrechner prüfen"), true);
    }, Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::zahlungUngesichert, this, [this](const Zahlung &, const QString &grund) { meldeUngesichert(grund); }, Qt::QueuedConnection);
}

void NetzAnbindung::verknuepfeCheckin()
{
    // Check-in (2026-12-28), Wege wie beim Startgeld.
    connect(m_betrieb, &Netzbetrieb::checkinEmpfangen, this, [this](const Checkinbuchung &b, const QString &von) {
        if (!m_betrieb || m_betrieb->modus() != Netzbetrieb::Modus::Hauptrechner)
            return;
        QString f;
        if (!m_fenster->bucheCheckin(b, &f))
            melde(tr("Check-in nicht übernommen"), tr("Ein Check-in von „%1“ wurde nicht übernommen: %2").arg(von, kernText(f)), false);
    });
    connect(m_betrieb, &Netzbetrieb::checkinEintragen, this,
            [this](int turnier, const Checkinbuchung &b) { m_fenster->trageCheckinNach(turnier, b); });
    connect(m_betrieb, &Netzbetrieb::checkinErgebnis, this, [this](const QString &kennung, bool gebucht, const QString &grund) {
        CheckinFenster *c = m_fenster->checkinFenster();
        QString wer;
        const bool imFenster = m_fenster->wrCheckinErgebnis(kennung, gebucht, grund) || (c && c->checkinErgebnis(kennung, gebucht, grund, &wer));
        if (gebucht)
            meldeUngesichert(grund);
        if (imFenster || gebucht)
            return;
        // Fenster des Paares inzwischen geschlossen: sagen, um wen es geht.
        melde(tr("Check-in nicht gespeichert"),
              wer.isEmpty() ? kernText(grund)
                            : tr("Der Check-in von %1 wurde NICHT gespeichert. Bitte noch einmal suchen und den Stand prüfen.\n\n%2").arg(wer, kernText(grund)),
              false);
    }, Qt::QueuedConnection);
}

void NetzAnbindung::verknuepfeVerbindung()
{
    // Verzögert: nicht mitten im Rückruf der Netzverbindung einen modalen Dialog öffnen.
    connect(m_betrieb, &Netzbetrieb::fehler, this, &NetzAnbindung::fehlerMelden, Qt::QueuedConnection);
    connect(m_betrieb, &Netzbetrieb::sondiert, this, &NetzAnbindung::sondiert);
    connect(m_betrieb, &Netzbetrieb::sondierungFehlgeschlagen, this,
            [this](const QString &g) { melde(tr("Adresse von Hand"), g); });
    connect(m_betrieb, &Netzbetrieb::uebersichtGeaendert, this, &NetzAnbindung::fuelleSuchliste);
    connect(m_betrieb, &Netzbetrieb::bereitstellungBeendet, this, [this](const QString &grund) {
        if (m_bereit)
            m_bereit->close();
        if (!grund.isEmpty() && !m_automatik)
            melde(tr("Bereitstellung beendet"), grund, false);
        QTimer::singleShot(0, this, &NetzAnbindung::pruefeAutomatik); // ggf. neue Veranstaltung bereitstellen
    });
}

// Nicht modal und ohne Fokus: Am Hauptrechner wird vielleicht gerade gewertet, ein Enter soll nichts erlauben.
void NetzAnbindung::frageFreigabe(const QString &rechner, const QString &name)
{
    if (!m_betrieb || m_betrieb->modus() != Netzbetrieb::Modus::Hauptrechner || m_betrieb->darfTurniereFuehren(rechner))
        return;
    const QString titel = tr("Turniere an „%1“ führen").arg(name);
    const QString text = tr("Rechner „%1“ möchte ein Turnier dieser Veranstaltung führen. Darf er Turniere führen?\n\nDie Antwort gilt für die "
                            "ganze Veranstaltung und lässt sich im Netzwerkstatus ändern. Ansehen und Check-in gehen auch ohne.").arg(name);
    if (rueckfrage) {
        m_betrieb->entscheideFreigabe(rechner, rueckfrage(titel, text));
        return;
    }
    auto *box = new QMessageBox(QMessageBox::Question, titel, text, QMessageBox::NoButton, eltern());
    box->setObjectName(QStringLiteral("freigabeFrage"));
    box->setTextFormat(Qt::PlainText); // den Namen nennt der andere Rechner
    QPushButton *ja = box->addButton(tr("Darf Turniere führen"), QMessageBox::YesRole);
    QPushButton *nein = box->addButton(tr("Nicht erlauben"), QMessageBox::NoRole);
    for (QPushButton *b : {ja, nein})
        b->setAutoDefault(false);
    box->setEscapeButton(nein);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setAttribute(Qt::WA_ShowWithoutActivating);
    box->setWindowFlag(Qt::WindowStaysOnTopHint); // sonst hinter dem Turnierfenster, in dem gerade gewertet wird
    box->setWindowModality(Qt::NonModal);
    connect(box, &QMessageBox::buttonClicked, this, [this, rechner, ja](QAbstractButton *b) {
        if (m_betrieb)
            m_betrieb->entscheideFreigabe(rechner, b == ja);
    });
    connect(box, &QDialog::finished, this, [this, rechner, box] { // Fensterkreuz: keine Antwort
        if (m_betrieb && !box->clickedButton())
            m_betrieb->vertageFreigabe(rechner);
    });
    connect(m_betrieb, &Netzbetrieb::bereitstellungBeendet, box, &QWidget::close);
    box->show();
}

void NetzAnbindung::freigabenDialog(QWidget *eltern)
{
    if (!m_betrieb || m_betrieb->modus() != Netzbetrieb::Modus::Hauptrechner)
        return;
    const QString titel = tr("Wer darf Turniere führen?");
    if (m_betrieb->codeVerlangt()) {
        melde(titel, tr("Mit Kopplungscode darf jeder verbundene Rechner Turniere führen: Wer den Code hat, ist eingeladen."));
        return;
    }
    const auto rechner = m_betrieb->verbundeneRechner();
    if (rechner.isEmpty()) {
        melde(titel, tr("Es ist kein anderer Rechner verbunden."));
        return;
    }
    QDialog d(eltern);
    d.setWindowTitle(titel);
    auto *l = new QVBoxLayout(&d);
    auto *hinweis = new QLabel(tr("Verbundene Rechner. Ohne Haken gehen dort weiter Ansehen, Check-in und die Vorbereitung (Veranstaltungsdaten, Flächen, Turnierliste). Ein Turnier, das der Rechner gerade "
                                  "führt, behält er, bis es dort geschlossen oder hier freigegeben wird."), &d);
    hinweis->setWordWrap(true);
    l->addWidget(hinweis);
    QHash<QString, QCheckBox *> haken;
    for (auto it = rechner.constBegin(); it != rechner.constEnd(); ++it) {
        auto *h = new QCheckBox(it.value(), &d);
        h->setChecked(m_betrieb->darfTurniereFuehren(it.key()));
        l->addWidget(h);
        haken.insert(it.key(), h);
    }
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted || !m_betrieb)
        return;
    for (auto it = haken.constBegin(); it != haken.constEnd(); ++it)
        if (it.value()->isChecked() != m_betrieb->darfTurniereFuehren(it.key()))
            m_betrieb->entscheideFreigabe(it.key(), it.value()->isChecked());
}

QString NetzAnbindung::sperrenText() const
{
    if (!m_betrieb || m_betrieb->modus() == Netzbetrieb::Modus::Aus)
        return {};
    QStringList zeilen;
    for (const netz::Sperre &s : m_betrieb->sperren()) {
        const QString name = s.turnier > 0 ? turnierName(m_fenster->veranstaltung(), s.turnier)
                                           : sperrbereichName(m_fenster->veranstaltung(), s.bereich);
        if (s.inhaber == m_betrieb->einstellungen().rechnerKennung)
            zeilen << tr("%1 wird an diesem Rechner bearbeitet").arg(name);
        else
            zeilen << tr("%1 wird an Rechner „%2“ bearbeitet")
                          .arg(name, s.inhaberName.isEmpty() ? s.inhaber : s.inhaberName);
    }
    return zeilen.join(QStringLiteral(" · "));
}

QWidget *NetzAnbindung::eltern() const
{
    if (m_eltern)
        return m_eltern;
    return m_fenster;
}

bool NetzAnbindung::frage(const QString &titel, const QString &text)
{
    if (rueckfrage)
        return rueckfrage(titel, text);
    return Systemmeldung::question(eltern(), titel, text) == QMessageBox::Yes;
}

QString NetzAnbindung::frageText(const QString &titel, const QString &text)
{
    if (eingabe)
        return eingabe(titel, text);
    QInputDialog d(eltern());
    d.setWindowTitle(titel);
    d.setLabelText(text);
    QWidget *feld = d.findChild<QLineEdit *>();
    schwaerzeImBericht(feld ? feld : &d); // hier wird der Kopplungscode getippt
    return d.exec() == QDialog::Accepted ? d.textValue() : QString();
}

void NetzAnbindung::melde(const QString &titel, const QString &text, bool modal)
{
    if (hinweis) {
        hinweis(titel, text);
        return;
    }
    if (modal) {
        Systemmeldung::information(eltern(), titel, text);
        Systemmeldung::beendeOhneFenster();
        return;
    }
    auto *box = new QMessageBox(QMessageBox::Information, titel, text, QMessageBox::Ok, eltern());
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setAttribute(Qt::WA_ShowWithoutActivating); // ein Enter beim Werten schlösse die Meldung ungelesen
    box->setWindowFlag(Qt::WindowStaysOnTopHint);
    box->setWindowModality(Qt::NonModal);
    connect(box, &QDialog::finished, qApp, &Systemmeldung::beendeOhneFenster, Qt::QueuedConnection);
    box->show();
}

void NetzAnbindung::zustandAnzeigen()
{
    const Netzbetrieb::Modus modus = m_betrieb ? m_betrieb->modus() : Netzbetrieb::Modus::Aus;
    const QString sperren = sperrenText();
    if (CheckinFenster *c = m_fenster->checkinFenster())
        c->setzeVerbunden(!m_fenster->nurAnsicht() || (modus == Netzbetrieb::Modus::Arbeitsplatz && m_betrieb->checkinMoeglich()
                                                       && m_betrieb->checkinVeraltet().isEmpty()),
                          m_betrieb ? m_betrieb->checkinVeraltet() : QString());
    // Zwei Rechner mit derselben Veranstaltung: an beiden einmal deutlich sagen, nicht nur in der Statuszeile.
    const bool abgeloest = m_betrieb && m_betrieb->abgeloest(), loesteAb = m_betrieb && !m_betrieb->abgeloesteHauptrechner().isEmpty();
    if (std::exchange(m_abgeloest, abgeloest) != abgeloest) {
        m_fenster->abloesungGeaendert();
        if (abgeloest)
            melde(tr("Anderer Hauptrechner"), m_betrieb->konfliktText(), false);
    }
    if (!std::exchange(m_loesteAb, loesteAb) && loesteAb)
        melde(tr("Anderer Hauptrechner abgelöst"), m_betrieb->abloesungText(), false);
    if (m_sperrenStatus) {
        m_sperrenStatus->setzeText(sperren, QString(sperren).replace(QStringLiteral(" · "), QStringLiteral("\n")));
        m_sperrenStatus->setVisible(!sperren.isEmpty());
    }
    // Beide Einstiege bleiben aktiv: Bereitstellen zeigt am Hauptrechner Code
    // und QR erneut, sonst erklären sie „nur eine Veranstaltung je Rechner“.
    const bool verwaist = modus == Netzbetrieb::Modus::Aus && m_fenster->nurAnsicht();
    m_anzeige->setVisible(modus != Netzbetrieb::Modus::Aus || verwaist);
    m_beenden->setEnabled(modus != Netzbetrieb::Modus::Aus || verwaist);
    m_beenden->setText(modus == Netzbetrieb::Modus::Hauptrechner ? tr("Bereitstellung beenden")
                                                                  : tr("Verbindung trennen"));
    if (verwaist) {
        // Teilnahme beendet (z. B. Ablehnung nach neuem Kopplungscode): alte Kopie, nicht verbunden.
        m_anzeige->setText(tr("Arbeitsplatz · nicht verbunden"));
        setzeAmpel(m_anzeige, Farbrolle::Fehler, false, true);
        m_fenster->setzeNetzHinweis(tr("Dieser Rechner zeigt nur an und ist NICHT mit dem Hauptrechner verbunden – "
                                       "der Stand ist veraltet. Netzwerk → Verbindung trennen, dann neu suchen."));
        return;
    }
    if (modus == Netzbetrieb::Modus::Aus) {
        m_fenster->setzeNetzHinweis(QString());
        m_anzeige->setVisible(!m_ruheText.isEmpty());
        m_anzeige->setText(m_ruheText);
        setzeAmpel(m_anzeige, Farbrolle::Gedaempft, true, false);
        m_anzeige->setToolTip(tr("Gespeicherte Veranstaltungen werden von selbst im Netz bereitgestellt (abschaltbar im "
                                 "Menü Netzwerk). Beim ersten Mal fragt die Firewall – bitte zulassen, sonst finden "
                                 "die Arbeitsplätze nichts."));
        return;
    }
    const netz::Ampelfarbe a = m_betrieb->ampel();
    m_anzeige->setText(m_betrieb->statusText());
    m_anzeige->setToolTip(modus == Netzbetrieb::Modus::Hauptrechner
                              ? tr("Netzwerkstatus öffnen. Finden Arbeitsplätze nichts: Firewall dieses Rechners für das "
                                   "Programm zulassen.")
                              : tr("Netzwerkstatus öffnen"));
    setzeAmpel(m_anzeige, rolle(a), false, true);
    if (modus == Netzbetrieb::Modus::Arbeitsplatz)
        m_fenster->setzeNetzHinweis(a == netz::Ampelfarbe::Rot
                                        ? tr("Dieser Rechner zeigt nur an · Verbindung zum Hauptrechner wird "
                                             "hergestellt …")
                                        : m_fenster->nurAnsichtText());
    if (m_bereitStatus)
        m_bereitStatus->setText(m_betrieb->statusText() + (m_betrieb->konfliktText().isEmpty()
                                                               ? QString()
                                                               : QStringLiteral("\n\n") + m_betrieb->konfliktText()));
}

// --- Hauptrechner ----------------------------------------------------------

bool NetzAnbindung::bereitstellen(QString *meldung)
{
    auto fehler = [meldung](const QString &t) {
        if (meldung)
            *meldung = t;
        return false;
    };
    if (m_fenster->nurAnsicht())
        return fehler(tr("Dieser Rechner ist Arbeitsplatz einer anderen Veranstaltung. Ein Rechner nimmt nur an "
                         "einer Veranstaltung teil; zuerst die Verbindung trennen."));
    if (m_fenster->zeigtAuswahl() || m_fenster->pfad().isEmpty())
        return fehler(tr("Bitte zuerst eine gespeicherte Veranstaltung öffnen. Nur eine Veranstaltung mit Datei "
                         "lässt sich im Netz bereitstellen."));
    if ((m_fenster->geaendert() || m_fenster->veranstaltung().kennung.empty()) && !m_fenster->speichereJetzt())
        return fehler(tr("Die Veranstaltung ließ sich nicht speichern; ohne gespeicherten Stand keine Bereitstellung."));
    Hauptfenster *f = m_fenster;
    if (betrieb()->modus() == Netzbetrieb::Modus::Aus) {
        // Auch von Hand keine zweite Bereitstellung derselben Veranstaltung
        // (ohne Code wäre das ein echter Konflikt, der alles anhält).
        const QString kennung = QString::fromStdString(f->veranstaltung().kennung);
        m_betrieb->starte();
        for (const Netzziel &z : m_betrieb->gefunden())
            if (z.kennung == kennung && z.hauptrechner != m_betrieb->einstellungen().rechnerKennung)
                return fehler(tr("„%1“ läuft schon auf dem Rechner „%2“ (%3). Ein zweiter Hauptrechner derselben "
                                 "Veranstaltung würde beide anhalten. Hier als Arbeitsplatz verbinden: Veranstaltung "
                                 "schließen und "
                                 "„Netzwerk → Veranstaltung im Netz suchen …“.")
                                  .arg(z.name, z.hauptrechnerName, z.adresse));
    }
    m_nichtVonSelbst.clear();
    const auto r = betrieb()->bereitstellen([f] { return &f->veranstaltung(); });
    switch (r) {
    case Netzbetrieb::Bereitstellung::Ok:
        return true;
    case Netzbetrieb::Bereitstellung::NichtGespeichert:
        return fehler(tr("Die Veranstaltung ist noch nicht vollständig gespeichert; bitte speichern."));
    case Netzbetrieb::Bereitstellung::SchonInVeranstaltung:
        return fehler(tr("Dieser Rechner nimmt schon an „%1“ teil. Ein Rechner kann nur an einer Veranstaltung "
                         "gleichzeitig teilnehmen.")
                          .arg(m_betrieb->veranstaltungName()));
    case Netzbetrieb::Bereitstellung::AndererHauptrechnerAktiv:
        return fehler(tr("Für diese Veranstaltung ist im Netz schon ein Hauptrechner aktiv. Diesen Rechner als "
                         "Arbeitsplatz verbinden: Veranstaltung schließen und "
                         "„Netzwerk → Veranstaltung im Netz suchen …“."));
    case Netzbetrieb::Bereitstellung::DienstNichtGestartet:
        return fehler(tr("Der Netzdienst ließ sich nicht starten (Port %1/TCP belegt oder die Netz-Identität "
                         "fehlt). Läuft das Programm schon ein zweites Mal?")
                          .arg(m_betrieb->einstellungen().dienstPort));
    case Netzbetrieb::Bereitstellung::NichtGestartet:
        return fehler(tr("Der Netzbetrieb ließ sich nicht starten."));
    }
    return false;
}

void NetzAnbindung::bereitstellenDialog()
{
    QString meldung;
    if (!bereitstellen(&meldung)) {
        melde(tr("Veranstaltung im Netz bereitstellen"), meldung);
        return;
    }
    if (m_bereit) {
        m_bereit->raise();
        m_bereit->activateWindow();
        return;
    }
    auto *dlg = new QDialog(m_fenster);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Bereitstellung im Netz"));
    m_bereit = dlg;
    auto *lay = new QVBoxLayout(dlg);
    auto *kopf = new QLabel;
    kopf->setWordWrap(true);
    lay->addWidget(kopf);
    auto *code = new QLabel;
    code->setObjectName(QStringLiteral("kopplungscode"));
    QFont gross = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    gross.setPointSize(34);
    gross.setBold(true);
    code->setFont(gross);
    code->setAlignment(Qt::AlignCenter);
    code->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(code);
    auto *qrBild = new QLabel;
    qrBild->setAlignment(Qt::AlignCenter);
    lay->addWidget(qrBild);
    auto *daten = new QLabel;
    daten->setWordWrap(true);
    daten->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(erweitertKnopf(daten, tr("Technische Angaben (Abgleich, Adresse von Hand)")));
    lay->addWidget(daten);
    m_bereitStatus = new QLabel;
    m_bereitStatus->setWordWrap(true);
    lay->addWidget(m_bereitStatus);
    QPushButton *neu = nullptr;
    auto fuellen = [this, kopf, code, qrBild, daten, &neu] {
        if (!m_betrieb)
            return;
        const bool mitCode = m_betrieb->codeVerlangt();
        kopf->setText(mitCode ? tr("„%1“ ist im Netz bereitgestellt. Arbeitsplätze wählen "
                                   "„Netzwerk → Veranstaltung im Netz suchen …“ und "
                                   "geben diesen Kopplungscode ein:")
                                    .arg(m_betrieb->veranstaltungName())
                              : tr("„%1“ ist im Netz bereitgestellt – ohne Kopplungscode. Arbeitsplätze wählen "
                                   "„Netzwerk → Veranstaltung im Netz suchen …“ und verbinden per Doppelklick. Jedes Gerät im selben Netz kann die "
                                   "Veranstaltung damit lesen (verschlüsselt, aber ohne Zugangsschutz); in offenen "
                                   "WLANs „Netzwerk → Kopplungscode verlangen“ einschalten.")
                                    .arg(m_betrieb->veranstaltungName()));
        code->setText(m_betrieb->kopplungscode());
        code->setVisible(mitCode);
        for (QWidget *w : std::initializer_list<QWidget *>{code, qrBild, daten})
            schwaerzeImBericht(w);
        if (neu)
            neu->setVisible(mitCode);
        const QString text = m_betrieb->verbindungstext();
        const qr::QrCode q = qr::erzeuge(text.toUtf8());
        if (q.gueltig()) {
            QPixmap p;
            p.loadFromData(qr::alsPng(q, 5), "PNG");
            qrBild->setPixmap(p);
        } else {
            qrBild->setText(tr("(QR-Code: Text zu lang)"));
        }
        daten->setText(tr("Adressen dieses Rechners: %1 · Port %2/TCP\n\nErkennungsmerkmal dieses Rechners "
                          "(„Fingerabdruck“). Arbeitsplätze merken es sich bei der ersten Verbindung und warnen, "
                          "wenn es sich ändert – dann hier vergleichen:\n%3\n\nVerbindungstext für "
                          "„Adresse von Hand“:\n%4")
                           .arg(m_betrieb->eigeneAdressen().join(QStringLiteral(", ")))
                           .arg(m_betrieb->knoten() && m_betrieb->knoten()->dienst()
                                    ? m_betrieb->knoten()->dienst()->port()
                                    : 0)
                           .arg(gruppiert(m_betrieb->eigenerFingerabdruck()), text));
    };
    auto *knoepfe = new QDialogButtonBox;
    neu = knoepfe->addButton(tr("Neuen Kopplungscode …"), QDialogButtonBox::ActionRole);
    fuellen();
    auto *ende = knoepfe->addButton(tr("Bereitstellung beenden"), QDialogButtonBox::DestructiveRole);
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    connect(neu, &QPushButton::clicked, dlg, [this, code] {
        if (!frage(tr("Neuer Kopplungscode"),
                   tr("Alle Arbeitsplätze werden getrennt und müssen den neuen Code eingeben. Fortfahren?")))
            return;
        m_betrieb->neuerKopplungscode();
        code->setText(m_betrieb->kopplungscode());
    });
    connect(ende, &QPushButton::clicked, dlg, [this, dlg] {
        if (frage(tr("Bereitstellung beenden"),
                  tr("Die Arbeitsplätze verlieren die Verbindung zu dieser Veranstaltung. Beenden?"))) {
            m_nichtVonSelbst = m_betrieb ? m_betrieb->kennung() : QString(); // nicht sofort neu starten
            beenden(false);
            dlg->close();
        }
    });
    zustandAnzeigen();
    dlg->show();
}

// --- Arbeitsplatz ----------------------------------------------------------

void NetzAnbindung::suchenDialog()
{
    if (betrieb()->modus() == Netzbetrieb::Modus::Hauptrechner && m_betrieb->arbeitsplatzAnzahl() == 0) {
        // Häufig: die offene Veranstaltung wurde von selbst bereitgestellt.
        if (!frage(tr("Veranstaltung im Netz suchen"),
                   tr("Dieser Rechner stellt „%1“ gerade selbst im Netz bereit (kein Arbeitsplatz verbunden). Ein "
                      "Rechner nimmt nur an einer Veranstaltung teil.\n\nBereitstellung beenden und im Netz suchen?")
                       .arg(m_betrieb->veranstaltungName())))
            return;
        m_nichtVonSelbst = m_betrieb->kennung();
        m_betrieb->beenden();
    }
    if (m_betrieb->modus() != Netzbetrieb::Modus::Aus) {
        melde(tr("Veranstaltung im Netz suchen"),
              tr("Dieser Rechner nimmt schon an „%1“ teil. Ein Rechner kann nur an einer Veranstaltung "
                 "gleichzeitig teilnehmen; zuerst trennen bzw. die Bereitstellung beenden.")
                  .arg(m_betrieb->veranstaltungName()));
        return;
    }
    m_betrieb->starte();
    if (m_suche) {
        m_suche->raise();
        m_suche->activateWindow();
        return;
    }
    auto *dlg = new QDialog(eltern());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Veranstaltung im Netz suchen"));
    dlg->resize(720, 380);
    m_suche = dlg;
    auto *lay = new QVBoxLayout(dlg);
    m_sucheTabelle = new QTableWidget(0, 5);
    m_sucheTabelle->setHorizontalHeaderLabels({tr("Veranstaltung"), tr("Datum"), tr("Hauptrechner"), tr("Adresse"),
                                               tr("Stand")});
    m_sucheTabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_sucheTabelle->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_sucheTabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_sucheTabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_sucheTabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_sucheTabelle->verticalHeader()->hide();
    lay->addWidget(m_sucheTabelle, 1);
    m_sucheHinweis = new QLabel;
    m_sucheHinweis->setWordWrap(true);
    lay->addWidget(m_sucheHinweis);
    auto *knoepfe = new QDialogButtonBox;
    auto *hand = knoepfe->addButton(tr("Adresse von Hand …"), QDialogButtonBox::ActionRole);
    auto *verbinden = knoepfe->addButton(tr("Verbinden"), QDialogButtonBox::AcceptRole);
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    auto gewaehlt = [this]() -> std::optional<Netzziel> {
        // Über den Schlüssel der Zeile suchen (fuelleSuchliste), nicht über die Zeilennummer:
        // Die Liste kann sich zwischen Anzeige und Klick geändert haben.
        const int zeile = m_sucheTabelle ? m_sucheTabelle->currentRow() : -1;
        const QTableWidgetItem *item = zeile >= 0 ? m_sucheTabelle->item(zeile, 0) : nullptr;
        if (!item)
            return std::nullopt;
        const QString schluessel = item->data(Qt::UserRole).toString();
        for (const Netzziel &z : m_betrieb->gefunden())
            if (QStringLiteral("%1|%2|%3:%4").arg(z.kennung, z.hauptrechner, z.adresse).arg(z.port) == schluessel)
                return z;
        return std::nullopt;
    };
    connect(verbinden, &QPushButton::clicked, dlg, [this, gewaehlt] {
        if (const auto z = gewaehlt())
            verbindeMit(*z);
    });
    connect(m_sucheTabelle, &QTableWidget::cellDoubleClicked, dlg, [this, gewaehlt] {
        if (const auto z = gewaehlt())
            verbindeMit(*z);
    });
    connect(hand, &QPushButton::clicked, this, &NetzAnbindung::adresseVonHand);
    auto *takt = new QTimer(dlg);
    takt->setInterval(1000);
    connect(takt, &QTimer::timeout, this, &NetzAnbindung::fuelleSuchliste);
    takt->start();
    fuelleSuchliste();
    dlg->show();
}

void NetzAnbindung::adresseVonHand()
{
    const QString vorgabe = m_betrieb->einstellungen().letzteAdresse;
    QString t = frageText(tr("Adresse von Hand"),
                          tr("Adresse des Hauptrechners, z. B. 192.168.1.20 oder 192.168.1.20:%1, oder den "
                             "Verbindungstext (tznetz:…) aus dem Bereitstellungsfenster:%2")
                              .arg(netz::kDienstPort)
                              .arg(vorgabe.isEmpty() ? QString() : tr("\n(zuletzt: %1)").arg(vorgabe)))
                    .trimmed();
    if (t.isEmpty())
        return;
    if (const auto z = Netzbetrieb::ausVerbindungstext(t)) {
        verbindeMit(*z);
        return;
    }
    quint16 port = m_betrieb->einstellungen().dienstPort;
    if (const qsizetype d = t.lastIndexOf(QLatin1Char(':')); d > 0) {
        port = static_cast<quint16>(t.mid(d + 1).toUInt());
        t = t.left(d);
    }
    if (port == 0) {
        melde(tr("Adresse von Hand"), tr("Ungültiger Port."));
        return;
    }
    if (m_sucheHinweis)
        m_sucheHinweis->setText(tr("Prüfe %1 (Port %2) … höchstens 6 Sekunden.").arg(t).arg(port));
    m_betrieb->sondieren(t, port); // Ergebnis: sondiert() oder sondierungFehlgeschlagen
}

void NetzAnbindung::fuelleSuchliste()
{
    if (!m_sucheTabelle || !m_betrieb)
        return;
    // Auswahl über Veranstaltung und Hauptrechner merken, nicht über die Zeile: Die Liste ist nach
    // Namen sortiert, eine neu gefundene Veranstaltung verschiebt sonst die Auswahl auf eine andere.
    auto schluessel = [](const Netzziel &z) {
        return QStringLiteral("%1|%2|%3:%4").arg(z.kennung, z.hauptrechner, z.adresse).arg(z.port);
    };
    const QString vorher = m_sucheTabelle->currentRow() >= 0 && m_sucheTabelle->item(m_sucheTabelle->currentRow(), 0)
                               ? m_sucheTabelle->item(m_sucheTabelle->currentRow(), 0)->data(Qt::UserRole).toString()
                               : QString();
    const QList<Netzziel> l = m_betrieb->gefunden();
    int zeile = -1;
    QStringList unpassend;
    m_sucheTabelle->setRowCount(static_cast<int>(l.size()));
    for (int i = 0; i < l.size(); ++i) {
        const Netzziel &z = l.at(i);
        const QStringList werte{z.name, z.datum, hauptrechnerText(z), QStringLiteral("%1:%2").arg(z.adresse).arg(z.port),
                                QString::number(z.stand)};
        for (int s = 0; s < werte.size(); ++s)
            m_sucheTabelle->setItem(i, s, new QTableWidgetItem(werte.at(s)));
        m_sucheTabelle->item(i, 0)->setData(Qt::UserRole, schluessel(z));
        if (const QString hinweis = Netzbetrieb::versionshinweis(z); !hinweis.isEmpty()) {
            for (int s = 0; s < werte.size(); ++s) {
                m_sucheTabelle->item(i, s)->setForeground(farbe(Farbrolle::Fehler));
                m_sucheTabelle->item(i, s)->setToolTip(hinweis);
            }
            unpassend << tr("„%1“ ist im Netz, lässt sich hier aber nicht öffnen: %2").arg(z.name, hinweis);
        }
        if (!vorher.isEmpty() && schluessel(z) == vorher)
            zeile = i;
    }
    if (zeile >= 0)
        m_sucheTabelle->selectRow(zeile);
    else if (l.size() == 1 && vorher.isEmpty())
        m_sucheTabelle->selectRow(0); // nur eine Veranstaltung: Vorwahl ist eindeutig
    else
        m_sucheTabelle->setCurrentCell(-1, -1); // gewählte ist verschwunden oder mehrere zur Wahl: nichts vorwählen
    QString h = l.isEmpty()
                    ? tr("Suche läuft … Noch keine Veranstaltung gefunden. Am Hauptrechner muss die Veranstaltung "
                         "gespeichert und geöffnet sein (sie wird dann von selbst bereitgestellt; beim ersten Mal "
                         "fragt dort die Firewall – zulassen). Findet sich nach einigen Sekunden nichts (z. B. WLAN "
                         "mit Gerätetrennung, Firewall), hilft „Adresse von Hand …“.")
                    : tr("%n Veranstaltung(en) gefunden. Die Liste läuft live mit.", nullptr, static_cast<int>(l.size()));
    if (!unpassend.isEmpty())
        h += QLatin1Char('\n') + unpassend.join(QLatin1Char('\n'));
    const bool eingeschraenkt = m_betrieb->gestartet() && !m_betrieb->udpMulticast();
    if (eingeschraenkt)
        h += tr(" Hinweis: Die automatische Suche ist in diesem Netz eingeschränkt; findet sie nichts, hilft "
                "„Adresse von Hand …“.");
    if (m_sucheHinweis) {
        m_sucheHinweis->setText(h);
        m_sucheHinweis->setToolTip(eingeschraenkt ? tr("Technisch: Multicast nicht verfügbar, Suche nur über "
                                                       "Broadcast.")
                                                  : QString());
    }
}

void NetzAnbindung::sondiert(const Netzziel &z)
{
    verbindeMit(z);
}

bool NetzAnbindung::verbindeMit(const Netzziel &zielIn, const QString &kopplungscode)
{
    Netzbetrieb *b = betrieb();
    Netzziel ziel = zielIn;
    if (ziel.nurAnzeige()) {
        melde(tr("Versionen passen nicht zusammen"), Netzbetrieb::versionshinweis(ziel));
        return false;
    }
    const QString hrName = ziel.hauptrechnerName.isEmpty() ? ziel.adresse : ziel.hauptrechnerName;
    if (b->istAngeheftet(ziel.hauptrechner) && !ziel.fingerabdruck.isEmpty()
        && b->angehefteter(ziel.hauptrechner) != ziel.fingerabdruck) {
        if (!frage(tr("Hauptrechner nicht wiedererkannt (Fingerabdruck geändert)"),
                   tr("Der Hauptrechner „%1“ weist sich anders aus als bei der ersten Verbindung: Sein "
                      "Erkennungsmerkmal („Fingerabdruck“) hat sich geändert.\n\nBisher:\n%2\n\nJetzt:\n%3\n\n"
                      "Das passiert nach einer Neuinstallation des Hauptrechners – oder wenn sich ein anderer Rechner "
                      "für ihn ausgibt. Bitte mit der Anzeige am Hauptrechner vergleichen (Netzwerk → Bereitstellung "
                      "im Netz → Technische Angaben).\n\nDas neue Erkennungsmerkmal annehmen und verbinden?")
                       .arg(hrName, gruppiert(b->angehefteter(ziel.hauptrechner)), gruppiert(ziel.fingerabdruck))))
            return false;
        b->fingerabdruckVerwerfen(ziel.hauptrechner);
    }
    if (!b->istAngeheftet(ziel.hauptrechner)) {
        if (ziel.fingerabdruck.isEmpty()) {
            melde(tr("Verbinden"), tr("Der Hauptrechner hat sich bei der Suche nicht ausgewiesen (kein "
                                      "Fingerabdruck gemeldet); bitte „Adresse von Hand …“ verwenden."));
            return false;
        }
        // Erste Verbindung: Fingerabdruck wird still angeheftet (Nutzervorgabe
        // 2026-12-20); Anzeige im Netzwerkstatus. Nur ein geänderter warnt.
    }
    const QString code = kopplungscode; // leer = ohne Kopplungscode
    switch (b->verbinden(ziel, code)) {
    case Netzbetrieb::Verbinden::Ok:
        break;
    case Netzbetrieb::Verbinden::CodeUngueltig:
        melde(tr("Kopplungscode"), tr("Der Kopplungscode hat 12 Zeichen (z. B. ABC-DEF-GHJ-KMN)."));
        return false;
    case Netzbetrieb::Verbinden::SchonInVeranstaltung:
        return false; // Meldung kam über fehler()
    case Netzbetrieb::Verbinden::ZielUnvollstaendig:
    case Netzbetrieb::Verbinden::NichtGestartet:
        melde(tr("Verbinden"), tr("Verbinden nicht möglich (Ziel unvollständig oder Netz nicht gestartet)."));
        return false;
    }
    m_letztesZiel = ziel;
    m_letzterCode = code;
    if (m_suche)
        m_suche->close();
    return true;
}

void NetzAnbindung::empfangen(const Veranstaltung &v)
{
    if (!m_betrieb || m_betrieb->modus() != Netzbetrieb::Modus::Arbeitsplatz)
        return;
    if (!m_fenster->nurAnsicht() && !m_fenster->setzeNurAnsicht(true)) {
        beenden(false); // offene Veranstaltung ließ sich nicht verlassen
        return;
    }
    m_fenster->uebernehmeNetzstand(v);
    zustandAnzeigen();
}

void NetzAnbindung::fehlerMelden(Netzbetrieb::Fehlerart art, const QString &meldung)
{
    const QString text = kernText(meldung);
    using F = Netzbetrieb::Fehlerart;
    if (m_meldungOffen)
        return; // eine Meldung genügt; alles steht im Netzprotokoll
    m_meldungOffen = true;
    struct Zuruecksetzen {
        bool &b;
        ~Zuruecksetzen() { b = false; }
    } zuruecksetzen{m_meldungOffen};
    if (art == F::FingerabdruckGeaendert && !m_letztesZiel.hauptrechner.isEmpty()) {
        if (frage(tr("Hauptrechner nicht wiedererkannt (Fingerabdruck geändert)"),
                  text + tr("\n\nDas neue Erkennungsmerkmal des Hauptrechners annehmen?"))
            && frage(tr("Neuen Fingerabdruck annehmen"),
                     tr("Wirklich annehmen? Danach gilt das neue Erkennungsmerkmal. Bitte vorher mit der Anzeige am "
                        "Hauptrechner vergleichen (Netzwerk → Bereitstellung im Netz → Technische Angaben)."))) {
            m_betrieb->fingerabdruckVerwerfen(m_letztesZiel.hauptrechner);
            const Netzziel z = m_letztesZiel;
            const QString c = m_letzterCode;
            QTimer::singleShot(100, this, [this, z, c] { verbindeMit(z, c); });
        }
        return;
    }
    if (art == F::KopplungscodeFalsch && !m_letztesZiel.kennung.isEmpty()) {
        // Hauptrechner verlangt einen Code (Einstellung dort): erfragen, neu verbinden.
        const QString c = frageText(tr("Kopplungscode"), text + tr("\n\nKopplungscode (12 Zeichen):")).trimmed();
        if (!c.isEmpty()) {
            // Aktuelles Ziel des Betriebs (Adresse kann sich geändert haben).
            const Netzziel z = m_betrieb->ziel().kennung.isEmpty() ? m_letztesZiel : m_betrieb->ziel();
            QTimer::singleShot(100, this, [this, z, c] { verbindeMit(z, c); });
        }
        return;
    }
    // Nicht erreichbar, anderer Rechner: ruhig, nicht modal (es wird weiter versucht und weiter gewertet).
    melde(art == F::NichtErreichbar ? tr("Hauptrechner nicht erreichbar") : art == F::AndererHauptrechner ? tr("Anderer Hauptrechner") : tr("Netzwerk"), text,
          art != F::NichtErreichbar && art != F::AndererHauptrechner);
}

// Einmal sagen, bis der Hauptrechner wieder speichert; das Check-in-Fenster zeigt es bei jedem Paar.
void NetzAnbindung::meldeUngesichert(const QString &grund)
{
    if (std::exchange(m_ungesichert, !grund.isEmpty()) || grund.isEmpty())
        return;
    melde(tr("Am Hauptrechner nicht gespeichert"),
          tr("Der Hauptrechner hat die Buchung angenommen, kann die Veranstaltung aber gerade nicht speichern: %1\n\nBitte dort Bescheid geben. "
             "Fällt der Hauptrechner vorher aus, fehlen die Buchungen; dieser Rechner bietet sie nach dem nächsten Verbinden zum Nachtragen an.")
              .arg(kernText(grund)),
          false);
}

void NetzAnbindung::beenden(bool zurAuswahl)
{
    const bool warArbeitsplatz = m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Arbeitsplatz;
    if (m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Hauptrechner)
        m_nichtVonSelbst = m_betrieb->kennung(); // von Hand beendet: nicht gleich wieder von selbst
    if (m_betrieb)
        m_betrieb->beenden();
    m_letzterCode.clear();
    if (m_fenster->nurAnsicht() || warArbeitsplatz) {
        m_fenster->setzeNurAnsicht(false);
        if (zurAuswahl)
            m_fenster->zeigeAuswahl(); // die Kopie im Speicher wird nicht bearbeitbar gelassen
    }
    zustandAnzeigen();
}

void NetzAnbindung::statusDialog()
{
    Netzbetrieb *b = betrieb();
    if (m_statusDlg) {
        m_statusDlg->raise();
        return;
    }
    auto *dlg = new QDialog(m_fenster);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Netzwerkstatus"));
    dlg->resize(640, 320);
    m_statusDlg = dlg;
    auto *lay = new QVBoxLayout(dlg);
    auto *kopf = new QLabel;
    kopf->setWordWrap(true);
    lay->addWidget(kopf);
    // Eigene IP-Adresse(n) immer sichtbar: wird am Turniertag am häufigsten
    // gebraucht (Adresse von Hand, Tablets, Fehlersuche mit dem Hallennetz).
    auto *adressen = new QLabel;
    adressen->setObjectName(QStringLiteral("eigeneadressen"));
    adressen->setWordWrap(true);
    adressen->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(adressen);
    auto *sperren = new QLabel;
    sperren->setObjectName(QStringLiteral("sperrenstatus"));
    sperren->setWordWrap(true);
    setzeTextrolle(sperren, Farbrolle::Keine, true);
    lay->addWidget(sperren);
    auto *tab = new QTableWidget(0, 5);
    tab->setHorizontalHeaderLabels({tr("Rechner"), tr("Rolle"), tr("Zustand"), tr("Stand"), tr("Version")});
    tab->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tab->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tab->verticalHeader()->hide();
    lay->addWidget(tab, 1);
    auto *konflikt = new QLabel;
    konflikt->setWordWrap(true);
    setzeTextrolle(konflikt, Farbrolle::Fehler, true);
    lay->addWidget(konflikt);
    auto *technik = new QLabel;
    technik->setWordWrap(true);
    technik->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *technikKnopf = erweitertKnopf(technik, tr("Technische Angaben"));
    lay->addWidget(technikKnopf);
    lay->addWidget(technik);
    auto *knoepfe = new QDialogButtonBox;
    auto *ende = knoepfe->addButton(tr("Bereitstellung an diesem Rechner beenden"), QDialogButtonBox::DestructiveRole);
    // Hauptrechner: Sperre eines (hängenden) Arbeitsplatzes von Hand aufheben (2026-12-21).
    auto *aufheben = knoepfe->addButton(tr("Bearbeitung freigeben …"), QDialogButtonBox::ActionRole);
    aufheben->setObjectName(QStringLiteral("sperreAufheben"));
    connect(aufheben, &QPushButton::clicked, dlg, [this, dlg] {
        if (!m_betrieb || m_betrieb->modus() != Netzbetrieb::Modus::Hauptrechner)
            return;
        QStringList namen, bereiche;
        for (const netz::Sperre &s : m_betrieb->sperren()) {
            if (s.inhaber == m_betrieb->einstellungen().rechnerKennung)
                continue;
            namen << tr("%1 – Rechner „%2“%3")
                         .arg(sperrbereichName(m_fenster->veranstaltung(), s.bereich),
                              s.inhaberName.isEmpty() ? s.inhaber : s.inhaberName,
                              s.haengend ? tr(" (hängt)") : QString());
            bereiche << s.bereich;
        }
        if (namen.isEmpty()) {
            melde(tr("Bearbeitung freigeben"), tr("Kein anderer Rechner bearbeitet gerade etwas."));
            return;
        }
        bool ok = false;
        const QString wahl = QInputDialog::getItem(dlg, tr("Bearbeitung freigeben"),
                                                   tr("Danach kann ein anderer Rechner weiterarbeiten. Was der bisherige noch nicht übertragen "
                                                      "hat, kommt nicht mehr von selbst an: Es liegt dann dort unter „Nicht übertragene "
                                                      "Eingaben“.\n\nWelche Bearbeitung freigeben?"),
                                                   namen, 0, false, &ok);
        if (!ok || !frage(tr("Bearbeitung freigeben"), tr("%1\n\nWirklich freigeben? Bitte vorher dort nachfragen, ob noch gewertet wird.").arg(wahl)))
            return;
        const QString bereich = bereiche.value(namen.indexOf(wahl));
        if (!m_betrieb->bereichAufheben(bereich))
            melde(tr("Bearbeitung freigeben"), tr("Die Bearbeitung konnte nicht freigegeben werden."));
        zustandAnzeigen();
    });
    auto *duerfen = knoepfe->addButton(tr("Wer darf Turniere führen? …"), QDialogButtonBox::ActionRole);
    duerfen->setObjectName(QStringLiteral("turnierRechner"));
    duerfen->setVisible(m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Hauptrechner);
    connect(duerfen, &QPushButton::clicked, dlg, [this, dlg] { freigabenDialog(dlg); });
    // Prüfliste der nicht übertragenen Eingaben (2026-12-21, prueflistedialog.cpp).
    auto *pruef = knoepfe->addButton(tr("Nicht übertragene Eingaben …"), QDialogButtonBox::ActionRole);
    pruef->setObjectName(QStringLiteral("prueflisteOeffnen"));
    connect(pruef, &QPushButton::clicked, dlg, [this] { prueflisteDialog(); });
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    connect(ende, &QPushButton::clicked, dlg, [this, dlg] {
        const bool ap = m_betrieb && m_betrieb->modus() == Netzbetrieb::Modus::Arbeitsplatz;
        if (frage(ap ? tr("Verbindung trennen") : tr("Bereitstellung beenden"),
                  ap ? tr("Verbindung zum Hauptrechner trennen?") : tr("Bereitstellung an diesem Rechner beenden?"))) {
            beenden();
            dlg->close();
        }
    });
    auto fuellen = [this, b, kopf, adressen, sperren, tab, konflikt, ende, aufheben, technik, technikKnopf, pruef] {
        const int offen = prueflisteAnzahl();
        pruef->setText(offen > 0 ? tr("Nicht übertragene Eingaben (%1) …").arg(offen) : tr("Nicht übertragene Eingaben …"));
        QString k = b->modus() == Netzbetrieb::Modus::Aus
                        ? tr("Dieser Rechner nimmt an keiner Veranstaltung im Netz teil. Rechner „%1“.")
                              .arg(b->einstellungen().rechnerName)
                        : b->statusText();
        QString t;
        if (b->modus() == Netzbetrieb::Modus::Arbeitsplatz && b->istAngeheftet(b->ziel().hauptrechner))
            t = tr("Erkennungsmerkmal des Hauptrechners („Fingerabdruck“, bei der ersten Verbindung gemerkt): %1")
                    .arg(gruppiert(b->angehefteter(b->ziel().hauptrechner)).replace(QLatin1Char('\n'), QLatin1Char(' ')));
        else if (b->modus() == Netzbetrieb::Modus::Hauptrechner) {
            k += QStringLiteral(" · ") + (b->codeVerlangt() ? tr("mit Kopplungscode") : tr("ohne Kopplungscode"));
            t = tr("Erkennungsmerkmal dieses Rechners („Fingerabdruck“): %1")
                    .arg(gruppiert(b->eigenerFingerabdruck()).replace(QLatin1Char('\n'), QLatin1Char(' ')));
        }
        kopf->setText(k);
        const QStringList ips = b->eigeneAdressen();
        if (ips.isEmpty()) {
            adressen->setText(tr("IP-Adresse dieses Rechners: keine – der Rechner ist mit keinem Netz verbunden."));
        } else {
            QString a = (ips.size() == 1 ? tr("IP-Adresse dieses Rechners: %1") : tr("IP-Adressen dieses Rechners: %1"))
                            .arg(ips.join(QStringLiteral(", ")));
            if (b->modus() == Netzbetrieb::Modus::Hauptrechner && b->knoten() && b->knoten()->dienst())
                a += tr(" · Port %1/TCP").arg(b->knoten()->dienst()->port());
            adressen->setText(a);
        }
        technik->setText(t);
        technikKnopf->setVisible(!t.isEmpty());
        if (t.isEmpty())
            technik->setVisible(false);
        else
            technik->setVisible(technikKnopf->isChecked());
        const QString sperrtext = sperrenText();
        sperren->setText(sperrtext.isEmpty() ? tr("Zurzeit bearbeitet kein Rechner etwas für sich.")
                                             : sperrtext);
        aufheben->setVisible(b->modus() == Netzbetrieb::Modus::Hauptrechner);
        sperren->setVisible(b->modus() != Netzbetrieb::Modus::Aus);
        const auto l = b->rechnerliste();
        tab->setRowCount(static_cast<int>(l.size()));
        for (int i = 0; i < l.size(); ++i) {
            const QStringList w{l[i].name, l[i].rolle, kernText(l[i].zustand), l[i].stand,
                                l[i].programm.isEmpty() ? tr("–") : l[i].programm};
            for (int s = 0; s < w.size(); ++s) {
                auto *it = new QTableWidgetItem(w[s]);
                if (l[i].konflikt || (s == 4 && l[i].andereVersion))
                    it->setForeground(farbe(Farbrolle::Fehler));
                tab->setItem(i, s, it);
            }
        }
        konflikt->setText(b->konfliktText());
        konflikt->setVisible(!b->konfliktText().isEmpty());
        ende->setVisible(b->modus() != Netzbetrieb::Modus::Aus);
        ende->setText(b->modus() == Netzbetrieb::Modus::Arbeitsplatz ? tr("Verbindung trennen")
                                                                      : tr("Bereitstellung an diesem Rechner beenden"));
    };
    fuellen();
    auto *takt = new QTimer(dlg);
    takt->setInterval(1000);
    connect(takt, &QTimer::timeout, dlg, fuellen);
    takt->start();
    dlg->show();
}

} // namespace tz
