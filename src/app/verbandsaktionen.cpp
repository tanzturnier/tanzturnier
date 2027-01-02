#include "verbandsaktionen.h"

#include "esv/esv.h"
#include "esvausfaelle.h"
#include "esvlizenzen.h"
#include "esvnachlauf.h"
#include "esvranglistendialog.h"
#include "esvveranstaltung.h"
#include "esvzugang.h"
#include "exportdialoge.h"
#include "freiesfenster.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "lizenzdialog.h"
#include "seiten.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "wdsfdialog.h"
#include "wdsfhochladen.h"
#include "wdsflizenzen.h"
#include "wdsfoffiziellehochladen.h"
#include "wdsfrangliste.h"
#include "wdsfturnier.h"
#include "zugangsdialog.h"

#include <QApplication>
#include <QDateTime>
#include <QMenu>
#include <QPushButton>
#include <QScopeGuard>
#include <QStatusBar>

#include <algorithm>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

void zaehleDazu(WdsfImportbericht &gesamt, const WdsfImportbericht &b)
{
    ++gesamt.turniere;
    gesamt.runden += b.runden;
    gesamt.rundenUnveraendert += b.rundenUnveraendert;
    gesamt.abgeschlossen += b.abgeschlossen;
    gesamt.ohneErgebnisse += b.ohneErgebnisse;
    gesamt.rundenRoh += b.rundenRoh;
    gesamt.plaetzeVerglichen += b.plaetzeVerglichen;
    gesamt.plaetzeGleich += b.plaetzeGleich;
    gesamt.meldungen += b.meldungen;
    gesamt.hinweise << b.hinweise;
}

} // namespace

Verbandsaktionen::Verbandsaktionen(const Fensterzugang &fenster) : QObject(fenster.fenster), m_f(fenster) {}

bool Verbandsaktionen::gesperrt() const { return m_f.zeigtAuswahl() || m_f.nurAnsicht(); }

// Index des links gewählten Turniers; sonst der Hinweis, wofür eines zu wählen ist, und -1.
int Verbandsaktionen::gewaehltes(const QString &hinweis) const
{
    const int index = m_f.gewaehltesTurnier();
    if (index >= 0 && index < static_cast<int>(m_f.v.turniere.size()))
        return index;
    Systemmeldung::information(m_f.fenster, Texte::tr("Kein Turnier gewählt"), hinweis);
    return -1;
}

// Starter, Meldungen und Turniere gehören der ganzen Veranstaltung: im Netz nur mit Sperre.
// Danach turnierlisteLoslassen().
bool Verbandsaktionen::haelt() const
{
    const QString grund = m_f.kontext.turnierlisteHalten();
    if (!grund.isEmpty())
        Systemmeldung::warning(m_f.fenster, Texte::tr("Übernahme nicht möglich"), grund);
    return grund.isEmpty();
}

// Gespeichertes Token der WDSF, sonst nach dem Zugang fragen; leer = abgebrochen.
QString Verbandsaktionen::wdsfToken() const
{
    const QString token = ladeWdsfToken(true);
    if (!token.isEmpty())
        return token;
    return ZugangsDialog(ZugangsDialog::Reiter::Wdsf, m_f.fenster).exec() == QDialog::Accepted ? ladeWdsfToken(false) : QString();
}

// Sicherung, bevor Runden wegfallen; ohne sie nur auf ausdrücklichen Wunsch weiter.
bool Verbandsaktionen::vorErsetzenGesichert() const
{
    QString fehler;
    return !m_f.kontext.kannSichern || !m_f.kontext.kannSichern() || m_f.kontext.sichereVorErsetzen(&fehler)
           || Systemmeldung::question(m_f.fenster, Texte::tr("Sicherung fehlgeschlagen"),
                                      Texte::tr("Vor dem Ersetzen der Runden ließ sich keine Sicherung anlegen (%1). Trotzdem übernehmen?").arg(fehler))
                  == QMessageBox::Yes;
}

