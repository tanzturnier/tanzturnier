#include "personalplantexte.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "turniertitel.h"

#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QDate>

#include <algorithm>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QString uhr(const std::string &iso) { return iso.size() >= 16 ? qs(iso.substr(11, 5)) : QString(); }

// Ohne Zeitangabe zuletzt.
bool frueher(const std::string &a, const std::string &b)
{
    return a.empty() != b.empty() ? !a.empty() : a < b;
}

QString beginnzeit(const std::string &von, bool mitTag)
{
    const QString vor = mitTag && von.size() >= 10 ? tagFilterText(von.substr(0, 10)) + QLatin1Char(' ') : QString();
    return vor + uhr(von);
}

// „~“: noch nicht eingeplant, Dauer geschätzt
QString endzeit(const Einsatzzeit &e)
{
    const std::string &bis = e.mitEhrung.back().bis;
    return bis.empty() ? QString() : (e.geschaetzt ? QStringLiteral("~") : QString()) + uhr(bis);
}

// Aufgegangene Turniere tanzen im führenden mit, ausgefallene brauchen niemanden.
bool brauchtPersonal(const Veranstaltung &v, const Turnier &t)
{
    return !fuehrendesTurnier(v, t) && t.ablauf.zustand != Ablaufzustand::Ausgefallen;
}

std::set<Planperson> eingeteiltePersonen(const Turnier &t)
{
    std::set<Planperson> l;
    for (const Planrolle r : kPlanrollen)
        for (int id : eingeteilte(t, r))
            l.insert({r == Planrolle::Wertungsrichter, id});
    return l;
}

// Ist jemand aus `wer` in dem Turnier eingeteilt und kann zeitlich nicht?
bool verhindert(const Turnier &t, const Personalplan &plan, const std::set<Planperson> &wer)
{
    for (const Planrolle r : kPlanrollen)
        for (int id : eingeteilte(t, r))
            if (wer.count({r == Planrolle::Wertungsrichter, id}) && plan.pruefe(t, r, id).stufe(Eignungsbefund::Art::Zeit) == Eignungsstufe::Nein)
                return true;
    return false;
}

} // namespace

QString eignungszeichen(Eignungsstufe s)
{
    return s == Eignungsstufe::Passt ? QStringLiteral("✓") : s == Eignungsstufe::Klaeren ? QStringLiteral("?") : QStringLiteral("✕");
}

QString eignungstext(const Eignung &e)
{
    QStringList l;
    for (const Eignungsstufe s : {Eignungsstufe::Nein, Eignungsstufe::Klaeren})
        for (const Eignungsbefund &b : e.befunde)
            if (b.stufe == s)
                l << kernText(b.text);
    return l.isEmpty() ? Personalplantexte::tr("passt") : l.join(QStringLiteral(" · "));
}

QString eignungsliste(const Eignung &e)
{
    QStringList l;
    for (const Eignungsbefund &b : e.befunde)
        l << eignungszeichen(b.stufe) + QLatin1Char(' ') + kernText(b.text);
    return l.join(QLatin1Char('\n'));
}

std::vector<std::string> veranstaltungstage(const Veranstaltung &v)
{
    std::set<std::string> tage;
    for (const Turnier &t : v.turniere)
        if (!t.datum.empty())
            tage.insert(t.datum.substr(0, 10));
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (!t.positionen.empty())
            tage.insert(t.tag);
    const QDate von = QDate::fromString(qs(v.datumVon), Qt::ISODate), bis = QDate::fromString(qs(v.datumBis), Qt::ISODate);
    if (von.isValid())
        for (QDate d = von; d <= (bis.isValid() ? bis : von) && d < von.addDays(31); d = d.addDays(1))
            tage.insert(d.toString(Qt::ISODate).toStdString());
    return {tage.begin(), tage.end()};
}

QString verfuegbarkeitstext(const Verfuegbarkeit &x)
{
    const QString tag = tagFilterText(x.tag);
    if (x.abwesend)
        return Personalplantexte::tr("%1 nicht").arg(tag);
    if (x.von.empty() && x.bis.empty())
        return Personalplantexte::tr("%1 ganztägig").arg(tag);
    if (x.bis.empty())
        return Personalplantexte::tr("%1 ab %2").arg(tag, qs(x.von));
    if (x.von.empty())
        return Personalplantexte::tr("%1 bis %2").arg(tag, qs(x.bis));
    return QStringLiteral("%1 %2–%3").arg(tag, qs(x.von), qs(x.bis));
}

