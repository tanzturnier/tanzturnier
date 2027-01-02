#include "hauptfenster.h"
#include "wachhalten.h"
#include "app/expertenmodus.h"

#include "diagnose/flugschreiber.h"
#include "assistentanbindung.h"
#include "diagnoseanbindung.h"
#include "freiesfenster.h"

#include "ansichtssperre.h"
#include "ausgaben.h"
#include "fensterrahmen.h"
#include "fenstertitel.h"
#include "netzansicht.h"
#include "netzwege.h"
#include "nuransicht.h"
#include "serverbetrieb.h"
#include "videobetrieb.h"

#include "gestaltung.h"
#include "hilfefenster.h"
#include "programmstil.h"
#include "seitenleiste.h"
#include "sprache.h"

#include "daten/speicher.h"
#include "ordner.h"
#include "ligafenster.h"
#include "serienfenster.h"
#include "lizenzdialog.h"
#include "netzdialoge.h"
#include "netzuebernahme.h"
#include "hauptmenue.h"
#include "hilfemenue.h"
#include "speicherziel.h"
#include "pruefliste.h"
#include "befundsprung.h"
#include "seitenbereiche.h"
#include "sicherungsanzeige.h"
#include "standardmenues.h"
#include "turnierfensterliste.h"
#include "kern/ablauf.h"
#include "kern/stammdaten.h"
#include "kern/kombiniert.h"
#include "druckoptionen.h"
#include "druckwege.h"
#include "kombinationsdialog.h"
#include "exportdialoge.h"
#include "checkinbetrieb.h"
#include "digianbindung.h"
#include "digiseite.h"
#include "digiuebersicht.h"
#include "liveexport.h"
#include "vorschau.h"
#include "zettelausdrucke.h"
#include "daten/sicherung.h"
#include "systemfarben.h"
#include "turnierfilter.h"
#include "turniertitel.h"
#include "fenstergroesse.h"
#include "chairfreigabe.h"
#include "systemmeldung.h"
#include "updateanbindung.h"
#include "veranstaltungsdatei.h"
#include "verbandsaktionen.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <QResizeEvent>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QComboBox>
#include "uebersicht.h"
#include "personalplanseite.h"
#include "pruefungsfenster.h"
#include "zeitplanseite.h"

#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QDialog>

#include <algorithm>

