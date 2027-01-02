#include "leitungsdaten.h"

#include "kern/paarsperre.h"
#include "kern/satz.h"
#include "kern/qsatz.h"
#include "kern/ajs.h"
#include "kern/aufstellung.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/solofinale.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/rundenablauf.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/ablauf.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/vorstellung.h"
#include "server/monitorfolge.h"

#include <QUuid>
#include <QJsonArray>
#include <QStringList>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <vector>

namespace tz {

namespace {

QString q(const std::string &s)
{
    return QString::fromStdString(s);
}

int zahl(std::size_t n)
{
    return static_cast<int>(n);
}

QString personName(const Person &p)
{
    return q((p.vorname + " " + p.nachname)).trimmed();
}

const char *anwesenheitText(const Meldung &m)
{
    if (m.status == Meldestatus::Abgemeldet)
        return SATZTEXT("abgemeldet");
    switch (m.anwesenheit) {
    case Anwesenheit::Anwesend: return SATZTEXT("anwesend");
    case Anwesenheit::FehltEntschuldigt: return SATZTEXT("fehlt entschuldigt");
    case Anwesenheit::FehltUnentschuldigt: return SATZTEXT("fehlt");
    case Anwesenheit::Offen: break;
    }
    return SATZTEXT("offen");
}

// Kennungen der Anwesenheit für das Tablet, in der Reihenfolge von `Anwesenheit`.
constexpr const char *kVermerk[] = {"offen", "anwesend", "entschuldigt", "fehlt"};

std::optional<Anwesenheit> vermerkAus(const QString &s)
{
    for (int i = 0; i < 4; ++i)
        if (s == QLatin1String(kVermerk[i]))
            return static_cast<Anwesenheit>(i);
    return std::nullopt;
}

// Warum sich die Anwesenheit am Tablet nicht (mehr) setzen lässt; leer = geht.
std::string anwesenheitssperre(const Turnier &t)
{
    const Turnierzustand z = turnierstand(t).zustand;
    if (z == Turnierzustand::Ausgefallen)
        return SATZTEXT("Das Turnier fällt aus.");
    if (!t.runden.empty() || z == Turnierzustand::Abgeschlossen)
        return SATZTEXT("Die erste Runde ist angelegt. Anwesenheit ändert jetzt nur der Turnierrechner.");
    return {};
}

QString flaecheText(const Veranstaltung &v, int id)
{
    const Flaeche *f = findeFlaeche(v, id);
    return f ? q(f->kuerzel.empty() ? std::to_string(f->id) : f->kuerzel) : QString();
}

// R2-MT-7: LTV und Nation wie auf den Listen: Nation nur, wenn sie etwas unterscheidet; WDSF nur die Nation.
bool nationZeigen(const Turnier &t, const std::vector<const Verein *> &vereine)
{
    if (verbandDesTurniers(t) == Verband::WDSF)
        return true;
    std::set<std::string> n;
    for (const Verein *v : vereine)
        if (!v->nation.empty())
            n.insert(v->nation);
    return n.size() >= 2;
}

QString land(const Turnier &t, const Verein &v, bool nationen)
{
    QStringList l;
    if (verbandDesTurniers(t) == Verband::DTV && !v.ltv.empty())
        l << q(v.ltv);
    if (nationen && !v.nation.empty())
        l << q(v.nation);
    return l.join(QStringLiteral(" · "));
}

// R4-MT-2: dieselbe Regel für das ganze Turnier, damit jede Liste dasselbe nennt. Ab zwei Nationen hat ein anderer
// gemeldeter Starter eine andere als dieser.
bool nationZeigen(const Veranstaltung &v, const Turnier &t, const Starter &s)
{
    return verbandDesTurniers(t) == Verband::WDSF
           || std::any_of(v.starter.begin(), v.starter.end(), [&](const Starter &x) {
                  return !x.verein.nation.empty() && x.verein.nation != s.verein.nation
                         && std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) { return m.starterId == x.id; });
              });
}

QJsonObject starterJson(const Veranstaltung &v, const Turnier &t, int nummer)
{
    QJsonObject o{{"startnummer", nummer}};
    if (const Starter *s = starterMitNummer(v, t, nummer)) {
        o["name"] = q(anzeigename(*s));
        o["verein"] = q(s->verein.name);
        if (const QString l = land(t, s->verein, nationZeigen(v, t, *s)); !l.isEmpty())
            o["land"] = l;
    }
    return o;
}

int laufendeRunde(const Turnier &t)
{
    const int n = zahl(t.runden.size());
    if (n == 0)
        return -1;
    if (t.ablauf.runde >= 0 && t.ablauf.runde < n)
        return t.ablauf.runde;
    return n - 1;
}

int rundeOderLaufende(const Turnier &t, int runde)
{
    const int n = zahl(t.runden.size());
    return runde >= 0 && runde < n ? runde : laufendeRunde(t);
}

bool istKreuz(const Runde &r)
{
    return erfassungsart(r) == Erfassungsart::Kreuze;
}

// Runden mit Zwischenstand: Kreuze oder absolute Wertung, aus denen sich Starter qualifizieren.
bool hatZwischenstand(const Runde &r)
{
    return istKreuz(r) || (istAjsRunde(r) && istAuswahlrunde(r));
}

// Kombiniertes Turnier (kern/kombiniert.h): die übrigen beteiligten Turniere.
// Das führende trägt Starter und Runden aller; Partner verweisen auf es (`fuehrend`).
void setzeKombination(QJsonObject &o, const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    const Turnier &kopf = f ? *f : t;
    QJsonArray mit;
    if (f)
        mit.append(QJsonObject{{"turnier", q(turnierTitel(v, *f))}});
    for (const Turnier *p : partnerturniere(v, kopf))
        if (p->id != t.id)
            mit.append(QJsonObject{{"turnier", q(turnierTitel(v, *p))}});
    if (!mit.isEmpty())
        o["kombiniertMit"] = mit;
    if (f)
        o["fuehrend"] = f->id;
}

// Stand der Wertung einer Runde.
struct Rundenstand {
    bool fertig = false;   // vollständig und auswertbar
    int erfasst = 0;       // Wertungsrichter mit erfasstem Zettel
    int wertungsrichter = 0;
    QString text;          // „Wertung läuft, 2 von 5 Wertungsrichtern erfasst“
};

