// Erzeugung der ESV-Ergebnisdatei. Quellen: docs/schnittstelle-esv.md,
// Abschnitt „Ergebnisdatei“. Alle Plätze, Wertungen und Disqualifikationen
// kommen aus kern/auswertung.h, damit Datei und Ausdrucke übereinstimmen.
#include "esv/esv.h"
#include "kern/qsatz.h"
#include "kern/satz.h"
#include "esv/zuordnung.h"

#include "kern/ajs.h"
#include "kern/equality.h"
#include "kern/aufstellung.h"
#include "kern/formation.h"
#include "kern/doppelstart.h"
#include "kern/eingabemaske.h"
#include "kern/kombiniert.h"
#include "kern/beschluss.h"
#include "kern/auswertung.h"
#include "kern/rundenablauf.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace tz::esv {

bool Ergebnisdatei::fehlerfrei() const
{
    return std::none_of(befunde.begin(), befunde.end(),
                        [](const Befund &b) { return b.schwere == Schwere::Fehler; });
}

QByteArray serialisiere(const QJsonDocument &d)
{
    return d.toJson(QJsonDocument::Compact);
}

// --- Bausteine ---------------------------------------------------------------

namespace {

QJsonValue zahl(double x)
{
    // Ganze Zahlen als Ganzzahl schreiben (1 statt 1.0); JSON kennt keinen
    // Unterschied, Schema-`integer` verlangt aber einen ganzzahligen Wert.
    if (std::floor(x) == x && std::abs(x) < 1e15)
        return static_cast<qint64>(x);
    return x;
}

QJsonValue optZahl(const std::optional<double> &x)
{
    return x ? zahl(*x) : QJsonValue(QJsonValue::Null);
}

QJsonObject zelle(int anzahl, std::optional<int> summe)
{
    QJsonObject o;
    o.insert(QStringLiteral("anzahl"), anzahl);
    o.insert(QStringLiteral("summe"), summe ? QJsonValue(*summe) : QJsonValue(QJsonValue::Null));
    return o;
}

struct Spalte {
    int anzahl = 0;
    int summe = 0;
    bool operator==(const Spalte &) const = default;
};

Spalte spalte(const std::vector<int> &wertungen, int platz)
{
    Spalte s;
    for (int w : wertungen)
        if (w >= 1 && w <= platz) {
            ++s.anzahl;
            s.summe += w;
        }
    return s;
}

// Spiegel von kern/skating.cpp (ordne/loeseAuf), zusätzlich mit Buchführung,
// bis zu welcher Spalte ein Starter betrachtet wurde und wo die Summe zur
// Entscheidung nötig war. Die Plätze werden gegen werteTanz() geprüft.
struct Ausrechnung {
    std::vector<int> letzteSpalte;              // [starter]
    std::vector<std::set<int>> summeNoetig;     // [starter] Spalten
    std::vector<std::vector<int>> gruppen;      // Platzreihenfolge
};

void loeseAuf(const TanzWertungen &w, std::vector<int> gleiche, int platz, int maxPlatz, Ausrechnung &a)
{
    if (gleiche.size() == 1 || platz > maxPlatz) {
        a.gruppen.push_back(std::move(gleiche));
        return;
    }
    for (int s : gleiche) {
        a.letzteSpalte[s] = std::max(a.letzteSpalte[s], platz);
        for (int o : gleiche)
            if (o != s && spalte(w[o], platz).anzahl == spalte(w[s], platz).anzahl)
                a.summeNoetig[s].insert(platz);
    }
    std::stable_sort(gleiche.begin(), gleiche.end(), [&](int x, int y) {
        const Spalte sx = spalte(w[x], platz), sy = spalte(w[y], platz);
        if (sx.anzahl != sy.anzahl)
            return sx.anzahl > sy.anzahl;
        return sx.summe < sy.summe;
    });
    for (size_t i = 0; i < gleiche.size();) {
        size_t j = i + 1;
        while (j < gleiche.size() && spalte(w[gleiche[j]], platz) == spalte(w[gleiche[i]], platz))
            ++j;
        loeseAuf(w, {gleiche.begin() + static_cast<std::ptrdiff_t>(i), gleiche.begin() + static_cast<std::ptrdiff_t>(j)},
                 platz + 1, maxPlatz, a);
        i = j;
    }
}

// Spiegel von kern::ordne. `nurErsteGruppe`: aufhören, sobald die erste
// Gruppe feststeht (so nutzt kern::werteSumme Regel 11).
void ordneVerfolgt(const std::vector<std::vector<int>> &w, std::vector<int> offen, int abPlatz, int maxPlatz,
                   int majoritaet, bool nurErsteGruppe, Ausrechnung &a)
{
    for (int platz = abPlatz; !offen.empty(); ++platz) {
        if (nurErsteGruppe && !a.gruppen.empty())
            break;
        if (platz > maxPlatz) {
            a.gruppen.push_back(offen);
            break;
        }
        std::vector<int> mit, rest;
        for (int s : offen) {
            a.letzteSpalte[s] = std::max(a.letzteSpalte[s], platz);
            (spalte(w[s], platz).anzahl >= majoritaet ? mit : rest).push_back(s);
        }
        if (!mit.empty())
            loeseAuf(w, std::move(mit), platz, maxPlatz, a);
        offen = std::move(rest);
    }
}

Ausrechnung rechneTanz(const TanzWertungen &w)
{
    const int n = static_cast<int>(w.size());
    Ausrechnung a;
    a.letzteSpalte.assign(n, 0);
    a.summeNoetig.assign(n, {});
    if (n == 0)
        return a;
    std::vector<int> offen(n);
    for (int i = 0; i < n; ++i)
        offen[i] = i;
    ordneVerfolgt(w, offen, 1, n, static_cast<int>(w.front().size()) / 2 + 1, false, a);
    return a;
}

// Zellen der Skatingtabelle je Starter: Spalte → {anzahl, summe}.
struct Skatingzellen {
    std::vector<std::map<int, std::pair<int, std::optional<int>>>> regel10, regel11;
};

// Spiegel von kern::werteSumme (Regeln 9–11) mit Buchführung der Zellen, die
// die Ausrechnung tatsächlich betrachtet. Plätze kommen weiter aus kern.
Skatingzellen rechneSkating(const std::vector<std::vector<double>> &tp, const std::vector<TanzWertungen> &wertungen)
{
    const int taenze = static_cast<int>(tp.size());
    const int n = taenze ? static_cast<int>(tp.front().size()) : 0;
    Skatingzellen z;
    z.regel10.resize(n);
    z.regel11.resize(n);
    std::vector<double> summe(n, 0);
    std::vector<std::vector<int>> alle(n);
    for (int t = 0; t < taenze; ++t)
        for (int s = 0; s < n; ++s) {
            summe[s] += tp[t][s];
            alle[s].insert(alle[s].end(), wertungen[t][s].begin(), wertungen[t][s].end());
        }
    const int maj11 = n ? static_cast<int>(alle.front().size()) / 2 + 1 : 1;
    auto r10 = [&](int s, int platz) {
        std::pair<int, double> r{0, 0.0};
        for (int t = 0; t < taenze; ++t)
            if (tp[t][s] <= platz) {
                ++r.first;
                r.second += tp[t][s];
            }
        return r;
    };
    auto verteile = [&](auto &&selbst, std::vector<int> gruppe, int platz) -> void {
        while (gruppe.size() > 1) {
            for (int s : gruppe) {
                const auto r = r10(s, platz);
                bool gleicheAnzahl = false;
                for (int o : gruppe)
                    gleicheAnzahl = gleicheAnzahl || (o != s && r10(o, platz).first == r.first);
                const bool ganz = std::floor(r.second) == r.second;
                z.regel10[s][platz] = {r.first, gleicheAnzahl && ganz ? std::optional<int>(static_cast<int>(r.second))
                                                                      : std::nullopt};
            }
            auto besser = [&](int a, int b) {
                const auto ra = r10(a, platz), rb = r10(b, platz);
                return ra.first != rb.first ? ra.first > rb.first : ra.second < rb.second;
            };
            int best = gruppe.front();
            for (int s : gruppe)
                if (besser(s, best))
                    best = s;
            std::vector<int> beste, rest;
            for (int s : gruppe)
                (r10(s, platz) == r10(best, platz) ? beste : rest).push_back(s);
            const int k = static_cast<int>(beste.size());
            if (k > 1) {
                Ausrechnung a;
                a.letzteSpalte.assign(n, 0);
                a.summeNoetig.assign(n, {});
                ordneVerfolgt(alle, beste, platz, n, maj11, true, a);
                for (int s : beste)
                    for (int c = platz; c <= a.letzteSpalte[s]; ++c) {
                        const Spalte sp = spalte(alle[s], c);
                        z.regel11[s][c] = {sp.anzahl, a.summeNoetig[s].count(c) ? std::optional<int>(sp.summe)
                                                                                : std::nullopt};
                    }
                const std::vector<int> sieger = a.gruppen.empty() ? beste : a.gruppen.front();
                std::erase_if(beste, [&](int s) { return std::find(sieger.begin(), sieger.end(), s) != sieger.end(); });
                selbst(selbst, beste, platz + static_cast<int>(sieger.size()));
            }
            platz += k;
            gruppe = std::move(rest);
        }
    };
    std::vector<int> folge(n);
    for (int i = 0; i < n; ++i)
        folge[i] = i;
    std::stable_sort(folge.begin(), folge.end(), [&](int a, int b) { return summe[a] < summe[b]; });
    for (int i = 0; i < n;) {
        int j = i + 1;
        while (j < n && summe[folge[j]] == summe[folge[i]])
            ++j;
        verteile(verteile, {folge.begin() + i, folge.begin() + j}, i + 1);
        i = j;
    }
    return z;
}

} // namespace

QJsonArray kreuzwertung(const std::vector<WrKreuze> &jeWr, double gesamtsumme)
{
    QJsonArray a;
    for (const WrKreuze &wr : jeWr) {
        QJsonArray z;
        for (const auto &t : wr.taenze)
            z.append(optZahl(t));
        z.append(optZahl(wr.summe));
        a.append(z);
    }
    a.append(zahl(gesamtsumme));
    return a;
}