namespace tz {

Hauptfenster::Hauptfenster(QWidget *eltern)
    : QMainWindow(eltern)
    , m_server(this)
    , m_seiten(this, {.zeigeSeite = [this](Seitenart art, int turnier) { zeigeSeite(art, turnier); },
                      .oeffneTurnier = [this](int turnier) { oeffneTurnierfenster(turnier); },
                      .checkin = [this](const QString &tag) { tag.isEmpty() ? m_checkin->oeffneHeute() : void(oeffneCheckin(-1, tag)); },
                      .pruefung = [this] { zeigePruefung(); },
                      .startgeld = [this] {
                          if (CheckinFenster *c = oeffneCheckin())
                              c->oeffneStartgeld();
                      },
                      .minuteVergangen = [this] {
                          if (!zeigtAuswahl())
                              m_leiste->gruppiereNeu();
                      }})
{
    m_verband = new Verbandsaktionen(fensterzugang());
    m_datei = new Veranstaltungsdatei(fensterzugang());
    connect(m_datei, &Veranstaltungsdatei::standGewechselt, this, &Hauptfenster::aktualisiereTitel);
    connect(m_datei, &Veranstaltungsdatei::speichernUnterGewuenscht, this, &Hauptfenster::speichernUnter);
    m_druck = new Druckwege(fensterzugang(), [this] { return druckOrdner(); }, [this](Liste liste, int turnier) { merkeDruck(liste, turnier); });
    m_regelwerk = std::make_unique<Veranstaltungsregelwerk>(fensterzugang());
    m_regelwerk->meldeAn();
    m_regelwerk->waehle();

    richteServerEin();
    baueTeile();
    verbindeKontext();
    verbindeDruckUndCheckin();
    m_ausgaben = new Ausgaben(fensterzugang(), [this] { return pfad(); });
    connect(this, &Hauptfenster::standGeaendert, m_ausgaben, [this] { m_ausgaben->standGeaendert(m_wirdGeladen); });
    verbindeAblaufaktionen();
    setzeProgrammstil();
    baueLeiste();
    m_seiten.baue(m_kontext);
    QWidget *seitenRahmen = baueSeitenrahmen();
    m_rahmen = new Fensterrahmen(this, m_leiste);
    m_rahmen->baueArbeitsteiler(seitenRahmen, [this](const QString &name) { rahmenaktion(name); });
    baueAuswahl();
    m_rahmen->baueZentral(seitenRahmen, m_auswahl);

    baueStatusanzeigen();
    baueNetzansicht();
    m_server.digi().setzeBediener(anmeldename());

    baueMenues();
    resize(1280, 800);
#ifdef Q_OS_MACOS
    setUnifiedTitleAndToolBarOnMac(true); // Werkzeugleiste „Netzwerk“ verschmilzt mit der Titelleiste
#endif
    fuelleOffeneListe();
    baueNavigation(Seitenart::Veranstaltung, -1);
    aktualisiereTitel();
}

Hauptfenster::~Hauptfenster() = default;

// Herausgelöste Teile mit Rückwegen ins Fenster; gerufen werden sie erst im Betrieb.
void Hauptfenster::baueTeile()
{
    m_video = new Videobetrieb(fensterzugang());
    m_ansicht = new Nuransicht(fensterzugang(), this);
    m_turnierfenster = new Turnierfensterliste(fensterzugang(), {.listeNeu = [this] { fuelleOffeneListe(); },
                                                                 .seiteNeu = [this] { m_leiste->meldeWahl(); },
                                                                 .nebenfensterNachziehen = [this] {
                                                                     m_checkin->aktualisiere();
                                                                     m_video->aktualisiere();
                                                                 }});
    m_digis = new Digianbindung(fensterzugang(), {.seiteNeu = [this] { m_leiste->meldeWahl(); },
                                                  .zeitplanNachziehen = [this] {
                                                      if (m_seiten.stapel->currentWidget() == m_seiten.zeitplan)
                                                          m_seiten.zeitplan->nachziehen();
                                                  }});
    m_checkin = new Checkinbetrieb(fensterzugang(), {.nurAnsichtText = [this] { return nurAnsichtText(); },
                                                     .gefilterterTag = [this] { return tagFilter()->currentIndex() > 0 ? tagFilter()->currentData().toString() : QString(); },
                                                     .startlisteNeu = [this] { m_netzansicht->zeigeStartlisteNeu(); },
                                                     .nachgetragen = [this] {
                                                         zieheLeisteNach();
                                                         m_netzansicht->zeigeStartlisteNeu();
                                                         m_turnierfenster->ausHauptfenster(); // Check-in im Turnierfenster
                                                     }});
    m_netzuebernahme = std::make_unique<Netzuebernahme>(fensterzugang(), Netzuebernahme::Wege{
        .merkeSeite = [this] { return [this, gezeigt = seitenwahl()] { zeigeWieder(gezeigt); }; },
        .zeigeTurnierNeu = [this](int id) { m_netzansicht->zeigeTurnierNeu(id); },
        .bearbeitetAusNetz = [this] {
            const QScopedValueRollback<bool> ausNetz(m_ausNetz, true);
            bearbeitet();
        },
        .abgleichen = [this] { abgleichen(); },
        .abgleichAnstossen = [this] { m_turnierfenster->stosseAn(); },
        .leisteNachziehen = [this] { zieheLeisteNach(); },
        .titelNachziehen = [this] { aktualisiereTitel(); },
        .nurAnsichtText = [this] { return nurAnsichtText(); },
        .speichere = [this](QString *fehler) { return pfad().isEmpty() || speichereJetzt(fehler); },
    });
}

void Hauptfenster::baueMenues()
{
    m_menue = new Hauptmenue(fensterzugang(), menuBar(), {.ausgaben = m_ausgaben, .checkin = m_checkin, .druck = m_druck, .verband = m_verband},
                             {.veranstaltungWechseln = [this] { zeigeAuswahl(); },
                              .oeffnen = [this] { oeffne(); },
                              .speichern = [this] { speichern(); },
                              .speichernUnter = [this] { speichernUnter(); },
                              .sicherungen = [this] {
                                  zeigeSicherungen(fensterzugang(), *m_datei, [this](const Veranstaltung &v) {
                                      m_datei->liesStandNeu();
                                      setzeVeranstaltung(v);
                                      m_datei->setzeGeaendert(false);
                                      aktualisiereTitel();
                                      emit standErsetzt();
                                  });
                              },
                              .spracheWechseln = [this] { wechsleSprache(); },
                              .neuesTurnier = [this] { neuesTurnier(); },
                              .pruefen = [this] { zeigePruefung(); },
                              .startgelder = [this] { startgelderFestlegen(); },
                              .video = [this] { oeffneVideo(); },
                              .fuelleOeffnen = [this](QMenu *m) { fuelleOeffnenMenue(m); },
                              .ordner = [this] { return pfad().isEmpty() ? veranstaltungsordner() : ordner::ordnerVon(pfad()); }});
    m_menue->baueDatei();
    baueBearbeitenmenue(this);
    m_menue->baueTurnier();
    m_menue->baueDruck();

    m_netz = new NetzAnbindung(this); // Menü „Netzwerk“, Ampel (Mehrplatz Stufe 2a)

    baueFenstermenue(this);

    const Hilfeteile hilfe = baueHilfemenue(this, m_verband);
    m_diagnose = hilfe.diagnose;
    m_assistent = hilfe.assistent;
    m_update = hilfe.update;
}

Fensterzugang Hauptfenster::fensterzugang()
{
    return {.fenster = this,
            .v = m_veranstaltung,
            .kontext = m_kontext,
            .zeigtAuswahl = [this] { return zeigtAuswahl(); },
            .nurAnsicht = [this] { return m_nurAnsicht; },
            .betrieb = [this]() -> Netzbetrieb * { return m_netz && m_netz->hatBetrieb() ? m_netz->betrieb() : nullptr; },
            .speichereSofort = [this] {
                if (!pfad().isEmpty())
                    speichereJetzt();
            },
            .alleNachziehen = [this] { m_turnierfenster->alleNachziehen(); },
            .gewaehltesTurnier = [this] { return gewaehltesTurnier(); },
            .zeigeSeite = [this](Seitenart art, int turnier) { zeigeSeite(art, turnier); },
            .melde = [this](const QString &text, int ms) { statusBar()->showMessage(text, ms); }};
}

void Hauptfenster::pruefeEsvMeldestand() { m_verband->pruefeEsvMeldestand(); }

void Hauptfenster::druckeListe(Liste liste, int turnier) { m_druck->druckeListe(liste, turnier); }
void Hauptfenster::oeffneDruckDialog(int turnier, int runde) { m_druck->oeffneDruckDialog(turnier, runde); }
DruckDialog *Hauptfenster::druckDialog() const { return m_druck->dialog(); }
void Hauptfenster::sichereCodeschluessel() { m_druck->sichereCodeschluessel(); }

std::shared_ptr<const DigiVergleichsdaten> Hauptfenster::digiVergleichsdaten(int turnier) { return m_druck->digiVergleichsdaten(turnier); }

int Hauptfenster::schreibePdf(Liste liste, int turnier, const QString &pfad, QString *meldung)
{
    return m_druck->schreibePdf(liste, turnier, pfad, meldung);
}

void Hauptfenster::oeffneEsvDatei(int turnier, bool ausfall) { m_verband->oeffneEsvDatei(turnier, ausfall); }

void Hauptfenster::richteServerEin()
{
    m_kontext.server = &m_server;
    m_server.setzeSprache(aktiveSprache() == Oberflaechensprache::Englisch ? QStringLiteral("en") : QStringLiteral("de"));
    new Wachbedarf([this] { // D3-1
        const Netzbetrieb *nb = aktiverNetzbetrieb();
        return mussWachBleiben(m_server, nb ? nb->arbeitsplatzAnzahl() : 0);
    }, this);
}

void Hauptfenster::verbindeKontext()
{
    verbindeNetzwege(fensterzugang());
    m_kontext.v = &m_veranstaltung;
    m_kontext.regelwerk = &m_regelwerk->regeln();
    m_kontext.webadresse = [this] {
        return Serverbetrieb::webadresse(m_server);
    };
    m_kontext.anzeigebilderGewaehlt = [this] { ladeAnzeigebilderNeu(); };
    m_kontext.geaendert = [this] { bearbeitet(); };
    m_kontext.eingabeGesperrt = [this](QWidget *w) { return m_bereiche && m_bereiche->eingabe(w, true); };
    m_kontext.regelwerkGewechselt = [this] { m_regelwerk->waehle(); };
    m_kontext.struktur = [this](int turnier) {
        baueNavigation(turnier >= 0 ? Seitenart::Turnier : Seitenart::Veranstaltung, turnier);
        bearbeitet();
    };
    m_kontext.turnierliste = [this] {
        const auto wahl = m_leiste->wahl();
        baueNavigation(!wahl || wahl->art == Seitenart::Turnier ? Seitenart::Turniere : wahl->art, -1);
        bearbeitet();
    };
    m_kontext.zeigeTurnier = [this](int turnier) { oeffneTurnierfenster(turnier); };
    m_kontext.turnierlisteHalten = [this] { return m_netzuebernahme->turnierlisteHalten(); };
    m_kontext.turnierlisteLoslassen = [this] { turnierlisteLoslassen(); };
}

void Hauptfenster::verbindeDruckUndCheckin()
{
    m_kontext.drucken = [this](Liste liste, int turnier) { druckeListe(liste, turnier); };
    m_kontext.druckDialog = [this](int turnier, int runde) { oeffneDruckDialog(turnier, runde); };
    m_kontext.vorschau = [this](const QList<Dokument> &d) { zeigeVorschau(d, this, QString(), druckOrdner()); };
    m_kontext.druckvorschau = [this](const QList<Dokument> &d) { zeigeVorschau(d, this, QString(), druckOrdner(), false, Vorschauweg::Drucken); };
    m_kontext.checkin = [this](int turnier) { oeffneCheckin(turnier); };
    m_kontext.wrCheckin = [this](int turnier) {
        if (CheckinFenster *c = oeffneCheckin(turnier))
            c->setzeWrModus(true);
    };
    m_kontext.htmlExport = [this](int turnier) { oeffneHtmlExport(turnier); };
}

void Hauptfenster::verbindeAblaufaktionen()
{
    m_kontext.onlineTool = [this] { m_ausgaben->zeigeOnlineDialog(); };
    m_kontext.rundeAbgeschlossen = [this](int turnierId) {
        if (m_nurAnsicht)
            return; // exportiert der Hauptrechner, sobald der Stand dort ist (uebernehmeTurnier)
        m_ausgaben->rundeAbgeschlossen(turnierId);
    };
    m_kontext.errechneteKombination = [this] {
        if (zeigtAuswahl() || m_nurAnsicht) // im Netz nur am Hauptrechner
            return;
        KombinationsDialog dlg(m_kontext, this);
        fuehreAus(dlg);
    };
    m_kontext.startgelderFestlegen = [this] { startgelderFestlegen(); };
    m_kontext.esvDatei = [this](int turnier, bool ausfall) { oeffneEsvDatei(turnier, ausfall); };
    m_kontext.wertungsrichterZuteilen = [this](int turnier) {
        zeigeSeite(Seitenart::Turnier, turnier);
        if (m_seiten.turnier)
            m_seiten.turnier->zeigeWertungsrichter();
        holeNachVorn(this);
    };
    m_kontext.turnierleitungEintragen = [this](int turnier) {
        zeigeSeite(Seitenart::Turnier, turnier);
        if (m_seiten.turnier)
            m_seiten.turnier->zeigeTurnierleitung();
        holeNachVorn(this);
    };
    m_kontext.wertungsrichterStammdaten = [this](int) {
        zeigeSeite(Seitenart::Wertungsrichter);
        holeNachVorn(this);
    };
    m_kontext.kannSichern = [this] {
        if (m_nurAnsicht)
            return aktiverNetzbetrieb() != nullptr;
        const auto *dienst = findChild<Sicherungsdienst *>();
        return dienst && !pfad().isEmpty() && anlassAktiv(dienst->einstellungen(), Sicherungsanlass::VorRundenErsetzen);
    };
    m_kontext.sichereVorErsetzen = [this](QString *fehler) { return tz::sichereJetzt(fensterzugang(), Sicherungsanlass::VorRundenErsetzen, fehler); };
    m_kontext.sichereVorHerausnehmen = [this](QString *fehler) { return tz::sichereJetzt(fensterzugang(), Sicherungsanlass::VorHerausnehmen, fehler); };
    m_kontext.veroeffentlicheSofort = [this] { return veroeffentlicheSofort(); };
}

QString Hauptfenster::veroeffentlicheSofort()
{
    if (m_nurAnsicht)
        return {};
    m_server.setzeVeranstaltung(m_veranstaltung);
    m_video->aktualisiere();
    return m_ausgaben->veroeffentlicheSofort();
}

void Hauptfenster::setzeProgrammstil()
{
    // Programmweit, nicht nur am Hauptfenster: auch Fenster ohne Elternfenster
    // (Check-in, Turnierfenster, Dialoge) brauchen #warnung, #ablaufstatus usw.
    qApp->setStyleSheet(programmstil());
    // Hell/Dunkel gewechselt: Stylesheet und Zustandsfarben der Navigation neu.
    connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] {
        qApp->setStyleSheet(programmstil());
        aktualisiereNavigationsfarben();
    });
}

