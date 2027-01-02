#include "wdsfattrappe.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace tz {

namespace {

using Status = HttpStatus;

HttpAntwort meldung(Status s, int nummer, const QString &text)
{
    HttpAntwort a(QJsonObject{{"code", static_cast<int>(s)}, {"messageId", nummer}, {"message", text}}, s);
    a.setzeKopf("Content-Type", "application/vnd.worlddancesport.status+json");
    return a;
}
QByteArray json(const QJsonArray &a) { return QJsonDocument(a).toJson(QJsonDocument::Compact); }
QByteArray json(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }

QJsonObject wettbewerb(int id, bool ganz)
{
    QJsonObject o{{"id", id},
                  {"name", QStringLiteral("Open Musterstadt %1").arg(id)},
                  {"discipline", id % 2 ? "Latin" : "Standard"},
                  {"age", "Adult"},
                  {"division", "General"},
                  {"status", "Registering"},
                  {"country", "GER"},
                  {"location", "Musterstadt"},
                  {"date", "2027-03-13"},
                  {"coefficient", "1.25"}, // die API schreibt Zahlen auch als Text
                  {"lastmodifiedDate", "2027-01-02T03:04:05"}};
    if (ganz) {
        o["type"] = "WORLD OPEN NS";
        o["eventId"] = 77;
        o["groupId"] = 5;
    } else {
        o["competitionType"] = "International Open";
    }
    return o;
}

QJsonObject offizieller(int id, bool ganz)
{
    const int n = id - 9000;
    const bool chair = n == 0;
    QJsonObject o{{"id", id}, {"country", n % 2 ? "GER" : "AUT"}};
    const QString name = QStringLiteral("Wertung %1").arg(QChar('A' + n));
    if (!ganz) {
        o["name"] = name + (chair ? QStringLiteral(" (Chairman)") : QStringLiteral(" (Adjudicator)"));
        return o;
    }
    o["name"] = name;
    o["task"] = chair ? "Chairman" : "Adjudicator";
    o["letter"] = chair ? QJsonValue() : QJsonValue(QString(QChar('A' + n - 1)));
    o["min"] = 10090000 + n;
    o["competitionId"] = 4711;
    return o;
}

QJsonObject teilnehmerGanz(int id)
{
    const auto marke = [](int wr, bool gesetzt) { return QJsonObject{{"kind", "mark"}, {"adjudicator", wr}, {"set", gesetzt}}; };
    const auto platz = [](int wr, int p) { return QJsonObject{{"kind", "final"}, {"adjudicator", wr}, {"rank", p}}; };
    const auto punkte = [](int wr) {
        return QJsonObject{{"kind", "onScaleSkating"}, {"adjudicator", wr}, {"tq", 8.5}, {"mm", "9.25"}, {"ps", 8}, {"cp", 9},
                           {"reduction", 0}, {"set", false}};
    };
    if (id == 502) // zweites Paar der Startliste, ohne Wertungen
        return {{"id", id}, {"number", 0}, {"status", "Registered"}, {"name", "Probe, Paul - Test, Tina"}, {"country", "Austria"},
                {"coupleId", "rls-2"}, {"competitionId", 4711},
                {"athletes", QJsonArray{QJsonObject{{"name", "Paul"}, {"surname", "Probe"}, {"min", 10000003}, {"country", "Austria"}},
                                        QJsonObject{{"name", "Tina"}, {"surname", "Test"}, {"min", 10000004}, {"country", "Austria"}}}}};
    return {{"id", id},
            {"number", 12},
            {"status", "Present"},
            {"name", "Muster, Max - Beispiel, Erika"},
            {"country", "GER"},
            {"coupleId", "rls-1234"},
            {"nationalreference", "DE-42"},
            {"competitionId", 4711},
            {"basepoints", 312.5},
            {"rank", "3"},
            {"coach", "Yes"},
            {"performanceName", QJsonValue()},
            {"athletes", QJsonArray{QJsonObject{{"name", "Max"}, {"surname", "Muster"}, {"min", 10000001}, {"country", "GER"}, {"yearOfBirth", 1999}},
                                    QJsonObject{{"name", "Erika"}, {"surname", "Beispiel"}, {"min", "10000002"}, {"country", "GER"}, {"yearOfBirth", 0}}}},
            {"coaches", QJsonArray{QJsonObject{{"min", 10000050}, {"name", "Toni"}, {"surname", "Trainer"}, {"discipline", "Latin"}, {"blocked", true}}}},
            {"rounds",
             QJsonArray{QJsonObject{{"name", "1"}, {"recalls", 24}, {"marksRequested", QJsonValue()},
                                    {"dances", QJsonArray{QJsonObject{{"name", "SAMBA"}, {"isGroupDance", false},
                                                                      {"scores", QJsonArray{marke(9001, false), marke(9002, true)}}}}}},
                        QJsonObject{{"name", "F"}, {"maxDeviation", 1.5},
                                    {"dances", QJsonArray{QJsonObject{{"name", "SAMBA"}, {"isGroupDance", true},
                                                                      {"scores", QJsonArray{platz(9001, 3), platz(9002, 2), punkte(9003)}}}}}}}}};
}

HttpAntwort nein(int nummer, const char *text) { return meldung(Status::Conflict, nummer, QString::fromLatin1(text)); }

QJsonObject mit(QJsonObject o, const QJsonObject &angaben)
{
    for (auto e = angaben.begin(); e != angaben.end(); ++e)
        o[e.key()] = e.value();
    return o;
}

} // namespace