Rundenstand standDer(const Turnier &t, const Runde &r)
{
    Rundenstand s;
    const auto &wr = effektiveWertungsrichter(t, r);
    s.wertungsrichter = zahl(wr.size());
    for (int id : wr)
        s.erfasst += zettelErfasst(t, r, id) ? 1 : 0; // nicht bei AJS
    // Baustein der Runde (kern/verfahren.h). Kreuzsummen sind immer verwendbar;
    // eine Kreuzrunde ist erst fertig, wenn alle Kreuze erfasst sind.
    const Rundenergebnis e = werteRunde(t, r);
    s.fertig = erfassungsart(r) == Erfassungsart::Kreuze ? e.vollstaendig : e.auswertbar;
    if (s.fertig)
        s.text = QSATZ("ausgewertet");
    else if (r.eingabeart == Eingabeart::Kreuzsumme && istKreuz(r))
        s.text = QSATZ("Wertung läuft (Kreuzsummen offen)");
    else if (istAjsRunde(r)) { // ein Zettel je Wertungsrichter und Tanz, wie im Ablauf
        const AjsZettelstand z = ajsZettelstandDerRunde(t, r);
        s.text = QSATZ("Wertung läuft, %1 von %2 Zetteln erfasst").arg(z.ist).arg(z.soll);
    }
    else
        s.text = QSATZ("Wertung läuft, %1 von %2 Wertungsrichtern erfasst").arg(s.erfasst).arg(s.wertungsrichter);
    return s;
}

// R2-MT-11: Wer fehlt noch? Bei absoluter Wertung je Tanz, deshalb alle mit mindestens einem offenen Zettel.
QString fehlendeZettel(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    QStringList l;
    // R4-MT-4: Kreuzsummen je Paar haben keinen Zettel je Wertungsrichter, die vom Summenzettel schon.
    const bool summen = r.eingabeart == Eingabeart::Kreuzsumme && istKreuz(r);
    if (summen && r.maske != Eingabemaske::Summenzettel)
        return {};
    const auto &wr = effektiveWertungsrichter(t, r);
    for (std::size_t i = 0; i < wr.size(); ++i) {
        bool fehlt = summen ? !summenzettelErfasst(t, r, wr[i]) : !zettelErfasst(t, r, wr[i]);
        if (istAjsRunde(r)) {
            fehlt = false;
            for (std::size_t d = 0; d < effektiveTaenze(t, r).size(); ++d)
                fehlt = fehlt || !ajsZettelstand(t, r, wr[i], static_cast<int>(d)).vollstaendig();
        }
        if (fehlt) {
            const Wertungsrichter *w = findeWertungsrichter(v, wr[i]);
            l << (w && !w->kennung.empty() ? q(w->kennung) : QString(QChar(u'A' + static_cast<int>(i) % 26)));
        }
    }
    return l.join(QStringLiteral(", "));
}

QJsonArray rundenListe(const Veranstaltung &v, const Turnier &t)
{
    QJsonArray a;
    const int aktuell = laufendeRunde(t);
    for (int i = 0; i < zahl(t.runden.size()); ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        const Rundenstand s = standDer(t, r);
        QJsonObject o{{"index", i},
                             {"name", q(rundenName(t, i))},
                             {"endrunde", istPlatzierungsrunde(r)},
                             {"absolut", istAjsRunde(r)},
                             {"paare", gestartetePaare(t, r)},
                             {"stand", s.text},
                             {"fertig", s.fertig},
                             {"laufend", i == aktuell}};
        if (const QString fehlen = s.fertig ? QString() : fehlendeZettel(v, t, r); !fehlen.isEmpty())
            o["fehlen"] = fehlen;
        a.append(o);
    }
    return a;
}