// Rückwege der nativen Werkzeugleiste. Was gerade nicht geht, zeigt sie nicht (schalteMenues).
void Hauptfenster::rahmenaktion(const QString &name)
{
    if (zeigtAuswahl())
        return;
    if (name == QLatin1String("digis"))
        zeigeDigiUebersicht(m_server, this);
    else if (name == QLatin1String("checkin"))
        m_checkin->oeffneHeute();
    else if (name == QLatin1String("drucken")) // rein lesend, auch „nur Ansicht“
        oeffneDruckDialog(gewaehltesTurnier(), -1);
}

void Hauptfenster::baueLeiste()
{
    m_leiste = new Seitenleiste(m_veranstaltung, this);
    connect(m_leiste, &Seitenleiste::seiteGewaehlt, this, [this](Seitenart art, int turnier) {
        m_seiten.zeige(art, turnier);
        m_bereiche->seiteGewechselt(); // verlassene Seite gibt ihre Sperre zurück (2026-12-21)
    });
    connect(m_leiste, &Seitenleiste::turnierGewuenscht, this, &Hauptfenster::oeffneTurnierfenster);
    connect(m_leiste, &Seitenleiste::fensterGewuenscht, this, [this](int zeile) {
        if (const auto *f = m_turnierfenster->alle().value(zeile))
            oeffneTurnierfenster(f->turnierIndex());
    });
    connect(m_leiste, &Seitenleiste::videoGewuenscht, this, [this] { oeffneVideo(); });
    connect(m_leiste, &Seitenleiste::gefiltert, this, [this](const Turnierfilter &f, const QString &text) {
        m_seiten.uebersicht->setzeFilter({f.tag.value_or(QString()).toStdString(), f.flaeche}, text);
    });
}

// Sperrbereiche im Netz (2026-12-21): Hinweis über der Seite und
// Anfordern bei der ersten Eingabe (Hauptrechner; am Arbeitsplatz über
// die Ansichtssperre).
QWidget *Hauptfenster::baueSeitenrahmen()
{
    auto *seitenRahmen = new QWidget;
    auto *seitenLayout = new QVBoxLayout(seitenRahmen);
    seitenLayout->setContentsMargins(0, 0, 0, 0);
    seitenLayout->setSpacing(0);
    m_bereiche = new Seitenbereiche(fensterzugang(),
                                    {.stapel = m_seiten.stapel,
                                     .veranstaltung = m_seiten.veranstaltung,
                                     .flaechen = m_seiten.flaechen,
                                     .turniere = m_seiten.turniere,
                                     .turnier = m_seiten.turnier,
                                     .startliste = m_seiten.startliste,
                                     .runden = m_seiten.runden,
                                     .ergebnis = m_seiten.ergebnis,
                                     .uebersicht = m_seiten.uebersicht,
                                     .starter = m_seiten.starter},
                                    [this] { return m_leiste->turnier(); });
    seitenLayout->addWidget(m_bereiche->baueHinweis());
    seitenLayout->addWidget(m_seiten.stapel, 1);
    m_seitenSperre = new Ansichtssperre(m_seiten.stapel, this, [this](QWidget *w, bool druecken) {
        return !m_nurAnsicht && m_bereiche->eingabe(w, druecken);
    });
    qApp->installEventFilter(m_seitenSperre);
    return seitenRahmen;
}