HttpAntwort WdsfAttrappe::antwort(const QByteArray &typ, const QByteArray &inhalt) const
{
    if (listen.contains(typ))
        return HttpAntwort("application/vnd.worlddancesport." + typ + "+json", json(listen.value(typ)));
    if (!wettbewerbsangaben.isEmpty() && (typ == "competition" || typ == "competitions")) {
        const QJsonDocument d = QJsonDocument::fromJson(inhalt);
        QJsonArray l;
        for (const QJsonValue &w : d.array())
            l << mit(w.toObject(), wettbewerbsangaben);
        return HttpAntwort("application/vnd.worlddancesport." + typ + "+json", d.isArray() ? json(l) : json(mit(d.object(), wettbewerbsangaben)));
    }
    return HttpAntwort("application/vnd.worlddancesport." + typ + "+json", inhalt);
}

std::optional<HttpAntwort> WdsfAttrappe::vorab(const QString &pfad, const HttpAnfrage &a)
{
    QString zeile = pfad;
    if (const QString q = a.query().toString(QUrl::FullyDecoded); !q.isEmpty())
        zeile += QLatin1Char('?') + q;
    anfragen << zeile;
    if (a.value("Accept") != "application/json")
        ++ohneAccept;
    if (a.value("X-WDSF-API-Key") != m_token)
        return HttpAntwort(Status::Unauthorized); // die WDSF antwortet hier ohne Inhalt
    if (antworte429 > 0) {
        --antworte429;
        HttpAntwort r = meldung(Status::TooManyRequests, 10100, QStringLiteral("Too many requests. Reduce the request rate and retry."));
        r.setzeKopf("Retry-After", QByteArray::number(retryAfter));
        return r;
    }
    if (leiteWeiter) {
        HttpAntwort r(Status::TemporaryRedirect);
        r.setzeKopf("Location", "/api/2/fremd");
        return r;
    }
    if (antworteMit >= 500)
        return meldung(static_cast<Status>(antworteMit), 10001, QStringLiteral("An unexpected error occurred."));
    if (antworteMit > 0)
        return meldung(static_cast<Status>(antworteMit), 100, QStringLiteral("Not allowed."));
    return std::nullopt;
}

WdsfAttrappe::WdsfAttrappe(const QByteArray &token) : m_token(token)
{
    get(QStringLiteral("/fremd"), [this] {
        ++fremd;
        return HttpAntwort("application/json", "[]");
    });
    stammdatenrouten();
    veranstaltungsrouten();
    teilnehmerrouten();
    offiziellenrouten();
    personenrouten();
    paarrouten();
    teamrouten();
    schreibrouten();
}