QJsonObject teilStarter(const Veranstaltung &v, const Turnier &t, bool setzen)
{
    std::vector<const Meldung *> liste;
    for (const Meldung &m : t.meldungen)
        liste.push_back(&m);
    std::sort(liste.begin(), liste.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    const std::string sperre = setzen ? anwesenheitssperre(t) : std::string();
    QJsonArray zeilen;
    int anwesend = 0, gemeldet = 0;
    for (const Meldung *m : liste) {
        QJsonObject o = starterJson(v, t, m->startnummer);
        o["anwesenheit"] = QString::fromUtf8(anwesenheitText(*m));
        if (setzen && sperre.empty() && m->status != Meldestatus::Abgemeldet) {
            o["id"] = m->starterId;
            o["vermerk"] = QString::fromLatin1(kVermerk[static_cast<int>(m->anwesenheit)]);
            // Gebucht wird nur dieses Turnier: sagen, wo das Paar am selben Tag noch offen ist.
            QJsonArray weitere;
            for (const Turnier &x : v.turniere)
                if (x.id != t.id && x.datum == t.datum && anwesenheitssperre(x).empty()
                    && std::any_of(x.meldungen.begin(), x.meldungen.end(), [&](const Meldung &y) {
                           return y.starterId == m->starterId && y.status != Meldestatus::Abgemeldet && y.anwesenheit == Anwesenheit::Offen;
                       }))
                    weitere.append(QJsonObject{{"turnier", q(turnierTitel(v, x))}});
            if (!weitere.isEmpty())
                o["weitere"] = weitere;
        }
        zeilen.append(o);
        gemeldet += m->status != Meldestatus::Abgemeldet ? 1 : 0;
        anwesend += m->status != Meldestatus::Abgemeldet && m->anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
    }
    QJsonObject o{{"teil", "starter"}, {"zeilen", zeilen}, {"gemeldet", gemeldet}, {"anwesend", anwesend}};
    if (!sperre.empty())
        o["hinweis"] = q(sperre);
    return o;
}

// Als Liste: Die englische Antwort übersetzt jeden Tanz für sich (R4-MT-5).
QJsonArray tanzfolge(const Turnier &t, const Runde &r)
{
    QJsonArray l;
    for (const auto &tanz : effektiveTaenze(t, r))
        l.append(q(tanz));
    return l;
}

// MT3-4: Angesetzte, noch nicht ausgewertete Stichrunden jeder Art, auch die nur um die Meisterschaft.
void setzeStichrunden(QJsonObject &o, const Veranstaltung &v, const Turnier &t)
{
    QJsonArray offen;
    for (const Stichrunde &s : t.stichrunden) {
        if (stichrundeUeberholt(t, s) || werteStichrundeImTurnier(t, s, regelnDesTurniers(v, t)).auswertbar)
            continue;
        QJsonArray paare, taenze;
        for (int nr : s.startnummern)
            paare.append(starterJson(v, t, nr));
        for (const std::string &tanz : taenzeDerStichrunde(t, s))
            taenze.append(q(tanz));
        offen.append(QJsonObject{{"rundenname", q(stichrundenName(s))}, {"taenze", taenze}, {"zeilen", paare}});
    }
    if (!offen.isEmpty())
        o["stichrunden"] = offen;
}

QJsonObject teilVorstellung(const Veranstaltung &v, const Turnier &t, int ri)
{
    // Die antretenden Paare der gewählten Runde, vor der ersten Runde alle startenden.
    // Dieselbe Herleitung wie die gedruckte Vorstellungsliste (kern/vorstellung.h).
    const Vorstellung vor = vorstellung(t, ri);
    const QString grundlage = vor.rundenIndex >= 0 ? q(rundenName(t, vor.rundenIndex)) : QSATZ("alle Starter");
    QJsonArray zeilen;
    std::vector<const Verein *> vereine;
    for (int nr : vor.startnummern)
        if (const Starter *s = starterMitNummer(v, t, nr))
            vereine.push_back(&s->verein);
    const bool nationen = nationZeigen(t, vereine);
    for (int nr : vor.startnummern) {
        QJsonObject o{{"startnummer", nr}};
        if (const Starter *s = starterMitNummer(v, t, nr)) {
            if (!s->teamname.empty())
                o["teamname"] = q(s->teamname);
            const QString a = personName(s->partner), b = personName(s->partnerin);
            if (!a.isEmpty())
                o["partner"] = a;
            if (!b.isEmpty() && s->art == StarterArt::Paar)
                o["partnerin"] = b;
            o["verein"] = q(s->verein.name);
            if (const QString l = land(t, s->verein, nationen); !l.isEmpty())
                o["land"] = l;
        }
        zeilen.append(o);
    }
    QJsonObject o{{"teil", "vorstellung"}, {"runde", vor.rundenIndex}, {"grundlage", grundlage}, {"ausgelost", vor.aufrufreihenfolge}, {"zeilen", zeilen}};
    if (vor.rundenIndex >= 0) // R2-MT-6
        o["tanzfolge"] = tanzfolge(t, t.runden[static_cast<std::size_t>(vor.rundenIndex)]);
    setzeStichrunden(o, v, t);
    return o;
}

// Finale mit Solotänzen: je Solotanz die Startfolge, ein Paar je Kasten.
QJsonArray solofolgen(const Turnier &t, const Runde &r)
{
    const auto &namen = effektiveTaenze(t, r);
    QJsonArray taenze;
    for (std::size_t d = 0; d < namen.size(); ++d) {
        QJsonArray folge;
        for (int nr : solofolge(t, r, static_cast<int>(d)))
            folge.append(QJsonArray{nr});
        if (!folge.isEmpty())
            taenze.append(QJsonObject{{"tanz", QSATZ("%1 (solo)").arg(q(namen[d]))}, {"solo", true}, {"gruppen", folge}});
    }
    return taenze;
}

// Gruppen eines Tanzes ohne die Ausgefallenen: Sie behalten nur ihren Platz für die Rücknahme.
QJsonArray gruppenOhneAusgefallene(const std::vector<std::vector<int>> &los, const std::vector<int> &da)
{
    const bool startfolge = std::all_of(los.begin(), los.end(), [](const auto &g) { return g.size() <= 1; });
    QJsonArray gruppen;
    for (const auto &g : los) {
        QJsonArray n;
        for (int nr : g)
            if (std::find(da.begin(), da.end(), nr) != da.end())
                n.append(nr);
        if (!n.isEmpty() || !startfolge) // eine Startfolge rückt auf, Gruppen behalten ihre Nummer
            gruppen.append(n);
    }
    return gruppen;
}

QJsonObject ausgelosterTanz(const Turnier &t, const Runde &r, std::size_t d)
{
    const auto &namen = effektiveTaenze(t, r);
    const QString name = !r.auslosung.jeTanz ? QSATZ("alle Tänze")
                         : d < namen.size()  ? q(namen[d])
                                             : QSATZ("Tanz %1").arg(d + 1);
    QJsonObject tanz{{"tanz", name}, {"gruppen", gruppenOhneAusgefallene(r.auslosung.gruppen[d], antretendePaare(r))}};
    QJsonArray ausgefallen; // R2-MT-10: erst ab diesem oder einem früheren Tanz nicht mehr dabei
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz > 0 && (!r.auslosung.jeTanz || a.abTanz <= static_cast<int>(d)))
            ausgefallen.append(a.startnummer);
    if (!ausgefallen.isEmpty())
        tanz["ausgefallen"] = ausgefallen;
    return tanz;
}

