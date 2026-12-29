#include "checkinterminal.h"

#include "kern/startgeld.h"
#include "kern/stammdaten.h"
#include "server/monitorfolge.h"

#include <QJsonArray>
#include <QRegularExpression>
#include <QStringList>
#include <QUuid>

#include <algorithm>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

// Für den Vergleich: klein, ohne Akzente; „Müller“, „Mueller“ und „Muller“ gleich.
QStringList woerter(const QString &text)
{
    QString s = text.toCaseFolded().replace(u'ß', QStringLiteral("ss")).normalized(QString::NormalizationForm_D);
    s.remove(QRegularExpression(QStringLiteral("\\p{Mn}")));
    s.replace(QChar(0x0142), u'l').replace(QChar(0x00f8), u'o');
    for (const char *umlaut : {"ae", "oe", "ue"})
        s.replace(QLatin1String(umlaut), QString(QLatin1Char(umlaut[0])));
    static const QRegularExpression trenner(QStringLiteral("[^\\p{L}\\p{N}]+"));
    return s.split(trenner, Qt::SkipEmptyParts);
}

// Jedes eingegebene Wort beginnt ein Wort des Namens, mindestens eines davon
// den Nachnamen oder Teamnamen (ab drei Buchstaben oder ganz).
bool namePasst(const Starter &s, const QStringList &eingabe)
{
    const QStringList nach = woerter(q(s.partner.nachname + " " + s.partnerin.nachname + " " + s.teamname));
    const QStringList vor = woerter(q(s.partner.vorname + " " + s.partnerin.vorname));
    bool nachname = false;
    for (const QString &e : eingabe) {
        const auto beginnt = [&](const QString &w) { return w.startsWith(e); };
        const bool inNach = std::any_of(nach.begin(), nach.end(), [&](const QString &w) { return w == e || (e.size() >= 3 && w.startsWith(e)); });
        nachname = nachname || inNach;
        if (!inNach && !std::any_of(vor.begin(), vor.end(), beginnt) && !std::any_of(nach.begin(), nach.end(), beginnt))
            return false;
    }
    return nachname;
}

bool kennungPasst(const Starter &s, const QString &e)
{
    for (const std::string *id : {&s.partner.dtvId, &s.partner.wdsfId, &s.partnerin.dtvId, &s.partnerin.wdsfId, &s.paarId, &s.wdsfKennung})
        if (!id->empty() && q(*id).trimmed().compare(e, Qt::CaseInsensitive) == 0)
            return true;
    return false;
}

const char *hindernis(const Turnier &t, const Meldung &m, bool startgeldOffen, const Terminaleinstellung &e)
{
    if (m.anwesenheit != Anwesenheit::Offen)
        return "abwesend";
    if (!t.runden.empty() || turnierAbgeschlossen(t))
        return "begonnen";
    return startgeldOffen && !e.trotzStartgeld ? "startgeld" : nullptr;
}

} // namespace

QJsonObject terminalPaar(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e, int starterId)
{
    const Starter *s = findeStarter(v, starterId);
    const auto zeilen = meldungenZumCheckin(v, {tag, -1}, starterId);
    if (!s || s->gesperrt || zeilen.empty()) // steht im Foyer: Gesperrte schickt es zum Check-in
        return {};
    const bool offen = startgeldDesStarters(v, starterId).offen > 0;
    QJsonArray turniere;
    for (const Checkinzeile &z : zeilen) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(z.turnier)];
        QJsonObject o{{"id", t.id}, {"turnier", q(turnierTitel(t))}, {"uhrzeit", q(t.uhrzeit)}, {"startnummer", z.startnummer}};
        if (z.anwesenheit == Anwesenheit::Anwesend) {
            o["lage"] = "da";
            o["um"] = q(uhrzeitAus(z.eingechecktUm));
        } else if (const char *warum = hindernis(t, *meldungVon(t, starterId), offen, e)) {
            o["lage"] = "schalter";
            o["warum"] = warum;
        } else {
            o["lage"] = "offen";
        }
        turniere.append(o);
    }
    return {{"id", s->id}, {"name", q(anzeigename(*s))}, {"verein", q(s->verein.name)}, {"startgeldOffen", offen}, {"turniere", turniere}};
}

