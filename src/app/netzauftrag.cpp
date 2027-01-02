#include "netzauftrag.h"

#include "netzbetrieb.h" // Netzbetrieb::tr
#include "netzteile.h"

#include "daten/speicher.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/startnummern.h"

#include <algorithm>

namespace tz {

using namespace netzteile;

QStringList nachmeldungGesperrtBei(const Auftragsumfeld &u, const Checkinbuchung &b)
{
    QStringList l;
    const Veranstaltung *v = &u.dort;
    // Kombiniert: Eine Nachmeldung zum Partner steht im führenden Turnier.
    const auto ort = [v](int id) {
        const auto t = std::find_if(v->turniere.begin(), v->turniere.end(), [id](const Turnier &x) { return x.id == id; });
        const Turnier *f = t == v->turniere.end() ? nullptr : fuehrendesTurnier(*v, *t);
        return f ? f->id : id;
    };
    // Abgemeldet noch im Partner (ältere Datei): Die Meldung zieht mit um.
    const auto liegt = [&](int id) {
        return std::any_of(v->turniere.begin(), v->turniere.end(), [&](const Turnier &x) { return x.id == id && meldungVon(x, b.starterId); });
    };
    for (const netz::Sperre &s : u.sperren)
        for (const Checkinbuchung::Eintrag &e : b.eintraege)
            if ((s.turnier == ort(e.turnierId) || (s.turnier == e.turnierId && liegt(e.turnierId))) && s.inhaber != u.hauptrechner && (e.nachmeldung || e.ruecknahme))
                l << Netzbetrieb::tr("%1 wird an Rechner „%2“ bearbeitet").arg(sperrbereichName(*v, s.bereich), s.inhaberName);
    return l;
}

QString pruefeCheckinauftrag(const Auftragsumfeld &u, const netz::Auftrag &a)
{
    Checkinbuchung b;
    if (!checkinbuchungAusJson(objektAus(a.nutzlast), b))
        return Netzbetrieb::tr("Die Check-in-Buchung ist nicht lesbar.");
    if (const QStringList bei = nachmeldungGesperrtBei(u, b); !bei.isEmpty())
        return Netzbetrieb::tr("Nachmelden geht gerade nicht: %1. Bitte dort die Turnierseite verlassen, dann hier noch einmal speichern.")
            .arg(bei.join(QStringLiteral(", ")));
    Veranstaltung probe = u.dort;
    return QString::fromStdString(bucheCheckin(probe, b));
}

// Wovon ging ein Auftrag aus, der vor einem Neustart des Hauptrechners begonnen wurde? Das Protokoll zählt wieder ab 0, der
// erwartete Stand sagt dann nichts. Es zählt, ob der Absender vom heutigen Stand ausging (oder sein Auftrag schon angewendet
// ist, nur die Bestätigung fehlte).
enum class Ausgangsstand { Heutiger, NurEingecheckt, Veraltet };
static Ausgangsstand ausgangsstand(const Turnier &dort, const QJsonObject &huelle, const QJsonObject &teil)
{
    const QString heute = pruefsumme(turnierTeil(dort));
    if (heute == huelle.value(QStringLiteral("basis")).toString() || heute == pruefsumme(teil)
        || huelle.value(QStringLiteral("gestellt")).toArray().contains(heute))
        return Ausgangsstand::Heutiger;
    if (!huelle.contains(QStringLiteral("basisAnwesenheit")))
        return Ausgangsstand::Veraltet;
    // inzwischen nur eingecheckt: lässt sich zusammenführen wie ohne den Neustart
    const QString ohne = pruefsumme(ohneAnwesenheit(turnierTeil(dort)));
    return ohne == huelle.value(QStringLiteral("basisOhneAnwesenheit")).toString() || ohne == pruefsumme(ohneAnwesenheit(teil))
               ? Ausgangsstand::NurEingecheckt
               : Ausgangsstand::Veraltet;
}

// Am Arbeitsplatz nachgemeldet: Bei gemeinsamen Nummern kann sie ein anderer Rechner gleichzeitig vergeben haben, auch
// länger unbemerkt, wenn die Verbindung weg war. Dann hängt schon die Arbeit eines ganzen Turniers daran: übernehmen und
// die Turnierleitung eine der beiden Nummern ändern lassen. Im selben Turnier bleibt jede Nummer eindeutig.
static QString pruefeNachgemeldeteNummern(const Veranstaltung &v, const Turnier &dort, const Turnier &neu, QSet<int> &doppelteNummer)
{
    doppelteNummer.remove(neu.id);
    if (v.startnummernModus == StartnummernModus::JeTurnier)
        return {};
    for (const Meldung &m : neu.meldungen) {
        if (m.startnummer <= 0
            || std::any_of(dort.meldungen.begin(), dort.meldungen.end(), [&](const Meldung &y) { return y.starterId == m.starterId; }))
            continue;
        Veranstaltung probe = v;
        Turnier &y = probe.turniere[static_cast<size_t>(&dort - v.turniere.data())];
        y = neu;
        if (startnummerFrei(probe, y, m.startnummer, m.starterId))
            continue;
        if (std::any_of(neu.meldungen.begin(), neu.meldungen.end(), [&](const Meldung &o) { return o.startnummer == m.startnummer && o.starterId != m.starterId; }))
            return Netzbetrieb::tr("Die Startnummer %1 ist inzwischen anderweitig vergeben.").arg(m.startnummer);
        doppelteNummer.insert(neu.id);
    }
    return {};
}

QString pruefeTurnierauftrag(const Auftragsumfeld &u, int id, netz::Auftrag &a, Turnierpruefung &erg)
{
    const Veranstaltung &v = u.dort;
    const auto dort = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return t.id == id; });
    if (dort == v.turniere.end())
        return Netzbetrieb::tr("Das Turnier gibt es am Hauptrechner nicht (mehr).");
    const QJsonObject huelle = objektAus(a.nutzlast);
    const QJsonObject teil = huelle.value(QStringLiteral("t")).toObject();
    const auto t = turnierAus(teil);
    if (!t || t->id != id)
        return Netzbetrieb::tr("Die Turnier-Änderung ist nicht lesbar.");
    auto ausgang = Ausgangsstand::Heutiger;
    if (huelle.contains(QStringLiteral("amtszeit"))
        && huelle.value(QStringLiteral("amtszeit")).toString().toULongLong() != u.amtszeit) {
        ausgang = ausgangsstand(*dort, huelle, teil);
        if (ausgang == Ausgangsstand::Veraltet)
            return netz::anordnungText(netz::Anordnung::VersionVeraltet);
        a.erwarteterBereichsstand = -1; // gezählt im alten Protokoll
    }
    if (const QString grund = pruefeNachgemeldeteNummern(v, *dort, *t, erg.doppelteNummer); !grund.isEmpty())
        return grund;
    if (ausgang == Ausgangsstand::NurEingecheckt) { // Der Hauptrechner und der Absender tragen es in den neuen Stand ein.
        const auto nach = anwesenheitNachtragen(*dort, *t, huelle.value(QStringLiteral("basisAnwesenheit")).toObject(), true);
        if (!nach)
            return netz::anordnungText(netz::Anordnung::VersionVeraltet);
        erg.nachtragen = *nach;
    }
    return {};
}