void WdsfAttrappe::stammdatenrouten()
{
    get(QStringLiteral("/country"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/country"), a))
            return *v;
        return antwort("countries", json(QJsonArray{QJsonObject{{"name", "AUT"}, {"iso2Code", "AT"}, {"isActiveNMB", true}},
                                                    QJsonObject{{"name", "GER"}, {"iso2Code", "DE"}, {"isActiveNMB", true}},
                                                    QJsonObject{{"name", "XYZ"}, {"iso2Code", "XY"}, {"isActiveNMB", false}}}));
    });
    get(QStringLiteral("/age"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/age"), a))
            return *v;
        return antwort("ages", json(QJsonArray{QJsonObject{{"name", "Youth"}, {"fromAge", 16}, {"toAge", "18"},
                                                           {"minBirthdate", "2009-01-01T00:00:00"}, {"maxBirthdate", "2011-12-31T00:00:00"},
                                                           {"allowedToDanceIn", QJsonArray{"Adult", "Under 21"}}, {"divisions", QJsonArray{"General"}},
                                                           {"isPerson", true}, {"isCouple", true}, {"isTeam", false}, {"isCompetition", true}}}));
    });
    get(QStringLiteral("/age/CheckForCompetition/<arg>/<arg>"), [this](const QString &min, const QString &wettbewerbe, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/age/CheckForCompetition/%1/%2").arg(min, wettbewerbe), a))
            return *v;
        QJsonArray l;
        for (const QString &w : wettbewerbe.split(QLatin1Char(',')))
            l << QJsonObject{{"competitionId", w.toInt()}, {"permitted", w.toInt() % 2 == 1},
                             {"reason", w.toInt() % 2 ? "" : "The couple is too young for this competition."}};
        return antwort("age.verifications", json(l));
    });
}


QJsonObject WdsfAttrappe::gruppe() const
{
    return mit({{"id", 5}, {"location", "Musterstadt"}, {"country", "Germany"}, {"startDate", "2027-03-13"}, {"endDate", "2027-03-14"}}, gruppenangaben);
}

void WdsfAttrappe::veranstaltungsrouten()
{
    get(QStringLiteral("/group"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/group"), a))
            return *v;
        const QString ort = a.query().queryItemValue("Location", QUrl::FullyDecoded);
        return antwort("groups", json(ort.isEmpty() || ort == gruppe()["location"].toString() ? QJsonArray{gruppe()} : QJsonArray{}));
    });
    get(QStringLiteral("/group/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/group/%1").arg(id), a))
            return *v;
        QJsonObject g = gruppe();
        g["id"] = id;
        QJsonArray l;
        for (int w : wettbewerbeDerGruppe.keys())
            l << QJsonObject{{"id", w}};
        g["competitions"] = l.isEmpty() ? QJsonArray{QJsonObject{{"id", 1000}}, QJsonObject{{"id", "1001"}}} : l;
        return antwort("group", json(g));
    });

    get(QStringLiteral("/competition"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/competition"), a))
            return *v;
        return wettbewerbsliste(a.query());
    });
    get(QStringLiteral("/competition/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/competition/%1").arg(id), a))
            return *v;
        if (wettbewerbsstatus.contains(id)) {
            QJsonObject w = mit(wettbewerb(id, true), wettbewerbeDerGruppe.value(id));
            w["status"] = wettbewerbsstatus.value(id);
            return antwort("competition", json(w));
        }
        if (id < 1000)
            return meldung(Status::NotFound, 3000, QStringLiteral("Competition not found."));
        return antwort("competition", json(wettbewerb(id, true)));
    });
}

// /competition ohne Kennung: seitenweise, außer die Wettbewerbe sind vorgegeben.
HttpAntwort WdsfAttrappe::wettbewerbsliste(const QUrlQuery &q) const
{
    if (!wettbewerbeDerGruppe.isEmpty()) {
        QJsonArray l;
        for (auto w = wettbewerbeDerGruppe.cbegin(); w != wettbewerbeDerGruppe.cend(); ++w)
            l << mit(wettbewerb(w.key(), false), w.value());
        return antwort("competitions", json(l));
    }
    bool ok1 = true, ok2 = true;
    int seite = q.hasQueryItem("Page") ? q.queryItemValue("Page").toInt(&ok1) : (seiten == Seiten::AbNull ? 0 : 1);
    const int verlangt = q.hasQueryItem("PageSize") ? q.queryItemValue("PageSize").toInt(&ok2) : 50;
    const HttpAntwort ungueltig = meldung(Status::BadRequest, 8, QStringLiteral("The pagination values are invalid."));
    if (!ok1 || !ok2 || seite < 0 || verlangt < 1)
        return ungueltig;
    if (seiten != Seiten::AbNull) {
        if (seite == 0 && seiten == Seiten::AbEinsNullAbgelehnt)
            return ungueltig;
        seite = std::max(0, seite - 1);
    }
    // Ein Filter engt auf wenige ein, damit Tests beides sehen.
    const int gesamt = q.hasQueryItem("Location") ? 3 : q.hasQueryItem("GroupId") ? 2 : wettbewerbe;
    const int groesse = std::min(verlangt, groessteSeite);
    if (seite > 0 && seite * groesse >= gesamt)
        return ungueltig;
    QJsonArray l;
    for (int i = seite * groesse; i < std::min(gesamt, (seite + 1) * groesse); ++i)
        l << wettbewerb(1000 + i, false);
    return antwort("competitions", json(l));
}

