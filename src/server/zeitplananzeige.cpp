#include "zeitplananzeige.h"

#include "kern/qsatz.h"
#include "kern/programm.h"
#include "kern/zeitplan.h"
#include "server/monitorfolge.h"

#include <QCryptographicHash>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>

#include <algorithm>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }
QString uhr(const std::string &iso) { return iso.size() >= 16 ? q(iso.substr(11, 5)) : QString(); }

QString titelDesTurniers(const Veranstaltung &v, int id)
{
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    return it == v.turniere.end() ? QString() : q(turnierTitel(v, *it));
}

const char *kennung(Prognosezeit::Stand s)
{
    return s == Prognosezeit::Stand::Laeuft ? "laeuft" : s == Prognosezeit::Stand::Beendet ? "beendet" : "kommt";
}

QString verspaetungstext(const Programmflaeche &f, bool en)
{
    if (!f.verspaetungBekannt)
        return {};
    const int m = f.verspaetung;
    if (std::abs(m) < 5) // Schwelle wie in der Übersicht
        return en ? QStringLiteral("on schedule") : QStringLiteral("im Plan");
    if (m < 0)
        return (en ? QStringLiteral("%1 min early") : QStringLiteral("%1 min früher")).arg(-m);
    return (en ? QStringLiteral("%1 min late") : QStringLiteral("%1 min später")).arg(m);
}

} // namespace

QString tagestext(const std::string &iso, bool en)
{
    const QDate d = QDate::fromString(q(iso), Qt::ISODate);
    return en ? QLocale(QLocale::English).toString(d, QStringLiteral("dddd, d MMMM"))
              : QLocale(QLocale::German).toString(d, QStringLiteral("dddd, d. MMMM"));
}

QByteArray bildtyp(const QByteArray &d)
{
    if (d.startsWith("\x89PNG\r\n\x1a\n"))
        return "image/png";
    if (d.startsWith("\xff\xd8\xff"))
        return "image/jpeg";
    if (d.startsWith("GIF87a") || d.startsWith("GIF89a"))
        return "image/gif";
    if (d.startsWith("RIFF") && d.mid(8, 4) == "WEBP")
        return "image/webp";
    return {};
}