QJsonObject teilAuslosung(const Turnier &t, int ri)
{
    QJsonObject o{{"teil", "auslosung"}, {"runde", ri}};
    if (ri < 0) {
        o["grund"] = QSATZ("Runde noch nicht ausgelost");
        return o;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    o["rundenname"] = q(rundenName(t, ri));
    o["tanzfolge"] = tanzfolge(t, r);
    if (!hatAuslosung(r)) {
        o["grund"] = QSATZ("Runde noch nicht ausgelost");
        return o;
    }
    o["passt"] = auslosungPasst(t, r);
    if (!r.auslosung.zeitpunkt.empty())
        o["zeitpunkt"] = q(r.auslosung.zeitpunkt); // R2-MT-12: überholte Zettel erkennen
    o["jeTanz"] = r.auslosung.jeTanz;
    if (hatSolotaenze(t, r)) {
        o["taenze"] = solofolgen(t, r);
        return o;
    }
    QJsonArray taenze;
    const std::size_t anzahl = r.auslosung.jeTanz ? r.auslosung.gruppen.size() : std::min<std::size_t>(1, r.auslosung.gruppen.size());
    for (std::size_t d = 0; d < anzahl; ++d)
        taenze.append(ausgelosterTanz(t, r, d));
    o["taenze"] = taenze;
    return o;
}

// Was der Zwischenstand einer Auswahlrunde je Paar zeigt: Kreuze oder Punkte.
class Kreuzanzeige {
public:
    Kreuzanzeige(const Turnier &t, const Runde &r, bool fertig)
        : m_t(t), m_r(r), m_summiert(!r.kreuzeAusRunden.empty())
    {
        // AJS 3.0: Gesamtpunkte in Tausendsteln statt der Kreuzsumme. AJS 24 zählt Kreuze.
        const bool ajs = istAjsRunde(r);
        m_punkte = ajs && !ajsMitSkating(r.ajs.regeln);
        if (!fertig)
            return;
        std::vector<int> summen;
        if (ajs)
            for (const AjsPaarergebnis &p : werteAjsRunde(t, r).paare)
                summen.push_back(p.gesamt);
        else
            summen = wertungskreuze(t, r);
        for (std::size_t i = 0; i < r.startnummern.size() && i < summen.size(); ++i)
            m_kreuze[r.startnummern[i]] = summen[i];
    }

    bool punkte() const { return m_punkte; }
    // Diamond Cup: Über Weiterkommen und Platz entscheidet die Summe mehrerer Runden, „23 (12 + 11)“.
    bool summiert() const { return m_summiert; }
    bool hat(int nr) const { return m_kreuze.count(nr) > 0; }
    int summe(int nr) const
    {
        const auto k = m_kreuze.find(nr);
        return k == m_kreuze.end() ? 0 : k->second;
    }
    QJsonValue wert(int x) const { return m_punkte ? QJsonValue(q(ajsPunkteText(x))) : QJsonValue(x); }
    QJsonValue fuer(int nr) const { return m_summiert ? QJsonValue(q(wertungskreuzeText(m_t, m_r, nr))) : wert(summe(nr)); }

private:
    const Turnier &m_t;
    const Runde &m_r;
    bool m_punkte = false, m_summiert = false;
    std::map<int, int> m_kreuze;
};

// Paare mit ihren Kreuzen, soweit vorhanden.
QJsonArray kreuzzeilen(const Veranstaltung &v, const Turnier &t, const std::vector<int> &feld, const Kreuzanzeige &k)
{
    QJsonArray zeilen;
    for (int nr : feld) {
        QJsonObject z = starterJson(v, t, nr);
        if (k.hat(nr))
            z["kreuze"] = k.fuer(nr);
        zeilen.append(z);
    }
    return zeilen;
}

// Ausgewertet, Schnitt noch offen: nur die Kreuzsummen, kein Weiter/Raus.
QJsonArray offeneKreuzsummen(const Veranstaltung &v, const Turnier &t, const Runde &r, const Kreuzanzeige &k)
{
    std::vector<int> folge(r.startnummern);
    std::stable_sort(folge.begin(), folge.end(), [&](int a, int b) { return k.summe(a) != k.summe(b) ? k.summe(a) > k.summe(b) : a < b; });
    QJsonArray zeilen;
    for (int nr : folge) {
        QJsonObject z = starterJson(v, t, nr);
        z["kreuze"] = k.fuer(nr);
        zeilen.append(z);
    }
    return zeilen;
}

QJsonArray ausgeschiedeneZeilen(const Veranstaltung &v, const Turnier &t, int ri, const Kreuzanzeige &k)
{
    QJsonArray zeilen;
    for (const AusgeschiedenesPaar &p : ausgeschiedenePaare(t, ri)) {
        QJsonObject z = starterJson(v, t, p.startnummer);
        z["platz"] = p.platzVon > 0 ? q(platzText(Platzbereich{p.platzVon, p.platzBis})) : QStringLiteral("disq.");
        if (!p.ohneKreuze)
            z["kreuze"] = k.summiert() ? k.fuer(p.startnummer) : k.wert(p.kreuze);
        zeilen.append(z);
    }
    return zeilen;
}

// Kleines Finale, Platzierungsrunde, Hoffnungsrunde: Diese Paare tanzen noch und sind nicht ausgeschieden.
QJsonArray zweiteRunden(const Veranstaltung &v, const Turnier &t, int ri, const Kreuzanzeige &k)
{
    QJsonArray weitere;
    for (int j : rundenDerUebrigen(t, ri)) {
        std::vector<int> feld = t.runden[static_cast<std::size_t>(j)].startnummern;
        std::sort(feld.begin(), feld.end());
        weitere.append(QJsonObject{{"rundenname", q(rundenName(t, j))}, {"ziel", q(rundeMitArtikel(rundenName(t, j)))}, {"zeilen", kreuzzeilen(v, t, feld, k)}});
    }
    return weitere;
}

// Zwischenstand nach der Entscheidung über Auswahlrunde `ri`: wer weiter ist und wer nicht.
void setzeEntscheidung(QJsonObject &o, const Veranstaltung &v, const Turnier &t, int ri, const Kreuzanzeige &k)
{
    std::vector<int> weiter = feldDerGewaehlten(t, ri);
    std::sort(weiter.begin(), weiter.end());
    const int folge = rundeDerGewaehlten(t, ri);
    o["naechste"] = folge >= 0 ? q(rundenName(t, folge)) : QSATZ("nächste Runde");
    o["ziel"] = q(zielDerGewaehlten(t, ri)); // „das Große Finale“, nur für den deutschen Satz
    if (const QJsonArray weitere = zweiteRunden(v, t, ri, k); !weitere.isEmpty())
        o["zweiteRunden"] = weitere;
    if (const std::string w = folgefeldWarnung(t, ri, regelnDesTurniers(v, t)); !w.empty())
        o["warnung"] = q(w);
    if (folgtHoffnungsrunde(t, ri))
        o["hinweis"] = QSATZ("%1 direkt weiter, %2 in der Hoffnungsrunde").arg(weiter.size())
                           .arg(t.runden[static_cast<std::size_t>(ri) + 1].startnummern.size());
    else if (const std::vector<int> direkt = direktQualifizierte(t, ri); !direkt.empty())
        o["hinweis"] = QSATZ("%1 Aufsteiger, dazu %2 direkt Qualifizierte").arg(weiter.size()).arg(direkt.size());
    o["qualifiziert"] = kreuzzeilen(v, t, weiter, k);
    o["ausgeschieden"] = ausgeschiedeneZeilen(v, t, ri, k);
}

// Zwischenstand der Auswahlrunde k (letzte bis zur gewählten Runde).
QJsonObject teilZwischenstand(const Veranstaltung &v, const Turnier &t, int ri)
{
    QJsonObject o{{"teil", "zwischenstand"}};
    int k = ri;
    while (k >= 0 && !hatZwischenstand(t.runden[static_cast<std::size_t>(k)]))
        --k;
    o["runde"] = k;
    if (k < 0) {
        o["grund"] = QSATZ("Keine Vor- oder Zwischenrunde");
        return o;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(k)];
    o["rundenname"] = q(rundenName(t, k));
    setzeStichrunden(o, v, t);
    const Rundenstand s = standDer(t, r);
    const bool entschieden = k + 1 < zahl(t.runden.size());
    // Entschieden (Folgerunde angelegt) zählt auch ohne vollständige Kreuze,
    // z. B. bei übernommenen Runden; Kreuzsummen dann nur, soweit vorhanden.
    if (!s.fertig && !entschieden) {
        o["grund"] = s.text;
        return o;
    }
    const Kreuzanzeige kreuze(t, r, s.fertig);
    if (kreuze.punkte())
        o["absolut"] = true;
    if (kreuze.summiert())
        o["kreuzeAusRunden"] = static_cast<int>(r.kreuzeAusRunden.size()) + 1;
    o["entschieden"] = entschieden;
    o["aufstieg"] = QSATZ("Aufstiegspunkte werden nicht angezeigt (Berechnung nach Regelfassung abgeschaltet).");
    if (entschieden) {
        setzeEntscheidung(o, v, t, k, kreuze);
    } else {
        o["kreuzsummen"] = offeneKreuzsummen(v, t, r, kreuze);
        o["hinweis"] = QSATZ("Schnitt noch nicht entschieden");
    }
    return o;
}

QJsonArray wrKennungen(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    QJsonArray a;
    int i = 0;
    for (int id : effektiveWertungsrichter(t, r)) {
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        // Ohne Stammdatensatz oder Kennung: Buchstabe nach Reihenfolge.
        a.append(w && !w->kennung.empty() ? q(w->kennung) : QString(QChar(u'A' + i % 26)));
        ++i;
    }
    return a;
}

QString zahlText(double x)
{
    QString s = QString::number(x, 'f', 1);
    if (s.endsWith(QLatin1String(".0")))
        s.chop(2);
    return s.replace(QLatin1Char('.'), QLatin1Char(','));
}

// AJS 24: Kreuze, im Finale die Summe der Tanzplätze.
QString ajsSummentext(const AjsAuswertung &a, const AjsPaarergebnis &p)
{
    if (a.art != AjsErgebnisart::Plaetze)
        return q(ajsErgebnisText(a, p));
    return p.letzter ? QString() : QString::number(p.skating.summe).replace(QLatin1Char('.'), QLatin1Char(','));
}

void setzeAbsoluteWertung(QJsonObject &o, const Veranstaltung &v, const Turnier &t, const Runde &r, const Rundenstand &s)
{
    o["art"] = QStringLiteral("absolut");
    const AjsAuswertung a = werteAjsRunde(t, r);
    if (!a.auswertbar) {
        o["grund"] = a.vollstaendig ? QSATZ("Absolute Wertung mit Fehlern, noch kein Ergebnis") : s.text;
        return;
    }
    if (a.art != AjsErgebnisart::Punkte) // AJS 24
        o["einheit"] = a.art == AjsErgebnisart::Kreuze ? QStringLiteral("kreuze") : QStringLiteral("plaetze");
    QJsonArray zeilen;
    for (std::size_t i : a.rangfolge) {
        const AjsPaarergebnis &p = a.paare[i];
        QJsonObject z = starterJson(v, t, p.startnummer);
        QJsonArray je;
        for (const AjsTanzergebnis &e : p.taenze)
            je.append(q(ajsTanzText(a, e)));
        z["tanzpunkte"] = je;
        z["punkte"] = ajsSummentext(a, p);
        if (ajsEinstufung(r.ajs.regeln)) // Sichtung: Klasse statt Platz
            z["klasse"] = p.klasse.empty() ? QStringLiteral("–") : q(p.klasse);
        else
            z["platz"] = q(platzText(p.platz));
        zeilen.append(z);
    }
    o["zeilen"] = zeilen;
}

// Wertungen des Paares `i` in einem Tanz, je Wertungsrichter.
QJsonArray paarwertungen(const std::vector<std::vector<int>> &tanz, std::size_t i)
{
    QJsonArray w;
    if (i < tanz.size())
        for (int x : tanz[i])
            w.append(x);
    return w;
}

void setzeKreuze(QJsonObject &o, const Runde &r, const Rundenstand &s)
{
    o["art"] = QStringLiteral("kreuze");
    if (!s.fertig) {
        o["grund"] = s.text;
        return;
    }
    const auto kreuze = effektiveKreuze(r);
    const auto summen = kreuzsummenDerRunde(r);
    const bool nurSumme = r.eingabeart == Eingabeart::Kreuzsumme;
    o["nurSumme"] = nurSumme;
    QJsonArray zeilen;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        QJsonObject z{{"startnummer", r.startnummern[i]}};
        if (!nurSumme) {
            QJsonArray je;
            for (const auto &tanz : kreuze)
                je.append(paarwertungen(tanz, i));
            z["werte"] = je;
        }
        z["summe"] = i < summen.size() ? summen[i] : 0;
        zeilen.append(z);
    }
    o["zeilen"] = zeilen;
}