QString angabenText(const std::vector<Verfuegbarkeit> &l)
{
    QStringList t;
    for (const Verfuegbarkeit &x : l)
        t << verfuegbarkeitstext(x);
    return t.join(QStringLiteral(", "));
}

std::vector<Verfuegbarkeit> gemeinsameAngaben(const std::vector<std::vector<Verfuegbarkeit>> &listen)
{
    if (listen.empty())
        return {};
    std::vector<Verfuegbarkeit> l = listen.front();
    for (const auto &andere : listen)
        std::erase_if(l, [&](const Verfuegbarkeit &x) { return std::find(andere.begin(), andere.end(), x) == andere.end(); });
    return l;
}

bool passtZurSuche(const QString &suche, const QString &name, const QString &verein, const QString &lizenz)
{
    return suche.isEmpty() || (name + u'\n' + verein + u'\n' + lizenz).contains(suche, Qt::CaseInsensitive);
}

int fehlendePersonen(const Veranstaltung &v, const Turnier &t, Planrolle r)
{
    const bool leitung = verbandDesTurniers(t) == Verband::WDSF ? r == Planrolle::Chairperson
                                                                : r == Planrolle::Turnierleiter || (r == Planrolle::Beisitzer && beisitzerVorgesehen(t));
    const int soll = r == Planrolle::Wertungsrichter ? besetzungssoll(v, t) : leitung ? 1 : 0;
    return soll - static_cast<int>(eingeteilte(t, r).size());
}

std::map<Planperson, QStringList> einsaetzeJePerson(const Veranstaltung &v, const Personalplan *plan)
{
    std::map<Planperson, QStringList> wo;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        if (!brauchtPersonal(v, t))
            continue;
        const Einsatzzeit *z = plan ? plan->zeit(t.id) : nullptr;
        const QString wann = z && !z->mitEhrung.empty() ? QStringLiteral("%1 %2–%3 ").arg(tagFilterText(z->mitEhrung.front().tag), uhr(z->mitEhrung.front().von), uhr(z->mitEhrung.back().bis))
                                                        : QString();
        for (const Planperson &x : eingeteiltePersonen(t))
            wo[x] << wann + anzeigeTitel(t, i);
    }
    return wo;
}

// ---------------------------------------------------------------------------
// Liste der Turniere
// ---------------------------------------------------------------------------

QString Personalplantexte::besetzungstext(const Personalplan::Besetzung &b)
{
    if (b.nein > 0)
        return tr("✕ %1 passt nicht").arg(b.nein);
    if (!b.vollstaendig())
        return tr("offen");
    return b.klaeren > 0 ? tr("? %1 klären").arg(b.klaeren) : tr("✓ besetzt");
}

Personalplantexte::Turnierzeile Personalplantexte::turnierzeile(const Veranstaltung &v, int index, const Personalplan::Besetzung &b)
{
    const Turnier &t = v.turniere[static_cast<size_t>(index)];
    const Flaeche *fl = findeFlaeche(v, t.flaecheId);
    Turnierzeile x;
    x.turnierId = t.id;
    x.flaeche = fl ? qs(fl->kuerzel) : QString();
    x.titel = anzeigeTitel(t, index);
    x.richter = b.soll > 0 ? QStringLiteral("%1/%2").arg(b.ist).arg(b.soll) : QString::number(b.ist);
    x.leitung = b.ohneLeitung ? tr("fehlt") : QStringLiteral("✓");
    x.stand = besetzungstext(b);
    x.stufe = b.nein > 0 || !b.vollstaendig() ? Eignungsstufe::Nein : b.klaeren > 0 ? Eignungsstufe::Klaeren : Eignungsstufe::Passt;
    x.gedaempft = b.nein == 0 && !b.vollstaendig();
    return x;
}