QJsonArray platzwertung(const std::vector<std::optional<std::vector<int>>> &jeTanzWr,
                        const std::vector<double> &platzziffern)
{
    QJsonArray a;
    double laufend = 0;
    for (size_t d = 0; d < jeTanzWr.size(); ++d) {
        if (!jeTanzWr[d]) {
            a.append(QJsonValue(QJsonValue::Null));
            continue;
        }
        const double pz = d < platzziffern.size() ? platzziffern[d] : 0;
        laufend += pz;
        QJsonArray z;
        for (int m : *jeTanzWr[d])
            z.append(m < 0 ? QJsonValue(QJsonValue::Null) : QJsonValue(m)); // -1 = hat diese Runde nicht gewertet
        z.append(zahl(pz));
        z.append(zahl(laufend));
        a.append(z);
    }
    return a;
}

QJsonArray endrundentabelle(const std::vector<TanzWertungen> &wertungen, std::vector<std::vector<double>> *plaetze)
{
    QJsonArray tabelle;
    if (plaetze)
        plaetze->clear();
    for (const TanzWertungen &w : wertungen) {
        const int n = static_cast<int>(w.size());
        const Ausrechnung a = rechneTanz(w);
        QJsonArray zeilen;
        for (int s = 0; s < n; ++s) {
            QJsonArray z;
            for (int k = 1; k <= n; ++k) {
                if (k > a.letzteSpalte[s]) {
                    z.append(QJsonValue(QJsonValue::Null));
                    continue;
                }
                const Spalte sp = spalte(w[s], k);
                z.append(zelle(sp.anzahl, a.summeNoetig[s].count(k) ? std::optional<int>(sp.summe) : std::nullopt));
            }
            zeilen.append(z);
        }
        tabelle.append(zeilen);
        if (plaetze) {
            std::vector<double> p(n, 0);
            int naechster = 1;
            for (const auto &g : a.gruppen) {
                const double platz = naechster + (static_cast<double>(g.size()) - 1) / 2.0;
                for (int s : g)
                    p[s] = platz;
                naechster += static_cast<int>(g.size());
            }
            plaetze->push_back(p);
        }
    }
    return tabelle;
}

QJsonObject skatingtabelle(const std::vector<std::vector<double>> &tanzplaetze,
                           const std::vector<TanzWertungen> &wertungen, const std::vector<Endplatz> &plaetze)
{
    const Skatingzellen z = rechneSkating(tanzplaetze, wertungen);
    const int n = static_cast<int>(plaetze.size());
    auto tabelle = [&](const auto &zellen, int regel) {
        QJsonArray t;
        for (int s = 0; s < n; ++s) {
            QJsonArray reihe;
            for (int k = 1; k <= n; ++k) {
                const auto it = zellen[s].find(k);
                reihe.append(it == zellen[s].end() ? QJsonValue(QJsonValue::Null)
                                                   : QJsonValue(zelle(it->second.first, it->second.second)));
            }
            const bool bestimmt = !zellen[s].empty() && plaetze[s].regel == regel && !plaetze[s].geteilt;
            QJsonArray zeile;
            zeile.append(reihe);
            zeile.append(bestimmt ? zahl(plaetze[s].platz) : QJsonValue(QJsonValue::Null));
            t.append(zeile);
        }
        return t;
    };
    const bool r11 = std::any_of(plaetze.begin(), plaetze.end(), [](const Endplatz &x) { return x.regel == 11; });
    QJsonObject o;
    o.insert(QStringLiteral("regel10"), tabelle(z.regel10, 10));
    o.insert(QStringLiteral("regel11"), r11 ? QJsonValue(tabelle(z.regel11, 11)) : QJsonValue(QJsonValue::Null));
    return o;
}

// --- Erzeugung -----------------------------------------------------------------

namespace {

QJsonValue nullWert()
{
    return QJsonValue(QJsonValue::Null);
}

// Vermerke des Turnierberichts, die der ESV als Vorkommnis oder Entscheidung zu melden sind (TSO C 16.3.2, C 16.5.1).
// Nicht dabei: was nur die Bedienung des Programms festhält (Testmodus, Regelstand, Assistent, Sterne, Aufstellung aus
// der ESV) und der gewöhnliche Abschluss; der Abschluss trotz offener Punkte ist eine begründete Entscheidung.
bool gehoertZuVorkommnissen(const Vermerk &m)
{
    static const std::set<std::string> arten = {"Wertungsgericht", "Chairperson", "Turnierleitung", "Kontrollkommission", "Entscheidung",
                                                "Schnitt", "Korrektur", "Ausfall", "Nachrücken", "Nachmeldung", "Stichrunde",
                                                "Kreuzvorgabe", "Auslosung", "Tanzfolge", "Paar", "AJS", "Aufstieg durch Beschluss"};
    return arten.contains(m.art) || (m.art == "Abschluss" && m.text.find("Begründung: ") != std::string::npos);
}

QJsonValue textOderNull(const std::string &s)
{
    return s.empty() ? nullWert() : QJsonValue(QString::fromStdString(s));
}

std::optional<int> alsGanzzahl(const std::string &s)
{
    bool ok = false;
    const int x = QString::fromStdString(s).trimmed().toInt(&ok);
    return ok ? std::optional<int>(x) : std::nullopt;
}

QJsonValue wdsfMin(const std::string &s)
{
    if (s.empty())
        return nullWert();
    bool ok = false;
    const qlonglong x = QString::fromStdString(s).trimmed().toLongLong(&ok);
    return ok ? QJsonValue(x) : QJsonValue(QString::fromStdString(s));
}

// Name in einem Feld → Vor- und Nachname: letztes Wort = Nachname.
std::pair<QString, QString> teileName(const std::string &name)
{
    const QString n = QString::fromStdString(name).simplified();
    const qsizetype i = n.lastIndexOf(QLatin1Char(' '));
    if (i < 0)
        return {QString(), n};
    return {n.left(i), n.mid(i + 1)};
}

// ISO-8601 nach Schema `iso8601-date-time-nullable` (Sekunden Pflicht, Zone
// optional). "YYYY-MM-DDTHH:MM" wird um ":00" ergänzt, Leerzeichen statt T
// akzeptiert. Leer/ungültig → null.
QJsonValue zeitpunkt(const std::string &iso, bool *ungueltig)
{
    *ungueltig = false;
    QString s = QString::fromStdString(iso).trimmed();
    if (s.isEmpty())
        return nullWert();
    if (s.size() >= 11 && s.at(10) == QLatin1Char(' '))
        s[10] = QLatin1Char('T');
    static const QRegularExpression ohneSekunden(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}$"));
    if (ohneSekunden.match(s).hasMatch())
        s += QStringLiteral(":00");
    static const QRegularExpression muster(
        QStringLiteral("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2}(?:Z|[\\+\\-]+\\d{2}(:\\d{2})?)?$"));
    if (!muster.match(s).hasMatch()) {
        *ungueltig = true;
        return nullWert();
    }
    return s;
}

class Erzeuger
{
public:
    // `ursprung`: kombiniertes Turnier (F I 6.1) – Upload für dieses
    // Ursprungsturnier aus dem führenden Turnier `t` (nullptr: nicht kombiniert).
    Erzeuger(const Veranstaltung &v, const Turnier &t, const Optionen &o, const Turnier *ursprung = nullptr)
        : v_(v), t_(t), u_(ursprung ? *ursprung : t), kombiniert_(ursprung != nullptr)
    {
        endergebnis_ = o.endergebnis ? *o.endergebnis : endergebnisFuerUnterlagen(t);
    }

    Ergebnisdatei erzeuge();

private:
    void fehler(const QString &s) { befunde_.append({Schwere::Fehler, s}); }
    void hinweis(const QString &s) { befunde_.append({Schwere::Hinweis, s}); }

    QJsonObject funktionaer(const QString &rolle, const QString &kuerzel, const std::string &name,
                            const Verein &verein, const std::string &verbandsId, bool idPflicht);
    QJsonArray funktionaerListe(const QString &rolle, const QString &kuerzelBasis, const std::vector<int> &ids,
                                bool idPflicht);
    QJsonArray wertungsrichter();
    QJsonValue ablauf();
    QJsonObject starter(const Meldung &m);
    QJsonValue wertungDesStarters(int startnummer);
    QJsonValue kreuzrunde(const Runde &r, int idx, int startnummer);
    QJsonValue endrunde(int rundenIndex, int idx);
    QJsonValue endrundentabellen();
    QJsonArray skatingtabellen();
    std::vector<int> reihenfolge(const std::vector<int> &startnummern) const;

    // Zeilen der Tabellen nur für die eigenen Starter (kombiniertes Turnier).
    QJsonArray nurEigeneZeilen(const QJsonArray &zeilen, const std::vector<int> &startnummern) const;
    // Finals einer Formation oder Gruppe: „FA“ (A-Finale) und „FB“ (B-Finale), wenn es beide gibt, sonst „F“.
    QString finalschluessel(int rundenIndex) const;
    // Absolute Wertung: Typ JS, je Starter die Punktsumme der Runde (docs/schnittstelle-esv.md 8.13).
    static bool absolut(const Runde &r) { return erfassungsart(r) == Erfassungsart::AjsWerte; }
    void stichrunden(); // füllt stichrunden_, stichrundentabellen_ und stichrundenwertung_