// Platz in der Endrunde; nach einer Disqualifikation aufgerückt (WDSF).
void setzeEndrundenplatz(QJsonObject &z, const Endplatz &p, const Gesamtergebnis &gesamt, int startnummer)
{
    const auto mitStern = [](double platz, bool geteilt) { return zahlText(platz) + (geteilt ? QStringLiteral("*") : QString()); };
    QString platz = mitStern(p.platz, p.geteilt);
    bool geteilt = p.geteilt;
    for (const Ergebniszeile &x : gesamt.zeilen) {
        const bool disqualifiziert = x.status == Ergebnisstatus::Disqualifiziert;
        if (x.startnummer != startnummer || (!disqualifiziert && x.platz.ohnePlatz()))
            continue;
        geteilt = x.platz.geteilt();
        platz = disqualifiziert ? q(platzMitStatus(x)) : mitStern((x.platz.von + x.platz.bis) / 2.0, geteilt);
    }
    z["platz"] = platz;
    z["geteilt"] = geteilt;
}

QJsonObject endrundenzeile(const Endrundenauswertung &e, const Gesamtergebnis &gesamt, int startnummer, std::size_t i)
{
    QJsonObject z{{"startnummer", startnummer}};
    QJsonArray je, tanzplaetze;
    for (std::size_t d = 0; d < e.wertungen.size(); ++d) {
        je.append(paarwertungen(e.wertungen[d], i));
        tanzplaetze.append(d < e.ergebnis.tanzplaetze.size() && i < e.ergebnis.tanzplaetze[d].size()
                               ? zahlText(e.ergebnis.tanzplaetze[d][i])
                               : QString());
    }
    const Endplatz &p = e.ergebnis.plaetze[i];
    z["werte"] = je;
    z["tanzplaetze"] = tanzplaetze;
    z["summe"] = zahlText(p.summe);
    setzeEndrundenplatz(z, p, gesamt, startnummer);
    if (p.regel == 10 || p.regel == 11)
        z["regel"] = p.regel;
    return z;
}

void setzeEndrunde(QJsonObject &o, const Veranstaltung &v, const Turnier &t, const Runde &r, const Rundenstand &s)
{
    o["art"] = QStringLiteral("endrunde");
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    if (!e.auswertbar) {
        const std::string mangel = zettelmaengelText(v, t, r); // nennt die Kennung statt „WR 3“
        o["grund"] = e.vollstaendig && !e.fehler.empty()
                         ? QSATZ("Eingaben fehlerhaft: %1").arg(q(mangel.empty() ? e.fehler.front() : mangel))
                         : s.text;
        return;
    }
    QJsonArray zeilen;
    QStringList regeln;
    const Gesamtergebnis gesamt = gesamtergebnisOhneStichrunden(t, &regelnDesTurniers(v, t));
    for (std::size_t i : endrundenAnzeigefolge(t, r, e.ergebnis.plaetze)) {
        const QJsonObject z = endrundenzeile(e, gesamt, r.startnummern[i], i);
        if (z.contains(QStringLiteral("regel")))
            regeln << QSATZ("Nr. %1: Regel %2").arg(r.startnummern[i]).arg(z["regel"].toInt());
        zeilen.append(z);
    }
    o["zeilen"] = zeilen;
    if (!regeln.isEmpty())
        o["skating"] = QSATZ("Skating-Regeln entschieden – %1").arg(regeln.join(QStringLiteral(", ")));
    QJsonArray hinweise;
    for (const auto &h : e.hinweise)
        hinweise.append(q(h));
    o["hinweise"] = hinweise;
}