void WdsfAttrappe::teilnehmerrouten()
{
    get(QStringLiteral("/participant"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/participant"), a))
            return *v;
        const int w = a.query().queryItemValue("competitionId").toInt();
        if (w <= 0)
            return meldung(Status::BadRequest, 1000, QStringLiteral("The competitionId filter is required."));
        QJsonArray bestand;
        QString art = QStringLiteral("couple");
        for (const QJsonObject &p : std::as_const(teilnehmer))
            if (p["competitionId"].toInt() == w) {
                art = p["art"].toString(art);
                bestand << QJsonObject{{"id", p["id"]}, {"number", p["number"]}, {"name", p["name"]}, {"country", p["country"]}, {"status", p["status"]}};
            }
        if (!bestand.isEmpty())
            return antwort("participants." + art.toLatin1(), json(bestand));
        if (w == 4712) // Formationsturnier
            return antwort("participants.team", json(QJsonArray{QJsonObject{{"id", 801}, {"number", 1}, {"name", "TSC Beispiel A"}, {"country", "GER"},
                                                                            {"kind", "Formation"}, {"status", "Registered"}, {"coach", "No"}}}));
        return antwort("participants.couple",
                       json(QJsonArray{QJsonObject{{"id", 501}, {"number", 12}, {"name", "Muster, Max - Beispiel, Erika"}, {"country", "GER"},
                                                   {"status", "Present"}, {"coach", "Yes"}, {"nationalreference", "DE-42"}},
                                       QJsonObject{{"id", "502"}, {"number", "0"}, {"name", "Probe, Paul - Test, Tina"}, {"country", "AUT"},
                                                   {"status", "Registered"}, {"coach", "No"}, {"nationalreference", ""}}}));
    });
    get(QStringLiteral("/participant/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/participant/%1").arg(id), a))
            return *v;
        if (teilnehmer.contains(id))
            return antwort("participant." + teilnehmer[id]["art"].toString(QStringLiteral("couple")).toLatin1(), json(teilnehmer[id]));
        return antwort("participant.couple", json(teilnehmerGanz(id)));
    });
}

void WdsfAttrappe::offiziellenrouten()
{
    get(QStringLiteral("/official"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/official"), a))
            return *v;
        if (a.query().queryItemValue("competitionId").toInt() <= 0)
            return meldung(Status::BadRequest, 6005, QStringLiteral("The competitionId filter is required."));
        QJsonArray l;
        for (const QJsonObject &o : std::as_const(offizielle))
            if (o["competitionId"].toInt() == a.query().queryItemValue("competitionId").toInt())
                l << QJsonObject{{"id", o["id"]}, {"name", o["name"]}, {"country", o["country"]}};
        if (!l.isEmpty() || !erfundeneOffizielle)
            return antwort("officials", json(l));
        for (int i = 0; i < 4; ++i)
            l << offizieller(9000 + i, false);
        return antwort("officials", json(l));
    });
    get(QStringLiteral("/official/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/official/%1").arg(id), a))
            return *v;
        return antwort("official", json(offizielle.contains(id) ? offizielle.value(id) : offizieller(id, true)));
    });
}

