#include "netzhauptrechner.h"

#include "netzbetrieb.h"
#include "netzteile.h"
#include "pruefliste.h"

#include "daten/speicher.h"
#include "kern/startgeld.h"
#include "kern/startnummern.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>

namespace tz {

using namespace netzteile;

void Hauptrechnerseite::beginne(const Veranstaltung &v)
{
    m_verteilt.clear();
    m_hinweisGegeben.clear();
    m_doppelteNummer.clear();
    Netzstand n = v.netz;
    n.amtszeit = m_n.m_knoten->automat()->eigeneAmtszeit();
    Veranstaltung huelle;
    huelle.netz = n;
    for (const Turnier &t : v.turniere) // womit diese Bereitstellung beginnt
        huelle.netz.staende[t.id][std::string()] = kurzsumme(turnierTeil(t)).toStdString();
    m_netzHuelle = nachJson(huelle).value(QLatin1String(kNetzstand)).toObject();
    if (!m_netzHuelle.contains(QLatin1String(kNetzCheckins)))
        m_netzHuelle.insert(QLatin1String(kNetzCheckins), QJsonObject());
    m_netzHuelle.insert(QLatin1String(kNetzVorher), QString::number(v.netz.amtszeit));
    emit m_n.netzstandGeaendert(n);
}

void Hauptrechnerseite::verteile(const Veranstaltung &v)
{
    QJsonObject doc = nachJson(v);
    doc.insert(QLatin1String(kBausteinliste), bausteinliste(v, m_n.m_zusatzbausteine));
    doc.insert(QLatin1String(kNimmtCheckin), true);
    doc.insert(QLatin1String(kNetzstand), m_netzHuelle); // unverändert, sonst ginge mit jedem Turnierstand der ganze Kopf hinaus
    verteileTeile(doc, m_verteilt.isEmpty());
}

void Hauptrechnerseite::verteileVollstaendig(const QJsonObject &doc, const QJsonObject &kopf, const QMap<int, QJsonObject> &teile, const QElapsedTimer &uhr)
{
    // Erste Verteilung: vollständiger Stand, sofort Basis (wie Stufe 2a).
    const QByteArray json = kompakt(doc);
    const QByteArray nutzlast = qCompress(json, 6);
    m_n.m_knoten->auftrag(QString::fromLatin1(kBereich), nutzlast);
    m_n.m_knoten->verdichten(nutzlast);
    m_verteilt.clear();
    m_verteilt.insert(QStringLiteral("kopf"), kompakt(kopf));
    for (auto it = teile.constBegin(); it != teile.constEnd(); ++it)
        m_verteilt.insert(teilSchluessel(it.key()), kompakt(it.value()));
    m_n.m_letzteNutzlastBytes = nutzlast.size();
    const quint64 nr = m_n.m_knoten->protokoll()->position().nummer;
    m_n.protokolliere(QStringLiteral("Stand %1 gesendet: vollständig (%2 Byte, gepackt %3, %4 ms)")
                      .arg(nr)
                      .arg(json.size())
                      .arg(nutzlast.size())
                      .arg(uhr.elapsed()));
    emit m_n.standGesendet(nr);
}

void Hauptrechnerseite::zaehleKopfausschnitte(const QJsonObject &kopf)
{
    // Geänderte Kopf-Ausschnitte zählen ihren Bereichsstand hoch (leere
    // Stand-Marke „kopf:<x>“), damit ein veralteter Auftrag eines
    // Sperrinhabers abgelehnt wird – außer die Änderung stammt gerade aus
    // dessen eigenem Auftrag.
    const QJsonObject alt = QJsonDocument::fromJson(m_verteilt.value(QStringLiteral("kopf"))).object();
    for (const QString &b : {kSperreVeranstaltung, kSperreFlaechen, kSperreTurniere}) {
        const QByteArray jetzt = kopfAusschnitt(kopf, b);
        if (jetzt == kopfAusschnitt(alt, b))
            continue;
        if (m_kopfVonAuftrag.take(b) == jetzt)
            continue;
        // Nur nötig, solange ein anderer Rechner den Ausschnitt hält (nur er
        // kann einen Auftrag auf veraltetem Stand senden).
        const auto liste = m_n.m_knoten->sperren();
        if (std::none_of(liste.begin(), liste.end(), [&](const netz::Sperre &sp) {
                return sp.bereich == b && sp.inhaber != m_n.m_e.rechnerKennung;
            }))
            continue;
        m_n.m_knoten->auftrag(QLatin1String(kKopfAuftrag) + b, QByteArray());
    }
}

void Hauptrechnerseite::meldeNichtVerteilt(int turnierId, const QJsonObject &teil, const QString &inhaber)
{
    // Fremd gesperrt: nicht verteilen. Der Sperrinhaber überschreibt
    // das Turnier mit seinem nächsten Stand (Teil 1, dokumentiert).
    // Offene Check-in-Buchungen trägt der Sperrinhaber selbst ein: kein Hinweis.
    if (!m_hinweisGegeben.contains(turnierId) && !m_n.m_checkinOffen.contains(turnierId)) {
        m_hinweisGegeben.insert(turnierId);
        // Ohne eigenen Titel heißt das Turnier wie in den Listen nach Startgruppe, Klasse und Art.
        const auto feld = [&](const char *k) { return teil.value(QLatin1String(k)).toString(); };
        QString titel = feld("titel").trimmed();
        if (titel.isEmpty())
            titel = QStringList{feld("startgruppe"), feld("startklasse"), feld("turnierart")}.join(QLatin1Char(' ')).simplified();
        const QString text = Netzbetrieb::tr("Eine Änderung am Turnier „%1“ wurde nicht verteilt: Es wird gerade an „%2“ "
                                "bearbeitet. Bitte die Änderung nach dem Schließen dort wiederholen.")
                                 .arg(titel, inhaber);
        m_n.protokolliere(QStringLiteral("HINWEIS %1").arg(text));
        emit m_n.hinweis(text);
    }
}

void Hauptrechnerseite::verteileTeile(const QJsonObject &doc, bool erzwingen)
{
    QElapsedTimer uhr;
    uhr.start();
    QJsonObject kopf;
    QMap<int, QJsonObject> teile;
    zerlegen(doc, kopf, teile);
    const quint64 vorher = m_n.m_knoten->protokoll()->position().nummer;
    if (erzwingen) {
        verteileVollstaendig(doc, kopf, teile, uhr);
        return;
    }
    QStringList gesendet;
    qint64 bytes = 0;
    const QByteArray k = kompakt(kopf);
    if (std::exchange(m_kopfErneut, false) || k != m_verteilt.value(QStringLiteral("kopf"))) {
        zaehleKopfausschnitte(kopf);
        const QByteArray n = qCompress(k, 6);
        m_n.m_knoten->auftrag(QString::fromLatin1(kBereichKopf), n);
        m_verteilt.insert(QStringLiteral("kopf"), k);
        bytes += n.size();
        gesendet << QStringLiteral("Kopf");
    }
    const QList<netz::Sperre> gesperrt = m_n.m_knoten->sperren();
    for (auto it = teile.constBegin(); it != teile.constEnd(); ++it) {
        const QString schluessel = teilSchluessel(it.key());
        const QByteArray j = kompakt(it.value());
        if (j == m_verteilt.value(schluessel)) {
            m_n.m_checkinOffen.remove(it.key());
            m_hinweisGegeben.remove(it.key());
            continue;
        }
        QString inhaber;
        for (const netz::Sperre &sp : gesperrt)
            if (sp.turnier == it.key() && sp.inhaber != m_n.m_e.rechnerKennung)
                inhaber = sp.inhaberName;
        if (!inhaber.isEmpty()) {
            meldeNichtVerteilt(it.key(), it.value(), inhaber);
            continue;
        }
        m_hinweisGegeben.remove(it.key());
        const QJsonObject huelle{{QStringLiteral("t"), it.value()}, {QStringLiteral("bis"), QStringLiteral("0")}};
        const QByteArray n = qCompress(kompakt(huelle), 6);
        const auto abgelehntVorher = m_n.m_knoten->abgelehnt().size();
        m_n.m_knoten->auftrag(turnierBereich(it.key()), n);
        if (m_n.m_knoten->abgelehnt().size() > abgelehntVorher)
            continue; // nicht verteilt (Meldung im Protokoll); beim nächsten Mal erneut
        m_verteilt.insert(schluessel, j);
        m_n.m_checkinOffen.remove(it.key());
        bytes += n.size();
        gesendet << QString::number(it.key());
    }
    // Entfernte Turniere: der Kopf trägt die neue Liste.
    for (auto it = m_verteilt.begin(); it != m_verteilt.end();) {
        if (it.key().startsWith(QLatin1String("t:")) && !teile.contains(it.key().mid(2).toInt()))
            it = m_verteilt.erase(it);
        else
            ++it;
    }
    if (gesendet.isEmpty())
        return;
    m_n.m_letzteNutzlastBytes = bytes;
    m_n.verdichtenWennNoetig();
    const quint64 nr = m_n.m_knoten->protokoll()->position().nummer;
    m_n.protokolliere(QStringLiteral("Stand %1 gesendet: %2 Teil(e) [%3], %4 Byte gepackt, %5 ms")
                      .arg(nr)
                      .arg(gesendet.size())
                      .arg(gesendet.join(QStringLiteral(", ")))
                      .arg(bytes)
                      .arg(uhr.elapsed()));
    if (nr != vorher)
        emit m_n.standGesendet(nr);
}

QByteArray Hauptrechnerseite::basis() const
{
    // Basis aus dem VERTEILTEN Stand (nicht aus dem Modell: fremd gesperrte,
    // nicht verteilte Änderungen gehören nicht hinein).
    const QJsonObject kopf = QJsonDocument::fromJson(m_verteilt.value(QStringLiteral("kopf"))).object();
    QMap<int, QJsonObject> teile;
    for (auto it = m_verteilt.constBegin(); it != m_verteilt.constEnd(); ++it)
        if (it.key().startsWith(QLatin1String("t:")))
            teile.insert(it.key().mid(2).toInt(), QJsonDocument::fromJson(it.value()).object());
    QJsonObject doc = zusammensetzen(kopf, teile);
    for (const char *feld : {kBausteinliste, kNimmtCheckin}) // Hülle des Kopfs, zusammensetzen nimmt sie heraus
        if (kopf.contains(QLatin1String(feld)))
            doc.insert(QLatin1String(feld), kopf.value(QLatin1String(feld)));
    return qCompress(kompakt(doc), 6);
}

Auftragsumfeld Hauptrechnerseite::auftragsumfeld(const Veranstaltung &v, const QString &absender) const
{
    return {v, m_n.m_knoten->sperren(), m_n.m_e.rechnerKennung, m_n.m_knoten->protokoll() ? m_n.m_knoten->protokoll()->position().amtszeit : 0,
            m_n.darfTurniereFuehren(absender)};
}

// Hauptrechner: fachliche Prüfung vor dem Einordnen. Löschen eines Turniers,
// das ein anderer Rechner hält, wird abgelehnt (mit Rechnername).
QString Hauptrechnerseite::pruefe(netz::Auftrag &a)
{
    // Angenommen heißt angewendet (2026-12-21): Aufträge, die der Hauptrechner
    // nicht anwenden könnte, werden vor dem Einordnen abgelehnt; der
    // Arbeitsplatz sichert dann seine Eingabe.
    if (a.urheber == m_n.m_e.rechnerKennung)
        return {};
    const bool kopf = istKopfAuftrag(a.bereich);
    const auto id = netz::turnierAusBereich(a.bereich);
    const bool checkin = istCheckinBereich(a.bereich);
    // Ganze Stände verteilt nur der Hauptrechner; ein anders geschriebenes „turnier:01“ ginge an der Sperre vorbei.
    if ((!kopf && !id && !checkin && !istStartgeldBereich(a.bereich)) || (id && a.bereich != netz::turnierSperrbereich(*id)))
        return Netzbetrieb::tr("Diese Änderung nimmt nur der Hauptrechner vor.");
    if (!kopf && !id && !checkin)
        return {};
    const Veranstaltung *v = m_n.m_quelle ? m_n.m_quelle() : nullptr;
    if (!v)
        return Netzbetrieb::tr("Die Veranstaltung ist am Hauptrechner nicht geöffnet.");
    const Auftragsumfeld umfeld = auftragsumfeld(*v, a.urheber);
    if (checkin)
        return pruefeCheckinauftrag(umfeld, a);
    if (!id)
        return pruefeKopfauftrag(umfeld, a);
    Turnierpruefung erg{m_doppelteNummer, {}};
    if (const QString grund = pruefeTurnierauftrag(umfeld, *id, a, erg); !grund.isEmpty())
        return grund;
    for (const Checkinbuchung &b : std::as_const(erg.nachtragen))
        m_n.checkinEinordnen(b);
    return {};
}

void Hauptrechnerseite::merkeNetzstand(int turnierId, const QString &rechner, const QString &summe)
{
    const Veranstaltung *v = m_n.m_quelle ? m_n.m_quelle() : nullptr;
    if (!v)
        return;
    Netzstand n = v->netz; // aus der Datei: Wird eine ältere geöffnet, gilt deren Netzstand
    std::string &s = n.staende[turnierId][rechner.toStdString()];
    // Vergeben ohne neuen Auftrag: Hatte der Rechner denselben Stand zuletzt selbst geschickt, bleibt die Nummer stehen.
    if (s == summe.toStdString() || s.starts_with(summe.toStdString() + "/"))
        return;
    s = summe.toStdString();
    emit m_n.netzstandGeaendert(n);
}

void Hauptrechnerseite::fremdeZahlung(const netz::Aenderung &a)
{
    Zahlung z;
    if (!zahlungAusJson(objektAus(a.nutzlast), z)) {
        m_n.protokolliere(QStringLiteral("FEHLER Zahlung %1 von „%2“ nicht lesbar").arg(a.nummer).arg(a.urheberName));
        return;
    }
    const Veranstaltung *offen = m_n.m_quelle ? m_n.m_quelle() : nullptr;
    if (!offen || QString::fromStdString(offen->kennung) != m_n.m_kennung) {
        m_n.protokolliere(QStringLiteral("FEHLER Zahlung von „%1“ nicht gebucht: bereitgestellte Veranstaltung nicht "
                                     "mehr geöffnet (%2)")
                          .arg(a.urheberName, zahlungKurz(z)));
        return;
    }
    m_n.protokolliere(QStringLiteral("Zahlung von „%1“ empfangen (Änderung %2): %3")
                      .arg(a.urheberName)
                      .arg(a.nummer)
                      .arg(zahlungKurz(z)));
    emit m_n.zahlungEmpfangen(z, a.urheberName); // bucht, speichert und verteilt (Kopf)
}

void Hauptrechnerseite::fremderCheckin(const netz::Aenderung &a)
{
    Checkinbuchung b;
    const Veranstaltung *offen = m_n.m_quelle ? m_n.m_quelle() : nullptr;
    if (!checkinbuchungAusJson(objektAus(a.nutzlast), b) || !offen || QString::fromStdString(offen->kennung) != m_n.m_kennung) {
        m_n.protokolliere(QStringLiteral("FEHLER Check-in %1 von „%2“ nicht gebucht").arg(a.nummer).arg(a.urheberName));
        return;
    }
    m_n.protokolliere(QStringLiteral("Check-in von „%1“ empfangen (Änderung %2): %3 (%4)")
                      .arg(a.urheberName)
                      .arg(a.nummer)
                      .arg(a.bereich, QString::fromStdString(b.kennung)));
    for (const Checkinbuchung::Eintrag &e : b.eintraege)
        m_n.m_checkinOffen[e.turnierId].append(b); // bis das Turnier verteilt oder vom Sperrinhaber zurück ist
    // Vor der Buchung, damit dieselbe Speicherung beides ablegt: Fehlt der Vermerk in einer Datei, fehlt auch die Buchung.
    Netzstand n = offen->netz;
    n.checkins[a.urheber.toStdString()] = std::to_string(m_n.m_knoten->automat()->eigeneAmtszeit()) + "/" + std::to_string(a.auftragNr);
    emit m_n.netzstandGeaendert(n);
    emit m_n.checkinEmpfangen(b, a.urheberName); // bucht, speichert und verteilt
    // Nachmeldungen sofort: Nähme sich gleich danach jemand das Turnier, begänne er
    // ohne das Paar, und sein nächster Stand löschte es (trageCheckinEin legt keins an).
    if (std::any_of(b.eintraege.begin(), b.eintraege.end(), [](const Checkinbuchung::Eintrag &e) { return e.nachmeldung || e.ruecknahme; }))
        m_n.standJetztSenden();
}

void Hauptrechnerseite::fremderKopfteil(const netz::Aenderung &a)
{
    const QJsonObject teil = objektAus(a.nutzlast);
    m_n.protokolliere(QStringLiteral("%1 von „%2“ empfangen (Änderung %3, %4 Byte gepackt)")
                      .arg(a.bereich, a.urheberName)
                      .arg(a.nummer)
                      .arg(a.nutzlast.size()));
    const QString b = a.bereich.mid(5);
    QSet<int> vorher;
    if (const Veranstaltung *v = m_n.m_quelle ? m_n.m_quelle() : nullptr)
        for (const Turnier &t : v->turniere)
            vorher.insert(t.id);
    m_kopfVonAuftrag.insert(b, kopfAusschnitt(teil, b));
    // Vor dem Anwenden, damit dieselbe Speicherung Turnier und Vermerk ablegt (pruefeBestaetigteTurnierliste).
    if (b == kSperreTurniere) {
        const QJsonObject neu = teil.value(QStringLiteral("neu")).toObject();
        for (auto it = neu.begin(); it != neu.end(); ++it)
            if (!vorher.contains(it.key().toInt()))
                merkeNetzstand(it.key().toInt(), a.urheber, kurzsumme(it.value().toObject()));
    }
    emit m_n.kopfteilEmpfangen(b, teil, a.urheberName, a.urheber); // anwenden, speichern, Kopf verteilen
    // Gelöschte Turniere: ihre Sperren entfallen (sonst Geistersperre).
    if (const Veranstaltung *v = m_n.m_quelle ? m_n.m_quelle() : nullptr) {
        for (const Turnier &t : v->turniere)
            vorher.remove(t.id);
        for (int id : std::as_const(vorher))
            if (m_n.m_knoten->sperreVonHandLoesen(netz::turnierSperrbereich(id), true)
                == netz::Sperrverwaltung::Loesung::Geloest)
                m_n.protokolliere(QStringLiteral("Sperre des gelöschten Turniers %1 entfernt").arg(id));
    }
}

// Check-ins, die der Sperrinhaber beim Senden noch nicht kannte, nachtragen.
bool Hauptrechnerseite::trageOffeneCheckinsNach(Turnier &t, const QJsonArray &kennt)
{
        bool nachgetragen = false;
    if (auto offen = m_n.m_checkinOffen.find(t.id); offen != m_n.m_checkinOffen.end()) {
        offen->removeIf([&](const Checkinbuchung &b) { return kennt.contains(QString::fromStdString(b.kennung)); });
        for (const Checkinbuchung &b : std::as_const(*offen))
            nachgetragen = trageCheckinEin(t, b) || nachgetragen;
        if (offen->isEmpty())
            m_n.m_checkinOffen.erase(offen);
    }
    return nachgetragen;
}

void Hauptrechnerseite::meldeDoppelteNummer(int id)
{
    if (m_doppelteNummer.remove(id))
        if (const Veranstaltung *v = m_n.m_quelle ? m_n.m_quelle() : nullptr)
            for (const Turnier &x : v->turniere)
                if (x.id == id)
                    if (const QString text = QString::fromStdString(nummernkonfliktHinweis(*v, x)); !text.isEmpty()) {
                        m_n.protokolliere(QStringLiteral("HINWEIS Turnier %1: %2").arg(id).arg(text));
                        emit m_n.nummernkonflikt(id, text);
                    }
}

void Hauptrechnerseite::fremdesTurnier(int id, const netz::Aenderung &a)
{
    const QJsonObject huelle = objektAus(a.nutzlast);
    const QJsonObject teil = huelle.value(QStringLiteral("t")).toObject();
    auto t = turnierAus(teil);
    if (!t || t->id != id) {
        m_n.protokolliere(QStringLiteral("FEHLER Turnier-Änderung %1 von „%2“ nicht lesbar").arg(a.nummer).arg(a.urheberName));
        return;
    }
    m_verteilt.insert(teilSchluessel(id), kompakt(teil));
    merkeNetzstand(id, a.urheber, QStringLiteral("%1/%2").arg(kurzsumme(teil)).arg(a.auftragNr));
    const bool nachgetragen = trageOffeneCheckinsNach(*t, huelle.value(QStringLiteral("checkin")).toArray());
    m_n.protokolliere(QStringLiteral("Turnier %1 von „%2“ übernommen (Änderung %3, %4 Byte gepackt)")
                      .arg(id)
                      .arg(a.urheberName)
                      .arg(a.nummer)
                      .arg(a.nutzlast.size()));
    const QList<Starter> neu = starterAus(huelle.value(QStringLiteral("starter")).toArray());
    for (const Starter &x : neu)
        emit m_n.starterEmpfangen(x);
    emit m_n.turnierEmpfangen(*t, a.urheberName);
    const QList<Teameingabe> teams = teamsAus(huelle.value(QStringLiteral("starter")).toArray());
    if (const Veranstaltung *v = m_n.m_quelle ? m_n.m_quelle() : nullptr; v && !teams.isEmpty()) { // wie beim Check-in vor der Aufstellung selbst
        Netzstand n = v->netz;
        n.teams[a.urheber.toStdString()] = std::to_string(m_n.m_knoten->automat()->eigeneAmtszeit()) + "/" + std::to_string(a.auftragNr);
        emit m_n.netzstandGeaendert(n);
    }
    for (const Teameingabe &x : teams) // nach dem Turnier: Wer dort nicht mehr aufgestellt ist, lässt sich entfernen
        emit m_n.teamEmpfangen(x.team, x.aenderung);
    meldeDoppelteNummer(id);
    m_kopfErneut = !teams.isEmpty(); // auch unverändert: Erst daran sieht der Arbeitsplatz, ob seine Änderung am Team eingetragen ist
    if (!neu.isEmpty() || !teams.isEmpty())
        m_n.standJetztSenden(); // die anderen sollen das Turnier nicht ohne seinen Starter sehen
    // Darstellung des eigenen Modells gilt als verteilt (kein Echo) – außer mit
    // nachgetragenen Check-ins: Die gehen nach der Sperre hinaus.
    if (nachgetragen) {
        m_n.verdichtenWennNoetig();
        return;
    }
    if (const Veranstaltung *v = m_n.m_quelle ? m_n.m_quelle() : nullptr)
        for (const Turnier &x : v->turniere)
            if (x.id == id)
                m_verteilt.insert(teilSchluessel(id), kompakt(turnierTeil(x)));
    m_n.verdichtenWennNoetig();
}

void Hauptrechnerseite::uebernimm(const netz::Aenderung &a)
{
    if (a.urheber == m_n.m_e.rechnerKennung)
        return;
    if (istStartgeldBereich(a.bereich)) {
        fremdeZahlung(a);
        return;
    }
    if (istCheckinBereich(a.bereich)) {
        fremderCheckin(a);
        return;
    }
    if (istKopfAuftrag(a.bereich)) {
        fremderKopfteil(a);
        return;
    }
    const auto id = netz::turnierAusBereich(a.bereich);
    if (!id)
        return;
    fremdesTurnier(*id, a);
}

} // namespace tz