QJsonObject teilWertung(const Veranstaltung &v, const Turnier &t, int ri)
{
    QJsonObject o{{"teil", "wertung"}, {"runde", ri}};
    if (ri < 0) {
        o["grund"] = QSATZ("Noch keine Wertungen erfasst");
        return o;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    o["rundenname"] = q(rundenName(t, ri));
    QJsonArray taenze;
    for (const auto &name : effektiveTaenze(t, r))
        taenze.append(q(name));
    o["taenze"] = taenze;
    o["wertungsrichter"] = wrKennungen(v, t, r);
    const Rundenstand s = standDer(t, r);
    o["stand"] = s.text;
    if (istAjsRunde(r))
        setzeAbsoluteWertung(o, v, t, r, s);
    else if (istKreuz(r))
        setzeKreuze(o, r, s);
    else
        setzeEndrunde(o, v, t, r, s);
    return o;
}

// R2-MT-4: Aufruffolge der Siegerehrung wie auf der Siegerehrungsliste, letzter Platz zuerst.
QJsonArray siegerehrungsfolge(const Veranstaltung &v, const Turnier &t)
{
    const Turnierendstand stand = endstandDesTurniers(v, t);
    std::vector<std::pair<int, int>> folge; // Platz, Startnummer
    for (const Ergebniszeile &z : stand.ergebnis.zeilen)
        if (stehtAufSiegerehrungsliste(stand, z) && z.status == Ergebnisstatus::Platziert && !z.platz.ohnePlatz())
            folge.emplace_back(z.platz.von, z.startnummer);
    std::sort(folge.begin(), folge.end(), [](const auto &a, const auto &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    QJsonArray a;
    for (const auto &[platz, nr] : folge)
        a.append(nr);
    return a;
}

QJsonObject teilErgebnis(const Veranstaltung &v, const Turnier &t)
{
    QJsonObject o{{"teil", "ergebnis"}};
    if (!endrundeAuswertbar(t)) {
        o["grund"] = QSATZ("Endrunde noch nicht ausgewertet");
        return o;
    }
    o["abgeschlossen"] = ergebnisFreigegeben(t);
    const bool steht = ergebnisFreigegeben(t) || anzeigestand(v, t).endeOffen;
    o["steht"] = steht;
    QJsonArray zeilen;
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    const Gesamtergebnis g = nachKlassen(t, gesamtergebnisImTurnier(t, regeln));
    if (istSichtung(t)) { // Klassen statt Plätzen (TAF F.2.8.10)
        const std::map<int, std::string> klassen = sichtungsklassen(t);
        for (const Ergebniszeile &e : g.zeilen) {
            QJsonObject z = starterJson(v, t, e.startnummer);
            const auto k = klassen.find(e.startnummer);
            z["klasse"] = k == klassen.end() ? QStringLiteral("–") : q(k->second);
            zeilen.append(z);
        }
        o["sichtung"] = true;
        o["zeilen"] = zeilen;
        return o;
    }
    for (const Ergebniszeile &e : g.zeilen) {
        QJsonObject z = starterJson(v, t, e.startnummer);
        z["platz"] = q(platzMitStatus(e));
        z["geteilt"] = e.platz.geteilt();
        zeilen.append(z);
    }
    o["zeilen"] = zeilen;
    if (steht)
        o["siegerehrung"] = siegerehrungsfolge(v, t);
    // Derselbe Grund wie auf der Siegerehrungsliste: Die Plätze gelten noch nicht. Dazu, wer die offene Stichrunde tanzt.
    if (const std::string w = stichrundeHaeltErgebnisAuf(t, regeln); !w.empty()) {
        o["warnung"] = q(w);
    }
    setzeStichrunden(o, v, t);
    // Kombiniertes Turnier: Plätze je Turnier für die Siegerehrung.
    QJsonArray teile;
    for (const Teilergebnis &te : teilergebnisse(v, t, g)) {
        const auto u = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == te.turnierId; });
        QJsonArray plaetze;
        for (const Teilzeile &x : te.zeilen) {
            QJsonObject z = starterJson(v, t, x.startnummer);
            const std::string platz = teilplatzText(g, x);
            z["platz"] = platz.empty() ? QStringLiteral("–") : q(platz);
            z["geteilt"] = x.turnier.geteilt();
            plaetze.append(z);
        }
        QJsonObject teil{{"turnier", q(u == v.turniere.end() ? te.titel : turnierTitel(v, *u))}, {"zeilen", plaetze}};
        if (steht && u != v.turniere.end())
            teil["siegerehrung"] = siegerehrungsfolge(v, *u);
        teile.append(teil);
    }
    if (!teile.isEmpty())
        o["teilergebnisse"] = teile;
    return o;
}

// Welche Reiter haben Daten? Grund, wenn nicht.
QJsonObject reiterStand(const Turnier &t)
{
    const auto eintrag = [](bool daten, const char *grund) {
        return daten ? QJsonObject{{"daten", true}} : QJsonObject{{"daten", false}, {"grund", QString::fromUtf8(grund)}};
    };
    bool auslosung = false, zwischen = false, wertung = false;
    for (const Runde &r : t.runden) {
        auslosung = auslosung || hatAuslosung(r);
        zwischen = zwischen || (hatZwischenstand(r) && (standDer(t, r).fertig || &r != &t.runden.back()));
        wertung = wertung || !ohneWertungen(r) || !r.ajs.wertungen.empty()
                  || std::any_of(r.kreuzsummen.begin(), r.kreuzsummen.end(), [](int x) { return x >= 0; });
    }
    return QJsonObject{{"starter", eintrag(!t.meldungen.empty(), SATZTEXT("Keine Meldungen"))},
                       {"auslosung", eintrag(auslosung, SATZTEXT("Runde noch nicht ausgelost"))},
                       {"zwischenstand", eintrag(zwischen, SATZTEXT("Noch keine Kreuzrunde ausgewertet"))},
                       {"wertung", eintrag(wertung, SATZTEXT("Noch keine Wertungen erfasst"))},
                       {"ergebnis", eintrag(endrundeAuswertbar(t), SATZTEXT("Endrunde noch nicht ausgewertet"))},
                       {"vorstellung", eintrag(!t.meldungen.empty(), SATZTEXT("Keine Meldungen"))}};
}

} // namespace