void Hauptfenster::baueAuswahl()
{
    m_auswahl = new AuswahlSeite;
    connect(m_auswahl, &AuswahlSeite::eingeordnet, this,
            [this](const QString &meldung) { statusBar()->showMessage(meldung, 15000); });
    connect(m_auswahl, &AuswahlSeite::oeffnen, this, [this](const QString &pfad) {
        QString meldung;
        if (!oeffneVeranstaltungsdatei(pfad, &meldung))
            fehler(tr("Öffnen fehlgeschlagen"), meldung);
    });
    // Frisch aus der WDSF: die Lizenzen der Offiziellen im Hintergrund nachladen.
    connect(m_auswahl, &AuswahlSeite::ausWdsfAngelegt, this, [this] {
        if (zeigtAuswahl() || m_nurAnsicht)
            return; // ließ sich nicht öffnen
        m_seiten.wertungsrichter->wdsf()->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false);
        m_seiten.offizielle->wdsf()->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false);
    });
    // Verzögert, damit das Menü vorher zu ist.
    connect(m_auswahl, &AuswahlSeite::spracheGewechselt, this, &Hauptfenster::wechsleSprache, Qt::QueuedConnection);
}

void Hauptfenster::baueStatusanzeigen()
{
    statusBar()->addPermanentWidget(m_datei->anzeige());
    m_serverbetrieb = std::make_unique<Serverbetrieb>(fensterzugang(), m_server);
    statusBar()->addPermanentWidget(m_serverbetrieb->anzeige());
    baueSicherungsstatus(this, statusBar(), [this] { return &m_veranstaltung; }, [this] { return pfad(); });
    m_verband->baueStatusknoepfe(statusBar());
    m_ausgaben->baueOnlinestatus(statusBar());
    m_ausgaben->baueWebstatus(statusBar());
}

// Zuletzt, wenn alle Teile da sind, die sie nachzieht.
void Hauptfenster::baueNetzansicht()
{
    m_netzansicht = new Netzansicht(fensterzugang(),
                                    {.seiten = &m_seiten,
                                     .bereiche = m_bereiche,
                                     .fenster = m_turnierfenster,
                                     .checkin = m_checkin,
                                     .druck = m_druck,
                                     .datei = m_datei,
                                     .video = m_video,
                                     .serverbetrieb = m_serverbetrieb.get(),
                                     .server = m_server},
                                    {.seitenwahl = [this] { return seitenwahl(); },
                                     .zeigeWieder = [this](const Seitenwahl &w) { zeigeWieder(w); },
                                     .leisteNachziehen = [this] { zieheLeisteNach(); },
                                     .titelNachziehen = [this] { aktualisiereTitel(); },
                                     .offeneListeNeu = [this] { fuelleOffeneListe(); },
                                     .regelwerkWaehlen = [this] { m_regelwerk->waehle(); },
                                     .arbeitsbereichZeigen = [this] {
                                         zeigeArbeitsbereich();
                                         nurAnsichtAktionen();
                                     },
                                     .nurAnsichtText = [this] { return nurAnsichtText(); }});
}

VideoSteuerung *Hauptfenster::video() const { return m_video->steuerung(); }
VideoSteuerung *Hauptfenster::oeffneVideo(int turnier) { return m_video->oeffne(turnier); }
bool Hauptfenster::starteServer() { return m_serverbetrieb->starte(); }
void Hauptfenster::ladeAnzeigebilderNeu() { m_serverbetrieb->ladeAnzeigebilderNeu(); }
QString Hauptfenster::nurAnsichtText() const { return m_ansicht->text(); }
void Hauptfenster::setzeNetzHinweis(const QString &text) { m_ansicht->setzeHinweis(text); }
void Hauptfenster::uebernehmeNetzstand(const Veranstaltung &v) { m_netzansicht->uebernehme(v); }

QString Hauptfenster::tastenkuerzelText() const
{
    return tz::tastenkuerzelText(menuBar());
}

void Hauptfenster::setzeVeranstaltung(const Veranstaltung &v)
{
    m_bereiche->gibAb();
    m_checkin->schliesse();
    if (VideoSteuerung *v = video())
        v->setzeAusgabeAktiv(false); // gefragt wurde beim Verlassen der Veranstaltung
    m_video->schliesse();
    schliesseTurnierfenster(); // die Fenster gehören zum bisherigen Stand
    m_druck->schliesseDialog();
    m_server.digi().zuruecksetzen();
    Zettelausdrucke::hier().vergiss();
    m_veranstaltung = v;
    m_seiten.turnier->vergissWechsel();
    m_startgeldVerlauf.clear();
    normalisiere(m_veranstaltung);
    ergaenzeTurniertageAusTiteln(m_veranstaltung);
    belegeRegelwerkVor(m_veranstaltung);
    m_regelwerk->waehle();
    m_leiste->neueVeranstaltung();
    zeigeArbeitsbereich();
    baueNavigation(m_veranstaltung.turniere.empty() ? Seitenart::Veranstaltung : Seitenart::Uebersicht, -1);
    m_leiste->rolleNachOben();
    aktualisiereTitel();
    m_serverbetrieb->reicheSofortWeiter();
    ladeAnzeigebilderNeu();
    m_ausgaben->neueVeranstaltung();
    if (auto *sicherung = findChild<Sicherungsdienst *>()) // R13: Grundlage der Ereigniserkennung
        sicherung->neuerStand();
    // R4: Digi-Zustand der Veranstaltung laden (Neustart/Wechsel) und nach
    // einem Absturz fehlende abgesendete Bögen ins Modell nachholen.
    m_server.digi().setzeAblage(pfad());
    m_server.digi().meldeAbgesendeteNach();
    if (m_assistent)
        m_assistent->veranstaltungGewechselt();
    m_wirdGeladen = true;
    emit standGeaendert();
    m_wirdGeladen = false;
}

void Hauptfenster::bearbeitet()
{
    if (m_nurAnsicht) {
        m_netzansicht->bearbeitetAmArbeitsplatz();
        return;
    }
    setzePartnermerkerZurueck(m_veranstaltung); // kombiniert: auch die ESV-Datei des Partners gilt nicht mehr
    emit standGeaendert();
    m_datei->vermerkeAenderung();
    if (auto *sicherung = findChild<Sicherungsdienst *>()) // R13: Sicherung bei Auslosung, Zettel, Rundenende …
        sicherung->aenderung();
    aktualisiereTitel();
    m_verband->zeigeLizenzhinweis(); // der Verband eines Turniers kann gewechselt haben
    m_digis->sperreBeendete();
    m_serverbetrieb->reicheWeiter();
    if (!m_ausNetz) // aus dem Netz: uebernehmeTurnier lädt selbst nach
        m_turnierfenster->nachAenderung();
    zieheLeisteNach();
}