    const Veranstaltung &v_;
    const Turnier &t_;
    const Turnier &u_;               // Ursprungsturnier des Uploads (= t_, wenn nicht kombiniert)
    bool kombiniert_ = false;
    std::map<int, Platzbereich> platzTurnier_; // Startnummer → Platz im Ursprungsturnier (F I 7.1.10)
    bool endergebnis_ = false;
    QString wettbewerbsart_;
    bool soloDuoStdLat_ = false;      // Solo/Synchro Duo Standard/Latein: Runden und Wertung wie Einzel
    QString typ(Rundenart art) const { return wertungstyp(soloDuoStdLat_ ? QStringLiteral("Einzel") : wettbewerbsart_, art); }
    QStringList taenze_;              // ESV-Kürzel
    std::vector<int> wrIds_;          // Spaltenfolge im Ergebnis: Wertungsgericht und wer nur frühere Runden gewertet hat
    // Spalte von wrIds_[w] in der Runde, -1 = hat sie nicht gewertet (Ausfall, Ersatz).
    int spalteInRunde(const Runde &r, std::size_t w) const
    {
        const auto &ids = effektiveWertungsrichter(t_, r);
        const auto it = std::find(ids.begin(), ids.end(), wrIds_[w]);
        return it == ids.end() ? -1 : static_cast<int>(it - ids.begin());
    }
    Gesamtergebnis gesamt_;
    std::vector<int> disqualifiziert_;
    std::map<int, Endrundenauswertung> endrunden_; // Rundenindex → Auswertung
    std::map<int, AjsAuswertung> punkte_;          // ebenso, Runden mit absoluter Wertung
    const AjsAuswertung &punkte(int rundenIndex)
    {
        const auto it = punkte_.find(rundenIndex);
        return it != punkte_.end() ? it->second : punkte_.emplace(rundenIndex, werteAjsRunde(t_, t_.runden[static_cast<std::size_t>(rundenIndex)])).first->second;
    }
    QJsonArray stichrunden_, stichrundentabellen_;
    std::map<int, QJsonObject> stichrundenwertung_; // Startnummer → Wertung, höchstens eine
    std::map<int, int> position_;     // Startnummer → Position im Starter-Array
    QList<Befund> befunde_;
};

QJsonObject Erzeuger::funktionaer(const QString &rolle, const QString &kuerzel, const std::string &name,
                                  const Verein &verein, const std::string &verbandsId, bool idPflicht)
{
    QJsonObject o;
    const auto [vorname, nachname] = teileName(name);
    if (kuerzel.isEmpty() || kuerzel.size() > 3)
        fehler(QSATZ("%1 „%2“: Kürzel fehlt oder ist länger als 3 Zeichen.")
                   .arg(rolle, QString::fromStdString(name)));
    o.insert(QStringLiteral("kuerzel"), kuerzel);
    if (verbandsId.empty() && idPflicht)
        fehler(QSATZ("%1 „%2“: DTV-ID fehlt (Pflicht, außer die ESV hat eine Ausnahme hinterlegt oder die Person ist Ausländer).")
                   .arg(rolle, QString::fromStdString(name)));
    if (vorname.isEmpty())
        hinweis(QSATZ("%1 „%2“: kein Vorname erkennbar (Name ist im Programm ein Feld; Vor-/Nachname getrennt erfassen).")
                    .arg(rolle, QString::fromStdString(name)));
    o.insert(QStringLiteral("id"), textOderNull(verbandsId));
    o.insert(QStringLiteral("vorname"), vorname);
    o.insert(QStringLiteral("nachname"), nachname);
    const QString ltv = landesverband(verein.ltv);
    if (!verein.ltv.empty() && ltv.isEmpty())
        hinweis(QSATZ("%1 „%2“: Landesverband „%3“ ist kein ESV-Schlüssel, übertragen als null.")
                    .arg(rolle, QString::fromStdString(name), QString::fromStdString(verein.ltv)));
    if (verein.name.empty() && ltv.isEmpty()) {
        o.insert(QStringLiteral("club"), nullWert());
    } else {
        QJsonObject c;
        c.insert(QStringLiteral("name"), textOderNull(verein.name));
        c.insert(QStringLiteral("ltv"), ltv.isEmpty() ? nullWert() : QJsonValue(ltv));
        o.insert(QStringLiteral("club"), c);
    }
    if (verein.nation.size() != 3)
        fehler(QSATZ("%1 „%2“: Staat (3-Buchstaben-Code) fehlt.").arg(rolle, QString::fromStdString(name)));
    o.insert(QStringLiteral("staat"), QString::fromStdString(verein.nation).left(3));
    return o;
}

QJsonArray Erzeuger::funktionaerListe(const QString &rolle, const QString &kuerzelBasis, const std::vector<int> &ids,
                                      bool idPflicht)
{
    QJsonArray a;
    int nr = 0;
    for (int id : ids) {
        const Funktionaer *f = findeFunktionaer(v_, id);
        if (!f) {
            fehler(QSATZ("%1: Eintrag %2 nicht in der Liste der Offiziellen.").arg(rolle).arg(id));
            continue;
        }
        ++nr;
        // Kürzel der Rolle (Annahme: die Doku verlangt nur für WR Eindeutigkeit).
        const QString k = ids.size() > 1 ? kuerzelBasis + QString::number(nr) : kuerzelBasis;
        a.append(funktionaer(rolle, k, f->name, f->verein, f->verbandsId, idPflicht));
    }
    return a;
}

QJsonArray Erzeuger::wertungsrichter()
{
    QJsonArray a;
    std::set<QString> kuerzel;
    for (int id : wrIds_) {
        const Wertungsrichter *w = findeWertungsrichter(v_, id);
        if (!w) {
            fehler(QSATZ("Wertungsrichter %1 nicht in der Liste der Wertungsrichter.").arg(id));
            continue;
        }
        const QString k = QString::fromStdString(w->kennung);
        if (!kuerzel.insert(k).second)
            fehler(QSATZ("Wertungsrichter-Kürzel „%1“ doppelt.").arg(k));
        // Pflicht für DTV-WR; Ausländer: null.
        const bool pflicht = w->verein.nation.empty() || w->verein.nation == "GER";
        a.append(funktionaer(QStringLiteral("Wertungsrichter"), k, w->name, w->verein, w->verbandsId, pflicht));
    }
    if (a.isEmpty())
        fehler(QSATZ("Keine Wertungsrichter eingeteilt (mindestens einer nötig)."));
    return a;
}

QJsonValue Erzeuger::ablauf()
{
    if (t_.runden.empty())
        return nullWert(); // „NULL für Upload von nur-Startlisten“
    QJsonArray a;
    int kreuzrunde = 0;
    for (size_t i = 0; i < t_.runden.size(); ++i) {
        const Runde &r = t_.runden[i];
        const bool er = istPlatzierungsrunde(r);
        const QJsonValue schluessel = er ? QJsonValue(finalschluessel(static_cast<int>(i))) : rundenschluessel(r.art, ++kreuzrunde);
        if (schluessel.isNull())
            fehler(QSATZ("Runde %1: mehr als 9 Vor-/Zwischenrunden sind nicht abbildbar.").arg(i + 1));
        const bool nurFinalsDanach = std::all_of(t_.runden.begin() + static_cast<long>(i), t_.runden.end(), istPlatzierungsrunde);
        if (er && i + 1 != t_.runden.size() && !(istGruppenwettbewerb(wettbewerbsart_) && nurFinalsDanach))
            fehler(QSATZ("Runde %1: Endrunde ist nicht die letzte Runde.").arg(i + 1));
        const bool js = absolut(r);
        if (js)
            hinweis(QSATZ("Runde %1: absolute Wertung, übertragen als Punktsumme (Wertungstyp JS). Ob die ESV sie so erwartet, ist noch nicht bestätigt.").arg(i + 1));
        if (js && !er && !punkte(static_cast<int>(i)).auswertbar) // die Endrunde meldet erzeuge()
            hinweis(QSATZ("Runde %1: absolute Wertung noch nicht vollständig, Punkte werden als null übertragen.").arg(i + 1));
        const QString typ = js ? QStringLiteral("JS") : this->typ(er ? Rundenart::Endrunde : r.art);
        if (!js && !er && r.eingabeart == Eingabeart::Kreuzsumme && r.maske != Eingabemaske::Summenzettel)
            hinweis(QSATZ("Runde %1: nur Kreuzsummen je Paar erfasst – Einzelkreuze und Summe je Wertungsrichter werden als null "
                          "übertragen.")
                        .arg(i + 1));
        QJsonObject o;
        o.insert(QStringLiteral("runde"), schluessel);
        o.insert(QStringLiteral("typ"), typ);
        o.insert(QStringLiteral("platz"), nullWert());
        // Startfolge der Auslosung, nur Gruppen, Formationen und JMC-Einzel (docs/anforderungen-dtv.md 1.6.3)
        static const QStringList mitFolge{QStringLiteral("FormationStdLat"), QStringLiteral("FormationJMC"),  QStringLiteral("SmallGroup"),
                                          QStringLiteral("Solo"),            QStringLiteral("SoloMaennlich"), QStringLiteral("SoloWeiblich"),
                                          QStringLiteral("Duo")};
        QJsonArray folge;
        if (!soloDuoStdLat_ && mitFolge.contains(wettbewerbsart_)) {
            std::vector<int> nummern = startfolge(t_, r);
            if (nummern.empty() && !r.auslosung.gruppen.empty()) // Runden mit mehreren Startern je Gruppe
                for (const auto &gruppe : r.auslosung.gruppen.front())
                    nummern.insert(nummern.end(), gruppe.begin(), gruppe.end());
            for (int nr : nummern)
                folge.append(nr);
            if (folge.isEmpty())
                hinweis(QSATZ("Runde %1: keine Startfolge ausgelost, übertragen als null.").arg(i + 1));
        }
        o.insert(QStringLiteral("startreihenfolge"), folge.isEmpty() ? nullWert() : QJsonValue(folge));
        if (!js && !er && r.zuQualifizieren > 0) { // laut Doku nur bei K, FK und JK
            QJsonObject k;
            k.insert(QStringLiteral("von"), r.zuQualifizieren);
            k.insert(QStringLiteral("bis"), r.zuQualifizieren);
            o.insert(QStringLiteral("kreuzvorgabe"), k);
        } else {
            if (!js && !er)
                hinweis(QSATZ("Runde %1: Kreuzvorgabe fehlt, übertragen als null.").arg(i + 1));
            o.insert(QStringLiteral("kreuzvorgabe"), nullWert());
        }
        QStringList fehlen;
        for (std::size_t w = 0; w < wrIds_.size(); ++w)
            if (spalteInRunde(r, w) < 0)
                if (const Wertungsrichter *x = findeWertungsrichter(v_, wrIds_[w]))
                    fehlen << QString::fromStdString(x->kennung);
        if (!fehlen.isEmpty())
            hinweis(QSATZ("Runde %1: %2 hat hier nicht gewertet, übertragen als null.").arg(i + 1).arg(fehlen.join(QStringLiteral(", "))));
        a.append(o);
    }
    return a;
}

QString Erzeuger::finalschluessel(int rundenIndex) const
{
    if (!istGruppenwettbewerb(wettbewerbsart_) || std::count_if(t_.runden.begin(), t_.runden.end(), istPlatzierungsrunde) < 2)
        return QStringLiteral("F");
    return rundenIndex == indexDerPlatzierungsrunde(t_) ? QStringLiteral("FA") : QStringLiteral("FB");
}

void Erzeuger::stichrunden()
{
    if (!istGruppenwettbewerb(wettbewerbsart_))
        return;
    const Regelwerk &regeln = regelnDesTurniers(v_, t_);
    for (const Stichrunde &s : t_.stichrunden) {
        const QString name = QString::fromStdString(stichrundenName(s));
        if (s.zweck != Stichrundenzweck::PlatzEins) {
            // Platzierungsrunde zur Qualifikation (TSO I 21.3): Die Plätze im Ergebnis sind schon die neuen, nur ihre Wertungen fehlen.
            hinweis(QSATZ("%1 nicht übertragen: Welchen Schlüssel die ESV dafür erwartet (PSR oder RSR), ist nicht eindeutig dokumentiert.").arg(name));
            continue;
        }
        if (const std::string grund = stichrundeUnvollstaendig(t_, s, regeln); !grund.empty()) {
            const QString text = QSATZ("Stichrunde nicht übertragen. %1").arg(QString::fromStdString(grund));
            endergebnis_ ? fehler(text) : hinweis(text);
            continue;
        }
        const std::vector<int> folge = reihenfolge(s.startnummern);
        std::vector<TanzWertungen> w;
        for (const TanzWertungen &tanz : s.wertungen) {
            TanzWertungen x;
            for (int i : folge)
                x.push_back(tanz[static_cast<std::size_t>(i)]);
            w.push_back(x);
        }
        std::vector<std::vector<double>> plaetze;
        QJsonArray tabelle;
        for (const QJsonValue &tanz : endrundentabelle(w, &plaetze))
            tabelle.append(nurEigeneZeilen(tanz.toArray(), s.startnummern));

        QJsonObject o;
        o.insert(QStringLiteral("runde"), QStringLiteral("PSR")); // RSR (Relegation) führt das Programm nicht
        o.insert(QStringLiteral("typ"), typ(Rundenart::Endrunde));
        o.insert(QStringLiteral("platz"), std::max(1, s.platzVon));
        o.insert(QStringLiteral("startreihenfolge"), nullWert());
        o.insert(QStringLiteral("kreuzvorgabe"), nullWert());
        hinweis(QSATZ("%1: Die Startfolge der Stichrunde ist im Programm nicht erfasst, übertragen als null.").arg(name));

        const std::vector<int> &richter = richterDerStichrunde(t_, s);
        for (std::size_t k = 0; k < folge.size(); ++k) {
            const int nr = s.startnummern[static_cast<std::size_t>(folge[k])];
            if (!position_.count(nr))
                continue;
            std::vector<std::optional<std::vector<int>>> jeTanz;
            std::vector<double> pz;
            for (std::size_t d = 0; d < w.size(); ++d) {
                std::vector<int> zeile;
                for (int id : wrIds_) {
                    const auto it = std::find(richter.begin(), richter.end(), id);
                    zeile.push_back(it == richter.end() ? -1 : w[d][k][static_cast<std::size_t>(it - richter.begin())]);
                }
                jeTanz.push_back(std::move(zeile));
                pz.push_back(plaetze[d][k]);
            }
            QJsonObject x;
            x.insert(QStringLiteral("stichrunde"), static_cast<int>(stichrunden_.size()));
            x.insert(QStringLiteral("wertung"), platzwertung(jeTanz, pz));
            if (!stichrundenwertung_.emplace(nr, x).second)
                fehler(QSATZ("Startnummer %1: Die ESV nimmt je Starter nur eine Stichrunde an.").arg(nr));
        }
        stichrunden_.append(o);
        stichrundentabellen_.append(tabelle);
    }
}

QJsonArray Erzeuger::nurEigeneZeilen(const QJsonArray &zeilen, const std::vector<int> &startnummern) const
{
    // Die Tabelle ist über alle Paare der Runde gerechnet (Spalten hängen vom
    // ganzen Feld ab); die eigenen Starter stehen in reihenfolge() vorn.
    if (!kombiniert_)
        return zeilen;
    int eigene = 0;
    for (int nr : startnummern)
        eigene += position_.count(nr) && !nieGestartet(t_, nr) ? 1 : 0;
    QJsonArray a;
    for (int i = 0; i < std::min<int>(eigene, static_cast<int>(zeilen.size())); ++i)
        a.append(zeilen[i]);
    return a;
}

std::vector<int> Erzeuger::reihenfolge(const std::vector<int> &startnummern) const
{
    // Indizes der Runde in der Reihenfolge des Starter-Arrays (Doku 2.0.0:
    // Tabellenzeilen „in Reihenfolge der an der Runde teilnehmenden Starter aus
    // dem Starter-Array“).
    std::vector<int> idx;
    for (size_t i = 0; i < startnummern.size(); ++i)
        if (!nieGestartet(t_, startnummern[i])) // stand nie auf der Fläche, nimmt also an der Runde nicht teil
            idx.push_back(static_cast<int>(i));
    std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) {
        const auto pa = position_.find(startnummern[a]), pb = position_.find(startnummern[b]);
        const int xa = pa == position_.end() ? 1 << 30 : pa->second;
        const int xb = pb == position_.end() ? 1 << 30 : pb->second;
        return xa < xb;
    });
    return idx;
}