std::string leitungsTag(const Veranstaltung &v, const std::string &heute)
{
    std::vector<std::string> tage;
    for (const auto &tag : turniereNachTagen(v))
        if (!tag.first.empty())
            tage.push_back(tag.first);
    if (tage.empty())
        return heute;
    for (const std::string &d : tage)
        if (d >= heute)
            return d; // heute oder der nächste Turniertag
    return tage.back();
}

namespace {

QJsonObject uebersichtszeile(const Veranstaltung &v, const Turnier &t)
{
    // Partner eines kombinierten Turniers: Stand und Starter stehen im führenden.
    const Turnier *f = fuehrendesTurnier(v, t);
    const Turnier &x = f ? *f : t;
    const Turnierstand st = turnierstand(x);
    int gemeldet = 0, anwesend = 0;
    for (const Meldung &m : x.meldungen) {
        if (m.status == Meldestatus::Abgemeldet || (f && ursprungDerMeldung(x, m) != t.id))
            continue;
        ++gemeldet;
        anwesend += m.anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
    }
    const int ri = laufendeRunde(x);
    QJsonObject o{{"id", t.id},
                  {"titel", q(turnierTitel(v, t))},
                  {"uhrzeit", q(t.uhrzeit)},
                  {"datum", q(t.datum)},
                  {"flaeche", flaecheText(v, t.flaecheId)},
                  {"zustand", QString::fromUtf8(zustandText(st.zustand))},
                  {"kurz", q(st.kurz)},
                  {"runde", ri >= 0 && st.zustand == Turnierzustand::Laeuft ? q(rundenName(x, ri)) : QString()},
                  {"starter", gemeldet},
                  {"anwesend", anwesend}};
    setzeKombination(o, v, t);
    return o;
}

// Funktionäre nach Aufgabe (frei geführte Bezeichnung), Reihenfolge des ersten Auftretens.
QJsonArray funktionenNachAufgabe(const Veranstaltung &v)
{
    std::vector<std::pair<std::string, QJsonArray>> aufgaben;
    for (const Funktionaer &f : v.funktionaere) {
        const std::string aufgabe = f.funktion.empty() ? satz("ohne Aufgabe") : f.funktion;
        auto it = std::find_if(aufgaben.begin(), aufgaben.end(), [&](const auto &a) { return a.first == aufgabe; });
        if (it == aufgaben.end()) {
            aufgaben.emplace_back(aufgabe, QJsonArray());
            it = aufgaben.end() - 1;
        }
        it->second.append(QJsonObject{{"name", q(f.name)}, {"verein", q(f.verein.name)}});
    }
    QJsonArray funktionen;
    for (const auto &a : aufgaben)
        funktionen.append(QJsonObject{{"aufgabe", q(a.first)}, {"personen", a.second}});
    return funktionen;
}

QJsonArray besetzteRollen(const Veranstaltung &v, const Turnier &t)
{
    QJsonArray rollen;
    const auto rolle = [&](const char *was, int id) {
        if (const Funktionaer *f = findeFunktionaer(v, id); f && !f->name.empty())
            rollen.append(QJsonObject{{"aufgabe", QString::fromUtf8(was)}, {"name", q(f->name)}});
    };
    rolle(leiterbezeichnung(t).c_str(), t.rollen.turnierleiterId);
    for (int id : t.rollen.beisitzerIds)
        rolle(SATZTEXT("Beisitzer"), id);
    for (int id : t.rollen.protokollIds)
        rolle(SATZTEXT("Protokoll"), id);
    rolle(SATZTEXT("Chairperson"), t.rollen.chairmanId);
    for (int id : t.rollen.musikIds)
        rolle(SATZTEXT("Musik/DJ"), id);
    return rollen;
}

QJsonArray wertungsgericht(const Veranstaltung &v, const Turnier &t)
{
    // MT3-3: Gemeinsam getanzt gilt das Gericht des führenden Turniers; Ausgefallene sind gekennzeichnet.
    const Turnier *f = fuehrendesTurnier(v, t);
    const Turnier &getanzt = f ? *f : t;
    const auto &aus = getanzt.ablauf.ajsAusgefallen;
    std::vector<const Wertungsrichter *> richter;
    std::vector<const Verein *> vereine;
    for (int id : getanzt.wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id)) {
            richter.push_back(w);
            vereine.push_back(&w->verein);
        }
    const bool nationen = nationZeigen(t, vereine);
    QJsonArray gericht;
    for (const Wertungsrichter *w : richter) {
        QJsonObject o{{"kennung", q(w->kennung)}, {"name", q(w->name)}, {"verein", q(w->verein.name)}};
        if (const QString l = land(t, w->verein, nationen); !l.isEmpty())
            o["land"] = l;
        if (std::find(aus.begin(), aus.end(), w->id) != aus.end())
            o["ausgefallen"] = true;
        gericht.append(o);
    }
    return gericht;
}

} // namespace

QJsonObject leitungUebersicht(const Veranstaltung &v, const std::string &heute, int flaecheId)
{
    const std::string tag = leitungsTag(v, heute);
    QJsonArray turniere;
    for (const auto &eintrag : turniereNachTagen(v)) {
        if (!eintrag.first.empty() && eintrag.first != tag)
            continue;
        for (int i : eintrag.second) {
            const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
            if (flaecheId <= 0 || t.flaecheId == flaecheId)
                turniere.append(uebersichtszeile(v, t));
        }
    }
    QJsonArray flaechen;
    for (const Flaeche &f : v.flaechen)
        flaechen.append(QJsonObject{{"id", f.id}, {"kuerzel", q(f.kuerzel)}});
    return QJsonObject{{"titel", q(v.titel)}, {"tag", q(tag)}, {"flaechen", flaechen}, {"turniere", turniere}};
}

QJsonObject leitungBesetzung(const Veranstaltung &v)
{
    QJsonObject o{{"titel", q(v.titel)}};
    if (!v.veranstalter.name.empty())
        o["veranstalter"] = q(v.veranstalter.name);
    if (!v.ausrichter.name.empty())
        o["ausrichter"] = q(v.ausrichter.name);
    o["funktionen"] = funktionenNachAufgabe(v);
    QJsonArray turniere;
    for (const Turnier &t : v.turniere) {
        const QJsonArray rollen = besetzteRollen(v, t), gericht = wertungsgericht(v, t);
        if (rollen.isEmpty() && gericht.isEmpty())
            continue;
        turniere.append(QJsonObject{{"id", t.id}, {"titel", q(turnierTitel(v, t))}, {"rollen", rollen}, {"wertungsgericht", gericht}});
    }
    o["turniere"] = turniere;
    return o;
}