void Hauptfenster::meldeBearbeitet()
{
    m_kontext.geaendert();
    m_turnierfenster->alleNachziehen();
}

// Farbschema gewechselt: Zustandszeichen und Kurzstand der Turnierliste neu
// einfärben, offene Turnierfenster ebenso (Symbole tragen Farben).
void Hauptfenster::aktualisiereNavigationsfarben()
{
    m_leiste->aktualisiereZeilen();
    fuelleOffeneListe();
}

// ---------------------------------------------------------------------------
// Turnierfenster
// ---------------------------------------------------------------------------

TurnierFenster *Hauptfenster::oeffneTurnierfenster(int turnier) { return m_turnierfenster->oeffne(turnier); }
QList<TurnierFenster *> Hauptfenster::turnierfenster() const { return m_turnierfenster->alle(); }
void Hauptfenster::schliesseTurnierfenster() { m_turnierfenster->schliesse(); }
void Hauptfenster::abgleichen() { m_turnierfenster->abgleichen(); }

StartlisteSeite *Hauptfenster::startlisteSeite() const
{
    if (const TurnierFenster *f = m_turnierfenster->aktives())
        return f->startliste();
    return m_seiten.startliste;
}

RundenSeite *Hauptfenster::rundenSeite() const
{
    if (const TurnierFenster *f = m_turnierfenster->aktives())
        return f->runden();
    return m_seiten.runden;
}

EndrundeSeite *Hauptfenster::endrundeSeite() const
{
    return rundenSeite()->endrundeSeite();
}

ErgebnisSeite *Hauptfenster::ergebnisSeite() const
{
    if (const TurnierFenster *f = m_turnierfenster->aktives())
        return f->ergebnis();
    return m_seiten.ergebnis;
}

void Hauptfenster::startgelderFestlegen()
{
    if (zeigtAuswahl())
        return;
    if (m_nurAnsicht) { // berührt viele Turniere: nur am Hauptrechner
        Systemmeldung::information(this, tr("Startgelder festlegen"),
                                   tr("Startgelder für mehrere Turniere legt nur der Hauptrechner fest. Ein einzelnes Turnier "
                                      "können Sie auch hier auf seiner Seite im Reiter „Startgeld“ ändern."));
        return;
    }
    Startgeldumgebung u;
    u.regelwerk = &m_regelwerk->regeln();
    u.titel = [this](const Turnier &t, int index) { return anzeigeTitelMitForm(m_veranstaltung, t, index); };
    u.gesperrtBei = m_kontext.turnierBearbeitetVon;
    u.uebernommen = [this] {
        zeigeWieder(seitenwahl()); // die gezeigte Turnierseite hielte sonst den alten Betrag im Feld
        bearbeitet();
        abgleichen(); // offene Turnierfenster und Check-in
        m_kontext.verteile(); // sofort: Der nächste Rechner, der ein Turnier sperrt, hat den neuen Stand
    };
    StartgeldzuweisungDialog d(m_veranstaltung, m_startgeldVerlauf, std::move(u), this);
    connect(this, &Hauptfenster::standGeaendert, &d, &StartgeldzuweisungDialog::aktualisiere);
    if (Netzbetrieb *nb = aktiverNetzbetrieb())
        connect(nb, &Netzbetrieb::sperrenGeaendert, &d, &StartgeldzuweisungDialog::aktualisiere);
    fuehreAus(d);
}

bool Hauptfenster::wrCheckinErgebnis(const QString &kennung, bool gebucht, const QString &grund)
{
    for (TurnierFenster *f : turnierfenster())
        if (f->ablauf()->wrCheckinErgebnis(kennung, gebucht, grund))
            return true;
    return false;
}

// ---------------------------------------------------------------------------
// Nativer Rahmen
// ---------------------------------------------------------------------------

// Die Obergrenze der Seitenleiste hängt an der Fensterbreite: nach jeder Größenänderung neu prüfen.
void Hauptfenster::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    QTimer::singleShot(0, this, [this] { m_leiste->passeBreiteAn(); });
}

void Hauptfenster::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    if (!e->spontaneous())
        m_rahmen->richteEin(m_bereiche->hinweis()->parentWidget(), m_auswahl);
}

void Hauptfenster::fuelleOffeneListe()
{
    if (!m_leiste)
        return;
    QList<Seitenleiste::OffenesFenster> offen;
    for (const TurnierFenster *f : turnierfenster()) {
        const int index = f->turnierIndex();
        const QString titel = index >= 0 && index < static_cast<int>(m_veranstaltung.turniere.size())
                                  ? turnierNavigationsTitel(m_veranstaltung.turniere[static_cast<size_t>(index)], index) + titelzusatz(m_veranstaltung, index)
                                  : f->titel();
        offen.append({index, titel, f->standText()});
    }
    m_leiste->setzeOffeneFenster(offen);
}

void Hauptfenster::fuelleOeffnenMenue(QMenu *menue) { m_leiste->fuelleOeffnenMenue(menue); }

QLineEdit *Hauptfenster::turnierFilter() const { return m_leiste->turnierFilter(); }
QComboBox *Hauptfenster::tagFilter() const { return m_leiste->tagFilter(); }
QComboBox *Hauptfenster::flaechenFilter() const { return m_leiste->flaechenFilter(); }
QListWidget *Hauptfenster::offeneTurniere() const { return m_leiste->offeneTurniere(); }
QTreeWidget *Hauptfenster::turnierNavigation() const { return m_leiste->turnierNavigation(); }
QLabel *Hauptfenster::veranstaltungsKopf() const { return m_leiste->kopf(); }

void Hauptfenster::neuesTurnier()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) { // im Netz nur mit Sperre (2026-12-21)
        statusBar()->showMessage(grund, 8000);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    m_veranstaltung.turniere.push_back(vorlageTurnier(m_veranstaltung, &m_regelwerk->regeln()));
    uebernimmVerband(m_veranstaltung, m_veranstaltung.turniere.back());
    m_kontext.struktur(static_cast<int>(m_veranstaltung.turniere.size()) - 1);
    m_seiten.turnier->beginneNeu();
}

void Hauptfenster::zeigeSeite(Seitenart art, int turnier)
{
    if (art == Seitenart::Startliste || art == Seitenart::Runden || art == Seitenart::Ergebnis) {
        m_leiste->zeigeTurnierzeile(turnier);
        TurnierFenster *f = oeffneTurnierfenster(turnier);
        if (!f)
            return;
        const int reiter = art == Seitenart::Startliste ? 1 : art == Seitenart::Runden ? 2 : 3;
        f->waehleReiter(reiter);
        return;
    }
    zeigeArbeitsbereich();
    m_leiste->waehle(art, turnier);
}