static QString pruefeGeloeschte(const Auftragsumfeld &u, const netz::Auftrag &a, const QJsonObject &teil)
{
    QSet<int> bleibt;
    for (const QJsonValue &w : teil.value(QStringLiteral("turnierIds")).toArray())
        bleibt.insert(w.toInt());
    if (teil.contains(QStringLiteral("bekannt"))) { // dem Absender unbekannte Turniere bleiben
        QSet<int> bekannt;
        for (const QJsonValue &w : teil.value(QStringLiteral("bekannt")).toArray())
            bekannt.insert(w.toInt());
        for (const Turnier &t : u.dort.turniere)
            if (!bekannt.contains(t.id))
                bleibt.insert(t.id);
    }
    for (const Turnier &t : u.dort.turniere) {
        if (bleibt.contains(t.id))
            continue;
        if (!t.runden.empty() && !u.darfFuehren)
            return Netzbetrieb::tr("„%1“ hat schon Runden. Löschen darf es nur ein Rechner, der Turniere führen darf.").arg(QString::fromStdString(t.titel));
        for (const netz::Sperre &s : u.sperren)
            if (s.turnier == t.id && s.inhaber != a.urheber)
                return Netzbetrieb::tr("„%1“ wird gerade an Rechner „%2“ bearbeitet und kann nicht gelöscht werden.")
                    .arg(QString::fromStdString(t.titel), s.inhaberName);
    }
    return {};
}

QString pruefeKopfauftrag(const Auftragsumfeld &u, const netz::Auftrag &a)
{
    const QString b = a.bereich.mid(5);
    const QJsonObject teil = objektAus(a.nutzlast);
    QSet<int> gesperrt;
    for (const netz::Sperre &s : u.sperren)
        if (s.turnier > 0 && s.inhaber != a.urheber)
            gesperrt.insert(s.turnier);
    Veranstaltung probe = u.dort;
    QString fehler;
    const bool anwendbar = wendeKopfteilAn(probe, b, teil, gesperrt, &fehler);
    if (b == kSperreTurniere)
        if (const QString grund = pruefeGeloeschte(u, a, teil); !grund.isEmpty())
            return grund;
    return anwendbar ? QString() : fehler;
}

} // namespace tz
