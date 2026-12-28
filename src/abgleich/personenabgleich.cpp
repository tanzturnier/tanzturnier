#include "personenabgleich.h"

#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

namespace {
QString q(const std::string &s) { return QString::fromStdString(s); }

const QList<std::pair<const char *, const char *>> kGruppen{
    {"Kinder I", "Juvenile I"},   {"Kinder II", "Juvenile II"},  {"Junioren I", "Junior I"},    {"Junioren II", "Junior II"},
    {"Jugend", "Youth"},          {"Unter 21", "Under 21"},      {"Hauptgruppe", "Adult"},      {"Senioren I", "Senior I"},
    {"Senioren II", "Senior II"}, {"Senioren III", "Senior III"}, {"Senioren IV", "Senior IV"}, {"Senioren V", "Senior V"}};

bool gleicheNummer(const std::string &a, const std::string &b)
{
    return !a.empty() && !b.empty() && q(a).trimmed().compare(q(b).trimmed(), Qt::CaseInsensitive) == 0;
}
bool andereNummer(const std::string &a, const std::string &b) { return !a.empty() && !b.empty() && !gleicheNummer(a, b); }

enum class Personenvergleich { Andere, Offen, Gleich };
Personenvergleich vergleiche(const Person &a, const Person &b)
{
    if (gleicheNummer(a.wdsfId, b.wdsfId) || gleicheNummer(a.dtvId, b.dtvId))
        return Personenvergleich::Gleich;
    return andereNummer(a.wdsfId, b.wdsfId) || andereNummer(a.dtvId, b.dtvId) ? Personenvergleich::Andere : Personenvergleich::Offen;
}
// Gemeinsame Mitglieder zweier Teams an der Nummer; 0, wenn es nicht mehr als die Hälfte des kleineren Kaders ist
// (A- und B-Team eines Vereins können sich Tänzer teilen).
int gemeinsameMitglieder(const Starter &a, const Starter &b)
{
    const auto n = std::count_if(a.aufstellung.begin(), a.aufstellung.end(), [&](const Aktiver &x) {
        return std::any_of(b.aufstellung.begin(), b.aufstellung.end(),
                           [&](const Aktiver &y) { return vergleiche(x.person, y.person) == Personenvergleich::Gleich; });
    });
    return 2 * n > static_cast<std::ptrdiff_t>(std::min(a.aufstellung.size(), b.aufstellung.size())) ? static_cast<int>(n) : 0;
}
} // namespace

QString wdsfGruppeZurDtvGruppe(const QString &dtv)
{
    for (const auto &[d, w] : kGruppen)
        if (dtv.trimmed().compare(QLatin1String(d), Qt::CaseInsensitive) == 0)
            return QString::fromLatin1(w);
    return {};
}

QString dtvGruppeZurWdsfGruppe(const QString &wdsf)
{
    for (const auto &[d, w] : kGruppen)
        if (wdsf.trimmed().compare(QLatin1String(w), Qt::CaseInsensitive) == 0)
            return QString::fromLatin1(d);
    return {};
}

Gleichheit gleichePersonen(const Starter &a, const Starter &b, bool *getauscht)
{
    if (getauscht)
        *getauscht = false;
    if (a.art != b.art || a.art == StarterArt::Team)
        return Gleichheit::Nein;
    using P = Personenvergleich;
    if (a.art == StarterArt::Einzel)
        return vergleiche(a.partner, b.partner) == P::Gleich ? Gleichheit::Nummer : Gleichheit::Nein;
    const auto paar = [&](const Person &x, const Person &y) {
        const P p = vergleiche(a.partner, x), r = vergleiche(a.partnerin, y);
        if (p == P::Andere || r == P::Andere || (p != P::Gleich && r != P::Gleich))
            return Gleichheit::Nein;
        return p == r ? Gleichheit::Nummer : Gleichheit::Teilweise;
    };
    const Gleichheit gerade = paar(b.partner, b.partnerin), gedreht = paar(b.partnerin, b.partner);
    if (getauscht)
        *getauscht = gedreht > gerade;
    return std::max(gerade, gedreht);
}

Startertreffer findeGleichenStarter(const Veranstaltung &v, const Starter &g, const Turnier *turnier)
{
    Startertreffer beste;
    int mitglieder = 0; // Team: die meisten gemeinsamen Mitglieder
    for (const Starter &s : v.starter) {
        if (s.art != g.art)
            continue;
        Startertreffer t{s.id, Gleichheit::Nein, false};
        t.art = gleichePersonen(s, g, &t.getauscht);
        const int gemeinsam = s.art == StarterArt::Team ? gemeinsameMitglieder(s, g) : 0;
        if (gemeinsam > mitglieder)
            t.art = Gleichheit::Teilweise;
        if (gleicheNummer(s.wdsfKennung, g.wdsfKennung) || (s.ausEsv && g.ausEsv && gleicheNummer(s.paarId, g.paarId))
            // Ältere Dateien führen die Team-ID der WDSF als Team-ID des Verbands.
            || (s.art == StarterArt::Team && !s.ausEsv && s.wdsfKennung.empty() && gleicheNummer(s.paarId, g.wdsfKennung)))
            t.art = Gleichheit::Kennung;
        else if (s.ausEsv && g.ausEsv && andereNummer(s.paarId, g.paarId))
            continue; // zwei Starter der ESV
        else if (t.art == Gleichheit::Teilweise && (andereNummer(s.wdsfKennung, g.wdsfKennung) || !turnier || !meldungVon(*turnier, s.id)))
            continue;
        if (t.art > beste.art || (t.art == beste.art && t.art == Gleichheit::Teilweise && gemeinsam > mitglieder)) {
            beste = t;
            mitglieder = gemeinsam;
        }
    }
    return beste;
}

bool ohneWdsfNummer(const Starter &s)
{
    if (!s.wdsfKennung.empty())
        return false;
    return s.art == StarterArt::Team || s.partner.wdsfId.empty() || (s.art == StarterArt::Paar && s.partnerin.wdsfId.empty());
}

QStringList doppeltGemeldet(const Veranstaltung &v, const Turnier &t)
{
    struct Eintrag {
        const Meldung *m;
        const Starter *s;
    };
    std::vector<Eintrag> l;
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = findeStarter(v, m.starterId); s && s->art != StarterArt::Team && m.status != Meldestatus::Abgemeldet)
            l.push_back({&m, s});
    const auto text = [](const Eintrag &e) { return QStringLiteral("%1 %2").arg(e.m->startnummer).arg(q(anzeigename(*e.s))); };
    QStringList aus;
    for (std::size_t i = 0; i < l.size(); ++i)
        for (std::size_t k = i + 1; k < l.size(); ++k) {
            bool doppelt = false;
            for (const Person *a : {&l[i].s->partner, &l[i].s->partnerin})
                for (const Person *b : {&l[k].s->partner, &l[k].s->partnerin})
                    doppelt = doppelt || vergleiche(*a, *b) == Personenvergleich::Gleich;
            if (doppelt)
                aus << QStringLiteral("%1 / %2").arg(text(l[i]), text(l[k]));
        }
    return aus;
}

} // namespace tz