void Hauptfenster::baueNavigation(Seitenart art, int turnier, bool nutzer)
{
    if (m_pruefung)
        m_pruefung->nachziehen();
    m_verband->zeigeWdsfKnopf();
    m_verband->zeigeLizenzhinweis();
    m_seiten.turnier->vergissGeloeschte();
    m_leiste->baue(art, turnier, nutzer);
}

Seitenwahl Hauptfenster::seitenwahl() const
{
    const auto wahl = m_leiste->wahl();
    if (zeigtAuswahl() || !wahl)
        return {};
    return seitenwahlFuer(m_veranstaltung, wahl->art, wahl->turnier);
}

void Hauptfenster::zeigeWieder(const Seitenwahl &w)
{
    bool turnierWeg = false;
    const Seitenwahl neu = wiedergefunden(m_veranstaltung, w, &turnierWeg);
    if (turnierWeg)
        statusBar()->showMessage(tr("Das gezeigte Turnier gibt es nicht mehr."), 10000);
    baueNavigation(neu.art, neu.index, false);
}

// Gruppen, Zeilen und Übersicht nach einer Änderung; die Seite mit dem Fokus
// bleibt unberührt.
void Hauptfenster::zieheLeisteNach()
{
    if (m_pruefung)
        m_pruefung->nachziehen();
    m_leiste->gruppiereNeu();
    m_seiten.uebersicht->nachziehen();
    m_seiten.ziehePlaeneNach();
    m_leiste->aktualisiereZeilen();
}

void Hauptfenster::aktualisiereTitel()
{
    const bool offen = !zeigtAuswahl();
    const QString titel = offen ? QString::fromStdString(m_veranstaltung.titel) : QString();
    m_leiste->setzeKopf(titel.trimmed());
#ifdef Q_OS_MACOS
    if (offen)
        setWindowFilePath(pfad());
#endif
    setWindowTitle(offen ? fenstertitel(titel, m_nurAnsicht) : auswahltitel());
    setWindowModified(offen && geaendert());
}

void Hauptfenster::fehler(const QString &titel, const QString &text)
{
    Systemmeldung::critical(this, titel, text);
}

// ---------------------------------------------------------------------------
// Veranstaltungsordner, Auswahl, automatisches Speichern
// ---------------------------------------------------------------------------

void Hauptfenster::setzeVeranstaltungsordner(const QString &pfad, bool merken)
{
    m_auswahl->setzeOrdner(pfad, merken);
}

QString Hauptfenster::veranstaltungsordner()
{
    if (m_auswahl->ordner().isEmpty())
        m_auswahl->setzeOrdner(ordner::gemerkterOrdner(), false);
    return m_auswahl->ordner();
}

bool Hauptfenster::zeigtAuswahl() const
{
    return m_rahmen && m_rahmen->zeigt(m_auswahl);
}

void Hauptfenster::zeigeArbeitsbereich()
{
    if (!m_rahmen || !m_rahmen->steht() || m_rahmen->zeigtArbeit())
        return;
    m_rahmen->zeigeArbeit();
    m_verband->zeigeWdsfKnopf();
    m_verband->zeigeLizenzhinweis();
    schalteMenues(false);
}

void Hauptfenster::zeigeOnlineStand() { m_ausgaben->zeigeOnlineStand(); }
void Hauptfenster::oeffneHtmlExport(int turnier) { m_ausgaben->oeffneHtmlExport(turnier); }
LiveExport *Hauptfenster::liveExport() const { return m_ausgaben->liveExport(); }
OnlineSender *Hauptfenster::onlineSender() const { return m_ausgaben->online(); }
HeatdrawAusgabe *Hauptfenster::heatdraw() const { return m_ausgaben->heatdraw(); }

CheckinFenster *Hauptfenster::oeffneCheckin(int turnier, const QString &tag) { return m_checkin->oeffne(turnier, tag); }
CheckinFenster *Hauptfenster::checkinFenster() const { return m_checkin->fenster(); }
CheckinFenster *Hauptfenster::bettCheckinEin(QWidget *eltern) { return m_checkin->bettEin(eltern); }
void Hauptfenster::zieheCheckintagNach() { m_checkin->zieheTagNach(); }
void Hauptfenster::setzeHeute(const QDate &tag) { m_checkin->setzeHeute(tag); }
bool Hauptfenster::bucheStartgeld(const Zahlung &z, QString *fehler) { return m_checkin->bucheStartgeld(z, fehler); }
bool Hauptfenster::bucheCheckin(const Checkinbuchung &b, QString *fehler) { return m_checkin->buche(b, fehler); }
void Hauptfenster::trageCheckinNach(int turnierId, const Checkinbuchung &b) { m_checkin->trageNach(turnierId, b); }

bool Hauptfenster::nimmFehlendesPaarAuf(int turnierId, int rundenIndex, int startnummer, const QString &wer)
{
    return m_digis->nimmFehlendesPaarAuf(turnierId, rundenIndex, startnummer, wer);
}
void Hauptfenster::gleicheDigiSperrenAb() { m_digis->gleicheSperrenAb(); }

void Hauptfenster::zeigeBefund(const Veranstaltungsbefund &b) { springeZumBefund(*this, b); }

QString Hauptfenster::pfad() const { return m_datei->pfad(); }
bool Hauptfenster::geaendert() const { return m_datei->geaendert(); }
bool Hauptfenster::speicherTaktLaeuft() const { return m_datei->taktLaeuft(); }
bool Hauptfenster::speichereJetzt(QString *meldung) { return m_datei->speichereJetzt(meldung); }
QString Hauptfenster::speicherfehler() const { return m_datei->speicherfehler(); }
bool Hauptfenster::schliesseDatei() { return m_datei->schliesse(); }
bool Hauptfenster::ueberschreibeFremdes(QString *meldung) { return m_datei->ueberschreibeFremdes(meldung); }
void Hauptfenster::setzeSperrfrage(std::function<bool(const QString &, const QString &)> f) { m_datei->setzeSperrfrage(std::move(f)); }

bool Hauptfenster::verlasseVeranstaltung()
{
    if (!m_ausgaben->schliesseAb())
        return false;
    m_bereiche->gibAb();
    if (m_nurAnsicht) { // Arbeitsplatz: nichts zu speichern, Verbindung trennen
        if (m_netz)
            m_netz->beenden(false);
        return true;
    }
    return m_datei->darfSchliessen();
}

bool Hauptfenster::zeigeAuswahl()
{
    if (!zeigtAuswahl() && !verlasseVeranstaltung())
        return false;
    const QString vorher = pfad();
    m_datei->verwirf();
    setzeVeranstaltung(Veranstaltung{});
    m_datei->anzeige()->clear();
    veranstaltungsordner(); // Ordner beim ersten Mal aus den Einstellungen
    // Hier ist sicher nichts geöffnet: Dateien aus früheren Fassungen bekommen ihren Ordner.
    m_auswahl->markiere(m_auswahl->raeumeEin(vorher));
    if (m_pruefung)
        m_pruefung->close();
    m_rahmen->zeige(m_auswahl);
    m_verband->zeigeWdsfKnopf();
    m_verband->zeigeLizenzhinweis();
    schalteMenues(false);
    aktualisiereTitel();
    m_auswahl->tabelle()->setFocus();
    return true;
}