void Verbandsaktionen::baueMenue(QMenu *turnier)
{
    turnier->addAction(Texte::tr("ESV: Startliste akt&ualisieren …"), this, &Verbandsaktionen::esvStartlisteAktualisieren);
    turnier->addAction(Texte::tr("&ESV-Ergebnisdatei speichern …"), this,
                       [this] { oeffneEsvDatei(m_f.gewaehltesTurnier(), false); });
    turnier->addAction(Texte::tr("ESV-&Ausfallmeldung speichern …"), this,
                       [this] { oeffneEsvDatei(m_f.gewaehltesTurnier(), true); });
    turnier->addAction(Texte::tr("ESV: Ausgefallene Turniere mel&den …"), this, &Verbandsaktionen::esvAusfaelleMelden);
    turnier->addAction(Texte::tr("ESV: Rangliste und Sternchenpaare …"), this, &Verbandsaktionen::esvRangliste);
    turnier->addAction(Texte::tr("ESV: Li&zenzträger suchen …"), this,
                       [this] { EsvLizenzsucheDialog(esvLizenzjahr(m_f.v), m_f.fenster).exec(); });
    turnier->addSeparator();
    turnier->addAction(Texte::tr("WDSF: &Offizielle, Startliste und Ergebnisse übernehmen …"), this, [this] { wdsfUebernehmen(); });
    turnier->addAction(Texte::tr("WDSF: O&ffizielle herunterladen …"), this, [this] { wdsfUebernehmen(true); });
    turnier->addAction(Texte::tr("WDSF: Off&izielle hochladen …"), this, &Verbandsaktionen::wdsfOffizielleHochladen);
    turnier->addAction(Texte::tr("WDSF: Alle Turniere a&ktualisieren …"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W), this,
                       &Verbandsaktionen::wdsfAktualisieren);
    turnier->addAction(Texte::tr("WDSF: Welt&rangliste und Sternpaare …"), this, &Verbandsaktionen::wdsfRangliste);
    turnier->addAction(Texte::tr("WDSF: Ergebnisse &hochladen …"), this, &Verbandsaktionen::wdsfHochladen);
    turnier->addAction(Texte::tr("WDSF: &Bestand und Lizenzen …"), this, &Verbandsaktionen::wdsfLizenzen);
}

void Verbandsaktionen::baueStatusknoepfe(QStatusBar *zeile)
{
    m_wdsfKnopf = new QPushButton(Texte::tr("WDSF aktualisieren"));
    m_wdsfKnopf->setToolTip(Texte::tr("Holt für alle WDSF-Turniere dieser Veranstaltung den aktuellen Stand aus der WDSF-Datenbank "
                               "(Offizielle, Startliste, Runden mit Wertungen). Nur lesend."));
    m_wdsfKnopf->setFlat(true);
    m_wdsfKnopf->hide();
    zeile->addPermanentWidget(m_wdsfKnopf);
    connect(m_wdsfKnopf, &QPushButton::clicked, this, &Verbandsaktionen::wdsfAktualisieren);
    m_lizenzKnopf = new QPushButton(Texte::tr("Senden an die ESV: Programmlizenz fehlt"));
    m_lizenzKnopf->setObjectName(QStringLiteral("programmlizenzKnopf"));
    m_lizenzKnopf->setToolTip(Texte::tr("Diese Veranstaltung enthält Turniere mit ESV-Nummer, und auf diesem Rechner ist keine Programmlizenz mit dem "
                                 "Modul DTV eingetragen, die am Tag des Turniers gilt. Alles außer dem Senden an die ESV geht auch ohne."));
    m_lizenzKnopf->setFlat(true);
    m_lizenzKnopf->hide();
    zeile->addPermanentWidget(m_lizenzKnopf);
    connect(m_lizenzKnopf, &QPushButton::clicked, this, &Verbandsaktionen::zeigeLizenz);
}

void Verbandsaktionen::zeigeWdsfKnopf()
{
    if (m_wdsfKnopf)
        m_wdsfKnopf->setVisible(!m_f.zeigtAuswahl() && !m_f.nurAnsicht() && !WdsfAktualisierenDialog::wdsfTurniere(m_f.v).empty());
}

void Verbandsaktionen::zeigeLizenzhinweis()
{
    if (m_lizenzKnopf)
        m_lizenzKnopf->setVisible(!m_f.zeigtAuswahl() && !m_f.nurAnsicht() && esvVersandlizenzFehlt(m_f.v));
}

void Verbandsaktionen::zeigeLizenz()
{
    LizenzDialog d(m_f.fenster);
    alsSheet(&d);
    d.exec();
    zeigeLizenzhinweis();
}