QJsonObject zeitplanAnzeige(const Veranstaltung &v, const QUrlQuery &a, const QString &jetzt, const QByteArray &logo,
                            const QList<QByteArray> &sponsoren)
{
    const bool en = a.queryItemValue(QStringLiteral("sprache")).toLower() == QLatin1String("en");
    const bool mitLogo = a.queryItemValue(QStringLiteral("logo")) != QLatin1String("0");
    const auto T = [en](const char *de, const char *e) { return QString::fromUtf8(en ? e : de); };
    int flaeche = a.queryItemValue(QStringLiteral("flaeche")).toInt();
    if (std::none_of(v.flaechen.begin(), v.flaechen.end(), [&](const Flaeche &f) { return f.id == flaeche; }))
        flaeche = 0;
    const std::string zeit = jetzt.toStdString();
    const Programm p = berechneProgramm(v, programmtag(v, zeit), zeit, en, flaeche);

    QJsonArray flaechen;
    for (const Programmflaeche &f : p.flaechen) {
        QJsonArray punkte;
        for (const Programmpunkt &x : f.punkte) {
            if (x.stand == Prognosezeit::Stand::Beendet)
                continue; // Erledigtes verschwindet
            QJsonObject o{{"stand", QLatin1String(kennung(x.stand))}, {"zeit", uhr(x.start)},
                          {"turnier", titelDesTurniers(v, x.turnierId)}, {"text", q(x.text)}};
            if (p.prognose && !x.geplant.empty() && uhr(x.geplant) != uhr(x.start))
                o["geplant"] = uhr(x.geplant);
            punkte.append(o);
        }
        QJsonObject o{{"name", f.name.empty() ? QString() : T("Fläche %1", "Floor %1").arg(q(f.name))}, {"punkte", punkte}};
        if (const QString t = verspaetungstext(f, en); !t.isEmpty()) {
            o["verspaetung"] = t;
            o["spaet"] = f.verspaetung >= 5;
        }
        flaechen.append(o);
    }
    QJsonArray hinweise;
    for (const std::string &h : gueltigeHinweise(v, zeit, en))
        hinweise.append(q(h));
    QJsonArray bilder;
    // Kennung hinter der Adresse, damit ein neues Bild auch neu geladen wird.
    const auto adresse = [](const QString &pfad, const QByteArray &b) {
        return pfad + QStringLiteral("?k=") + QString::fromLatin1(QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex().left(12));
    };
    for (qsizetype i = 0; mitLogo && i < sponsoren.size(); ++i)
        bilder.append(adresse(QStringLiteral("/api/zeitplan/sponsor/%1").arg(i), sponsoren.at(i)));
    const bool heute = p.tag == zeit.substr(0, 10) || p.prognose;
    QJsonObject o{{"sprache", en ? "en" : "de"},
                  {"titel", q(v.titel)},
                  {"tag", p.tag.empty() ? QString() : tagestext(p.tag, en)},
                  {"heute", heute},
                  {"flaechen", flaechen},
                  {"hinweise", hinweise},
                  {"sponsoren", bilder},
                  {"uhr", a.queryItemValue(QStringLiteral("uhr")) != QLatin1String("0")},
                  {"texte", QJsonObject{{"zeitplan", T("Zeitplan", "Schedule")},
                                        {"jetzt", T("Jetzt", "Now")},
                                        {"geplant", T("geplant", "scheduled")},
                                        {"ende", T("Programm beendet", "Programme finished")},
                                        {"weitere", T("%1 weitere", "%1 more")},
                                        {"leer", T("Der Zeitplan ist noch nicht veröffentlicht.", "The schedule has not been published yet.")},
                                        {"veraltet", T("Keine Verbindung. Stand %1 Uhr", "No connection. As of %1")}}}};
    if (mitLogo && !logo.isEmpty())
        o["logo"] = adresse(QStringLiteral("/api/zeitplan/logo"), logo);
    o["version"] = QString::fromLatin1(
        QCryptographicHash::hash(QJsonDocument(o).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex().left(16));
    o["serverzeit"] = jetzt;
    return o;
}

QJsonObject leitungZeitplan(const Veranstaltung &v, const QString &jetzt, bool meldenMoeglich, bool englisch)
{
    const std::string zeit = jetzt.toStdString();
    const Programm p = berechneProgramm(v, programmtag(v, zeit), zeit, englisch);
    QJsonArray flaechen;
    for (const Programmflaeche &f : p.flaechen) {
        QJsonArray punkte;
        for (const Programmpunkt &x : f.punkte) {
            const Istzeit *ist = istzeitDerPosition(v, x.positionId);
            // Die Siegerehrung bietet sich erst an, wenn keine Runde des Turniers mehr aussteht.
            const Zeitplanposition *pos = findePosition(v.zeitplan, x.positionId);
            const bool zuFrueh = pos && pos->art == Positionsart::Siegerehrung
                                 && std::any_of(f.punkte.begin(), f.punkte.end(), [&](const Programmpunkt &y) {
                                        return y.turnierId == x.turnierId && y.positionId != x.positionId
                                               && y.stand == Prognosezeit::Stand::Kommt;
                                    });
            QJsonObject o{{"position", x.positionId}, {"turnierId", x.turnierId}, {"stand", QLatin1String(kennung(x.stand))},
                          {"zeit", uhr(x.start)}, {"geplant", uhr(x.geplant)}, {"geschaetzt", x.geschaetzt},
                          {"turnier", titelDesTurniers(v, x.turnierId)}, {"text", q(x.text)},
                          {"startbar", meldenMoeglich && !zuFrueh && startHindernis(v, x.positionId, zeit).empty()},
                          {"ruecknehmbar", meldenMoeglich && p.prognose && x.stand == Prognosezeit::Stand::Laeuft && ist
                                               && !ist->start.empty()}};
            punkte.append(o);
        }
        flaechen.append(QJsonObject{{"id", f.flaecheId}, {"name", q(f.name)}, {"verspaetung", verspaetungstext(f, englisch)},
                                    {"spaet", f.verspaetungBekannt && f.verspaetung >= 5}, {"punkte", punkte}});
    }
    return QJsonObject{{"titel", q(v.titel)}, {"tag", p.tag.empty() ? QString() : tagestext(p.tag, englisch)}, {"flaechen", flaechen}};
}

QJsonObject leitungBlock(const Veranstaltung &v, const Turnier &t, const QString &jetzt)
{
    const Ablaufschritt s = t.ablauf.schritt;
    const bool ehrung = s == Ablaufschritt::Endrundenergebnis || s == Ablaufschritt::Turnierende;
    const bool runde = s == Ablaufschritt::Rundenermittlung || s == Ablaufschritt::Wertung;
    const int id = ehrung  ? positionDerRunde(v, t.id, -1)
                   : runde && t.ablauf.runde >= 0 ? positionDerRunde(v, t.id, t.ablauf.runde)
                                                  : 0;
    if (id == 0)
        return {};
    const Istzeit *ist = istzeitDerPosition(v, id);
    const bool startbar = startHindernis(v, id, jetzt.toStdString()).empty();
    if (!startbar && (!ist || ist->start.empty()))
        return {};
    return QJsonObject{{"position", id},
                       {"was", ehrung ? QSATZ("Siegerehrung") : QSATZ("Runde")},
                       {"geplant", uhr(findePosition(v.zeitplan, id)->veroeffentlicht)},
                       {"seit", ist ? uhr(ist->start) : QString()},
                       {"bis", ist ? uhr(ist->ende) : QString()},
                       {"startbar", startbar}};
}

} // namespace tz