// Auf der Auswahlseite ist nichts geöffnet. exit() statt quit(): Es schließt keine
// Fenster, das bisherige bleibt stehen, bis main.cpp das neue zeigt.
void Hauptfenster::wechsleSprache()
{
    if (!zeigtAuswahl() || gewaehlteSprache() == aktiveSprache() || !m_video->darfEnden())
        return;
    m_sprachwechsel = true;
    QCoreApplication::exit();
}

bool Hauptfenster::oeffneVeranstaltungsdatei(const QString &pfad, QString *meldung)
{
    const bool ausAuswahl = zeigtAuswahl();
    if (ausAuswahl) {
        m_auswahl->beginneFortschritt(2);
        m_auswahl->naechsterSchritt(tr("Lese die Veranstaltung …"));
    }
    const auto ende = qScopeGuard([this] { m_auswahl->beendeFortschritt(); });
    // Vor dem Lesen: Dieselbe Datei erneut öffnen darf keine eben gemachte Eingabe zurückdrehen.
    const bool dieselbe = m_datei->istOffen(pfad);
    if (dieselbe)
        m_datei->automatischSpeichern();
    std::unique_ptr<Dateisperre> sperre;
    if (!dieselbe && !m_datei->sperre(pfad, sperre, meldung))
        return false;
    const Dateistand stand = dateistand(pfad);
    Veranstaltung v;
    QString grund;
    const bool gelesen = lade(pfad, v, &grund);
    Flugschreiber::vermerke(QStringLiteral("Veranstaltung öffnen: %1, %2").arg(pfad, gelesen ? QStringLiteral("gelesen") : QStringLiteral("FEHLER ") + grund));
    if (!gelesen) {
        if (meldung)
            *meldung = grund;
        return false;
    }
    if (ausAuswahl)
        m_auswahl->naechsterSchritt(tr("Baue die Seiten der Veranstaltung auf …"));
    if (!zeigtAuswahl() && !verlasseVeranstaltung()) {
        if (meldung)
            *meldung = tr("Abgebrochen.");
        return false;
    }
    m_datei->uebernimm(pfad, std::move(sperre), stand);
    const bool regelwerkGewechselt = m_regelwerk->pruefeStand(v);
    setzeVeranstaltung(v);
    m_datei->zeigeGeoeffnet(regelwerkGewechselt);
    aktualisiereTitel();
    emit standErsetzt();
    // Erst nach dem Aufbau, sonst stünde die Rückfrage vor einem halb fertigen Fenster.
    if (esvMeldestandFehlt(m_veranstaltung, QDate::currentDate()))
        QTimer::singleShot(0, m_verband, &Verbandsaktionen::pruefeEsvMeldestand);
    return true;
}

Pruefungsfenster *Hauptfenster::zeigePruefung()
{
    if (zeigtAuswahl())
        return nullptr;
    if (!m_pruefung) {
        m_pruefung = new Pruefungsfenster(m_veranstaltung, this);
        connect(m_pruefung, &Pruefungsfenster::sprung, this, &Hauptfenster::zeigeBefund);
    }
    m_pruefung->pruefe();
    m_pruefung->show();
    m_pruefung->raise();
    m_pruefung->activateWindow();
    return m_pruefung;
}

void Hauptfenster::oeffne()
{
    const QString start = pfad().isEmpty() ? veranstaltungsordner() : ordner::ordnerVon(pfad());
    const QString pfad = QFileDialog::getOpenFileName(this, tr("Veranstaltung öffnen"), start,
                                                      tr("Tanzturnier (*.json);;Alle Dateien (*)"));
    if (pfad.isEmpty())
        return;
    QString meldung;
    if (!oeffneVeranstaltungsdatei(pfad, &meldung))
        fehler(tr("Öffnen fehlgeschlagen"), meldung);
}

bool Hauptfenster::speichern()
{
    if (zeigtAuswahl())
        return false;
    if (pfad().isEmpty())
        return speichernUnter();
    return m_datei->speichern();
}

bool Hauptfenster::speichernUnter()
{
    if (zeigtAuswahl())
        return false;
    const QString pfad = waehleSpeicherziel(this, m_veranstaltung, this->pfad(), [this] { return veranstaltungsordner(); });
    if (pfad.isEmpty())
        return false;
    std::unique_ptr<Dateisperre> sperre;
    if (QString belegt; !m_datei->sperreZiel(pfad, sperre, &belegt)) {
        if (!belegt.isEmpty())
            fehler(tr("Speichern fehlgeschlagen"), belegt);
        return false;
    }
    // Anstehendes gehört noch der bisherigen Veranstaltung; die Kopie schreibt nicht mehr in deren Ordner.
    const bool warFeed = m_ausgaben->schliesseFeedsAb();
    m_datei->zieheUm(pfad, std::move(sperre));
    // Mehrplatz: „Speichern unter“ ist eine neue Veranstaltung mit neuer Kennung
    // (Konzept mehrplatz.md 3.3); eine Kopie im Dateisystem behält sie.
    const std::string alteKennung = m_veranstaltung.kennung;
    m_veranstaltung.kennung = ordner::neueVeranstaltungskennung().toStdString();
    m_veranstaltung.netz = {};
    if (m_assistent)
        m_assistent->veranstaltungUmgezogen();
    const bool warLive = uebernimmExportEinstellungen(alteKennung, m_veranstaltung.kennung);
    const bool ok = speichern();
    m_ausgaben->zeigeWebStand();
    QStringList hinweise;
    if (warLive)
        hinweise << tr("Gespeichert. Die Webseiten werden aus dieser Kopie nicht automatisch aktualisiert; "
                       "bei Bedarf unter „Ergebnisse als Webseiten exportieren …“ einschalten.");
    if (warFeed)
        hinweise << tr("Diese Kopie schreibt und sendet keine Ergebnisdaten für Grafik und Medien und nichts an HeatDraw; bei Bedarf dort neu einschalten.");
    if (ok && !hinweise.isEmpty())
        statusBar()->showMessage(hinweise.join(u' '), 15000);
    return ok;
}

// ---------------------------------------------------------------------------
// Druck
// ---------------------------------------------------------------------------

int Hauptfenster::gewaehltesTurnier() const
{
    if (const int t = m_leiste->turnier(); t >= 0)
        return t;
    return m_veranstaltung.turniere.size() == 1 ? 0 : -1;
}

QString Hauptfenster::druckOrdner() const
{
    return pfad().isEmpty() ? QString() : QFileInfo(pfad()).dir().path();
}