void WdsfAttrappe::personenrouten()
{
    const QJsonArray personen{QJsonObject{{"id", "10000001"}, {"name", "Max"}, {"surname", "Muster"}, {"nickname", ""}, {"country", "GER"},
                                          {"sex", "Male"}, {"ageGroup", "Adult"},
                                          {"licenses", QJsonArray{QJsonObject{{"type", "Athlete"}, {"division", "General"}}}}},
                              QJsonObject{{"id", "10000002"}, {"name", "Erika"}, {"surname", "Beispiel"}, {"nickname", ""}, {"country", "GER"},
                                          {"sex", "Female"}, {"ageGroup", "Adult"},
                                          {"licenses", QJsonArray{QJsonObject{{"type", "Athlete"}, {"division", "General"}},
                                                                  QJsonObject{{"type", "Adjudicator"}, {"division", "General"}}}}}};
    get(QStringLiteral("/person/export"), [this, personen](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/person/export"), a))
            return *v;
        return antwort("persons.export", json(personen));
    });
    get(QStringLiteral("/person"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/person"), a))
            return *v;
        return antwort("persons", json(QJsonArray{QJsonObject{{"id", "10000001"}, {"name", "Muster, Max"}, {"country", "GER"}, {"sex", "Male"},
                                                              {"ageGroup", "Adult"}, {"activePartner", "Beispiel, Erika"},
                                                              {"activeCoupleId", "rls-1234"}, {"activeCoupleAgeGroup", "Adult"}}}));
    });
    get(QStringLiteral("/person/<arg>"), [this](int min, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/person/%1").arg(min), a))
            return *v;
        if (min < 10000000)
            return meldung(Status::Conflict, 9000, QStringLiteral("Person not found."));
        return antwort("person",
                       json(QJsonObject{{"id", min}, {"name", "Max"}, {"surname", "Muster"}, {"nickname", "Maxi"}, {"sex", "Male"},
                                        {"nationality", "Germany"}, {"country", "GER"}, {"ageGroup", "Adult"}, {"yearOfBirth", 1999},
                                        {"nationalReference", "DE-7"},
                                        {"licenses",
                                         QJsonArray{QJsonObject{{"type", "Athlete"}, {"status", "Active"}, {"division", "General"},
                                                                {"grade", QJsonValue()}, {"disciplines", QJsonArray{"Latin", "Standard"}},
                                                                {"expiresOn", "2027-12-31T00:00:00"}, {"wrlBLockedUntil", QJsonValue()},
                                                                {"cupOrChampionshipBlockedUntil", "2027-06-30"}},
                                                    QJsonObject{{"type", "Adjudicator"}, {"status", "Expired"}, {"division", "General"},
                                                                {"expiresOn", "2025-12-31"}}}}}));
    });
}

void WdsfAttrappe::paarrouten()
{
    const QJsonObject paarExport{{"id", "rls-1234"}, {"displayName", "Max Muster - Erika Beispiel"}, {"manName", "Max"}, {"manSurname", "Muster"},
                                 {"manNationality", "Germany"}, {"womanName", "Erika"}, {"womanSurname", "Beispiel"},
                                 {"womanNationality", "Germany"}, {"country", "GER"}, {"manMin", 10000001}, {"womanMin", 10000002},
                                 {"division", "General"}, {"agegroup", "Adult"}, {"nationalReference", "DE-42"}};
    get(QStringLiteral("/couple/export"), [this, paarExport](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/couple/export"), a))
            return *v;
        return antwort("couples.export", json(QJsonArray{paarExport}));
    });
    get(QStringLiteral("/couple"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/couple"), a))
            return *v;
        return antwort("couples", json(QJsonArray{QJsonObject{{"id", "rls-1234"}, {"name", "Muster, Max - Beispiel, Erika"}, {"country", "GER"},
                                                              {"division", "General"}, {"ageGroup", "Adult"}, {"status", "Active"},
                                                              {"nationalReference", "DE-42"}}}));
    });
    get(QStringLiteral("/couple/<arg>"), [this](const QString &id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/couple/") + id, a))
            return *v;
        return antwort("couple", json(QJsonObject{{"id", id}, {"name", "Muster, Max - Beispiel, Erika"}, {"country", "GER"}, {"age", "Adult"},
                                                  {"division", "General"}, {"status", "Active"}, {"retireOn", QJsonValue()},
                                                  {"wrlBLockedUntil", "2027-05-01T00:00:00"}, {"cupOrChampionshipBlockedUntil", QJsonValue()},
                                                  {"man", 10000001}, {"woman", 10000002}, {"customManName", QJsonValue()},
                                                  {"customWomanName", QJsonValue()}, {"nationalReference", "DE-42"}}));
    });
}