QJsonValue Erzeuger::kreuzrunde(const Runde &r, int idx, int startnummer)
{
    const auto &rt = effektiveTaenze(t_, r);
    int abTanz = static_cast<int>(rt.size());
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.startnummer == startnummer)
            abTanz = std::min(abTanz, a.abTanz);
    std::vector<WrKreuze> jeWr;
    double gesamt = 0;
    if (r.eingabeart == Eingabeart::Kreuzsumme) {
        for (size_t w = 0; w < wrIds_.size(); ++w) { // die Summe je Wertungsrichter kennt nur der Summenzettel
            // Wer mitten in der Runde ausfiel, steht nicht mehr in ihrem Gericht: Seine Summe zählt nicht mit, wie seine Einzelkreuze.
            const int summe = r.maske == Eingabemaske::Summenzettel && abTanz > 0 && spalteInRunde(r, w) >= 0 ? zettelsumme(r, wrIds_[w], startnummer) : -1;
            jeWr.push_back({std::vector<std::optional<double>>(t_.taenze.size()), summe < 0 ? std::nullopt : std::optional<double>(summe)});
        }
        // Gerechnet wird wie im Programm: Wer nicht antritt, darf leer bleiben und zählt 0.
        const int s = idx < static_cast<int>(r.kreuzsummen.size()) ? r.kreuzsummen[idx] : -1;
        if (s < 0 && abTanz > 0)
            fehler(QSATZ("Startnummer %1: Kreuzsumme fehlt.").arg(startnummer));
        const auto summen = kreuzsummenDerRunde(r);
        gesamt = idx < static_cast<int>(summen.size()) ? std::max(summen[static_cast<std::size_t>(idx)], 0) : 0;
        return kreuzwertung(jeWr, gesamt);
    }
    const auto ek = effektiveKreuze(r);
    for (size_t w = 0; w < wrIds_.size(); ++w) {
        WrKreuze z;
        double summe = 0;
        bool etwas = false;
        // In der noch offenen Runde ist ein fehlender Zettel unbekannt, nicht „kein Kreuz“.
        const bool fehlt = &r == &t_.runden.back() && !zettelErfasst(t_, r, wrIds_[w]);
        const int spalte = fehlt ? -1 : spalteInRunde(r, w);
        for (const std::string &tanz : t_.taenze) {
            const auto it = std::find(rt.begin(), rt.end(), tanz);
            const int j = it == rt.end() ? -1 : static_cast<int>(it - rt.begin());
            if (spalte < 0 || j < 0 || j >= abTanz || j >= static_cast<int>(ek.size()) || idx >= static_cast<int>(ek[j].size())
                || spalte >= static_cast<int>(ek[j][idx].size())) {
                z.taenze.push_back(std::nullopt);
                continue;
            }
            const double x = ek[j][idx][static_cast<std::size_t>(spalte)];
            z.taenze.push_back(x);
            summe += x;
            etwas = true;
        }
        z.summe = etwas ? std::optional<double>(summe) : std::nullopt;
        gesamt += summe;
        jeWr.push_back(z);
    }
    return kreuzwertung(jeWr, gesamt);
}

QJsonValue Erzeuger::endrunde(int rundenIndex, int idx)
{
    const Runde &r = t_.runden[rundenIndex];
    const Endrundenauswertung &e = endrunden_.at(rundenIndex);
    if (!e.auswertbar)
        return nullWert();
    const auto &rt = effektiveTaenze(t_, r);
    std::vector<std::optional<std::vector<int>>> jeTanz;
    std::vector<double> pz;
    for (const std::string &tanz : t_.taenze) {
        const auto it = std::find(rt.begin(), rt.end(), tanz);
        if (it == rt.end()) {
            jeTanz.push_back(std::nullopt);
            pz.push_back(0);
            continue;
        }
        const int j = static_cast<int>(it - rt.begin());
        std::vector<int> zeile;
        for (std::size_t w = 0; w < wrIds_.size(); ++w) {
            const int spalte = spalteInRunde(r, w);
            const auto &werte = e.wertungen[j][idx];
            zeile.push_back(spalte >= 0 && spalte < static_cast<int>(werte.size()) ? werte[static_cast<std::size_t>(spalte)] : spalte < 0 ? -1 : 0);
        }
        jeTanz.push_back(std::move(zeile));
        pz.push_back(e.ergebnis.tanzplaetze[j][idx]);
    }
    return platzwertung(jeTanz, pz);
}