// Merker der Abschlussliste: Turnierbericht und Ergebnisliste gelten als erstellt, gleich über
// welchen Weg sie in die Vorschau gingen (bisher nur über den geführten Ablauf). Wie esvErstellt.
void Hauptfenster::merkeDruck(Liste liste, int turnier)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_veranstaltung.turniere.size()))
        return;
    TurnierFenster *fenster = nullptr;
    if (m_nurAnsicht) { // Arbeitsplatz: nur im hier geführten Turnier
        const int id = m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].id;
        const Netzbetrieb *nb = aktiverNetzbetrieb();
        for (TurnierFenster *f : turnierfenster())
            if (f->turnierId() == id && nb && nb->haeltSperre(id))
                fenster = f;
        if (!fenster)
            return;
    }
    if (!ausdruckZaehlt(m_veranstaltung.turniere[static_cast<std::size_t>(turnier)]))
        return;
    auto &a = m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].ablauf;
    bool &merker = liste == Liste::Turnierbericht ? a.berichtErstellt : a.ergebnislisteErstellt;
    if ((liste != Liste::Turnierbericht && liste != Liste::Ergebnisliste) || merker)
        return;
    merker = true;
    if (!fenster) {
        bearbeitet();
        return;
    }
    aktiverNetzbetrieb()->turnierBearbeitet(fenster->turnierId());
    m_turnierfenster->aenderungAus(fenster);
    fenster->aktualisiere();
}

// ---------------------------------------------------------------------------
// Sperrbereiche im Netz (2026-12-21, mehrplatz.md §6/§7)
// ---------------------------------------------------------------------------

bool Hauptfenster::uebernehmeTurnier(const Turnier &t, const QString &von) { return m_netzuebernahme->turnier(t, von); }
void Hauptfenster::uebernehmeStarter(const Starter &s) { m_netzuebernahme->starter(s); }
QStringList Hauptfenster::uebernehmeTeam(const Starter &team, const Teamaenderung &a) { return m_netzuebernahme->team(team, a); }
void Hauptfenster::uebernehmeLaufenden(const Turnier &t, const QList<Starter> &neueStarter) { m_netzuebernahme->laufendes(t, neueStarter); }
bool Hauptfenster::uebernehmeGesicherteEingabe(const GesicherteEingabe &e, QString *fehler) { return m_netzuebernahme->gesicherteEingabe(e, fehler); }
bool Hauptfenster::uebernehmeKopfteil(const QString &bereich, const QJsonObject &teil, const QString &von, const QString &vonKennung, QString *fehler)
{
    return m_netzuebernahme->kopfteil(bereich, teil, von, vonKennung, fehler);
}
QString Hauptfenster::turnierlisteHalten() { return m_netzuebernahme->turnierlisteHalten(); }
void Hauptfenster::turnierlisteLoslassen() { m_netzuebernahme->turnierlisteLoslassen(); }
QString Hauptfenster::vorbereitungHalten() { return m_netzuebernahme->vorbereitungHalten(); }
void Hauptfenster::vorbereitungLoslassen() { m_netzuebernahme->vorbereitungLoslassen(); }

Netzbetrieb *Hauptfenster::aktiverNetzbetrieb() const
{
    if (!m_netz || !m_netz->hatBetrieb())
        return nullptr;
    Netzbetrieb *nb = m_netz->betrieb();
    return nb->modus() == Netzbetrieb::Modus::Aus ? nullptr : nb;
}

QString Hauptfenster::seitenBereich() const { return m_bereiche->gezeigt(); }
QLabel *Hauptfenster::seitenHinweis() const { return m_bereiche->hinweis(); }
void Hauptfenster::aktualisiereSeitenHinweis() { m_bereiche->aktualisiereHinweis(); }
void Hauptfenster::seitenBereichBeantwortet(const QString &bereich, bool erteilt, const QString &bei, bool melden)
{
    m_bereiche->beantwortet(bereich, erteilt, bei, melden);
}

void Hauptfenster::abloesungGeaendert()
{
    nurAnsichtAktionen();
    aktualisiereSeitenHinweis();
}

void Hauptfenster::closeEvent(QCloseEvent *e)
{
    auto *liga = findChild<LigaFenster *>();
    auto *serie = findChild<SerienFenster *>();
    if (!m_video->darfEnden() || !m_netz->darfEnden())
        e->ignore();
    else if (liga && liga->isVisible() && !liga->close()) // ungespeicherte Ligatabelle
        e->ignore();
    else if (serie && serie->isVisible() && !serie->close()) // ungespeicherte Serienwertung
        e->ignore();
    else if (zeigtAuswahl() || verlasseVeranstaltung())
        e->accept();
    else
        e->ignore();
}

// ---------------------------------------------------------------------------
// Mehrplatz: Arbeitsplatz „nur Ansicht“
// ---------------------------------------------------------------------------

void Hauptfenster::nurAnsichtAktionen()
{
    const Netzbetrieb *nb = aktiverNetzbetrieb();
    schalteMenues(m_nurAnsicht || (nb && nb->abgeloest()));
}

void Hauptfenster::schalteMenues(bool nurLesen)
{
    const bool offen = !zeigtAuswahl();
    m_menue->schalte(offen, nurLesen);
    if (!offen)
        turnierFilter()->clear(); // sonst filterte die nächste Veranstaltung nach einer Suche, die niemand mehr sieht
    m_rahmen->zeigeAktionen(offen);
}

bool Hauptfenster::setzeNurAnsicht(bool an)
{
    if (an == m_nurAnsicht)
        return true;
    if (an) {
        if (!zeigtAuswahl() && !verlasseVeranstaltung())
            return false;
        m_datei->verwirf();
        m_checkin->schliesse();
        m_video->schliesse();
        schliesseTurnierfenster();
        m_druck->schliesseDialog();
        m_server.digi().zuruecksetzen();      // Digi nur am Hauptrechner
        m_server.digi().setzeAblage(QString());
        if (auto *sicherung = findChild<Sicherungsdienst *>())
            sicherung->neuerStand();          // Sicherung nur am Hauptrechner
        m_nurAnsicht = true;
        m_seiten.uebersicht->setzeVerbunden([this] {
            return m_netz && m_netz->hatBetrieb() && m_netz->betrieb()->ampel() != netz::Ampelfarbe::Rot;
        });
        m_ansicht->schalteEin(m_seiten.stapel, [this](QWidget *w, bool druecken) {
            return m_bereiche->eingabe(w, druecken); // gehaltener Kopf-Ausschnitt ist bearbeitbar (2026-12-21)
        });
        m_datei->zeigeHinweis(tr("Nur Ansicht – nichts wird gespeichert"));
    } else {
        m_nurAnsicht = false;
        m_seiten.uebersicht->setzeVerbunden({});
        m_ansicht->schalteAus();
        m_datei->anzeige()->clear();
    }
    nurAnsichtAktionen();
    zeigeOnlineStand();
    aktualisiereTitel();
    return true;
}

} // namespace tz
