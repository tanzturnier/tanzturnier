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

namespace {

bool istKennungEinesWertungsrichters(const Veranstaltung &v, const QString &text)
{
    const auto gleich = [&](const std::string &id) { return !id.empty() && q(id).compare(text, Qt::CaseInsensitive) == 0; };
    return std::any_of(v.wertungsrichter.begin(), v.wertungsrichter.end(), [&](const Wertungsrichter &w) { return gleich(w.verbandsId) || gleich(w.wdsfId); });
}

// Nicht gesperrte Starter mit Meldungen am Tag, auf die der Text passt.
std::vector<int> treffer(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e, const QString &text)
{
    bool nummer = false;
    const int nr = text.toInt(&nummer);
    const QStringList namen = woerter(text);
    const auto passt = [&](const Starter &s, const auto &zeilen) {
        if (kennungPasst(s, text))
            return true;
        if (e.nurKennung)
            return false;
        if (nummer)
            return nr > 0 && std::any_of(zeilen.begin(), zeilen.end(), [nr](const Checkinzeile &z) { return z.startnummer == nr; });
        return !namen.isEmpty() && namePasst(s, namen);
    };
    std::vector<int> ids;
    for (const Starter &s : v.starter) {
        if (s.gesperrt)
            continue;
        const auto zeilen = meldungenZumCheckin(v, {tag, -1}, s.id);
        if (!zeilen.empty() && passt(s, zeilen))
            ids.push_back(s.id);
    }
    return ids;
}

QJsonObject suchantwort(const char *art)
{
    return QJsonObject{{"art", QLatin1String(art)}};
}

} // namespace

QJsonObject terminalSuche(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e, const QString &eingabe)
{
    const auto paar = [&](int id) {
        const QJsonObject p = terminalPaar(v, tag, e, id);
        if (p.isEmpty())
            return suchantwort("keine");
        QJsonObject o = suchantwort("paar");
        o["paar"] = p;
        return o;
    };
    const QString text = eingabe.left(100).simplified();
    if (text.isEmpty())
        return suchantwort("leer");
    if (const Checkincode c = leseCheckincode(text.toStdString()); c.art) {
        // Ohne Zusatz ist der Code nur eine laufende Nummer: So viel wert wie die Startnummer.
        const Codepruefung p = pruefeCheckincode(v, c);
        if (p == Codepruefung::Falsch || (p == Codepruefung::OhneZusatz && e.nurKennung))
            return suchantwort("altcode");
        return c.art == 'W' ? suchantwort("wertungsrichter") : paar(c.id);
    }
    if (istKennungEinesWertungsrichters(v, text))
        return suchantwort("wertungsrichter");

    const std::vector<int> ids = treffer(v, tag, e, text);
    if (ids.empty())
        return suchantwort("keine");
    if (ids.size() == 1)
        return paar(ids.front());
    if (ids.size() > static_cast<std::size_t>(kTerminalTreffer))
        return suchantwort("viele");
    QJsonArray auswahl;
    for (int id : ids) {
        const Starter *s = findeStarter(v, id);
        auswahl.append(QJsonObject{{"id", id}, {"name", q(anzeigename(*s))}, {"verein", q(s->verein.name)}});
    }
    QJsonObject o = suchantwort("auswahl");
    o["treffer"] = auswahl;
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