QJsonValue Erzeuger::wertungDesStarters(int startnummer)
{
    if (t_.runden.empty())
        return nullWert();
    int letzte = -1;
    for (size_t i = 0; i < t_.runden.size(); ++i) {
        const auto &sn = t_.runden[i].startnummern;
        if (std::find(sn.begin(), sn.end(), startnummer) != sn.end())
            letzte = static_cast<int>(i);
    }
    if (letzte < 0)
        return nullWert();
    QJsonArray a;
    for (int i = 0; i <= letzte; ++i) {
        const Runde &r = t_.runden[i];
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), startnummer);
        if (it == r.startnummern.end()) {
            a.append(nullWert()); // nicht getanzte Runde (z. B. gesetzt)
            continue;
        }
        const int idx = static_cast<int>(it - r.startnummern.begin());
        if (absolut(r)) {
            const AjsAuswertung &p = punkte(i);
            if (!p.auswertbar) {
                a.append(nullWert());
                continue;
            }
            const AjsPaarergebnis &x = p.paare.at(static_cast<std::size_t>(idx));
            // AJS 24 hat keine Punktsumme: Kreuze, im Finale die Summe der Tanzplätze.
            a.append(p.art == AjsErgebnisart::Punkte   ? zahl(x.gesamt / 1000.0)
                     : p.art == AjsErgebnisart::Kreuze ? QJsonValue(x.gesamt)
                     : x.letzter                       ? nullWert()
                                                       : zahl(x.skating.summe));
            continue;
        }
        a.append(istPlatzierungsrunde(r) ? endrunde(i, idx) : kreuzrunde(r, idx, startnummer));
    }
    return a;
}

QJsonObject Erzeuger::starter(const Meldung &m)
{
    const int nr = m.startnummer;
    const Starter *s = findeStarter(v_, m.starterId);
    QJsonObject o;
    const QString wer = s ? QSATZ("Startnummer %1 (%2)").arg(nr).arg(QString::fromStdString(anzeigename(*s)))
                          : QSATZ("Startnummer %1").arg(nr);
    if (!s) {
        fehler(wer + QSATZ(": Starter nicht in der Starterliste."));
        return o;
    }
    const bool deutsch = s->verein.nation.empty() || s->verein.nation == "GER";
    const auto id = alsGanzzahl(s->paarId);
    if (!id && deutsch)
        fehler(wer + QSATZ(": Starter-ID der ESV (Paar-ID) fehlt oder ist keine Zahl (Pflicht bei DTV-Paaren)."));
    o.insert(QStringLiteral("id"), id ? QJsonValue(*id) : nullWert());
    o.insert(QStringLiteral("startNr"), nr > 0 ? QJsonValue(nr) : nullWert());

    QJsonArray personen;
    auto person = [&](const Person &p) {
        if (p.vorname.empty() && p.nachname.empty())
            return;
        if (p.dtvId.empty() && deutsch)
            fehler(wer + QSATZ(": DTV-ID von %1 %2 fehlt (Pflicht bei DTV-Paaren).")
                             .arg(QString::fromStdString(p.vorname), QString::fromStdString(p.nachname)));
        QJsonObject x;
        x.insert(QStringLiteral("id"), textOderNull(p.dtvId));
        x.insert(QStringLiteral("vorname"), QString::fromStdString(p.vorname));
        x.insert(QStringLiteral("nachname"), QString::fromStdString(p.nachname));
        x.insert(QStringLiteral("wdsfMin"), wdsfMin(p.wdsfId));
        personen.append(x);
    };
    if (s->art == StarterArt::Team && !s->aufstellung.empty()) {
        // Nur, wer wirklich getanzt hat (docs/anforderungen-dtv.md 1.6.1)
        for (const Aktiver *a : eingesetzteAktive(t_, *s, nr))
            person(a->person);
    } else {
        person(s->partner);
        if (s->art != StarterArt::Einzel)
            person(s->partnerin);
    }
    // Ein Team, das nie auf der Fläche stand, hat niemanden eingesetzt.
    if (personen.isEmpty() && !(s->art == StarterArt::Team && !s->aufstellung.empty() && getanzteRunden(t_, nr).empty()))
        fehler(wer + QSATZ(": keine Personen erfasst."));
    o.insert(QStringLiteral("personen"), personen);

    if (s->verein.nation.size() != 3)
        fehler(wer + QSATZ(": Staat (3-Buchstaben-Code, z. B. GER) fehlt."));
    o.insert(QStringLiteral("staat"), QString::fromStdString(s->verein.nation));

    bool inRunde = false;
    for (const Runde &r : t_.runden)
        inRunde = inRunde || std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end();
    auto status = teilnahmestatus(m, inRunde);
    // Beim Check-in anwesend, dann aber nie auf der Fläche: fehlt (additiv 2026-12-26).
    const bool nieDa = nieGestartet(t_, nr);
    if (nieDa && inRunde && status.value_or(1) == 1)
        for (const Runde &r : t_.runden)
            for (const Rundenausfall &a : r.ausfaelle)
                if (a.startnummer == nr)
                    status = a.art == Ausfallart::NichtAngetreten && !a.entschuldigt ? 3 : 2;
    if (nieDa && !inRunde && status == 1) {
        status = 2;
        if (!s->gesperrt)
            hinweis(wer + QSATZ(": anwesend, stand aber in keiner Runde; übertragen als „fehlt entschuldigt“. Stimmt das nicht, bitte die Anwesenheit ändern."));
    }
    if (s->gesperrt)
        hinweis(wer + QSATZ(": vorläufig gesperrt. Die Meldung an die ESV enthält den Starter trotzdem mit Namen (Pflicht, TSO C 16.5.3). "
                            "Soll sein Name vorerst nicht erscheinen, bitte vor dem Hochladen mit dem DTV sprechen."));
    if (!status)
        fehler(wer + QSATZ(": Anwesenheit offen – teilgenommen, entschuldigt oder unentschuldigt?"));
    if (m.status == Meldestatus::Abgemeldet && !inRunde && m.anwesenheit == Anwesenheit::Offen)
        hinweis(wer + QSATZ(": abgemeldet, übertragen als „fehlt entschuldigt“ (Doku regelt Abmeldungen nicht)."));
    o.insert(QStringLiteral("status"), status.value_or(1));
    o.insert(QStringLiteral("meldungsTyp"), meldungstyp(m));
    const int sterne = sterneVon(m);
    o.insert(QStringLiteral("sterne"), sterne > 0 ? QJsonValue(sterne) : nullWert());

    // Ursprüngliche Startgruppe/Startklasse des Starters laut Startliste:
    // die eigene Einstufung laut Startbuch zur Turnierart (Ist-Einstufung,
    // z. B. beim Doppelstart; Paket 1), je Wert nur, wenn geliefert und ein
    // ESV-Schlüssel; sonst wie bisher die des Turniers (siehe Befund).
    const bool einzelStdLat = wettbewerbsart_ == QLatin1String("Einzel") || soloDuoStdLat_;
    const bool gruppe = istGruppenwettbewerb(wettbewerbsart_);
    QString sg = startgruppe(soloDuoStdLat_ ? startgruppeKurz(u_.startgruppe) : u_.startgruppe);
    QString sk = startklasse(u_.startklasse);
    if (const Startbuchstand *buch = einzelStdLat ? einstufungZurTurnierart(*s, u_) : nullptr) {
        std::vector<std::string> bekannt = {"Kinder I",     "Kinder II",   "Junioren I",  "Junioren II",
                                                  "Jugend",       "Hauptgruppe", "Hauptgruppe II", "Senioren I",
                                                  "Senioren II",  "Senioren III", "Senioren IV", "Senioren V"};
        if (soloDuoStdLat_) // F III 70.1, 70.6, 70.7
            bekannt.insert(bekannt.end(), {"Unter 8", "Kinder", "Junioren I/II"});
        const std::string name = startgruppeImRegelwerk(buch->startgruppe, bekannt);
        const QString eigeneGruppe = startgruppe(name.empty() ? buch->startgruppe : startgruppeKurz(name));
        const QString eigeneKlasse = buch->startklasse.empty() ? QString() : startklasse(buch->startklasse);
        const bool andereGruppe = name.empty() ? buch->startgruppe != u_.startgruppe
                                               : name != startgruppeImRegelwerk(u_.startgruppe, bekannt);
        if (!eigeneGruppe.isEmpty())
            sg = eigeneGruppe;
        else if (andereGruppe) // gleiche Gruppe wie das Turnier: nichts zu melden
            hinweis(wer + QSATZ(": Startgruppe laut Startbuch „%1“ ist kein ESV-Schlüssel, übertragen wird die "
                                         "des Turniers.")
                            .arg(QString::fromStdString(buch->startgruppe)));
        if (!eigeneKlasse.isEmpty())
            sk = eigeneKlasse;
        else if (!buch->startklasse.empty() && buch->startklasse != u_.startklasse)
            hinweis(wer + QSATZ(": Startklasse laut Startbuch „%1“ ist kein ESV-Schlüssel, übertragen wird die "
                                         "des Turniers.")
                            .arg(QString::fromStdString(buch->startklasse)));
    }
    if ((einzelStdLat || gruppe) && sg.isEmpty() && !u_.startgruppe.empty())
        hinweis(wer + QSATZ(": Startgruppe „%1“ hat keinen ESV-Schlüssel, übertragen wird keine.").arg(QString::fromStdString(u_.startgruppe)));
    o.insert(QStringLiteral("startgruppe"), (einzelStdLat || gruppe) && !sg.isEmpty() ? QJsonValue(sg) : nullWert());
    o.insert(QStringLiteral("startklasse"), einzelStdLat && !sk.isEmpty() ? QJsonValue(sk) : nullWert());
    const bool jmcEinzel = !soloDuoStdLat_ && (wettbewerbsart_.startsWith(QLatin1String("Solo")) || wettbewerbsart_ == QLatin1String("Duo"));
    o.insert(QStringLiteral("wettbewerbsart"), jmcEinzel ? QJsonValue(wettbewerbsart_) : nullWert());

    // Ergebnis: NULL bei Status 2/3 oder ohne Platz (nur Startliste/laufend).
    QJsonValue ergebnis = nullWert();
    if (status.value_or(1) == 1) {
        for (size_t i = 0; i < gesamt_.zeilen.size(); ++i) {
            const Ergebniszeile &z = gesamt_.zeilen[i];
            if (z.startnummer != nr)
                continue;
            int von = z.platz.von, bis = z.platz.bis;
            if (z.platz.ohnePlatz()) {
                // Unklar: ESV verlangt ganze Zahlen, die TSO gibt bei
                // Disqualifikation keinen Platz (C 19.1). Gewählt: Position der
                // Zeile im Gesamtergebnis (Ende der zuletzt getanzten Runde).
                von = bis = static_cast<int>(i) + 1;
                const QString text = wer
                                     + QSATZ(": disqualifiziert, ohne Platz – die ESV verlangt einen Platz, die Regel dafür ist "
                                             "nicht dokumentiert. Übertragen mit Platz %1 (Position am Ende der Runde, kann mit "
                                             "dem Platz anderer Paare zusammenfallen) und vd = %2; vor dem Upload klären.")
                                           .arg(von)
                                           .arg(verwarnungDisqualifikationImTurnier(t_, nr));
                endergebnis_ ? fehler(text) : hinweis(text);
            }
            QJsonObject e;
            e.insert(QStringLiteral("platzGesamtVon"), von);
            e.insert(QStringLiteral("platzGesamtBis"), bis);
            // Kombiniertes Turnier: Platz im Ursprungsturnier nach F I 7.1.10
            // (Teilergebnis, Annahme AP1.23); sonst wie bisher null.
            const auto pt = platzTurnier_.find(nr);
            const bool mitTurnierplatz = pt != platzTurnier_.end() && !pt->second.ohnePlatz();
            e.insert(QStringLiteral("platzTurnierVon"), mitTurnierplatz ? QJsonValue(pt->second.von) : nullWert());
            e.insert(QStringLiteral("platzTurnierBis"), mitTurnierplatz ? QJsonValue(pt->second.bis) : nullWert());
            e.insert(QStringLiteral("punkte"), nullWert());
            e.insert(QStringLiteral("platzierungenGesamt"), nullWert());
            e.insert(QStringLiteral("punkteGesamt"), nullWert());
            // F I 7.2.4: 2 = Aufstieg durch Beschluss (nur wenn weiterhin zulässig);
            // 1 (regulär) rechnet die ESV selbst (E 8.3.1) und wird nie geschrieben.
            {
                std::string befund;
                e.insert(QStringLiteral("aufstieg"), esvAufstieg(t_, regelnDesTurniers(v_, t_), gesamt_, nr, &befund,
                                                                     beschlussangaben(v_, t_)));
                if (!befund.empty()) {
                    const QString text = wer + QStringLiteral(": ") + QString::fromStdString(befund)
                                         + QSATZ(" Übertragen mit aufstieg = 0.");
                    endergebnis_ ? fehler(text) : hinweis(text);
                }
            }
            e.insert(QStringLiteral("laufzettel"), false);
            e.insert(QStringLiteral("vd"), verwarnungDisqualifikationImTurnier(t_, nr));
            ergebnis = e;
            break;
        }
        if (ergebnis.isNull() && endergebnis_)
            fehler(wer + QSATZ(": teilgenommen, aber ohne Platz im Gesamtergebnis."));
    }
    o.insert(QStringLiteral("ergebnis"), ergebnis);
    o.insert(QStringLiteral("wertung"), nieDa ? nullWert() : wertungDesStarters(nr));
    const auto st = stichrundenwertung_.find(nr);
    o.insert(QStringLiteral("stichrundenwertung"), st == stichrundenwertung_.end() ? nullWert() : QJsonValue(st->second));
    return o;
}