void WdsfAttrappe::teamrouten()
{
    get(QStringLiteral("/team"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/team"), a))
            return *v;
        return antwort("teams", json(QJsonArray{QJsonObject{{"id", 301}, {"name", "TSC Beispiel A"}, {"country", "GER"}}}));
    });
    get(QStringLiteral("/team/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/team/%1").arg(id), a))
            return *v;
        if (teams.contains(id))
            return antwort("team", json(teams.value(id)));
        return antwort("team", json(QJsonObject{{"id", id}, {"name", "TSC Beispiel A"}, {"country", "GER"}, {"status", "Active"},
                                                {"kind", "Formation"}, {"kindHipHop", ""}, {"size", "Large"}, {"division", "General"},
                                                {"age", "Adult"}, {"retireOn", QJsonValue()},
                                                {"members", QJsonArray{QJsonObject{{"id", "10000001"}, {"name", "Muster, Max"},
                                                                                   {"nationality", "Germany"}, {"ageGroup", "Adult"},
                                                                                   {"gender", "Male"}, {"status", "Active"},
                                                                                   {"expiresOn", "2027-12-31"}}}}}));
    });

    get(QStringLiteral("/ranking"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/ranking"), a))
            return *v;
        const QUrlQuery q = a.query();
        if (!q.hasQueryItem("ageGroup") || !q.hasQueryItem("discipline") || !q.hasQueryItem("division"))
            return meldung(Status::BadRequest, 9700, QStringLiteral("ageGroup, discipline and division are required."));
        if (q.queryItemValue("discipline") == QLatin1String("Breaking"))
            return antwort("ranking.single", json(QJsonArray{QJsonObject{{"id", 10000009}, {"name", "B-Boy Beispiel"}, {"country", "GER"},
                                                                         {"rank", 1}, {"points", 2100}}}));
        return antwort("ranking", json(QJsonArray{QJsonObject{{"name", "Muster, Max - Beispiel, Erika"}, {"country", "GER"}, {"rank", 1},
                                                              {"points", "1840"}, {"manMin", 10000001}, {"womanMin", 10000002},
                                                              {"coupleId", "rls-1234"}},
                                                  QJsonObject{{"name", "Probe, Paul - Test, Tina"}, {"country", "AUT"}, {"rank", 2},
                                                              {"points", 1795}, {"manMin", 10000003}, {"womanMin", 10000004},
                                                              {"coupleId", "rls-1300"}}}));
    });
}

// --- Schreiben ----------------------------------------------------------------

std::optional<HttpAntwort> WdsfAttrappe::vorabSchreibend(const QString &zeile, const QString &typ, const HttpAnfrage &a)
{
    const QJsonDocument d = QJsonDocument::fromJson(a.body());
    geschrieben << Geschrieben{zeile, a.value("Content-Type"), a.body(), d.object()};
    if (auto v = vorab(zeile, a))
        return v;
    if (nurLesen)
        return meldung(Status::Forbidden, 101, QStringLiteral("You are not allowed to modify this entity for this country."));
    if (!a.value("Content-Type").startsWith("application/vnd.worlddancesport." + typ.toLatin1()) || !a.value("Content-Type").endsWith("+json"))
        return meldung(static_cast<Status>(415), 0, QStringLiteral("Unsupported media type."));
    if (!d.isObject())
        return meldung(Status::Conflict, 4, QStringLiteral("The payload is invalid."));
    return std::nullopt;
}

std::optional<HttpAntwort> WdsfAttrappe::pruefeTeilnehmer(int wettbewerb, int id, const QJsonObject &o, const QByteArray &roh) const
{
    if (serverfehlerBei.contains(id))
        return meldung(Status::NotImplemented, 0, QStringLiteral("Interner Fehler"));
    const QString w = wettbewerbsstatus.value(wettbewerb);
    if (w == QLatin1String("Closed") || w == QLatin1String("Canceled"))
        return nein(3002, "The competition is closed or cancelled.");
    static const QStringList stati{"Registered", "Present", "Noshow", "Excused", "Disqualified", "Withdrawn"};
    if (o.contains(QLatin1String("status")) && !stati.contains(o["status"].toString()))
        return nein(1020, "The participant status is invalid.");
    if (const int nr = o["number"].toInt(); nr > 0)
        for (const QJsonObject &p : teilnehmer)
            if (p["id"].toInt() != id && p["competitionId"].toInt() == wettbewerb && p["number"].toInt() == nr)
                return nein(1014, "The start number is already used.");
    if (o.contains(QLatin1String("rank"))) {
        bool ok = o["rank"].isString();
        if (ok && !o["rank"].toString().isEmpty())
            o["rank"].toString().toInt(&ok);
        if (!ok)
            return nein(1021, "The rank was not recognized.");
    }
    if (roh.count("\"kind\"") != roh.count("{\"kind\"")) // wie .NET in der Voreinstellung: Kennzeichen zuerst
        return nein(4, "The payload is invalid.");
    for (const auto &r : o["rounds"].toArray())
        if (auto v = pruefeRunde(wettbewerb, r.toObject()))
            return v;
    return std::nullopt;
}