void Verbandsaktionen::pruefeEsvMeldestand()
{
    if (m_f.zeigtAuswahl() || m_f.nurAnsicht() || !esvMeldestandFehlt(m_f.v, QDate::currentDate()))
        return;
    if (Systemmeldung::warning(m_f.fenster, Texte::tr("Finaler Meldestand fehlt"),
                               Texte::tr("Die Startliste dieser Veranstaltung ist nicht der finale Meldestand der ESV (Stand: %1). Die ESV gibt ihn am Tag "
                                  "vor der Veranstaltung frei; er muss vor dem ersten Turnier geladen werden.\n\nJetzt laden?")
                                   .arg(esvMeldestandText(m_f.v.esv.status)),
                               QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
        == QMessageBox::Yes)
        esvStartlisteAktualisieren();
}

void Verbandsaktionen::esvAusfaelleMelden()
{
    if (gesperrt())
        return;
    EsvAusfallDialog d(m_f.v, m_f.fenster);
    d.exec();
    if (d.geaendert())
        m_f.kontext.geaendert();
}

void Verbandsaktionen::esvStartlisteAktualisieren()
{
    if (gesperrt())
        return;
    if (const QString grund = esvAbgleichGrund(m_f.v); !grund.isEmpty()) {
        Systemmeldung::information(m_f.fenster, Texte::tr("Startliste nicht aktualisierbar"), grund);
        return;
    }
    if (esvAdresse().isEmpty() || !ladeEsvZugang(true).vollstaendig()) {
        if (ZugangsDialog(ZugangsDialog::Reiter::Esv, m_f.fenster).exec() != QDialog::Accepted || esvAdresse().isEmpty()
            || !ladeEsvZugang(false).vollstaendig())
            return;
    }
    EsvStartlisteDialog dialog(m_f.v, m_f.fenster);
    if (dialog.exec() != QDialog::Accepted)
        return;
    // Starterliste und Meldungen gehören der ganzen Veranstaltung: im Netz nur mit Sperre.
    if (!haelt())
        return;
    const auto loslassen = qScopeGuard([this] { m_f.kontext.turnierlisteLoslassen(); });
    const EsvAbgleichbericht b = aktualisiereAusEsv(m_f.v, dialog.daten()); // in den Stand von jetzt
    if (!b.fehler.isEmpty()) {
        Systemmeldung::warning(m_f.fenster, Texte::tr("Übernahme nicht möglich"), b.fehler);
        return;
    }
    m_f.kontext.struktur(m_f.gewaehltesTurnier());
    m_f.melde(Texte::tr("Startliste der ESV übernommen, Meldestand %1. ").arg(esvMeldestandText(m_f.v.esv.status)) + esvAbgleichText(b), 15000);
}

void Verbandsaktionen::oeffneEsvDatei(int turnier, bool ausfall)
{
    if (m_f.nurAnsicht()) { // die Merker (Endzeit, erstellt) kämen sonst nicht beim Hauptrechner an
        Systemmeldung::information(m_f.fenster, Texte::tr("ESV-Datei"), Texte::tr("Dateien für die ESV erstellt der Hauptrechner. Öffnen Sie das Turnier dort, sobald es hier abgeschlossen und das Turnierfenster geschlossen ist."));
        return;
    }
    // Korrektur-Knöpfe im ESV-Dialog führen zur Stelle, an der nachgetragen wird.
    auto korrigieren = [this, turnier](EsvDialog::Korrektur k) {
        using K = EsvDialog::Korrektur;
        if (k == K::Keine)
            return;
        if (k == K::Wertungsrichter)
            m_f.zeigeSeite(Seitenart::Wertungsrichter, -1);
        else if (k == K::Offizielle)
            m_f.zeigeSeite(Seitenart::Offizielle, -1);
        else if (k == K::Starter)
            m_f.zeigeSeite(Seitenart::Starter, -1);
        else
            m_f.zeigeSeite(Seitenart::Turnier, turnier);
        holeNachVorn(m_f.fenster);
    };
    const EsvVorgang vorgang = beginneEsvVorgang(m_f.v, turnier, ausfall, QDateTime::currentDateTime());
    bool angenommen = false;
    const bool abgegeben = // gespeichert oder gesendet
        zeigeEsvDatei(m_f.v, turnier, ausfall ? EsvDialog::Art::Ausfall : EsvDialog::Art::Ergebnis,
                      QApplication::activeWindow() ? QApplication::activeWindow() : m_f.fenster, korrigieren, &angenommen);
    zeigeLizenzhinweis(); // im Dialog kann eine Lizenz eingetragen worden sein
    if (!abgegeben) {
        nimmEndzeitZurueck(m_f.v, vorgang);
        return;
    }
    if (ausfall && vermerkeAusfallmeldung(m_f.v, vorgang))
        m_f.kontext.geaendert();
    if (!vorgang.endergebnis) // ein Zwischenstand erledigt den Punkt der Abschlussliste nicht
        return;
    if (vermerkeStichrunden(m_f.v, vorgang))
        m_f.kontext.geaendert();
    if (vermerkeAnnahme(m_f.v, turnier, angenommen))
        m_f.kontext.geaendert();
    if (vermerkeErgebnisdatei(m_f.v, turnier)) {
        m_f.kontext.geaendert();
        zeigeLizenzhinweis();
        erinnereAnAusfaelle(m_f.v.turniere[static_cast<std::size_t>(turnier)].datum);
    }
}

// Am selben Tag Ausgefallenes nicht vergessen (docs/anforderungen-dtv.md 1.8)
void Verbandsaktionen::erinnereAnAusfaelle(const std::string &tag)
{
    if (const auto offen = ungemeldeteAusfaelle(m_f.v, tag); !offen.empty() && esvTestsperre(m_f.v).isEmpty()
        && Systemmeldung::question(m_f.fenster, Texte::tr("Ausgefallene Turniere"),
                                   Texte::tr("%n ausgefallene(s) Turnier(e) dieses Tages sind der ESV noch nicht gemeldet. Jetzt melden?", nullptr,
                                      static_cast<int>(offen.size())))
               == QMessageBox::Yes)
        esvAusfaelleMelden();
}

bool Verbandsaktionen::tafTurnierGewaehlt(int index)
{
    if (verbandDesTurniers(m_f.v.turniere[static_cast<std::size_t>(index)]) != Verband::TAF)
        return false;
    Systemmeldung::information(m_f.fenster, Texte::tr("TAF-Turnier"), Texte::tr("Mit der WDSF werden für TAF-Turniere keine Daten ausgetauscht."));
    return true;
}

void Verbandsaktionen::wdsfUebernehmen(bool nurOffizielle)
{
    if (gesperrt())
        return;
    const int index = gewaehltes(Texte::tr("Bitte zuerst links das Turnier wählen, in das die Daten der WDSF übernommen werden sollen."));
    if (index < 0)
        return;
    if (tafTurnierGewaehlt(index))
        return;
    const int turnierId = m_f.v.turniere[index].id;
    const QString token = wdsfToken();
    if (token.isEmpty())
        return;
    WdsfTurnierDialog dialog(token, m_f.v, turnierId, m_f.fenster, nurOffizielle);
    if (dialog.exec() != QDialog::Accepted)
        return;
    // Starter- und Wertungsrichterliste gehören der ganzen Veranstaltung: im Netz nur mit Sperre.
    if (!haelt())
        return;
    const auto loslassen = qScopeGuard([this] { m_f.kontext.turnierlisteLoslassen(); });
    // In den Stand von jetzt, nicht in den beim Öffnen des Dialogs; das Turnier über seine ID.
    int ziel = -1;
    for (size_t i = 0; i < m_f.v.turniere.size(); ++i)
        if (m_f.v.turniere[i].id == turnierId)
            ziel = static_cast<int>(i);
    if (ziel < 0)
        return;
    Turnier &turnier = m_f.v.turniere[static_cast<size_t>(ziel)];
    const WdsfUebernahme was = dialog.auswahl();
    // Runden fallen weg: vorher sichern, wie beim Ersetzen von Runden im Ablauf (R13).
    if (was.rundenErsetzen && !turnier.runden.empty() && !vorErsetzenGesichert())
        return;
    WdsfImportbericht b;
    uebernimmWdsf(m_f.v, turnier, dialog.daten(), was, b, [&dialog](const QString &land) { return dialog.kuerzel(land); },
                  QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
    m_f.kontext.struktur(ziel);
    zeigeWdsfBericht(m_f.fenster, Texte::tr("Aus der WDSF-Datenbank übernommen"), wdsfUebernahmeText(b, was, false), b.hinweise);
}

void Verbandsaktionen::wdsfLizenzen()
{
    if (gesperrt())
        return;
    // Ohne Token geht der Dialog trotzdem auf: Prüfung und Suche laufen gegen den Bestand auf dem Rechner.
    WdsfLizenzDialog dialog(ladeWdsfToken(false), m_f.v, m_f.fenster);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!haelt())
        return;
    const auto loslassen = qScopeGuard([this] { m_f.kontext.turnierlisteLoslassen(); });
    const int geaendert = ergaenzeWdsfKennungen(m_f.v, dialog.pruefung());
    if (geaendert > 0)
        m_f.kontext.struktur(m_f.gewaehltesTurnier());
    m_f.melde(Texte::tr("MIN und Paarkennungen aus dem WDSF-Bestand bei %1 Startern eingetragen.").arg(geaendert), 10000);
}

void Verbandsaktionen::wdsfOffizielleHochladen()
{
    if (gesperrt())
        return;
    const int index = gewaehltes(Texte::tr("Bitte zuerst links das Turnier wählen, dessen Offizielle zur WDSF sollen."));
    if (index < 0)
        return;
    if (tafTurnierGewaehlt(index))
        return;
    const int turnierId = m_f.v.turniere[static_cast<std::size_t>(index)].id;
    const QString token = wdsfToken();
    if (token.isEmpty())
        return;
    WdsfOffizielleHochladenDialog dialog(token, m_f.v, turnierId, m_f.fenster);
    dialog.exec();
    if (dialog.kennungen().empty()) // nichts gesendet
        return;
    // Gesendet ist gesendet: Ohne Sperre fehlen nur die Kennungen, ein Abruf holt sie nach.
    if (const QString grund = m_f.kontext.turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(m_f.fenster, Texte::tr("Kennungen nicht gespeichert"),
                               grund + QStringLiteral("\n\n")
                                   + Texte::tr("Die Offiziellen stehen bei der WDSF. Bitte später „WDSF: Offizielle herunterladen …“ ausführen, bevor Ergebnisse hochgeladen werden."));
        return;
    }
    const auto loslassen = qScopeGuard([this] { m_f.kontext.turnierlisteLoslassen(); });
    for (Turnier &t : m_f.v.turniere)
        if (t.id == turnierId)
            uebernimmWdsfKennungen(t, dialog.wettbewerb(), dialog.kennungen());
    m_f.kontext.geaendert();
}

void Verbandsaktionen::wdsfHochladen()
{
    if (gesperrt())
        return;
    const int index = gewaehltes(Texte::tr("Bitte zuerst links das Turnier wählen, dessen Ergebnisse zur WDSF sollen."));
    if (index < 0)
        return;
    if (tafTurnierGewaehlt(index))
        return;
    const QString token = wdsfToken();
    if (token.isEmpty())
        return;
    const int id = m_f.v.turniere[static_cast<std::size_t>(index)].id;
    WdsfHochladenDialog d(token, m_f.v, index, m_f.fenster);
    d.exec();
    // Gesendet oder begonnen: für die Abschlussliste merken, ob alles angekommen ist.
    const auto t = std::ranges::find(m_f.v.turniere, id, &Turnier::id);
    if (d.versucht() && t != m_f.v.turniere.end()) {
        merkeWdsfUpload(*t, d.vollstaendig());
        m_f.kontext.geaendert();
    }
}

void Verbandsaktionen::esvRangliste()
{
    if (gesperrt())
        return;
    const int index = gewaehltes(Texte::tr("Bitte zuerst links das Turnier wählen, zu dem die Rangliste geholt werden soll."));
    if (index < 0)
        return;
    const int turnierId = m_f.v.turniere[static_cast<size_t>(index)].id;
    EsvRanglisteDialog dialog(m_f.v, turnierId, m_f.fenster);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!haelt())
        return;
    const auto loslassen = qScopeGuard([this] { m_f.kontext.turnierlisteLoslassen(); });
    for (size_t i = 0; i < m_f.v.turniere.size(); ++i) {
        Turnier &t = m_f.v.turniere[i];
        if (t.id != turnierId)
            continue;
        const int geaendert = uebernimmEsvSterne(t, dialog.sterne(), dialog.rangliste(), QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
        m_f.kontext.struktur(static_cast<int>(i));
        m_f.melde(Texte::tr("Sterne nach der DTV-Rangliste übernommen (%1 geändert).").arg(geaendert), 10000);
        return;
    }
}

void Verbandsaktionen::wdsfRangliste()
{
    if (gesperrt())
        return;
    const int index = gewaehltes(Texte::tr("Bitte zuerst links das Turnier wählen, zu dem die Weltrangliste geholt werden soll."));
    if (index < 0)
        return;
    const int turnierId = m_f.v.turniere[static_cast<size_t>(index)].id;
    const QString token = wdsfToken();
    if (token.isEmpty())
        return;
    WdsfRanglisteDialog dialog(token, m_f.v, turnierId, m_f.fenster);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!haelt())
        return;
    const auto loslassen = qScopeGuard([this] { m_f.kontext.turnierlisteLoslassen(); });
    for (size_t i = 0; i < m_f.v.turniere.size(); ++i) {
        Turnier &t = m_f.v.turniere[i];
        if (t.id != turnierId)
            continue;
        const int geaendert = uebernimmSternpaare(t, dialog.vorschlag(), dialog.gesetzt(), dialog.stand());
        int freilose = 0, plaetze = 0;
        for (const Meldung &m : t.meldungen) {
            freilose += m.gesetztFuerRunde >= 2;
            plaetze += m.weltranglistenplatz > 0;
        }
        m_f.kontext.struktur(static_cast<int>(i));
        m_f.melde(Texte::tr("Weltrangliste übernommen: %1 Paare mit Platz, %2 Freilose (%3 geändert).").arg(plaetze).arg(freilose).arg(geaendert),
                                 10000);
        return;
    }
}