QJsonValue Erzeuger::endrundentabellen()
{
    if (!endergebnis_)
        return nullWert(); // „vor Turnierende NULL“
    QJsonArray a;
    for (const auto &[i, e] : endrunden_) {
        if (!e.auswertbar || absolut(t_.runden[i]))
            continue;
        const std::vector<int> folge = reihenfolge(t_.runden[i].startnummern);
        std::vector<TanzWertungen> w;
        for (const TanzWertungen &tanz : e.wertungen) {
            TanzWertungen x;
            for (int s : folge)
                x.push_back(tanz[s]);
            w.push_back(x);
        }
        std::vector<std::vector<double>> plaetze;
        {
            const QJsonArray tab = endrundentabelle(w, &plaetze);
            if (!kombiniert_) {
                a.append(tab);
            } else {
                QJsonArray je;
                for (const QJsonValue &tanz : tab)
                    je.append(nurEigeneZeilen(tanz.toArray(), t_.runden[i].startnummern));
                a.append(je);
            }
        }
        for (size_t d = 0; d < plaetze.size(); ++d)
            for (size_t k = 0; k < folge.size(); ++k)
                if (const double platz = e.ergebnis.tanzplaetze[d][folge[k]]; plaetze[d][k] != platz) {
                    // Gleichstand, den die unteren Wertungsrichter lösen (TSO G I 19.3): Die Tabelle endet beim geteilten Platz.
                    const double spanne = (static_cast<double>(std::count(plaetze[d].begin(), plaetze[d].end(), plaetze[d][k])) - 1) / 2;
                    if (!t_.runden[i].gleichstandGruppe.empty() && std::abs(platz - plaetze[d][k]) <= spanne)
                        hinweis(QSATZ("Startnummer %1: Platz %2 nach den Wertungen der unteren Wertungsrichter; die Endrundentabelle zeigt "
                                      "den geteilten Platz davor.")
                                    .arg(t_.runden[i].startnummern[folge[k]])
                                    .arg(platz));
                    else
                        fehler(QSATZ("Endrundentabelle Tanz %1: Ausrechnung weicht von der Auswertung ab.").arg(d + 1));
                }
    }
    return a;
}

QJsonArray Erzeuger::skatingtabellen()
{
    QJsonArray a;
    if (!endergebnis_)
        return a; // „vor Turnierende leeres Array“
    if (typ(Rundenart::Endrunde) != QLatin1String("P"))
        return a; // „nur bei Platzwertungen P“
    for (const auto &[i, e] : endrunden_) {
        if (!e.auswertbar || absolut(t_.runden[i]))
            continue;
        const auto &p = e.ergebnis.plaetze;
        if (std::none_of(p.begin(), p.end(), [](const Endplatz &x) { return x.regel >= 10; })) {
            // Doku: Element NULL, wenn kein Skating angewandt; das Schema lässt
            // null als Element nicht zu → Element weggelassen.
            continue;
        }
        // In die Reihenfolge des Starter-Arrays bringen.
        const std::vector<int> folge = reihenfolge(t_.runden[i].startnummern);
        std::vector<std::vector<double>> tp;
        for (const auto &tanz : e.ergebnis.tanzplaetze) {
            std::vector<double> x;
            for (int s : folge)
                x.push_back(tanz[s]);
            tp.push_back(x);
        }
        std::vector<TanzWertungen> w;
        for (const auto &tanz : e.wertungen) {
            TanzWertungen x;
            for (int s : folge)
                x.push_back(tanz[s]);
            w.push_back(x);
        }
        std::vector<Endplatz> pl;
        for (int s : folge)
            pl.push_back(p[s]);
        QJsonObject sk = skatingtabelle(tp, w, pl);
        if (kombiniert_)
            for (const QString &k : {QStringLiteral("regel10"), QStringLiteral("regel11")})
                if (sk.value(k).isArray())
                    sk.insert(k, nurEigeneZeilen(sk.value(k).toArray(), t_.runden[i].startnummern));
        a.append(sk);
    }
    return a;
}

