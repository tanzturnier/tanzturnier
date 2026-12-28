#include "esvjson.h"

#include "kern/jmc.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>
#include <initializer_list>

namespace tz {

namespace {

using O = QJsonObject;

QString text(const QJsonValue &w)
{
    // Namen kommen aus fremder Hand in Listen und Ausdrucke: keine Steuerzeichen, keine Zeilenumbrüche.
    return w.isString() ? w.toString().simplified() : w.isDouble() ? QString::number(w.toDouble(), 'g', 15) : QString();
}
// Freitext darf Zeilen haben, aber keine anderen Steuerzeichen.
QString freitext(const QJsonValue &w)
{
    QString s = w.toString();
    for (QChar &c : s)
        if (c.unicode() < 0x20 && c != QLatin1Char('\n'))
            c = QLatin1Char(' ');
    return s.trimmed();
}
// Schlüssel der Wettbewerbs-, Turnier- und Lizenzarten: alter Name JMD wird JMC.
QString schluessel(const QJsonValue &w)
{
    return QString::fromStdString(jmcStattJmd(text(w).toStdString()));
}
QStringList texte(const QJsonValue &w)
{
    QStringList l;
    for (const auto &e : w.toArray())
        if (const QString t = text(e); !t.isEmpty())
            l << t;
    return l;
}
bool wahr(const QJsonValue &w)
{
    return w.isBool() ? w.toBool() : w.isDouble() ? w.toDouble() != 0 : w.toString().compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}
QDateTime zeit(const QJsonValue &w)
{
    return QDateTime::fromString(w.toString().trimmed(), Qt::ISODateWithMs);
}
// Erstes vorhandenes Feld; die Doku und das Schema nennen manche Felder verschieden.
QJsonValue eins(const O &o, std::initializer_list<const char *> namen)
{
    for (const char *n : namen)
        if (const auto it = o.constFind(QLatin1String(n)); it != o.constEnd() && !it->isNull())
            return *it;
    return {};
}

QJsonDocument dokument(const QByteArray &json, bool liste, bool *ok)
{
    const QJsonDocument d = QJsonDocument::fromJson(json);
    if (ok)
        *ok = liste ? d.isArray() : d.isObject();
    return d;
}
template <typename T, typename F>
QList<T> liste(const QJsonValue &w, F lies)
{
    QList<T> l;
    const QJsonArray a = w.toArray();
    l.reserve(a.size());
    for (const auto &e : a)
        if (e.isObject())
            l << lies(e.toObject());
    return l;
}

EsvVerein verein(const QJsonValue &w)
{
    const O o = w.toObject();
    EsvVerein v;
    v.id = esvZahl(o["id"]);
    v.name = text(o["name"]);
    // Im Ergebnis ist der LTV nur der Schlüssel, sonst ein Objekt.
    if (o["ltv"].isObject()) {
        v.ltv.id = esvZahl(o["ltv"].toObject()["id"]);
        v.ltv.name = text(o["ltv"].toObject()["name"]);
    } else {
        v.ltv.name = text(o["ltv"]);
    }
    v.telefon = text(o["kontaktTelefon"]);
    v.email = text(o["kontaktEmail"]);
    return v;
}

EsvLizenztraeger lizenztraeger(const O &o)
{
    EsvLizenztraeger l;
    l.id = text(o["id"]);
    l.wdsfMin = text(o["wdsfMin"]);
    l.lizenzNr = text(o["lizenzNr"]);
    l.titel = text(o["titel"]);
    l.vorname = text(o["vorname"]);
    l.nachname = text(eins(o, {"nachname", "nachame"})); // Doku schreibt „nachame“
    l.club = verein(o["club"]);
    l.staat = text(o["staat"]);
    for (const QJsonValue &x : o["lizenzen"].toArray())
        if (const QString s = schluessel(x); !s.isEmpty())
            l.lizenzen << s;
    return l;
}

EsvPerson person(const O &o)
{
    EsvPerson p;
    p.id = text(o["id"]);
    p.titel = text(o["titel"]);
    p.vorname = text(o["vorname"]);
    p.nachname = text(o["nachname"]);
    p.geschlecht = text(o["geschlecht"]).toLower();
    p.wdsfMin = text(o["wdsfMin"]);
    p.nationalitaet = text(o["nationalitaet"]);
    p.startaufstellung = wahr(o["startaufstellung"]);
    return p;
}

EsvTurnier turnier(const O &o)
{
    EsvTurnier t;
    t.id = esvZahl(o["id"]);
    t.von = zeit(o["datumVon"]);
    t.bis = zeit(o["datumBis"]);
    t.startzeit = text(o["startzeitPlan"]);
    t.startzeitKorrigiert = text(o["startzeitPlanKorrigiert"]);
    t.titel = text(o["titel"]);
    t.veranstalter = verein(o["veranstalter"]);
    t.ausrichter = verein(o["ausrichter"]);
    t.flaeche = text(eins(o, {"flaechenId", "flaechenID"}));
    t.wettbewerbsart = schluessel(o["wettbewerbsart"]);
    t.turnierform = text(o["turnierform"]);
    t.startgruppe = text(o["startgruppe"]);
    t.startklasseLiga = text(o["startklasseLiga"]);
    t.turnierart = schluessel(o["turnierart"]);
    t.zulassung = texte(o["zulassung"]);
    t.wanderpokal = wahr(o["wanderpokal"]);
    t.turnierrang = esvZahl(o["turnierrang"]);
    t.aufstiegsturnier = wahr(o["aufstiegsturnier"]);
    t.ranglistenId = text(eins(o, {"ranglistenId", "ranglistenID"}));
    t.wdsfTurnierId = esvZahl(o["wdsfTurnierId"]);
    t.startgebuehr = text(o["startgebuehr"]);
    t.bemerkungen = freitext(eins(o, {"bemerkungen", "bemerkung"}));
    t.wertungsrichter = texte(o["wertungsrichter"]);
    t.turnierleiter = text(o["turnierleiter"]);
    t.beisitzer = text(o["beisitzer"]);
    t.chairman = text(o["chairman"]);
    return t;
}

EsvStartbuch startbuch(const O &o)
{
    EsvStartbuch b;
    b.wettbewerbsart = schluessel(o["wettbewerbsart"]);
    b.turnierart = schluessel(o["turnierart"]);
    b.startgruppe = text(o["startgruppe"]);
    b.startliga = text(o["startliga"]);
    b.startklasse = text(o["startklasse"]);
    b.naechsteStartklasse = text(eins(o, {"naechsteStartklasse", "zielStartklasse"}));
    b.punkteIst = esvZahl(o["punkte"].toObject()["ist"], -1);
    b.punkteZiel = esvZahl(o["punkte"].toObject()["ziel"], -1);
    b.platzierungenIst = esvZahl(o["platzierungen"].toObject()["ist"], -1);
    b.platzierungenZiel = esvZahl(o["platzierungen"].toObject()["ziel"], -1);
    b.minPunkte = esvZahl(o["regeln"].toObject()["minPunkte"], -1);
    b.platzierungBis = esvZahl(o["regeln"].toObject()["platzierungBis"], -1);
    b.laufzettel = wahr(o["flags"].toObject()["laufzettel"]);
    b.verwarnungSchrittbegrenzung = wahr(o["flags"].toObject()["verwarnungSchrittbegrenzung"]);
    return b;
}

EsvStarter starter(const O &o)
{
    EsvStarter s;
    s.id = esvZahl(o["id"]);
    if (const O t = o["team"].toObject(); !t.isEmpty()) {
        s.team = true;
        s.teamName = text(t["name"]);
        s.kapitaen = text(t["kapitaen"]);
        s.trainer = text(t["trainer"]);
        s.musikTitel = text(t["musikTitel"]);
        if (t.contains("aufstellungVersion"))
            s.aufstellungVersion = esvZahl(t["aufstellungVersion"]);
    }
    s.personen = liste<EsvPerson>(o["personen"], person);
    s.club = verein(o["club"]);
    s.staat = text(o["staat"]);
    s.meldungen = liste<EsvMeldung>(eins(o, {"meldungen", "startmeldungen"}), [](const O &m) {
        EsvMeldung e;
        e.turnierId = esvZahl(eins(m, {"turnierId", "turnierID", "id"}));
        e.meldung = m["meldung"].isNull() || wahr(m["meldung"]);
        e.bestaetigt = zeit(m["bestaetigt"]);
        e.startNr = esvZahl(m["startNr"]);
        e.startsperre = wahr(eins(m, {"startsperre", "startersperre"})); // das Beispiel im Schema schreibt „startersperre“
        return e;
    });
    s.startbuch = liste<EsvStartbuch>(o["startbuch"], startbuch);
    if (const O a = o["aufstellung"].toObject(); !a.isEmpty()) {
        s.aufstellungMin = esvZahl(a["min"], -1);
        s.aufstellungMax = esvZahl(a["max"], -1);
        s.aufstellungAusland = esvZahl(a["ausland"], -1);
    }
    return s;
}

} // namespace

int esvZahl(const QJsonValue &w, int ohne)
{
    bool ok = false;
    const double d = w.isString() ? w.toString().trimmed().toDouble(&ok) : w.toDouble();
    if (!(w.isDouble() || ok) || !std::isfinite(d) || std::fabs(d) > 2.0e9)
        return ohne;
    return static_cast<int>(d);
}

double esvKommazahl(const QJsonValue &w)
{
    const double d = w.isString() ? w.toString().trimmed().replace(QLatin1Char(','), QLatin1Char('.')).toDouble() : w.toDouble();
    return std::isfinite(d) ? d : 0;
}

QDate esvDatum(const QJsonValue &w)
{
    return QDate::fromString(w.toString().trimmed().left(10), Qt::ISODate);
}

EsvAntwort liesEsvAntwort(const QByteArray &json)
{
    const O o = QJsonDocument::fromJson(json).object();
    return {esvZahl(o["code"]), text(o["fehler"]), freitext(o["detail"].isString() ? o["detail"] : QJsonValue(text(o["detail"])))};
}

QList<EsvVeranstaltungKurz> liesEsvVeranstaltungen(const QByteArray &json, bool *ok)
{
    return liste<EsvVeranstaltungKurz>(dokument(json, true, ok).array(), [](const O &o) {
        return EsvVeranstaltungKurz{esvZahl(o["id"]), esvDatum(o["datumVon"]), esvDatum(o["datumBis"]), text(o["ort"]), text(o["titel"])};
    });
}

EsvVeranstaltung liesEsvVeranstaltung(const QByteArray &json, bool *ok)
{
    const O o = dokument(json, false, ok).object();
    EsvVeranstaltung v;
    v.id = esvZahl(o["id"]);
    v.von = esvDatum(o["datumVon"]);
    v.bis = esvDatum(o["datumBis"]);
    const O s = o["turnierstaette"].toObject();
    v.staetteName = text(s["name"]);
    v.staetteAnschrift = text(s["anschrift"]);
    v.staettePlz = text(s["plz"]);
    v.staetteOrt = text(s["ort"]);
    v.veranstalter = verein(o["veranstalter"]);
    v.ausrichter = verein(o["ausrichter"]);
    v.titel = text(o["titel"]);
    v.bemerkung = freitext(eins(o, {"bemerkung", "bemerkungen"}));
    v.wertungsrichter = liste<EsvLizenztraeger>(o["wertungsrichter"], lizenztraeger);
    v.funktionaere = liste<EsvLizenztraeger>(o["funktionaere"], lizenztraeger);
    v.flaechen = liste<EsvFlaeche>(o["flaechen"], [](const O &f) {
        return EsvFlaeche{text(f["id"]), text(f["typ"]), esvKommazahl(f["laenge"]), esvKommazahl(f["breite"])};
    });
    v.turniere = liste<EsvTurnier>(o["turniere"], turnier);
    return v;
}

EsvStartliste liesEsvStartliste(const QByteArray &json, bool *ok)
{
    const O o = dokument(json, false, ok).object();
    EsvStartliste l;
    l.status = esvZahl(o["status"], -1);
    for (const auto &e : o["nachmeldungen"].toArray())
        if (const int id = esvZahl(e); id > 0)
            l.nachmeldungen << id;
    for (const auto &e : o["digitaleStartaufstellung"].toArray())
        if (const int id = esvZahl(e); id > 0)
            l.digitaleStartaufstellung << id;
    l.starter = liste<EsvStarter>(o["starter"], starter);
    return l;
}

EsvStartaufstellung liesEsvStartaufstellung(const QByteArray &json, bool *ok)
{
    bool lesbar = false;
    const O o = dokument(json, false, &lesbar).object();
    EsvStartaufstellung a;
    a.turnier = esvZahl(o["turnier"]);
    a.mannschaft = esvZahl(o["mannschaft"]);
    a.startkarte = esvZahl(o["startkarte"]);
    a.version = esvZahl(o["version"]);
    a.erstelltAm = zeit(o["erstelltAm"]);
    a.gelesenAm = zeit(o["gelesenAm"]);
    a.einsatz = liste<EsvPerson>(o["einsatz"], person);
    a.ersatz = liste<EsvPerson>(o["ersatz"], person);
    if (ok) // eine Aufstellung darf nicht versehentlich leer ausfallen
        *ok = lesbar && a.version > 0 && o["einsatz"].isArray();
    return a;
}

QList<EsvRangliste> liesEsvRanglisten(const QByteArray &json, bool *ok)
{
    return liste<EsvRangliste>(dokument(json, true, ok).array(), [](const O &o) {
        EsvRangliste r;
        r.id = text(o["id"]);
        r.stand = esvDatum(o["stand"]);
        r.starter = liste<EsvRanglistenplatz>(o["starter"], [](const O &s) {
            EsvRanglistenplatz p;
            p.starter = esvZahl(s["id"]);
            p.rang = esvZahl(s["rang"].toObject()["rl"]);
            p.rangDm = esvZahl(s["rang"].toObject()["dm"]);
            p.personen = liste<EsvPerson>(s["personen"], person);
            p.club = verein(s["club"]);
            p.punkte = esvKommazahl(s["punkte"]);
            p.anzahlTurniere = esvZahl(s["anzahlTurniere"]);
            return p;
        });
        return r;
    });
}

EsvLizenztraeger liesEsvFunktionaer(const QByteArray &json, bool *ok)
{
    return lizenztraeger(dokument(json, false, ok).object());
}

QList<EsvLizenztraeger> liesEsvFunktionaere(const QByteArray &json, bool *ok)
{
    return liste<EsvLizenztraeger>(dokument(json, true, ok).array(), lizenztraeger);
}

QList<EsvAufstiegstabellen> liesEsvAufstiegstabellen(const QByteArray &json, bool *ok)
{
    return liste<EsvAufstiegstabellen>(dokument(json, true, ok).array(), [](const O &o) {
        EsvAufstiegstabellen a;
        a.ltv = texte(o["ltv"]);
        a.minPunkte = esvZahl(o["minPunkte"]);
        a.tabellen = liste<EsvAufstiegstabelle>(o["tabellen"], [](const O &t) {
            EsvAufstiegstabelle e;
            e.startgruppen = texte(t["startgruppen"]);
            e.turnierart = schluessel(t["turnierart"]);
            e.kriterien = liste<EsvAufstiegskriterium>(t["kriterien"], [](const O &k) {
                return EsvAufstiegskriterium{text(k["klasse"]),    text(k["zielklasse"]), esvZahl(k["punkte"]),
                                             esvZahl(k["plaetze"]), esvZahl(k["bisPlatz"]), wahr(k["doppelstart"])};
            });
            return e;
        });
        return a;
    });
}

} // namespace tz