Personalplantexte::Turnierliste Personalplantexte::turnierliste(const Veranstaltung &v, const Personalplan &plan, const std::string &tag, bool nurOffene)
{
    struct Zeile {
        std::string von;
        Turnierzeile x;
    };
    std::vector<Zeile> zeilen;
    int offen = 0, alle = 0;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        if (!brauchtPersonal(v, t))
            continue;
        const Personalplan::Besetzung b = plan.besetzung(t);
        const bool fertig = b.vollstaendig() && b.nein == 0;
        ++alle;
        offen += !fertig;
        if ((!tag.empty() && t.datum.substr(0, 10) != tag) || (nurOffene && fertig))
            continue;
        Zeile z{t.datum.substr(0, 10) + (t.uhrzeit.empty() ? std::string() : "T" + t.uhrzeit), turnierzeile(v, i, b)};
        if (const Einsatzzeit *e = plan.zeit(t.id); e && !e->mitEhrung.empty()) {
            z.von = e->mitEhrung.front().von;
            z.x.ende = endzeit(*e);
        }
        z.x.beginn = beginnzeit(z.von, tag.empty());
        zeilen.push_back(z);
    }
    std::stable_sort(zeilen.begin(), zeilen.end(), [](const Zeile &a, const Zeile &b) { return frueher(a.von, b.von); });
    Turnierliste l;
    for (Zeile &z : zeilen)
        l.zeilen.push_back(std::move(z.x));
    if (alle > 0)
        l.stand = offen == 0 ? tr("Alle %1 Turniere besetzt").arg(alle) : tr("%1 von %2 Turnieren noch offen").arg(offen).arg(alle);
    return l;
}

// ---------------------------------------------------------------------------
// Ersatz
// ---------------------------------------------------------------------------

Personalplantexte::Ersatzvorschau Personalplantexte::ersatzvorschau(const Veranstaltung &v, const std::vector<Ersatzzeile> &zeilen, const QString &ersatz)
{
    const auto titel = [&v](int id) {
        for (const Turnier &x : v.turniere)
            if (x.id == id)
                return qs(titelOderArt(x));
        return QString::number(id);
    };
    Ersatzvorschau e;
    for (const Ersatzzeile &z : zeilen) {
        const QString name = titel(z.turnierId);
        if (z.stand == Ersatzzeile::Stand::Uebernehmen) {
            e.vorgesehen.insert(z.turnierId);
            e.ersetzt << name;
            for (const std::string &b : z.bedenken)
                e.ersetzt << QStringLiteral("    ! ") + kernText(b);
        } else if (z.stand == Ersatzzeile::Stand::Begonnen)
            e.bleibt << tr("%1: hat begonnen, Ersatz im Turnierfenster").arg(name);
        else if (z.stand == Ersatzzeile::Stand::Gesperrt)
            e.bleibt << tr("%1: wird gerade an Rechner „%2“ bearbeitet").arg(name, qs(z.rechner));
        else
            e.bleibt << tr("%1: %2 wertet dort schon").arg(name, ersatz);
    }
    return e;
}

QString Personalplantexte::Ersatzvorschau::text(const QString &wer) const
{
    QStringList l{wer};
    if (!ersetzt.isEmpty())
        l << QString() << Personalplantexte::tr("Wird ersetzt:") << ersetzt;
    if (!bleibt.isEmpty())
        l << QString() << Personalplantexte::tr("Bleibt unverändert:") << bleibt;
    return l.join(u'\n');
}

Personalplantexte::Ersatzbedarf Personalplantexte::ersatzbedarf(const Veranstaltung &v, const Personalplan &plan, const std::set<Planperson> &wer)
{
    Ersatzbedarf e;
    QStringList wo;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        if (!brauchtPersonal(v, t) || t.ablauf.zustand == Ablaufzustand::Abgeschlossen || !verhindert(t, plan, wer))
            continue;
        ++e.zahl;
        if (wo.size() < 5)
            wo << anzeigeTitel(t, i);
    }
    if (e.zahl > wo.size())
        wo << QStringLiteral("…");
    if (e.zahl > 0)
        e.meldung = tr("Ersatz nötig in %1 Turnieren: %2. Im Reiter „Turniere“ die Person anklicken, darunter steht, wer passt.").arg(e.zahl).arg(wo.join(QStringLiteral(", ")));
    return e;
}

} // namespace tz