Ergebnisdatei Erzeuger::erzeuge()
{
    Ergebnisdatei d;
    d.endergebnis = endergebnis_;
    d.mediaType = QStringLiteral("application/vnd.tanzsport.esv.v1.ergebnis.l2+json");

    d.turnierId = alsGanzzahl(u_.turnierNummer);
    if (!d.turnierId)
        fehler(QSATZ("ESV-Turnier-ID fehlt: Feld „Turniernummer“ leer oder keine Zahl (wird für die Zuordnung gebraucht)."));
    // Kombiniertes Turnier (TSO F I 6.1/6.2): ein Upload je Ursprungsturnier mit
    // dessen Startern; kombiniertMit = ESV-ID des anderen Turniers (AP1.23).
    QJsonValue kombiniertMit = nullWert();
    if (kombiniert_) {
        std::vector<const Turnier *> andere;
        if (u_.id != t_.id)
            andere.push_back(&t_);
        for (const Turnier *p : partnerturniere(v_, t_))
            if (p->id != u_.id)
                andere.push_back(p);
        if (andere.size() != 1)
            fehler(QSATZ("Kombiniertes Turnier mit %1 Partnerturnieren: kombiniertMit nimmt genau eine Turnier-ID auf "
                                  "(TSO F I 6.2.3: immer nur zwei Turniere).")
                       .arg(andere.size()));
        if (!andere.empty()) {
            if (const auto id = alsGanzzahl(andere.front()->turnierNummer))
                kombiniertMit = *id;
            else
                fehler(QSATZ("Kombiniert mit „%1“: dessen Turniernummer ist leer oder keine Zahl – kombiniertMit "
                                      "bleibt leer.")
                           .arg(QString::fromStdString(andere.front()->titel)));
        }
        hinweis(QSATZ("Kombiniertes Turnier: Upload für „%1“ mit dessen Startern, Runden und Wertungen des "
                               "gemeinsamen Turniers „%2“; platzGesamt = Platz im gemeinsamen Ergebnis, platzTurnier = Platz "
                               "im eigenen Turnier (TSO F I 7.1.10). Ob die ESV es so erwartet, ist nicht dokumentiert.")
                    .arg(QString::fromStdString(u_.titel), QString::fromStdString(t_.titel)));
    }

    const bool wdsf = verbandDesTurniers(u_) == Verband::WDSF;
    wettbewerbsart_ = wettbewerbsart(u_.wettbewerbsart, u_.turnierart, wdsf); // Solo männlich/weiblich kombiniert: die eigene
    // Aus der ESV sind auch „SoloMaennlich“ und „SoloWeiblich“ in Standard/Latein das Solo (Kennung vorgegeben).
    soloDuoStdLat_ = istSoloDuoStdLat(u_.wettbewerbsart, wdsf || u_.ausEsv ? u_.turnierart : std::string{});
    if (soloDuoStdLat_ && !u_.ausEsv)
        hinweis(QSATZ("Solo und Synchro Duo Standard/Latein: Der ESV-Schlüssel der Wettbewerbsart („%1“, Wertungstyp K/P) ist nicht "
                      "dokumentiert und angenommen; vor dem Upload klären.")
                    .arg(wettbewerbsart_));
    if (wettbewerbsart_.isEmpty())
        fehler(QSATZ("Wettbewerbsart „%1“ hat keinen ESV-Schlüssel.").arg(QString::fromStdString(u_.wettbewerbsart)));
    else if (typ(Rundenart::Vorrunde).isEmpty())
        fehler(QSATZ("Wettbewerbsart %1 (Mannschaftspunkte) ist nicht abbildbar.").arg(wettbewerbsart_));

    QJsonArray taenze;
    for (const std::string &tanz : t_.taenze) {
        const QString k = tanzKuerzel(tanz, t_.turnierart);
        if (k.isEmpty())
            fehler(QSATZ("Tanz „%1“ hat kein ESV-Kürzel.").arg(QString::fromStdString(tanz)));
        taenze.append(k.isEmpty() ? QString::fromStdString(tanz) : k);
    }
    if (taenze.size() > 10)
        fehler(QSATZ("Mehr als 10 Tänze."));

    wrIds_ = t_.wertungsrichterIds;
    for (const Runde &r : t_.runden) // nur, wer dort auch gewertet hat; eine leere Folgerunde bringt niemanden dazu
        if (rundeGewertet(r))
            for (int id : effektiveWertungsrichter(t_, r))
                if (std::find(wrIds_.begin(), wrIds_.end(), id) == wrIds_.end())
                    wrIds_.push_back(id);
    disqualifiziert_ = disqualifizierte(t_);
    if (!t_.runden.empty())
        gesamt_ = gesamtergebnisImTurnier(t_, regelnDesTurniers(v_, t_));
    for (size_t i = 0; i < t_.runden.size(); ++i)
        if (istPlatzierungsrunde(t_.runden[i]))
            endrunden_[static_cast<int>(i)] = werteEndrundeImTurnier(t_, t_.runden[i]);

    // Reihenfolge der Starter: Gesamtergebnis, danach alle übrigen Meldungen
    // (abwesend, abgemeldet) nach Startnummer. Kombiniert: nur die Starter des
    // Ursprungsturniers.
    auto eigene = [&](const Meldung &m) { return !kombiniert_ || ursprungDerMeldung(t_, m) == u_.id; };
    if (kombiniert_) {
        const std::vector<Teilergebnis> teil = teilergebnisse(v_, t_, gesamt_);
        if (const Teilergebnis *te = teilergebnisVon(teil, u_.id))
            for (const Teilzeile &z : te->zeilen)
                platzTurnier_[z.startnummer] = z.turnier;
    }
    std::vector<const Meldung *> folge;
    for (const Ergebniszeile &z : gesamt_.zeilen)
        if (const Meldung *m = findeMeldung(t_, z.startnummer); m && eigene(*m))
            folge.push_back(m);
    std::vector<const Meldung *> rest;
    for (const Meldung &m : t_.meldungen)
        if (eigene(m) && std::find(folge.begin(), folge.end(), &m) == folge.end())
            rest.push_back(&m);
    std::stable_sort(rest.begin(), rest.end(),
                     [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    folge.insert(folge.end(), rest.begin(), rest.end());
    for (size_t i = 0; i < folge.size(); ++i)
        position_[folge[i]->startnummer] = static_cast<int>(i);
    stichrunden();
    for (const Runde &r : t_.runden)
        for (int nr : r.startnummern)
            if (!findeMeldung(t_, nr))
                fehler(QSATZ("Startnummer %1 steht in einer Runde, hat aber keine Meldung.").arg(nr));

    QJsonObject root;
    root.insert(QStringLiteral("endergebnis"), endergebnis_);
    root.insert(QStringLiteral("taenze"), taenze);
    root.insert(QStringLiteral("wr"), wertungsrichter());

    const Rollen &ro = t_.rollen;
    if (ro.turnierleiterId == 0)
        fehler(QSATZ("Turnierleiter fehlt (mindestens einer nötig)."));
    if (ro.beisitzerIds.empty())
        fehler(QSATZ("Beisitzer fehlt (mindestens einer nötig)."));
    root.insert(QStringLiteral("tl"), funktionaerListe(QStringLiteral("Turnierleiter"), QStringLiteral("TL"),
                                                       ro.turnierleiterId ? std::vector<int>{ro.turnierleiterId} : std::vector<int>{}, true));
    root.insert(QStringLiteral("bs"), funktionaerListe(QStringLiteral("Beisitzer"), QStringLiteral("BS"), ro.beisitzerIds, true));
    root.insert(QStringLiteral("ch"), funktionaerListe(QStringLiteral("Chairman"), QStringLiteral("CH"),
                                                       ro.chairmanId ? std::vector<int>{ro.chairmanId} : std::vector<int>{}, false));
    root.insert(QStringLiteral("moderatoren"), QJsonArray()); // Modell kennt keine Moderatoren
    root.insert(QStringLiteral("protokoll"), funktionaerListe(QStringLiteral("Protokollführer"), QStringLiteral("PR"), ro.protokollIds, false));
    {
        // Kombiniertes Turnier: Vermerk nach F I 6.2.7 an die besonderen
        // Vorkommnisse anhängen (nur bei der Ausgabe, AP1.25).
        std::string vk = t_.ablauf.vorkommnisse;
        if (kombiniert_)
            if (const std::string k = kombinationsvermerk(v_, t_); !k.empty())
                vk += (vk.empty() ? "" : "\n") + k;
        // Disqualifikationen mit Begründung (C 19.2) und die Entscheidungen des Turnierberichts (C 16.3.2) gehören dazu.
        for (const Ausfall &a : alleAusfaelle(t_))
            if (a.art == Ausfallart::Disqualifikation)
                vk += (vk.empty() ? "" : "\n")
                      + satz("%1: Nr. %2 disqualifiziert. Begründung: %3", rundenName(t_, a.runde), a.startnummer, a.begruendung.empty() ? "–" : a.begruendung);
        for (const Runde &r : t_.runden)
            for (const Schrittvermerk &x : r.schrittvermerke)
                if (x.disqualifikation)
                    vk += (vk.empty() ? "" : "\n")
                          + satz("%1: Nr. %2 disqualifiziert wegen Schrittbegrenzung.", rundenName(t_, static_cast<int>(&r - t_.runden.data())), x.startnummer);
        for (const Runde &r : t_.runden)
            for (const Trickvermerk &x : r.trickvermerke)
                if (x.disqualifikation)
                    vk += (vk.empty() ? "" : "\n")
                          + satz("%1: Nr. %2 disqualifiziert wegen Trickbegrenzung.", rundenName(t_, static_cast<int>(&r - t_.runden.data())), x.startnummer);
        for (const Vermerk &m : t_.ablauf.vermerke)
            if (gehoertZuVorkommnissen(m))
                vk += (vk.empty() ? "" : "\n") + m.text;
        root.insert(QStringLiteral("vorkommnisse"), textOderNull(vk));
    }

    bool ungueltig = false;
    root.insert(QStringLiteral("beginn"), zeitpunkt(t_.ablauf.beginn, &ungueltig));
    if (ungueltig)
        fehler(QSATZ("Beginnzeit „%1“ ist kein ISO-8601-Zeitpunkt.").arg(QString::fromStdString(t_.ablauf.beginn)));
    else if (t_.ablauf.beginn.empty())
        (endergebnis_ ? fehler(QSATZ("Beginnzeit des Turniers fehlt.")) : hinweis(QSATZ("Beginnzeit des Turniers fehlt.")));
    root.insert(QStringLiteral("ende"), zeitpunkt(t_.ablauf.ende, &ungueltig));
    if (ungueltig)
        fehler(QSATZ("Endzeit „%1“ ist kein ISO-8601-Zeitpunkt.").arg(QString::fromStdString(t_.ablauf.ende)));
    else if (t_.ablauf.ende.empty() && endergebnis_)
        fehler(QSATZ("Endzeit des Turniers fehlt."));

    root.insert(QStringLiteral("ablauf"), ablauf());
    if (istGruppenwettbewerb(wettbewerbsart_) && wettbewerbsart_ != QLatin1String("FormationStdLat")
        && std::count_if(t_.runden.begin(), t_.runden.end(), istPlatzierungsrunde) > 1)
        hinweis(QSATZ("Endrunde und Platzierungsrunde werden als A- und B-Finale (FA, FB) übertragen; für JMC ist das nicht "
                      "ausdrücklich dokumentiert."));
    root.insert(QStringLiteral("stichrunden"), stichrunden_.isEmpty() ? nullWert() : QJsonValue(stichrunden_));
    const bool gruppe = istGruppenwettbewerb(wettbewerbsart_);
    if (!gruppe && !t_.stichrunden.empty())
        hinweis(QSATZ("Stichrunde(n) nicht übertragen: die ESV-Schlüssel PSR/RSR gelten laut Doku nur für Gruppen- und "
                      "Formationswettbewerbe."));
    for (const Stichrunde &st : t_.stichrunden)
        if (!gruppe && st.zweck == Stichrundenzweck::PlatzEins)
            hinweis(QSATZ("Stichrunde um Platz 1: übertragen werden die Plätze nach der Stichrunde, die Endrundentabelle "
                                   "zeigt aber den geteilten Platz %1. Wie ESV eine Einzel-Stichrunde darstellt, ist nicht "
                                   "dokumentiert (offener Punkt) – bitte vor dem Hochladen mit der Ergebnisstelle klären.")
                        .arg(QString::fromStdString(platzText({st.platzVon, st.platzBis}))));
    root.insert(QStringLiteral("kombiniertMit"), kombiniertMit);
    if (t_.ablauf.zuschauer <= 0)
        hinweis(QSATZ("Zuschauerzahl nicht erfasst, übertragen als null."));
    root.insert(QStringLiteral("zuschauer"), t_.ablauf.zuschauer > 0 ? QJsonValue(t_.ablauf.zuschauer) : nullWert());

    QJsonArray starterListe;
    for (const Meldung *m : folge)
        starterListe.append(starter(*m));
    root.insert(QStringLiteral("starter"), starterListe);

    for (const auto &[i, e] : endrunden_)
        if (!e.auswertbar)
            (endergebnis_ ? fehler(QSATZ("Runde %1: Endrunde unvollständig oder fehlerhaft.").arg(i + 1))
                          : hinweis(QSATZ("Runde %1: Endrunde noch nicht auswertbar, Wertungen fehlen.").arg(i + 1)));
    if (endergebnis_ && !platzierungErreicht(t_))
        fehler(QSATZ("Endergebnis verlangt, aber das Turnier hat keine Endrunde."));
    root.insert(QStringLiteral("endrundentabellen"), endrundentabellen());
    root.insert(QStringLiteral("skatingtabellen"), skatingtabellen());
    root.insert(QStringLiteral("stichrundentabellen"), stichrundentabellen_.isEmpty() ? nullWert() : QJsonValue(stichrundentabellen_));

    hinweis(
        QSATZ("Punkte, Platzierungen und Aufstieg nicht berechnet (rechnet die ESV): punkte, platzierungenGesamt, punkteGesamt = "
              "null; aufstieg = 0 (2 nur bei erfasstem Aufstieg durch Beschluss, TSO F I 7.2.4); laufzettel = false."));
    {
        const Regelwerk &regeln = regelnDesTurniers(v_, t_);
        const std::vector<int> fehlend = fehlendePflichtaufstiege(t_, regeln, gesamt_, beschlussangaben(v_, t_));
        if (!fehlend.empty()) {
            QStringList nummern;
            for (int nr : fehlend)
                nummern << QString::number(nr);
            hinweis(QSATZ("Deutschland-Cup Hauptgruppe A: Die Plätze 1 bis 3 müssen aufsteigen (%1); "
                                   "kein Aufstieg durch Beschluss erfasst bei Nr. %2.")
                        .arg(QString::fromStdString(beschlussrahmen(t_, regeln).fundstelle), nummern.join(QStringLiteral(", "))));
        }
    }
    // Equality-Paare (TSO 2027 Anhang 8): die Schnittstelle kennt kein
    // DVET-Kennzeichen, das Verfahren im ESV-Portal ist laut Pilot noch nicht
    // beschrieben. Nichts erfinden: wie gewöhnliche Starter, aufstieg = 0 (AP1.6).
    if (const std::vector<int> eq = startnummernOhneAufstieg(v_, t_); !eq.empty()) {
        QStringList nummern;
        for (int nr : eq)
            nummern << QString::number(nr);
        hinweis(QSATZ("Equality-Paar Nr. %1: in der ESV-Datei ohne eigenes Kennzeichen (die Schnittstelle hat dafür "
                               "kein Feld; Verfahren im ESV-Portal laut %2 noch nicht beschrieben), aufstieg = 0.")
                    .arg(nummern.join(QStringLiteral(", ")), QString::fromStdString(equalityFundstelle(v_, t_))));
    }

    d.dokument = QJsonDocument(root);
    d.daten = serialisiere(d.dokument);
    d.befunde = befunde_;
    return d;
}

} // namespace

namespace {
// TAF-Turniere gehen nie an die ESV. Die Sperre sitzt hier, weil jeder Sendeweg
// seine Daten von hier holt: ohne Daten und Turnier-ID gibt es nichts zu senden.
QString tafSperre() { return QSATZ("TAF-Turnier: Es wird nicht an die ESV des DTV gemeldet."); }

bool istTaf(const Turnier &t) { return verbandDesTurniers(t) == Verband::TAF; }

bool tafBeteiligt(const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    return istTaf(t) || (f && istTaf(*f))
           || (istKombiniert(v, t) && std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
                  const Turnier *g = fuehrendesTurnier(v, x);
                  return istTaf(x) && g && (g == f || g == &t);
              }));
}
} // namespace

