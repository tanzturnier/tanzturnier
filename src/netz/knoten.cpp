#include "netz/knoten.h"

#include <algorithm>

namespace tz::netz {

Knoten::Knoten(QString rechnerKennung, QString rechnerName, AnkuendigungsKanal *kanal,
               const Uhr &uhr, Zeiten zeiten, QObject *eltern)
    : QObject(eltern), m_ich(std::move(rechnerKennung)), m_name(std::move(rechnerName)),
      m_kanal(kanal), m_uhr(uhr), m_zeiten(zeiten), m_sperren(uhr, zeiten), m_uebersicht(uhr, zeiten)
{
    if (m_kanal)
        connect(m_kanal, &AnkuendigungsKanal::empfangen, this, &Knoten::ankuendigungEmpfangen);
    const qint64 takt = std::max<qint64>(5, std::min(m_zeiten.herzschlagMs, m_zeiten.ankuendigungMs) / 2);
    m_takt.setInterval(static_cast<int>(takt));
    connect(&m_takt, &QTimer::timeout, this, &Knoten::takt);
    m_takt.start();
}

Knoten::~Knoten()
{
    m_takt.stop();
    if (m_dienst) {
        m_dienst->disconnect(this);
        delete m_dienst;
    }
    if (m_verbindung) {
        m_verbindung->disconnect(this);
        delete m_verbindung;
    }
}

void Knoten::setzeDienstAdresse(const QHostAddress &adresse, quint16 port)
{
    m_dienstAdresse = adresse;
    m_dienstPort = port;
    m_letzterDienstPort = 0;
}

void Knoten::setzeIdentitaet(const Identitaet &identitaet)
{
    m_identitaet = identitaet;
    if (m_dienst)
        m_dienst->setzeIdentitaet(identitaet);
}

void Knoten::setzeAngeheftete(const QHash<QString, QString> &a)
{
    m_angeheftet = a;
    if (m_verbindung)
        m_verbindung->setzeAngeheftete(a);
}

void Knoten::fingerabdruckVergessen(const QString &hauptrechner)
{
    m_angeheftet.remove(hauptrechner);
    if (m_verbindung)
        m_verbindung->vergessen(hauptrechner);
    emit angehefteteGeaendert();
}

Knoten::Teilnahme Knoten::teilnehmen(const Veranstaltungsangabe &v, const QString &kopplungscode)
{
    if (m_automat)
        return Teilnahme::SchonInVeranstaltung;
    if (v.kennung.isEmpty() || kopplungscodeNormalisieren(kopplungscode).isEmpty())
        return Teilnahme::Ungueltig;
    m_veranstaltung = v;
    m_schluessel = kopplungsschluessel(kopplungscode, v.kennung);
    m_automat = std::make_unique<Rollenautomat>(m_ich, v.kennung, m_uhr, m_zeiten);
    m_protokoll = std::make_unique<Aenderungsprotokoll>(v.kennung);
    m_sperren.uebernehmen({});
    m_sperrenKopie = {};
    m_uebernahmeliste.clear();
    m_abgelehnt.clear();
    m_letzterDienstPort = 0;
    abgleichen();
    return Teilnahme::Ok;
}

void Knoten::verlassen()
{
    dienstBeenden();
    verbindungBeenden();
    m_automat.reset();
    m_protokoll.reset();
    m_sperren.uebernehmen({});
    m_sperrenKopie = {};
    m_manuelleAdresse.clear();
    m_manuellerPort = 0;
    m_manuellerFingerabdruck.clear();
    m_veranstaltung = {};
    abgleichen();
}

Rolle Knoten::rolle() const { return m_automat ? m_automat->rolle() : Rolle::Getrennt; }

Ampelfarbe Knoten::ampel() const
{
    if (!m_automat || m_unterbrochen)
        return Ampelfarbe::Rot;
    const Rolle r = rolle();
    if (r == Rolle::Konflikt)
        return Ampelfarbe::Rot;
    if (m_automat->binHauptrechner())
        return Ampelfarbe::Gruen;
    return m_verbindung ? m_verbindung->ampel() : Ampelfarbe::Rot;
}

Rollenautomat::Ernennung Knoten::ernennen(bool trotzAktivemHauptrechner)
{
    if (!m_automat)
        return Rollenautomat::Ernennung::AndererHauptrechnerAktiv;
    const auto e = m_automat->ernennen(trotzAktivemHauptrechner);
    if (e == Rollenautomat::Ernennung::Ernannt) {
        abgleichen();
        if (!m_unterbrochen)
            ankuendigen();
    }
    return e;
}

void Knoten::zuruecktreten()
{
    if (!m_automat)
        return;
    m_automat->zuruecktreten();
    abgleichen();
}

void Knoten::manuelleAdresse(const QString &adresse, quint16 port, const QString &fingerabdruck)
{
    m_manuelleAdresse = adresse;
    m_manuellerPort = port;
    m_manuellerFingerabdruck = fingerabdruck;
    if (m_verbindung && !m_unterbrochen)
        m_verbindung->verbindeMit(adresse, port, fingerabdruck);
    abgleichen();
}

quint64 Knoten::auftrag(const QString &bereich, const QByteArray &nutzlast, qint64 erwartet)
{
    if (!m_automat)
        return 0;
    if (m_dienst) {
        quint64 nr = std::max(m_eigeneNr, m_protokoll->hoechsterAuftrag(m_ich));
        for (const auto &p : std::as_const(m_abgelehnt))
            nr = std::max(nr, p.first.auftragNr);
        m_eigeneNr = ++nr;
        Auftrag a;
        a.urheber = m_ich;
        a.urheberName = m_name;
        a.auftragNr = nr;
        a.bereich = bereich;
        a.erwarteterBereichsstand = erwartet;
        a.nutzlast = nutzlast;
        const auto e = m_dienst->auftragAusfuehren(a);
        if (e.art != Anordnung::Angenommen && e.art != Anordnung::Doppelt) {
            m_abgelehnt.append({a, e.grund});
            emit auftragAbgelehnt(a, e.grund);
        }
        return nr;
    }
    if (m_verbindung)
        return m_verbindung->auftrag(bereich, nutzlast, erwartet);
    return 0;
}

void Knoten::sperreAnfordern(const QString &bereich)
{
    if (m_dienst) {
        const auto e = m_dienst->sperreAnfordern(bereich, m_ich, m_name);
        emit sperreBeantwortet(bereich, e.erteilt, e.inhaberName);
    } else if (m_verbindung && m_verbindung->angemeldet()) {
        m_verbindung->sperreAnfordern(bereich);
    } else {
        emit sperreBeantwortet(bereich, false, QString()); // „warten auf Verbindung"
    }
}

void Knoten::sperreFreigeben(const QString &bereich)
{
    if (m_dienst)
        m_dienst->sperreFreigeben(bereich, m_ich);
    else if (m_verbindung)
        m_verbindung->sperreFreigeben(bereich);
}

Sperrverwaltung::Loesung Knoten::sperreVonHandLoesen(const QString &bereich, bool auchAktiv)
{
    if (!m_dienst)
        return Sperrverwaltung::Loesung::NichtGesperrt; // nur am Hauptrechner
    return m_dienst->sperreVonHandLoesen(bereich, auchAktiv);
}

void Knoten::setzeAuftragspruefung(std::function<QString(Auftrag &)> f)
{
    m_pruefung = std::move(f);
    if (m_dienst)
        m_dienst->setzeAuftragspruefung(m_pruefung);
}

void Knoten::setzeSpeicherpruefung(std::function<QString()> f)
{
    m_speicherpruefung = std::move(f);
    if (m_dienst)
        m_dienst->setzeSpeicherpruefung(m_speicherpruefung);
}

void Knoten::setzeFreigabepruefung(HauptrechnerDienst::Freigabepruefung f)
{
    m_freigabe = std::move(f);
    if (m_dienst)
        m_dienst->setzeFreigabepruefung(m_freigabe);
}

void Knoten::setzeVorErteilung(HauptrechnerDienst::VorErteilung f)
{
    m_vorErteilung = std::move(f);
    if (m_dienst)
        m_dienst->setzeVorErteilung(m_vorErteilung);
}

QList<Sperre> Knoten::sperren() const
{
    if (m_dienst)
        return m_sperren.liste();
    return Sperrverwaltung::ausJson(m_sperrenKopie);
}

void Knoten::verdichten(const QByteArray &stand)
{
    if (m_protokoll)
        m_protokoll->setzeBasis(m_protokoll->position(), stand);
}

void Knoten::setzeNetzUnterbrochen(bool ab)
{
    m_unterbrochen = ab;
    if (auto *sk = qobject_cast<Speicherkanal *>(m_kanal.data()))
        sk->setzeAbgeschnitten(ab);
    if (ab) {
        if (m_dienst)
            m_dienst->stoppe();
        if (m_verbindung)
            m_verbindung->trennen();
    } else {
        if (m_dienst && !m_dienst->laeuft())
            m_dienst->starte(m_dienstAdresse, m_letzterDienstPort ? m_letzterDienstPort : m_dienstPort);
        if (m_verbindung && !m_verbindung->zielAdresse().isEmpty())
            m_verbindung->verbindeMit(m_verbindung->zielAdresse(), m_verbindung->zielPort(),
                                      m_verbindung->zielFingerabdruck());
    }
    abgleichen();
}

void Knoten::takt()
{
    if (m_automat && m_automat->binHauptrechner() && !m_unterbrochen
        && m_uhr.jetztMs() - m_letzteAnkuendigung >= m_zeiten.ankuendigungMs)
        ankuendigen();
    if (m_dienst)
        m_dienst->verstummtePruefen();
    // Stufe 2b: hängende Kopf-Sperren nach der Frist freigeben (0 = nie).
    if (m_dienst && m_zeiten.sperreVerfaelltAbMs > 0)
        m_dienst->sperrenVerfallenLassen();
    abgleichen();
}

void Knoten::verabschieden()
{
    if (m_automat && m_automat->binHauptrechner() && !m_unterbrochen)
        ankuendigen(true);
}

void Knoten::ankuendigen(bool abschied)
{
    if (!m_kanal || !m_automat || !m_dienst || m_dienst->port() == 0)
        return;
    Ankuendigung a;
    a.veranstaltung = m_veranstaltung.kennung;
    a.veranstaltungName = m_veranstaltung.name;
    a.veranstaltungDatum = m_veranstaltung.datum;
    a.rechner = m_ich;
    a.rechnerName = m_name;
    a.nimmtAn = m_automat->rolle() == Rolle::Hauptrechner;
    a.amtszeit = m_automat->eigeneAmtszeit();
    a.port = abschied ? 0 : m_dienst->port();
    a.stand = m_protokoll->position().nummer;
    a.fingerabdruck = m_dienst->fingerabdruck();
    a.programm = m_programm;
    a.lauf = m_lauf;
    a.signieren(m_schluessel);
    m_letzteAnkuendigung = m_uhr.jetztMs();
    m_kanal->senden(a);
}

void Knoten::ankuendigungEmpfangen(const Ankuendigung &a, const QString &adresse)
{
    if (m_unterbrochen)
        return;
    m_uebersicht.ankuendigungEmpfangen(a, adresse);
    // R2-NP-03. In einer Veranstaltung zählt nur, was mit deren Schlüssel gezeichnet ist; beim Suchen gibt es noch keinen.
    if (a.rechner == m_ich && !a.lauf.isEmpty() && a.lauf != m_lauf && !a.abschied()
        && (!m_automat || (a.veranstaltung == m_veranstaltung.kennung && a.echt(m_schluessel))))
        emit gleicheKennung(a.rechnerName);
    if (a.protokoll != kProtokollVersion)
        return; // nur zur Anzeige
    if (m_automat && a.veranstaltung == m_veranstaltung.kennung) {
        if (!a.echt(m_schluessel)) {
            ++m_unecht; // ohne Kopplungscode gebildet: zählt nicht für die Rollen
            return;
        }
        m_automat->ankuendigungEmpfangen(a, adresse);
        abgleichen();
    }
}

int Knoten::frageDiagnose(quint64 nr)
{
    return m_dienst ? m_dienst->frageDiagnose(nr) : m_verbindung ? m_verbindung->frageDiagnose(nr) : 0;
}

// Fragen mehrere Rechner kurz nacheinander, genügt eine Zusammenstellung: Sie kostet
// auf alten Rechnern spürbar Zeit.
QByteArray Knoten::diagnose()
{
    constexpr qint64 kGiltMs = 20'000;
    if (const qint64 nun = m_uhr.jetztMs(); m_diagnosequelle && nun - m_diagnoseUm > kGiltMs) {
        m_diagnose = m_diagnosequelle();
        m_diagnoseUm = nun;
    }
    return m_diagnose;
}

void Knoten::dienstStarten()
{
    m_sperren.uebernehmen(m_sperrenKopie);
    if (!m_identitaet.gueltig()) {
        // Keine gespeicherte Identität gesetzt: flüchtige erzeugen. Nach einem
        // Neustart wechselt dann der Fingerabdruck (Arbeitsplätze lehnen ab).
        qWarning("netz: Hauptrechner ohne gesetzte TLS-Identität – flüchtige erzeugt");
        if (const auto e = identitaetErzeugen(m_name))
            m_identitaet = *e; // flüchtig; Stufe 2 legt den Speicherort fest
    }
    m_dienst = new HauptrechnerDienst(m_veranstaltung.kennung, m_ich, m_name, m_schluessel,
                                      m_identitaet, *m_protokoll, m_sperren, m_uhr, m_zeiten, this);
    m_dienst->setzeAuftragspruefung(m_pruefung);
    m_dienst->setzeSpeicherpruefung(m_speicherpruefung);
    m_dienst->setzeFreigabepruefung(m_freigabe);
    m_dienst->setzeVorErteilung(m_vorErteilung);
    m_dienst->setzeProgramm(m_programm);
    m_dienst->setzeDiagnosequelle([this] { return diagnose(); });
    connect(m_dienst, &HauptrechnerDienst::diagnoseEmpfangen, this, &Knoten::diagnoseEmpfangen);
    connect(m_dienst, &HauptrechnerDienst::aenderungVerteilt, this, &Knoten::aenderung);
    connect(m_dienst, &HauptrechnerDienst::sperrenGeaendert, this, [this] {
        m_sperrenKopie = m_sperren.alsJson();
        emit sperrenGeaendert();
    });
    if (!m_unterbrochen) {
        bool ok = m_letzterDienstPort && m_dienst->starte(m_dienstAdresse, m_letzterDienstPort);
        if (!ok)
            ok = m_dienst->starte(m_dienstAdresse, m_dienstPort);
        if (ok)
            m_letzterDienstPort = m_dienst->port();
    }
}

void Knoten::dienstBeenden()
{
    if (!m_dienst)
        return;
    m_sperrenKopie = m_sperren.alsJson();
    m_dienst->disconnect(this);
    m_dienst->stoppe();
    m_dienst->deleteLater();
    m_dienst = nullptr;
}

void Knoten::verbindungAnlegen()
{
    m_verbindung = new ArbeitsplatzVerbindung(m_veranstaltung.kennung, m_ich, m_name, m_schluessel,
                                              *m_protokoll, m_uhr, m_zeiten, this);
    m_verbindung->setzeDiagnosequelle([this] { return diagnose(); });
    connect(m_verbindung, &ArbeitsplatzVerbindung::diagnoseEmpfangen, this, &Knoten::diagnoseEmpfangen);
    connect(m_verbindung, &ArbeitsplatzVerbindung::aenderungEmpfangen, this, &Knoten::aenderung);
    connect(m_verbindung, &ArbeitsplatzVerbindung::abzugEmpfangen, this,
            [this](const QList<Aenderung> &verwaist) {
                if (verwaist.isEmpty())
                    return;
                m_uebernahmeliste.append(verwaist);
                emit uebernahmelisteGeaendert();
            });
    connect(m_verbindung, &ArbeitsplatzVerbindung::auftragAbgelehnt, this,
            [this](const Auftrag &a, const QString &grund) {
                m_abgelehnt.append({a, grund});
                emit auftragAbgelehnt(a, grund);
            });
    connect(m_verbindung, &ArbeitsplatzVerbindung::sperreBeantwortet, this, &Knoten::sperreBeantwortet);
    connect(m_verbindung, &ArbeitsplatzVerbindung::freigabeOffen, this, &Knoten::freigabeOffen);
    connect(m_verbindung, &ArbeitsplatzVerbindung::sperrenGeaendert, this, [this] {
        m_sperrenKopie = m_verbindung->sperren();
        emit sperrenGeaendert();
    });
    connect(m_verbindung, &ArbeitsplatzVerbindung::puls, this, [this](const HauptrechnerInfo &h) {
        if (m_automat)
            m_automat->lebenszeichen(h);
    });
    connect(m_verbindung, &ArbeitsplatzVerbindung::ampelGeaendert, this, [this] { abgleichen(); });
    m_verbindung->setzeAngeheftete(m_angeheftet);
    m_verbindung->setzeProgramm(m_programm);
    connect(m_verbindung, &ArbeitsplatzVerbindung::fingerabdruckAngeheftet, this,
            [this](const QString &r, const QString &fp) {
                m_angeheftet.insert(r, fp);
                emit angehefteteGeaendert();
            });
    connect(m_verbindung, &ArbeitsplatzVerbindung::fingerabdruckAbgelehnt, this,
            &Knoten::fingerabdruckAbgelehnt);
    connect(m_verbindung, &ArbeitsplatzVerbindung::andererRechnerAntwortet, this, &Knoten::andererRechnerAntwortet);
}

void Knoten::verbindungBeenden()
{
    if (!m_verbindung)
        return;
    m_verbindung->disconnect(this);
    m_verbindung->trennen();
    m_verbindung->deleteLater();
    m_verbindung = nullptr;
}

void Knoten::abgleichen()
{
    Rolle r = Rolle::Getrennt;
    if (m_automat) {
        r = m_automat->rolle();
        if (m_automat->binHauptrechner()) {
            QList<Auftrag> offen;
            if (m_verbindung) {
                offen = m_verbindung->ausgangEntnehmen();
                verbindungBeenden();
            }
            if (!m_dienst)
                dienstStarten();
            m_dienst->setzeAmtszeit(m_automat->eigeneAmtszeit());
            m_dienst->setzeAnnahme(r == Rolle::Hauptrechner);
            m_sperren.herzschlag(m_ich);
            // Noch nicht bestätigte eigene Aufträge jetzt selbst einordnen.
            for (const Auftrag &a : std::as_const(offen)) {
                const auto e = m_dienst->auftragAusfuehren(a);
                if (e.art != Anordnung::Angenommen && e.art != Anordnung::Doppelt) {
                    m_abgelehnt.append({a, e.grund});
                    emit auftragAbgelehnt(a, e.grund);
                }
            }
        } else {
            if (m_dienst)
                dienstBeenden();
            if (!m_verbindung)
                verbindungAnlegen();
            m_verbindung->setzeHoechsteAmtszeit(m_automat->hoechsteAmtszeit());
            if (!m_unterbrochen) {
                QString adr, fp;
                quint16 port = 0;
                if (const auto h = m_automat->gefolgterHauptrechner()) {
                    adr = h->adresse;
                    port = h->port;
                    fp = h->fingerabdruck;
                } else if (!m_manuelleAdresse.isEmpty() && m_verbindung->zielAdresse().isEmpty()) {
                    adr = m_manuelleAdresse;
                    port = m_manuellerPort;
                    fp = m_manuellerFingerabdruck;
                }
                // Zwei Adressen (LAN und WLAN) melden sich abwechselnd: Eine stehende
                // Verbindung zu demselben Rechner bleibt, gewechselt wird erst, wenn er
                // dort nicht mehr antwortet (Kabel gezogen: TCP merkt das erst spät).
                const bool steht = m_verbindung->angemeldet() && m_verbindung->ampel() != Ampelfarbe::Rot && !fp.isEmpty() && fp == m_verbindung->zielFingerabdruck();
                if (!adr.isEmpty() && !steht
                    && (adr != m_verbindung->zielAdresse() || port != m_verbindung->zielPort()
                        || fp != m_verbindung->zielFingerabdruck()))
                    m_verbindung->verbindeMit(adr, port, fp);
            }
        }
    }
    if (r != m_rolle) {
        m_rolle = r;
        emit rolleGeaendert(r);
    }
    const Ampelfarbe f = ampel();
    if (f != m_ampel) {
        m_ampel = f;
        emit ampelGeaendert(f);
    }
}

} // namespace tz::netz