std::optional<HttpAntwort> WdsfAttrappe::pruefeRunde(int wettbewerb, const QJsonObject &runde) const
{
    static const QStringList namen{"1", "R", "2", "3", "4", "5", "6", "7", "8", "9", "F"};
    if (!namen.contains(runde["name"].toString()))
        return nein(8000, "Unknown round name.");
    for (const auto &t : runde["dances"].toArray()) {
        if (t.toObject()["name"].toString().isEmpty())
            return nein(8001, "A dance name is missing.");
        QSet<int> schon;
        for (const auto &s : t.toObject()["scores"].toArray())
            if (auto v = pruefeWertung(wettbewerb, s.toObject(), schon))
                return v;
    }
    return std::nullopt;
}

// `schon`: Wertungsrichter, die diesen Tanz bereits gewertet haben.
std::optional<HttpAntwort> WdsfAttrappe::pruefeWertung(int wettbewerb, const QJsonObject &wertung, QSet<int> &schon) const
{
    static const QStringList arten{"mark", "final", "onScale3", "onScaleSkating"};
    const int wr = wertung["adjudicator"].toInt();
    if (!arten.contains(wertung["kind"].toString()))
        return nein(8005, "Invalid score type.");
    if (!offizielle.contains(wr))
        return nein(8003, "Unknown competition official.");
    if (offizielle[wr]["competitionId"].toInt() != wettbewerb)
        return nein(8004, "The official does not officiate at this competition.");
    if (offizielle[wr]["task"].toString() != QLatin1String("Adjudicator") && !wertung.contains(QLatin1String("reduction")))
        return nein(8006, "Only adjudicators can give scores.");
    if (schon.contains(wr))
        return nein(8007, "An adjudicator has given multiple scores for the same dance.");
    schon.insert(wr);
    return std::nullopt;
}

namespace {

HttpAntwort fertig(int code, int nummer, const char *text, int id)
{
    HttpAntwort a(QJsonObject{{"code", code}, {"messageId", nummer}, {"message", text}, {"id", QString::number(id)}}, static_cast<Status>(code));
    a.setzeKopf("Content-Type", "application/vnd.worlddancesport.status+json");
    return a;
}

QString artAus(const HttpAnfrage &a)
{
    const QByteArray typ = a.value("Content-Type");
    return typ.contains(".team") ? QStringLiteral("team") : typ.contains(".single") ? QStringLiteral("single") : QStringLiteral("couple");
}

} // namespace

HttpAntwort WdsfAttrappe::aendereTeilnehmer(int id, const HttpAnfrage &a)
{
    if (auto v = vorabSchreibend(QStringLiteral("PUT /participant/%1").arg(id), QStringLiteral("participant."), a))
        return *v;
    if (!teilnehmer.contains(id))
        return meldung(Status::Conflict, 1002, QStringLiteral("The participant does not exist."));
    const QJsonObject o = QJsonDocument::fromJson(a.body()).object();
    QJsonObject p = teilnehmer.value(id);
    const int w = p["competitionId"].toInt();
    if (p["art"].toString(QStringLiteral("couple")) != artAus(a))
        return meldung(static_cast<Status>(415), 1004, QStringLiteral("The competition does not take participants of this kind."));
    if (o.contains(QLatin1String("competitionId")) && o["competitionId"].toInt() != w)
        return meldung(Status::Conflict, 1003, QStringLiteral("The payload's competitionId is not the participant's competition."));
    if (auto v = pruefeTeilnehmer(w, id, o, a.body()))
        return *v;
    for (const char *feld : {"status", "rounds"})
        if (o.contains(QLatin1String(feld)))
            p[QLatin1String(feld)] = o[QLatin1String(feld)];
    if (o["number"].toInt() > 0)
        p["number"] = o["number"];
    if (!o["rank"].toString().isEmpty())
        p["rank"] = o["rank"];
    if (p["status"].toString() != QLatin1String("Present")) {
        p["rank"] = "0";
        p["rounds"] = QJsonArray();
    }
    teilnehmer[id] = p;
    return fertig(200, 3, "Entity updated.", id);
}