Ergebnisdatei erzeugeErgebnis(const Veranstaltung &v, int turnierIndex, const Optionen &o)
{
    if (turnierIndex < 0 || turnierIndex >= static_cast<int>(v.turniere.size())) {
        Ergebnisdatei d;
        d.befunde.append({Schwere::Fehler, QSATZ("Turnier %1 gibt es nicht.").arg(turnierIndex)});
        return d;
    }
    const Turnier &t = v.turniere[turnierIndex];
    if (tafBeteiligt(v, t)) {
        Ergebnisdatei d;
        d.befunde.append({Schwere::Fehler, tafSperre()});
        return d;
    }
    // Kombiniertes Turnier: Partner aus dem führenden Turnier, führendes mit Sicht auf sich selbst.
    if (const Turnier *f = fuehrendesTurnier(v, t))
        return Erzeuger(v, *f, o, &t).erzeuge();
    if (t.kombination.gesetzt())
        return Erzeuger(v, t, o, &t).erzeuge();
    return Erzeuger(v, t, o).erzeuge();
}

Ergebnisdatei erzeugeAusfallmeldung(const Veranstaltung &v, int turnierIndex)
{
    Ergebnisdatei d;
    if (turnierIndex < 0 || turnierIndex >= static_cast<int>(v.turniere.size())) {
        d.befunde.append({Schwere::Fehler, QSATZ("Turnier %1 gibt es nicht.").arg(turnierIndex)});
        return d;
    }
    const Turnier &t = v.turniere[turnierIndex];
    if (tafBeteiligt(v, t)) {
        d.befunde.append({Schwere::Fehler, tafSperre()});
        return d;
    }
    d.mediaType = QStringLiteral("application/vnd.tanzsport.esv.v1.turnierausfall.l2+json");
    d.turnierId = alsGanzzahl(t.turnierNummer);
    if (!d.turnierId)
        d.befunde.append({Schwere::Fehler, QSATZ("ESV-Turnier-ID fehlt: Feld „Turniernummer“ leer oder keine Zahl.")});
    if (t.ablauf.zustand != Ablaufzustand::Ausgefallen)
        d.befunde.append({Schwere::Fehler, QSATZ("Turnier ist nicht als ausgefallen vermerkt.")});
    if (!t.runden.empty())
        d.befunde.append({Schwere::Hinweis,
                          QSATZ("Turnier hat bereits Runden – statt der Ausfallmeldung wäre ein Ergebnis-Upload zu prüfen.")});
    QJsonObject root;
    std::string vk = t.ablauf.vorkommnisse;
    for (const Vermerk &m : t.ablauf.vermerke) // auch der Grund des Ausfalls
        if (gehoertZuVorkommnissen(m))
            vk += (vk.empty() ? "" : "\n") + m.text;
    root.insert(QStringLiteral("vorkommnisse"), textOderNull(vk));
    d.dokument = QJsonDocument(root);
    d.daten = serialisiere(d.dokument);
    d.endergebnis = true; // „immer ein Turnierabschluss“
    return d;
}

bool partnerdateiVeraltet(const Veranstaltung &v, const Turnier &neu)
{
    const auto alt = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return t.id == neu.id; });
    if (alt == v.turniere.end())
        return false;
    std::vector<int> abgegeben;
    for (const Turnier *p : partnerturniere(v, *alt))
        if (p->ablauf.esvErstellt && p->ablauf.zustand != Ablaufzustand::Ausgefallen) // dort steht er für die Ausfallmeldung
            abgegeben.push_back(static_cast<int>(p - v.turniere.data()));
    if (abgegeben.empty())
        return false;
    if (alt->ablauf.esvErstellt && !neu.ablauf.esvErstellt)
        return true;
    Veranstaltung danach = v;
    danach.turniere[static_cast<std::size_t>(alt - v.turniere.begin())] = neu;
    return std::any_of(abgegeben.begin(), abgegeben.end(),
                       [&](int i) { return erzeugeErgebnis(v, i).daten != erzeugeErgebnis(danach, i).daten; });
}

bool ersetzeTurnier(Veranstaltung &v, const Turnier &t)
{
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == t.id; });
    if (it == v.turniere.end())
        return false;
    const bool abgegeben = it->ablauf.esvErstellt, partnerdatei = partnerdateiVeraltet(v, t);
    *it = t;
    it->ablauf.partnerVeraltet = partnerdatei;
    setzePartnermerkerZurueck(v);
    // Abgegeben wird nur am Hauptrechner; ein älterer Stand des Partners setzt den Merker nicht wieder.
    if (!abgegeben && fuehrendesTurnier(v, *it))
        it->ablauf.esvErstellt = false;
    return true;
}

QString uploadSperre(const Turnier &t, bool endergebnis)
{
    if (istTaf(t))
        return tafSperre();
    for (int i = 0; i + 1 < static_cast<int>(t.runden.size()); ++i)
        if (folgerundeOhneBeste(t, i))
            return QSATZ("Nach dieser Runde folgt eine Hoffnungsrunde oder ein Kleines Finale; hochgeladen wird erst danach.");
    static const QStringList stichrunden{QStringLiteral("formation"), QStringLiteral("smallgroup"), QStringLiteral("small group")};
    const QString art = QString::fromStdString(t.wettbewerbsart).toLower();
    if (!endergebnis && std::any_of(stichrunden.begin(), stichrunden.end(), [&](const QString &x) { return art.contains(x); }))
        return QSATZ("Bei Formationen und Gruppen kann eine Stichrunde das Ergebnis noch ändern; hochgeladen wird nur das Endergebnis.");
    return {};
}

QString uploadSperre(const Veranstaltung &v, int turnierIndex, bool endergebnis)
{
    const Turnier &t = v.turniere.at(static_cast<std::size_t>(turnierIndex));
    const Turnier *f = fuehrendesTurnier(v, t);
    return uploadSperre(f ? *f : t, endergebnis);
}

QList<Befund> pruefeErgebnis(const Veranstaltung &v, int turnierIndex, const Optionen &o)
{
    return erzeugeErgebnis(v, turnierIndex, o).befunde;
}

} // namespace tz::esv