QJsonObject terminalSuche(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e, const QString &eingabe)
{
    const auto antwort = [](const char *art) { return QJsonObject{{"art", QLatin1String(art)}}; };
    const auto paar = [&](int id) {
        const QJsonObject p = terminalPaar(v, tag, e, id);
        if (p.isEmpty())
            return antwort("keine");
        QJsonObject o = antwort("paar");
        o["paar"] = p;
        return o;
    };
    const QString text = eingabe.left(100).simplified();
    if (text.isEmpty())
        return antwort("leer");
    if (const Checkincode c = leseCheckincode(text.toStdString()); c.art) {
        // Ohne Zusatz ist der Code nur eine laufende Nummer: So viel wert wie die Startnummer.
        const Codepruefung p = pruefeCheckincode(v, c);
        if (p == Codepruefung::Falsch || (p == Codepruefung::OhneZusatz && e.nurKennung))
            return antwort("altcode");
        return c.art == 'W' ? antwort("wertungsrichter") : paar(c.id);
    }
    for (const Wertungsrichter &w : v.wertungsrichter)
        if ((!w.verbandsId.empty() && q(w.verbandsId).compare(text, Qt::CaseInsensitive) == 0)
            || (!w.wdsfId.empty() && q(w.wdsfId).compare(text, Qt::CaseInsensitive) == 0))
            return antwort("wertungsrichter");

    bool nummer = false;
    const int nr = text.toInt(&nummer);
    const QStringList namen = woerter(text);
    std::vector<int> ids;
    for (const Starter &s : v.starter) {
        if (s.gesperrt)
            continue;
        const auto zeilen = meldungenZumCheckin(v, {tag, -1}, s.id);
        if (zeilen.empty())
            continue;
        bool passt = kennungPasst(s, text);
        if (!passt && !e.nurKennung)
            passt = nummer ? nr > 0 && std::any_of(zeilen.begin(), zeilen.end(), [nr](const Checkinzeile &z) { return z.startnummer == nr; })
                           : !namen.isEmpty() && namePasst(s, namen);
        if (passt)
            ids.push_back(s.id);
    }
    if (ids.empty())
        return antwort("keine");
    if (ids.size() == 1)
        return paar(ids.front());
    if (ids.size() > static_cast<std::size_t>(kTerminalTreffer))
        return antwort("viele");
    QJsonArray treffer;
    for (int id : ids) {
        const Starter *s = findeStarter(v, id);
        treffer.append(QJsonObject{{"id", id}, {"name", q(anzeigename(*s))}, {"verein", q(s->verein.name)}});
    }
    QJsonObject o = antwort("auswahl");
    o["treffer"] = treffer;
    return o;
}

std::optional<Checkinbuchung> terminalBuchung(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e,
                                              int starterId, const std::vector<int> &turnierIds, const std::string &jetzt)
{
    Checkinbuchung b;
    b.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    b.zeitpunkt = jetzt;
    b.starterId = starterId;
    const QJsonArray turniere = terminalPaar(v, tag, e, starterId)["turniere"].toArray();
    for (const QJsonValue &t : turniere)
        if (const int id = t["id"].toInt(); t["lage"].toString() == QLatin1String("offen")
                                            && std::find(turnierIds.begin(), turnierIds.end(), id) != turnierIds.end())
            b.eintraege.push_back({id, Anwesenheit::Offen, Anwesenheit::Anwesend, false, Sonderstart::Keine});
    if (b.eintraege.empty())
        return std::nullopt;
    return b;
}

} // namespace tz