HttpAntwort WdsfAttrappe::meldeTeilnehmer(const HttpAnfrage &a)
{
    if (auto v = vorabSchreibend(QStringLiteral("POST /participant"), QStringLiteral("participant."), a))
        return *v;
    QJsonObject o = QJsonDocument::fromJson(a.body()).object();
    const int w = o["competitionId"].toInt();
    if (auto v = pruefeTeilnehmer(w, 0, o, a.body()))
        return *v;
    for (const QJsonObject &p : std::as_const(teilnehmer))
        if (p["competitionId"].toInt() == w)
            for (const char *feld : {"coupleId", "teamId", "personId"})
                if (o.contains(QLatin1String(feld)) && p[QLatin1String(feld)] == o[QLatin1String(feld)])
                    return meldung(Status::Conflict, 1013, QStringLiteral("The participant is already registered at this competition."));
    const int id = teilnehmer.isEmpty() ? 5000 : teilnehmer.lastKey() + 1;
    o["id"] = id;
    o["art"] = artAus(a);
    if (!o.contains(QLatin1String("status")))
        o["status"] = "Present";
    teilnehmer[id] = o;
    return fertig(201, 2, "Entity created.", id);
}

HttpAntwort WdsfAttrappe::meldeOffiziellen(const HttpAnfrage &a)
{
    if (auto v = vorabSchreibend(QStringLiteral("POST /official"), QStringLiteral("official"), a))
        return *v;
    QJsonObject o = QJsonDocument::fromJson(a.body()).object();
    static const QStringList aufgaben{"Adjudicator", "Chairperson", "Chairman", "Scrutiny", "Invigilator", "HeadJudge", "DJ"};
    if (o["min"].toInt() <= 0)
        return meldung(Status::Conflict, 6000, QStringLiteral("The MIN for the official is missing."));
    if (!aufgaben.contains(o["task"].toString()))
        return meldung(Status::Conflict, 6001, QStringLiteral("The official's task is not valid."));
    const int id = offizielle.isEmpty() ? 7000 : offizielle.lastKey() + 1;
    o["id"] = id;
    offizielle[id] = o;
    return fertig(201, 2, "Entity created.", id);
}

HttpAntwort WdsfAttrappe::aendereStatus(int id, const HttpAnfrage &a)
{
    if (auto v = vorabSchreibend(QStringLiteral("PUT /competition/%1").arg(id), QStringLiteral("competition"), a))
        return *v;
    static const QStringList stati{"PreRegistration", "Registering", "RegistrationClosed", "InProgress", "Processing", "Closed", "Canceled"};
    const QString neu = QJsonDocument::fromJson(a.body()).object()["status"].toString();
    if (!wettbewerbsstatus.contains(id))
        return nein(3001, "The competition does not exist.");
    const QString alt = wettbewerbsstatus.value(id);
    if (alt == QLatin1String("Closed") || alt == QLatin1String("Canceled"))
        return nein(3003, "The competition status can not be changed once it is closed.");
    if (!stati.contains(neu))
        return nein(3004, "The competition status is invalid.");
    if (neu == QLatin1String("Processing") || neu == QLatin1String("Closed"))
        for (const QJsonObject &p : std::as_const(teilnehmer))
            if (p["competitionId"].toInt() == id && p["status"].toString() == QLatin1String("Present") && p["rank"].toString().toInt() <= 0)
                return nein(3012, "Not all present participants were ranked.");
    wettbewerbsstatus[id] = neu;
    return fertig(200, 3, "Entity updated.", id);
}

void WdsfAttrappe::schreibrouten()
{
    const QString b = QStringLiteral("/api/2");
    m_http.route(b + QStringLiteral("/participant/<arg>"), HttpMethode::Put, [this](int id, const HttpAnfrage &a) { return aendereTeilnehmer(id, a); });
    m_http.route(b + QStringLiteral("/participant"), HttpMethode::Post, [this](const HttpAnfrage &a) { return meldeTeilnehmer(a); });
    m_http.route(b + QStringLiteral("/official"), HttpMethode::Post, [this](const HttpAnfrage &a) { return meldeOffiziellen(a); });
    m_http.route(b + QStringLiteral("/competition/<arg>"), HttpMethode::Put, [this](int id, const HttpAnfrage &a) { return aendereStatus(id, a); });
}

bool WdsfAttrappe::starte(quint16 port)
{
    return m_http.oeffne(QHostAddress::LocalHost, port);
}

} // namespace tz