QJsonObject leitungTurnier(const Veranstaltung &v, const Turnier &t)
{
    const Turnierstand st = turnierstand(t);
    QJsonObject o{{"id", t.id},
                       {"titel", q(turnierTitel(v, t))},
                       {"uhrzeit", q(t.uhrzeit)},
                       {"datum", q(t.datum)},
                       {"flaeche", flaecheText(v, t.flaecheId)},
                       {"zustand", QString::fromUtf8(zustandText(st.zustand))},
                       {"laufendeRunde", laufendeRunde(t)},
                       {"runden", rundenListe(v, t)},
                       {"reiter", reiterStand(t)}};
    setzeKombination(o, v, t);
    return o;
}

QJsonObject leitungTeil(const Veranstaltung &v, const Turnier &t, const QString &teil, int runde, bool anwesenheitSetzen)
{
    const int ri = rundeOderLaufende(t, runde);
    if (teil == QLatin1String("vorstellung"))
        return teilVorstellung(v, t, ri);
    if (teil == QLatin1String("auslosung"))
        return teilAuslosung(t, ri);
    if (teil == QLatin1String("zwischenstand"))
        return teilZwischenstand(v, t, ri);
    if (teil == QLatin1String("wertung"))
        return teilWertung(v, t, ri);
    if (teil == QLatin1String("ergebnis"))
        return teilErgebnis(v, t);
    return teilStarter(v, t, anwesenheitSetzen);
}

std::string leitungAnwesenheit(const Veranstaltung &v, int turnierId, int starterId, const QString &vorher,
                               const QString &neu, const std::string &jetzt, Checkinbuchung &buchung)
{
    const auto alt = vermerkAus(vorher), ziel = vermerkAus(neu);
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == turnierId; });
    if (!alt || !ziel || t == v.turniere.end())
        return SATZTEXT("Die Check-in-Buchung ist nicht lesbar.");
    if (const std::string s = anwesenheitssperre(*t); !s.empty())
        return s;
    const auto m = std::find_if(t->meldungen.begin(), t->meldungen.end(), [&](const Meldung &x) { return x.starterId == starterId; });
    if (m == t->meldungen.end() || m->status == Meldestatus::Abgemeldet)
        return SATZTEXT("Das Paar ist zu diesem Turnier nicht gemeldet.");
    if (m->anwesenheit == *ziel)
        return {}; // doppelt getippt oder schon anderswo eingetragen
    if (m->anwesenheit != *alt)
        return SATZTEXT("Die Anwesenheit wurde inzwischen an anderer Stelle geändert. Bitte den neuen Stand prüfen.");
    buchung.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    buchung.zeitpunkt = jetzt;
    buchung.starterId = starterId;
    buchung.eintraege = {{turnierId, *alt, *ziel}};
    return {};
}

namespace {

// Angetretene Startnummern des Turniers `t`; `x` ist das führende, wenn es gemeinsam getanzt wird.
std::vector<int> oeffentlicheNummern(const Turnier &t, const Turnier &x)
{
    std::vector<int> nummern;
    for (const Meldung &m : x.meldungen)
        if (m.status != Meldestatus::Abgemeldet && m.startnummer > 0 && (&x == &t || ursprungDerMeldung(x, m) == t.id))
            nummern.push_back(m.startnummer);
    std::sort(nummern.begin(), nummern.end());
    return nummern;
}

void sortiereNachNamen(std::vector<int> &nummern, const Veranstaltung &v, const Turnier &t)
{
    const auto schluessel = [&](int nr) {
        const Starter *s = starterMitNummer(v, t, nr);
        return s ? std::tuple(din5007(s->teamname.empty() ? s->partner.nachname : s->teamname), din5007(s->partner.vorname)) : std::tuple<std::string, std::string>();
    };
    std::stable_sort(nummern.begin(), nummern.end(), [&](int a, int b) { return schluessel(a) < schluessel(b); });
}

QJsonObject oeffentlicherStarter(const Veranstaltung &v, const Turnier &t, int nr, bool verdeckt)
{
    QJsonObject s{{"startnummer", verdeckt ? 0 : nr}};
    if (const Starter *st = starterMitNummer(v, t, nr)) {
        s["partner"] = QJsonObject{{"vorname", q(st->partner.vorname)}, {"nachname", q(st->partner.nachname)}};
        s["partnerin"] = QJsonObject{{"vorname", q(st->partnerin.vorname)}, {"nachname", q(st->partnerin.nachname)}};
        if (!st->teamname.empty())
            s["teamname"] = q(st->teamname);
        s["club"] = QJsonObject{{"name", q(st->verein.name)}};
    }
    return s;
}

QJsonObject oeffentlichesTurnier(const Veranstaltung &v, const Turnier &t)
{
    // Partner eines kombinierten Turniers: Stand und Starter stehen im führenden.
    const Turnier *f = fuehrendesTurnier(v, t);
    const Turnier &x = f ? *f : t;
    std::vector<int> nummern = oeffentlicheNummern(t, x);
    // R4-DTV-2: Vor dem Start einer Meisterschaft ohne Startnummer und nach Namen, sonst verriete sie die Reihenfolge.
    // Im führenden Turnier stehen auch die Paare der Partner.
    const auto partner = f ? std::vector<const Turnier *>{} : partnerturniere(v, t);
    const bool verdeckt = startnummernVerdeckt(v, t)
                          || std::any_of(partner.begin(), partner.end(), [&](const Turnier *p) { return startnummernVerdeckt(v, *p); });
    if (verdeckt)
        sortiereNachNamen(nummern, v, x);
    QJsonArray starter;
    for (int nr : nummern)
        starter.append(oeffentlicherStarter(v, x, nr, verdeckt));
    QJsonObject o{{"id", t.id},
                  {"titel", q(turnierTitel(v, t))},
                  {"startgruppe", q(t.startgruppe)},
                  {"startklasse", q(t.startklasse)},
                  {"turnierart", q(t.turnierart)},
                  {"datum", q(t.datum)},
                  {"uhrzeit", q(t.uhrzeit)},
                  {"flaeche", t.flaecheId},
                  {"zustand", QString::fromUtf8(zustandText(turnierstand(x).zustand))},
                  {"starter", starter}};
    setzeKombination(o, v, t);
    return o;
}

} // namespace

QJsonObject oeffentlicheVeranstaltung(const Veranstaltung &alle)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    QJsonArray flaechen, turniere;
    for (const Flaeche &f : v.flaechen)
        flaechen.append(QJsonObject{{"id", f.id}, {"kuerzel", q(f.kuerzel)}});
    for (const Turnier &t : v.turniere)
        turniere.append(oeffentlichesTurnier(v, t));
    return QJsonObject{{"titel", q(v.titel)},
                       {"datumVon", q(v.datumVon)},
                       {"datumBis", q(v.datumBis)},
                       {"flaechen", flaechen},
                       {"turniere", turniere}};
}

} // namespace tz
