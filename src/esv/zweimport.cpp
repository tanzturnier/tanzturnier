#include "zweimport.h"

#include "esvimport.h"
#include "esvjson.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QDate>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <set>

namespace tz {

namespace {

struct Zwe {
    Q_DECLARE_TR_FUNCTIONS(tz::Zwe)
};

QString qs(const std::string &s) { return QString::fromStdString(s); }

QString vergleichsname(const QStringList &teile) { return teile.join(QLatin1Char(' ')).simplified().toCaseFolded(); }

bool gleicherName(const Wertungsrichter &w, const EsvLizenztraeger &l)
{
    const QString hier = vergleichsname({qs(w.name)});
    return hier == vergleichsname({l.titel, l.vorname, l.nachname}) || hier == vergleichsname({l.vorname, l.nachname});
}

bool gleicheId(const std::string &hier, const QString &dort) { return qs(hier).trimmed().compare(dort, Qt::CaseInsensitive) == 0; }

struct Fund {
    std::vector<Wertungsrichter>::iterator ziel; // end() = niemand
    bool namensgleich = false;                   // jemand heißt so, ist aber nicht sicher dieselbe Person
};

Fund finde(std::vector<Wertungsrichter> &pool, const EsvLizenztraeger &l)
{
    if (!l.id.isEmpty())
        if (const auto w = std::find_if(pool.begin(), pool.end(), [&](const Wertungsrichter &x) { return gleicheId(x.verbandsId, l.id); }); w != pool.end())
            return {w};
    Fund f{pool.end()};
    int treffer = 0;
    for (auto w = pool.begin(); w != pool.end(); ++w) {
        if (!gleicherName(*w, l))
            continue;
        const bool andereId = !l.id.isEmpty() && !w->verbandsId.empty();
        const bool andereNation = !w->verein.nation.empty() && !l.staat.isEmpty() && qs(w->verein.nation).compare(l.staat, Qt::CaseInsensitive) != 0;
        if (andereId || andereNation) {
            f.namensgleich = true;
            continue;
        }
        f.ziel = w;
        ++treffer;
    }
    return treffer > 1 ? Fund{pool.end(), true} : f;
}

void uebernimmAngaben(Wertungsrichter &w, const EsvLizenztraeger &l, int lizenzjahr, const QDateTime &jetzt)
{
    if (w.verbandsId.empty() && !l.id.isEmpty()) {
        w.verbandsId = l.id.toStdString();
        w.esvLizenzen = {};
    }
    // Der Export ist nicht die ESV: Er überschreibt ihre Angaben nicht und sperrt die Felder nicht.
    if (!w.ausEsv) {
        uebernimmEsvStammdaten(w, l);
        w.ausEsv = false;
    }
    const EsvLizenzstand &alt = w.esvLizenzen;
    const bool esvGehtVor = !alt.abgerufen.empty() && alt.quelle.empty() && alt.jahr >= lizenzjahr;
    if (!l.lizenzen.isEmpty() && !esvGehtVor) {
        EsvLizenzstand s;
        for (const QString &x : l.lizenzen)
            s.lizenzen.push_back(x.toStdString());
        s.abgerufen = jetzt.date().toString(Qt::ISODate).toStdString();
        s.jahr = lizenzjahr;
        s.quelle = kLizenzquelleZwe;
        w.esvLizenzen = std::move(s);
    }
}

bool gleicheAngaben(const Wertungsrichter &a, const Wertungsrichter &b)
{
    return a.name == b.name && a.verein.name == b.verein.name && a.verein.ltv == b.verein.ltv && a.verein.nation == b.verein.nation && a.verbandsId == b.verbandsId
           && a.wdsfId == b.wdsfId && a.esvLizenzen == b.esvLizenzen;
}

} // namespace

int zweLizenzjahr(const QString &dateiname, int ersatz)
{
    const QDate tag = QDate::fromString(QFileInfo(dateiname).fileName().left(8), QStringLiteral("yyyyMMdd"));
    return tag.isValid() && tag.year() >= 2000 ? tag.year() : ersatz;
}

ZweImportbericht uebernimmZwe(Veranstaltung &v, const QByteArray &datei, int lizenzjahr, const QDateTime &jetzt,
                              const std::function<bool(const QString &)> &istLand)
{
    ZweImportbericht b;
    bool ok = false;
    const QList<EsvLizenztraeger> personen = liesEsvFunktionaere(datei, &ok);
    const auto benannt = [](const EsvLizenztraeger &l) { return !l.nachname.isEmpty(); };
    if (!ok || (!personen.isEmpty() && std::none_of(personen.begin(), personen.end(), benannt))) {
        b.fehler = Zwe::tr("Die Datei ist kein Export des ZWE-Portals.");
        return b;
    }
    if (personen.isEmpty()) {
        b.fehler = Zwe::tr("Der Export enthält keine Wertungsrichter.");
        return b;
    }

    int ohneNamen = 0;
    std::set<int> erledigt; // steht jemand doppelt in der Datei, zählt er einmal
    for (EsvLizenztraeger l : personen) {
        if (!benannt(l)) {
            ++ohneNamen;
            continue;
        }
        const bool ausland = !l.staat.isEmpty() && l.staat.compare(QLatin1String("GER"), Qt::CaseInsensitive) != 0;
        if (ausland && l.club.ltv.name.isEmpty() && istLand && istLand(l.club.name))
            l.club.name.clear();

        auto &pool = v.wertungsrichter;
        const auto [ziel, namensgleich] = finde(pool, l);
        const bool neu = ziel == pool.end();
        Wertungsrichter w = neu ? neuerWertungsrichter(v) : *ziel;
        const Wertungsrichter vorher = w;
        if (!erledigt.insert(w.id).second)
            continue;
        b.personen.push_back(w.id);
        uebernimmAngaben(w, l, lizenzjahr, jetzt);

        if (neu) {
            pool.push_back(w);
            ++b.neu;
            if (namensgleich)
                b.hinweise << Zwe::tr("%1 steht jetzt mehrmals in der Liste. Bitte prüfen, ob es dieselbe Person ist.").arg(qs(w.name));
            continue;
        }
        const bool anders = !gleicheAngaben(w, vorher);
        *ziel = w;
        vermerkeWertungsrichterangaben(v, vorher, w, jetzt.toString(Qt::ISODate).toStdString());
        ++(anders ? b.aktualisiert : b.unveraendert);
    }

    if (ohneNamen > 0)
        b.hinweise << Zwe::tr("%1 Einträge ohne Namen ausgelassen.").arg(ohneNamen);
    // Wie das Portal Einsätze schreibt, ist nicht bekannt: Alle gesehenen Dateien hatten hier leere Listen.
    const QJsonArray roh = QJsonDocument::fromJson(datei).array();
    if (std::any_of(roh.begin(), roh.end(), [](const QJsonValue &x) { return !x.toObject()[QLatin1String("turniere")].toArray().isEmpty(); }))
        b.hinweise << Zwe::tr("Der Export nennt auch Turniere. Die Zuteilung wird nicht übernommen, bitte im jeweiligen Turnier ankreuzen.");
    return b;
}

} // namespace tz
