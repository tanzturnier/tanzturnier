#include "wdsfattrappe.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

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

} // namespace

HttpAntwort WdsfAttrappe::antwort(const QByteArray &typ, const QByteArray &inhalt) const
{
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
    const QString b = QStringLiteral("/api/2");
    const auto get = [&](const QString &pfad, auto handler) { m_http.route(b + pfad, HttpMethode::Get, handler); };

    m_http.route(b + QStringLiteral("/fremd"), HttpMethode::Get, [this] {
        ++fremd;
        return HttpAntwort("application/json", "[]");
    });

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

    const QJsonObject gruppe{{"id", 5}, {"location", "Musterstadt"}, {"country", "Germany"}, {"startDate", "2027-03-13"}, {"endDate", "2027-03-14"}};
    get(QStringLiteral("/group"), [this, gruppe](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/group"), a))
            return *v;
        const QString ort = a.query().queryItemValue("Location", QUrl::FullyDecoded);
        return antwort("groups", json(ort.isEmpty() || ort == QLatin1String("Musterstadt") ? QJsonArray{gruppe} : QJsonArray{}));
    });
    get(QStringLiteral("/group/<arg>"), [this, gruppe](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/group/%1").arg(id), a))
            return *v;
        QJsonObject g = gruppe;
        g["id"] = id;
        g["competitions"] = QJsonArray{QJsonObject{{"id", 1000}}, QJsonObject{{"id", "1001"}}};
        return antwort("group", json(g));
    });

    get(QStringLiteral("/competition"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/competition"), a))
            return *v;
        const QUrlQuery q = a.query();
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
    });
    get(QStringLiteral("/competition/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/competition/%1").arg(id), a))
            return *v;
        if (id < 1000)
            return meldung(Status::NotFound, 3000, QStringLiteral("Competition not found."));
        return antwort("competition", json(wettbewerb(id, true)));
    });

    get(QStringLiteral("/participant"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/participant"), a))
            return *v;
        const int w = a.query().queryItemValue("competitionId").toInt();
        if (w <= 0)
            return meldung(Status::BadRequest, 1000, QStringLiteral("The competitionId filter is required."));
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
        return antwort("participant.couple", json(teilnehmerGanz(id)));
    });

    get(QStringLiteral("/official"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/official"), a))
            return *v;
        if (a.query().queryItemValue("competitionId").toInt() <= 0)
            return meldung(Status::BadRequest, 6005, QStringLiteral("The competitionId filter is required."));
        QJsonArray l;
        for (int i = 0; i < 4; ++i)
            l << offizieller(9000 + i, false);
        return antwort("officials", json(l));
    });
    get(QStringLiteral("/official/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/official/%1").arg(id), a))
            return *v;
        return antwort("official", json(offizieller(id, true)));
    });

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

    get(QStringLiteral("/team"), [this](const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/team"), a))
            return *v;
        return antwort("teams", json(QJsonArray{QJsonObject{{"id", 301}, {"name", "TSC Beispiel A"}, {"country", "GER"}}}));
    });
    get(QStringLiteral("/team/<arg>"), [this](int id, const HttpAnfrage &a) {
        if (auto v = vorab(QStringLiteral("/team/%1").arg(id), a))
            return *v;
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

bool WdsfAttrappe::starte(quint16 port)
{
    return m_http.oeffne(QHostAddress::LocalHost, port);
}

} // namespace tz