void Verbandsaktionen::wdsfAktualisieren()
{
    if (gesperrt())
        return;
    if (WdsfAktualisierenDialog::wdsfTurniere(m_f.v).empty()) {
        Systemmeldung::information(m_f.fenster, Texte::tr("Kein WDSF-Turnier"),
                                   Texte::tr("Kein Turnier dieser Veranstaltung trägt eine Wettbewerbsnummer der WDSF. Die Nummer steht in den "
                                      "Turnierdaten im Feld WDSF-Nummer; „WDSF: Offizielle, Startliste und Ergebnisse übernehmen …“ trägt sie ein."));
        return;
    }
    const QString token = wdsfToken();
    if (token.isEmpty())
        return;
    WdsfAktualisierenDialog dialog(token, m_f.v, m_f.fenster);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!haelt())
        return;
    const auto loslassen = qScopeGuard([this] { m_f.kontext.turnierlisteLoslassen(); });
    const WdsfUebernahme was = dialog.auswahl();
    const auto ziel = [this](int id) -> Turnier * {
        for (Turnier &t : m_f.v.turniere)
            if (t.id == id)
                return &t;
        return nullptr;
    };
    bool ersetzt = false;
    for (const auto &p : dialog.posten())
        if (const Turnier *t = ziel(p.turnierId))
            ersetzt = ersetzt || (was.rundenErsetzen && !t->runden.empty() && wdsfRundenzahl(p.daten) >= static_cast<int>(t->runden.size()));
    if (ersetzt && !vorErsetzenGesichert())
        return;
    const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    WdsfImportbericht gesamt;
    for (const auto &p : dialog.posten())
        if (Turnier *t = ziel(p.turnierId)) {
            WdsfImportbericht b;
            uebernimmWdsf(m_f.v, *t, p.daten, was, b, [&dialog](const QString &land) { return dialog.kuerzel(land); }, jetzt);
            zaehleDazu(gesamt, b);
        }
    m_f.kontext.struktur(m_f.gewaehltesTurnier());
    zeigeWdsfBericht(m_f.fenster, Texte::tr("WDSF-Daten aktualisiert"),
                     Texte::tr("%1 Turniere aktualisiert, %2 neue Meldungen.").arg(gesamt.turniere).arg(gesamt.meldungen)
                         + (was.ergebnisse ? QLatin1Char('\n') + wdsfErgebnisText(gesamt) : QString()),
                     gesamt.hinweise);
}

} // namespace tz
