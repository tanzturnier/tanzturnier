#include "assistentvorbereitung.h"

#include "anzeigenamen.h"
#include "assistent/schema.h"
#include "assistentdiagnose.h"
#include "assistentschutz.h"
#include "assistentsperre.h"
#include "daten/speicher.h"
#include "diagnose/flugschreiber.h"
#include "kern/ablauf.h"
#include "kern/kombiniert.h"
#include "kern/planregeln.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"
#include "seiten.h"

#include <QCoreApplication>
#include <QDate>
#include <QJsonArray>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QTime>

#include <algorithm>

namespace tz {

namespace {

QString tr(const char *t) { return QCoreApplication::translate("tz", t); }
QString q(const std::string &s) { return QString::fromStdString(s); }

const QString kVorhanden = QStringLiteral("vorhanden-");
const QString kWeg = QStringLiteral("[ausgeblendet]");
constexpr int kEintraegeHoechstens = 200;

QString bezug(int id) { return kVorhanden + QString::number(id); }
int vorhanden(const QString &s) { return s.startsWith(kVorhanden) ? s.mid(kVorhanden.size()).toInt() : 0; }

bool istTag(const QString &s) { return s.size() == 10 && QDate::fromString(s, Qt::ISODate).isValid(); }
bool istUhrzeit(const QString &s)
{
    static const QRegularExpression u(QStringLiteral("^([01]\\d|2[0-3]):[0-5]\\d$"));
    return u.match(s).hasMatch();
}
QString uhr(const std::string &iso) { return iso.size() >= 16 ? q(iso.substr(11, 5)) : QString(); }
QString tagtext(const QString &iso) { return QDate::fromString(iso, Qt::ISODate).toString(QStringLiteral("dd.MM.yyyy")); }

QJsonObject text(int min, int max, const char *zweck) { return {{"type", "string"}, {"minLength", min}, {"maxLength", max}, {"description", zweck}}; }
QJsonObject zahl(const char *art, double min, double max, const char *zweck) { return {{"type", art}, {"minimum", min}, {"maximum", max}, {"description", zweck}}; }
QJsonObject liste(const QJsonObject &je, int max, const char *zweck) { return {{"type", "array"}, {"maxItems", max}, {"items", je}, {"description", zweck}}; }
QJsonObject objekt(const QJsonObject &felder, const QJsonArray &pflicht) { return {{"type", "object"}, {"properties", felder}, {"required", pflicht}, {"additionalProperties", false}}; }

// Regelwerk zur Turnierform: Die Formen der WDSF beginnen mit „WDSF“, daran erkennt es auch der Kern.
Verband verbandDerForm(const QString &form)
{
    Turnier t;
    t.turnierform = form.toStdString();
    return verbandDesTurniers(t);
}

QStringList namen(const std::vector<std::string> &l)
{
    QStringList a;
    for (const std::string &x : l)
        a << q(x);
    return a;
}
// Werte des Regelwerks für den Assistenten: aus eigenen Regeldateien nur, was auch in einer mitgelieferten steht.
QStringList hinaus(const QStringList &l)
{
    QStringList a;
    for (const QString &x : l)
        if (bekannterBegriff(x))
            a << x;
    return a;
}

struct Fehlerliste {
    Vorbereitungsprobe &p;
    void form(const QString &wo, const QString &t)
    {
        p.formfehler = true;
        p.fehler << wo + QStringLiteral(": ") + t;
        p.fehlerAssistent << p.fehler.last();
    }
    void stand(const QString &t) { stand(t, t); }
    void stand(const QString &mensch, const QString &assistent) { p.fehler << mensch, p.fehlerAssistent << assistent; }
};

void unbekannt(Fehlerliste &f, const QString &wo, const char *feld, const QStringList &erlaubt)
{
    const QStringList e = hinaus(erlaubt);
    f.form(wo, QStringLiteral("%1 gibt es im geltenden Regelwerk nicht. Erlaubt: %2. Passt nichts davon, das Turnier weglassen und unter offene_fragen nennen.")
                   .arg(QLatin1String(feld), e.isEmpty() ? QStringLiteral("nichts, das Feld bleibt leer") : e.join(QStringLiteral(", "))));
}

QString turnierwer(const Veranstaltung &v, int id)
{
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        if (v.turniere[i].id == id)
            return anzeigeTitel(v.turniere[i], static_cast<int>(i));
    return {};
}
QString flaechenwer(const Veranstaltung &v, int id)
{
    const Flaeche *f = findeFlaeche(v, id);
    return f ? q(f->kuerzel) : tr("ohne Fläche");
}

bool eingeplant(const Zeitplan &z, int turnierId)
{
    return std::any_of(z.tage.begin(), z.tage.end(), [&](const Zeitplantag &t) {
        return std::any_of(t.positionen.begin(), t.positionen.end(), [&](const Zeitplanposition &p) { return p.turnierId == turnierId; });
    });
}

// Ganze Turniere und Blöcke einer Fläche mit Beginn und Ende, in der Reihenfolge des Plans.
QList<Vorbereitungszeile> zeilen(const Veranstaltung &v, const Zeitplantag &t, const Zeitplanrechnung &r, const std::function<bool(int)> &nimm)
{
    QList<Vorbereitungszeile> l;
    QMap<int, qsizetype> wo; // Turnier → Zeile
    for (const Zeitplanposition &p : t.positionen) {
        const Planzeit *z = r.zeit(p.id);
        if (!nimm(p.id) || !z)
            continue;
        if (p.art == Positionsart::FreierBlock) {
            // Die Pausen zwischen den Runden eines Turniers gehören zu ihm.
            const auto dieses = std::find_if(t.positionen.begin(), t.positionen.end(), [&](const Zeitplanposition &y) { return y.id == p.id; });
            const auto naechste = std::find_if(dieses, t.positionen.end(), [](const Zeitplanposition &y) { return y.art != Positionsart::FreierBlock; });
            if (p.startetVonSelbst && (p.titel == "Pause" || p.titel == "Umziehpause") && p.nichtVor.empty() && naechste != t.positionen.end() && wo.contains(naechste->turnierId))
                continue;
            l << Vorbereitungszeile{{}, q(p.titel), {}, 0, false, z->start, z->ende};
            continue;
        }
        if (!wo.contains(p.turnierId)) {
            wo[p.turnierId] = l.size();
            l << Vorbereitungszeile{bezug(p.turnierId), turnierwer(v, p.turnierId), {}, z->paare, z->erwartet, z->start, z->ende};
        }
        Vorbereitungszeile &x = l[wo[p.turnierId]];
        x.ende = z->ende;
        const QString name = p.art == Positionsart::Siegerehrung ? tr("Siegerehrung") : anzeigePlanrunde(v, p.turnierId, p.runde, z->generalLook);
        x.runden += (x.runden.isEmpty() ? QString() : QStringLiteral(", ")) + name;
    }
    return l;
}

std::string endeDes(const Zeitplantag &t, const Zeitplanrechnung &r)
{
    std::string e;
    for (const Zeitplanposition &p : t.positionen)
        if (const Planzeit *z = r.zeit(p.id))
            e = std::max(e, z->ende);
    return e;
}

} // namespace

int Vorbereitungsprobe::zahl(Vorbereitungsbefund::Art a) const
{
    return static_cast<int>(std::count_if(befunde.begin(), befunde.end(), [a](const Vorbereitungsbefund &b) { return b.art == a; }));
}

bool unberuehrbar(const Turnier &t)
{
    return !t.runden.empty() || t.ablauf.schritt > Ablaufschritt::Pruefung || turnierstand(t).zustand != Turnierzustand::NichtBegonnen;
}

QJsonObject vorbereitungsfelder()
{
    static const QJsonObject o{
        {"flaechen", liste(objekt({{"kuerzel", text(1, 20, "kurzer Name, etwa „A“ oder „Saal 1“; darauf beziehen sich turniere und zeitplan")},
                                   {"belag", text(1, 40, "etwa „Parkett“")},
                                   {"laenge", zahl("number", 1, 200, "Meter")},
                                   {"breite", zahl("number", 1, 200, "Meter")},
                                   {"max_paare", zahl("integer", 1, 100, "so viele Paare tanzen höchstens zugleich")}},
                                  {"kuerzel"}),
                           10, "nur Flächen, die es in der Veranstaltung noch nicht gibt")},
        {"turniere", liste(objekt({{"kennung", text(1, 20, "frei gewählt, eindeutig im Vorschlag, etwa „t1“")},
                                   {"titel", text(1, 100, "nur, wenn die Ausschreibung einen eigenen Namen nennt, etwa „Maipokal“; ohne: Startgruppe, Klasse und Turnierart. Keine Personennamen")},
                                   {"wettbewerbsart", text(1, 60, "nach vorbereitung_regeln, etwa „Einzel“")},
                                   {"turnierform", text(1, 60, "Kürzel nach vorbereitung_regeln, etwa „OT“; Formen der WDSF beginnen mit „WDSF“")},
                                   {"startgruppe", text(1, 60, "genau wie im Regelwerk, etwa „Hauptgruppe“; Unbekanntes weist den ganzen Vorschlag ab. Fasst die Ausschreibung Gruppen zusammen (etwa „Kinder I/II“), nicht selbst aufteilen, sondern weglassen und unter offene_fragen nennen")},
                                   {"startklasse", text(1, 60, "etwa „B“; weglassen, wenn die Wettbewerbsart keine kennt")},
                                   {"turnierart", text(1, 60, "etwa „Standard“")},
                                   {"taenze", liste(text(1, 60, "Name nach vorbereitung_regeln"), 20, "nur bei Abweichung von den Tänzen des Regelwerks")},
                                   {"datum", text(10, 10, "JJJJ-MM-TT")},
                                   {"beginn", text(5, 5, "HH:MM, angekündigter Beginn; weglassen, wenn die Ausschreibung keinen nennt")},
                                   {"flaeche", text(1, 20, "Kürzel einer neuen Fläche oder „vorhanden-2“ aus vorbereitung_stand")},
                                   {"erwartete_paare", zahl("integer", 2, 500, "Zahl für den Zeitplan, bis Meldungen da sind; bei einer Spanne die obere. Nur, wenn der Anwender oder die Ausschreibung sie nennt; nicht schätzen, ohne es unter "
                                                                              "offene_fragen zu sagen")},
                                   {"zulassung", text(1, 60, "etwa „offen“ oder „nur Landesverband“, wenn genannt")}},
                                  {"kennung", "wettbewerbsart", "turnierform", "startgruppe", "turnierart", "datum"}),
                           60, "neue Turniere")},
        {"zeitplan", liste(objekt({{"tag", text(10, 10, "JJJJ-MM-TT")},
                                   {"flaeche", text(1, 20, "Kürzel einer neuen Fläche oder „vorhanden-2“; weglassen = ohne Fläche")},
                                   {"beginn", text(5, 5, "HH:MM, Beginn des ersten Eintrags")},
                                   {"eintraege", liste(objekt({{"turnier", text(1, 20, "kennung eines neuen Turniers oder „vorhanden-7“ aus vorbereitung_stand: alle Runden mit Pausen und Siegerehrung")},
                                                              {"block", text(1, 60, "statt turnier: freier Block, etwa „Eintanzen“, „Mittagspause“, „Show“")},
                                                              {"minuten", zahl("integer", 1, 600, "Dauer, nur bei block")},
                                                              {"nicht_vor", text(5, 5, "HH:MM, frühester Beginn, nur bei block; ein Turnier beginnt nicht vor seinem beginn")}},
                                                             {}),
                                                      100, "in der Reihenfolge des Ablaufs")}},
                                  {"tag", "eintraege"}),
                           40, "je Tag und Fläche ein Eintrag; wird hinten an einen vorhandenen Plan angehängt")},
        {"offene_fragen", liste(text(3, 300, "ein Satz für den Anwender"), 30, "was in der Ausschreibung fehlt, unklar ist oder angenommen wurde; nicht raten, sondern hier nennen")}};
    return o;
}

Vorbereitungsprobe pruefeVorbereitung(const Veranstaltung &v, const QJsonObject &inhalt, const std::string &jetzt)
{
    using Art = Vorbereitungsbefund::Art;
    Vorbereitungsprobe p;
    Fehlerliste f{p};
    // Auch beim Übernehmen: Die Vorschlagsdatei kann verändert sein.
    if (const QString x = assistent::schemafehler(objekt(vorbereitungsfelder(), {}), inhalt); !x.isEmpty()) {
        p.formfehler = true;
        p.fehler << x;
        p.fehlerAssistent << x;
        return p;
    }
    const QJsonArray flaechen = inhalt["flaechen"].toArray(), turniere = inhalt["turniere"].toArray(), plan = inhalt["zeitplan"].toArray();
    // Gerechnet wird im Oberflächen-Faden: begrenzen, was ein Aufruf kosten kann.
    if (qsizetype alle = 0; std::for_each(plan.begin(), plan.end(), [&alle](const QJsonValue &x) { alle += x["eintraege"].toArray().size(); }), alle > kEintraegeHoechstens) {
        f.form(QStringLiteral("zeitplan"), QStringLiteral("höchstens %1 eintraege insgesamt.").arg(kEintraegeHoechstens));
        return p;
    }
    if (flaechen.isEmpty() && turniere.isEmpty() && plan.isEmpty()) {
        f.form(QStringLiteral("Eingabe"), QStringLiteral("Der Vorschlag ist leer. Er braucht turniere, flaechen oder zeitplan."));
        return p;
    }
    Veranstaltung &n = p.danach = v;

    // --- Flächen ---
    QMap<QString, int> flaeche; // Bezug → Kennung
    for (const Flaeche &x : v.flaechen)
        flaeche[bezug(x.id)] = x.id;
    const auto flaechenbezug = [&](int id) {
        const auto it = std::find(flaeche.cbegin(), flaeche.cend(), id);
        return it == flaeche.cend() ? QString() : it.key();
    };
    for (qsizetype i = 0; i < flaechen.size(); ++i) {
        const QJsonObject o = flaechen.at(i).toObject();
        const QString wo = QStringLiteral("flaechen[%1]").arg(i), k = saubererText(o["kuerzel"].toString(), 20);
        if (k.isEmpty() || k.startsWith(kVorhanden) || flaeche.contains(k)) {
            f.form(wo, QStringLiteral("kuerzel ist leer, doppelt oder beginnt mit „vorhanden-“."));
            continue;
        }
        if (o.contains(QLatin1String("laenge")) != o.contains(QLatin1String("breite")))
            f.form(wo, QStringLiteral("laenge und breite nur zusammen."));
        Flaeche x;
        x.id = naechsteId(n.flaechen);
        x.kuerzel = k.toStdString();
        x.belag = saubererText(o["belag"].toString(), 40).toStdString();
        x.laenge = o["laenge"].toDouble();
        x.breite = o["breite"].toDouble();
        x.maxPaare = o["max_paare"].toInt();
        if (std::any_of(v.flaechen.begin(), v.flaechen.end(), [&](const Flaeche &y) { return y.kuerzel == x.kuerzel; }))
            p.befunde << Vorbereitungsbefund{Art::Unklar, k, k, tr("Eine Fläche mit diesem Kürzel gibt es schon. Der Vorschlag legt eine zweite an."), {}, {}, true}; // dem Assistenten nicht: freier Text
        flaeche[k] = x.id;
        p.neueFlaechen << x.id;
        n.flaechen.push_back(x);
    }

    // --- Turniere ---
    QMap<QString, int> turnier; // Schlüssel → Kennung
    const QDate von = QDate::fromString(q(v.datumVon), Qt::ISODate), bis = QDate::fromString(q(v.datumBis.empty() ? v.datumVon : v.datumBis), Qt::ISODate);
    if (!turniere.isEmpty() && !von.isValid())
        p.befunde << Vorbereitungsbefund{Art::Unklar, {}, {}, tr("Die Veranstaltung hat noch kein Datum. Tragen Sie es unter „Veranstaltung“ ein."), {}, {}, false};
    bool dtv = false;
    struct Sammlung {
        QStringList wo, wer;
        void operator<<(const QPair<QString, QString> &x) { wo << x.first, wer << x.second; }
    };
    Sammlung ohneBeginn, ohnePaare, ohneFlaeche; // gesammelt: je Turnier ein Satz wäre bei zwanzig Turnieren unlesbar
    for (qsizetype i = 0; i < turniere.size(); ++i) {
        const QJsonObject o = turniere.at(i).toObject();
        const QString k = o["kennung"].toString();
        static const QRegularExpression form(QStringLiteral("^[A-Za-z0-9_-]+$"));
        const QString wo = QStringLiteral("turniere[%1]").arg(i);
        if (!form.match(k).hasMatch() || k.startsWith(kVorhanden) || turnier.contains(k)) {
            f.form(wo, QStringLiteral("kennung braucht Buchstaben, Ziffern, - oder _, eindeutig und nicht „vorhanden-“ am Anfang."));
            continue;
        }
        Turnier t;
        t.id = naechsteId(n.turniere);
        turnier[k] = t.id; // auch mit Fehlern, sonst käme jeder im Zeitplan noch einmal
        const QString ort = QStringLiteral("%1 (%2)").arg(wo, k);
        const Verband verband = verbandDerForm(o["turnierform"].toString());
        const Regelwerk &regeln = regelnDerVeranstaltung(v, verband);
        const std::string gruppe = o["startgruppe"].toString().toStdString(), klasse = o["startklasse"].toString().toStdString(), art = o["turnierart"].toString().toStdString();
        const Wettbewerbsart *wa = regeln.wettbewerbsart(o["wettbewerbsart"].toString().toStdString());
        if (!wa) {
            QStringList l;
            for (const Wettbewerbsart &x : regeln.wettbewerbsarten)
                l << q(x.name);
            unbekannt(f, ort, "wettbewerbsart", l);
            continue;
        }
        const qsizetype bisher = p.fehler.size();
        QStringList formen, arten;
        for (const Turnierform &x : wa->turnierformen)
            formen << q(x.kuerzel);
        for (const Turnierart &x : wa->turnierarten)
            arten << q(x.name);
        if (!formen.contains(o["turnierform"].toString()))
            unbekannt(f, ort, "turnierform", formen);
        if (!namen(wa->startgruppen).contains(q(gruppe)))
            unbekannt(f, ort, "startgruppe", namen(wa->startgruppen));
        if (!klasse.empty() && !namen(wa->startklassen).contains(q(klasse)))
            unbekannt(f, ort, "startklasse", namen(wa->startklassen));
        if (!arten.contains(q(art)))
            unbekannt(f, ort, "turnierart", arten);
        if (!istTag(o["datum"].toString()))
            f.form(ort, QStringLiteral("datum ist kein Tag in der Form JJJJ-MM-TT."));
        if (o.contains(QLatin1String("beginn")) && !istUhrzeit(o["beginn"].toString()))
            f.form(ort, QStringLiteral("beginn ist keine Uhrzeit in der Form HH:MM."));
        if (o.contains(QLatin1String("flaeche"))) {
            if (const auto it = flaeche.constFind(o["flaeche"].toString()); it != flaeche.constEnd())
                t.flaecheId = *it;
            else if (vorhanden(o["flaeche"].toString()))
                f.stand(tr("Eine Fläche, auf die sich der Vorschlag bezieht, gibt es nicht mehr."));
            else
                f.form(ort, QStringLiteral("flaeche ist weder unter flaechen angelegt noch in vorbereitung_stand genannt."));
        }
        if (!o.contains(QLatin1String("flaeche")) && n.flaechen.size() == 1)
            t.flaecheId = n.flaechen.front().id; // die einzige, wie bei „Neues Turnier“
        const std::vector<std::string> soll = wa->taenzeFuer(art, klasse, gruppe);
        if (o.contains(QLatin1String("taenze"))) {
            const Turnierart *ta = wa->turnierart(art);
            for (const QJsonValue &x : o["taenze"].toArray()) {
                const std::string tanz = x.toString().toStdString();
                if (ta && std::find(ta->taenze.begin(), ta->taenze.end(), tanz) == ta->taenze.end())
                    f.form(ort, QStringLiteral("taenze: Einen der Tänze kennt das Regelwerk in dieser Turnierart nicht. Erlaubt: %1.").arg(hinaus(namen(ta->taenze)).join(QStringLiteral(", "))));
                if (std::find(t.taenze.begin(), t.taenze.end(), tanz) != t.taenze.end())
                    f.form(ort, QStringLiteral("taenze: Ein Tanz steht doppelt."));
                t.taenze.push_back(tanz);
            }
            if (t.taenze.empty())
                f.form(ort, QStringLiteral("taenze ist leer; weglassen heißt: nach dem Regelwerk."));
        } else {
            t.taenze = soll;
        }
        if (p.fehler.size() > bisher)
            continue;

        t.titel = saubererText(o["titel"].toString(), 100).toStdString();
        t.wettbewerbsart = wa->name;
        t.turnierform = o["turnierform"].toString().toStdString();
        t.startgruppe = gruppe;
        t.startklasse = klasse;
        t.turnierart = art;
        t.datum = o["datum"].toString().toStdString();
        t.uhrzeit = o["beginn"].toString().toStdString();
        t.zulassung = saubererText(o["zulassung"].toString(), 60).toStdString();
        t.erwartetePaare = o["erwartete_paare"].toInt();
        if (verbandDesTurniers(t) != verband) { // „WDSF …“ in der Zulassung stellte das Turnier auf ein anderes Regelwerk
            f.form(ort, QStringLiteral("zulassung darf nicht mit „WDSF“ beginnen; dafür gibt es die Turnierformen der WDSF."));
            continue;
        }
        vermerkeAssistent(t, jetzt);
        dtv |= verband == Verband::DTV;
        n.turniere.push_back(t);
        p.neueTurniere << t.id;

        const QString wer = turnierwer(n, t.id);
        const auto sage = [&](Art a, const QString &s, const QString &fundstelle = {}) { p.befunde << Vorbereitungsbefund{a, k, wer, s, {}, fundstelle, false}; };
        const QString tso = verband == Verband::DTV && wa->name == "Einzel" && !regeln.eigen() ? QStringLiteral("TSO ") : QString(); // Teil F I gilt nur dafür
        if (!klasse.empty() && !wa->klasseZulaessig(gruppe, klasse))
            sage(Art::Verstoss, tr("Die Klasse %1 gibt es in der Startgruppe %2 nach dem Regelwerk nicht.").arg(q(klasse), q(gruppe)), tso.isEmpty() ? tso : tso + QStringLiteral("F I 2.1"));
        if (klasse.empty() && !wa->startklassen.empty())
            sage(Art::Unklar, tr("Die Startklasse fehlt."));
        // Veranstaltungen von vor Revision 2 (TSO 2026) und 6 (TSO 2027) tragen Regeldaten ohne `anzahl`: Dort gälten für E alle Tänze.
        const int anzahl = wa->tanzanzahl(art, klasse, gruppe);
        const bool einTanz = anzahl == 1 || (anzahl == 0 && !tso.isEmpty() && klasse == "E");
        const bool regelgerecht = einTanz ? t.taenze.size() == 1 && std::find(soll.begin(), soll.end(), t.taenze.front()) != soll.end() : wa->taenzeRegelgerecht(t.taenze, art, klasse, gruppe);
        if (einTanz && t.taenze.size() != 1)
            sage(Art::Unklar, tr("In der Klasse E wird ein einzelner Tanz ausgetragen. Welcher, geht aus dem Vorschlag nicht hervor."), tso + QStringLiteral("F I 3.2"));
        else if (!soll.empty() && !regelgerecht)
            p.befunde << Vorbereitungsbefund{Art::Verstoss, k, wer, tr("Die Tänze weichen vom Regelwerk ab. Vorgesehen: %1.").arg(namen(soll).join(QStringLiteral(", "))),
                                             tr("Die Tänze weichen vom Regelwerk ab. Vorgesehen: %1.").arg(hinaus(namen(soll)).join(QStringLiteral(", "))), tso.isEmpty() ? tso : tso + QStringLiteral("F I 3.2"), false};
        // Angezeigt wird überall der Titel; nennt er eine andere Gruppe oder Klasse, führt er in die Irre.
        if (const QString titel = q(t.titel); !titel.isEmpty()) {
            QString gefunden;
            for (const std::string &g : wa->startgruppen)
                if (q(g).size() > gefunden.size() && QRegularExpression(QStringLiteral("\\b%1\\b(?! ?(I|V)+\\b)").arg(QRegularExpression::escape(q(g)))).match(titel).hasMatch())
                    gefunden = q(g);
            QString andere;
            if (!gefunden.isEmpty())
                if (const auto m = QRegularExpression(QRegularExpression::escape(gefunden) + QStringLiteral(" ([A-Z])\\b")).match(titel); m.hasMatch())
                    andere = m.captured(1);
            if ((!gefunden.isEmpty() && gefunden != q(gruppe)) || (!andere.isEmpty() && andere != q(klasse)))
                sage(Art::Unklar, tr("Der eigene Titel nennt eine andere Startgruppe oder Klasse als das Turnier."));
        }
        const QDate d = QDate::fromString(q(t.datum), Qt::ISODate);
        if (von.isValid() && (d < von || (bis.isValid() && d > bis)))
            sage(Art::Unklar, tr("Der %1 liegt außerhalb der Veranstaltung.").arg(tagtext(q(t.datum))));
        for (const Turnier &x : n.turniere)
            if (x.id != t.id && x.ablauf.zustand != Ablaufzustand::Ausgefallen && x.wettbewerbsart == t.wettbewerbsart && x.startgruppe == t.startgruppe && x.startklasse == t.startklasse && x.turnierart == t.turnierart
                && x.datum == t.datum && (!einTanz || x.taenze == t.taenze)) {
                const bool alt = std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &y) { return y.id == x.id; });
                if (alt)
                    p.rueckfragen << tr("Ein Turnier „%1“ gibt es an diesem Tag schon. Danach stünde es zweimal da.").arg(wer);
                sage(Art::Unklar, alt ? tr("Ein Turnier mit derselben Startgruppe, Klasse und Turnierart gibt es an diesem Tag schon.") : tr("Dieses Turnier steht zweimal im Vorschlag."));
                break;
            }
        if (t.uhrzeit.empty())
            ohneBeginn << qMakePair(k, wer);
        if (!t.erwartetePaare)
            ohnePaare << qMakePair(k, wer);
        if (!t.flaecheId && n.flaechen.size() > 1)
            ohneFlaeche << qMakePair(k, wer);
    }
    if (!p.fehler.isEmpty())
        return p;

    // --- Zeitplan: nur anhängen ---
    const Zeitplan vorher = n.zeitplan;
    const int abPosition = naechstePositionId(n.zeitplan);
    QSet<QString> benutzt;
    QSet<int> geplant;
    for (qsizetype i = 0; i < plan.size(); ++i) {
        const QJsonObject o = plan.at(i).toObject();
        const QString wo = QStringLiteral("zeitplan[%1]").arg(i), tag = o["tag"].toString(), fl = o["flaeche"].toString();
        int fid = 0;
        if (!istTag(tag))
            f.form(wo, QStringLiteral("tag ist kein Tag in der Form JJJJ-MM-TT."));
        if (o.contains(QLatin1String("beginn")) && !istUhrzeit(o["beginn"].toString()))
            f.form(wo, QStringLiteral("beginn ist keine Uhrzeit in der Form HH:MM."));
        if (!fl.isEmpty()) {
            if (const auto it = flaeche.constFind(fl); it != flaeche.constEnd())
                fid = *it;
            else if (vorhanden(fl))
                f.stand(tr("Eine Fläche, auf die sich der Vorschlag bezieht, gibt es nicht mehr."));
            else
                f.form(wo, QStringLiteral("flaeche ist weder unter flaechen angelegt noch in vorbereitung_stand genannt."));
        }
        if (fl.isEmpty() && n.flaechen.size() == 1)
            fid = n.flaechen.front().id;
        const QString stelle = tag + QLatin1Char(' ') + QString::number(fid);
        if (p.fehler.isEmpty() && benutzt.contains(stelle))
            f.form(wo, QStringLiteral("Tag und Fläche stehen schon in einem früheren Eintrag; dort zusammenfassen."));
        benutzt << stelle;
        const QJsonArray eintraege = o["eintraege"].toArray();
        if (eintraege.isEmpty())
            f.form(wo, QStringLiteral("eintraege ist leer."));
        if (!p.fehler.isEmpty())
            continue;

        Zeitplantag &z = zeitplantag(n.zeitplan, tag.toStdString(), fid);
        const std::string beginn = o["beginn"].toString().toStdString();
        const QString wer = tr("%1, Fläche %2").arg(tagtext(tag), flaechenwer(n, fid));
        if (const auto da = std::find_if(vorher.tage.begin(), vorher.tage.end(), [&](const Zeitplantag &y) { return y.tag == z.tag && y.flaecheId == fid; }); z.positionen.empty() && da != vorher.tage.end())
            p.leereTage.append(QJsonObject{{"tag", tag}, {"flaeche", fid}, {"beginn", q(da->beginn)}});
        if (z.positionen.empty() && z.beginn.empty() && !beginn.empty())
            z.beginn = beginn;
        else if (z.positionen.empty() && !beginn.empty() && beginn != z.beginn)
            p.befunde << Vorbereitungsbefund{Art::Hinweis, tag, wer, tr("Für diesen Tag ist schon ein Beginn eingetragen: %1 Uhr. Er bleibt.").arg(q(z.beginn)), {}, {}, false};
        else if (!beginn.empty() && beginn != z.beginn)
            p.befunde << Vorbereitungsbefund{Art::Hinweis, tag, wer, tr("Dort steht schon ein Plan. Der Vorschlag wird hinten angehängt, der Beginn des Tages bleibt."), {}, {}, false};
        for (qsizetype j = 0; j < eintraege.size(); ++j) {
            const QJsonObject e = eintraege.at(j).toObject();
            const QString hier = QStringLiteral("%1.eintraege[%2]").arg(wo).arg(j);
            const bool istTurnier = e.contains(QLatin1String("turnier"));
            if (istTurnier == e.contains(QLatin1String("block"))) {
                f.form(hier, QStringLiteral("genau eines von turnier und block."));
                continue;
            }
            if (!istTurnier) {
                Zeitplanposition b;
                b.art = Positionsart::FreierBlock;
                b.titel = saubererText(e["block"].toString(), 60).toStdString();
                b.dauer = e["minuten"].toInt() * 60;
                b.nichtVor = e["nicht_vor"].toString().toStdString();
                b.startetVonSelbst = b.endetVonSelbst = true;
                if (b.titel.empty() || b.dauer <= 0 || (!b.nichtVor.empty() && !istUhrzeit(q(b.nichtVor)))) {
                    f.form(hier, QStringLiteral("block braucht einen Namen und minuten; nicht_vor in der Form HH:MM."));
                    continue;
                }
                if (!fuegePositionEin(n, b, tag.toStdString(), fid, 0))
                    f.stand(tr("Der Zeitplan lässt sich an dieser Stelle nicht ergänzen."));
                continue;
            }
            if (e.contains(QLatin1String("minuten")) || e.contains(QLatin1String("nicht_vor"))) {
                f.form(hier, QStringLiteral("minuten und nicht_vor gehören zu block; die Dauer eines Turniers rechnet Tanzturnier."));
                continue;
            }
            const QString k = e["turnier"].toString();
            const int alt = vorhanden(k), id = alt ? alt : turnier.value(k);
            const auto t = std::find_if(n.turniere.begin(), n.turniere.end(), [id](const Turnier &x) { return x.id == id; });
            if (!alt && !id) {
                f.form(hier, QStringLiteral("turnier ist keine kennung aus turniere und keine Kennung aus vorbereitung_stand."));
                continue;
            }
            if (t == n.turniere.end()) {
                f.stand(tr("Ein Turnier, das der Vorschlag einplant, gibt es nicht mehr."));
                continue;
            }
            const QString titel = turnierwer(n, id);
            const QString kurz = titel.isEmpty() ? k : titel;
            if (geplant.contains(id)) {
                f.form(hier, QStringLiteral("Das Turnier steht zweimal im Zeitplan."));
                continue;
            }
            geplant << id;
            if (alt && unberuehrbar(*t)) {
                {
                    const QString s = tr("%1: Das Turnier ist ausgelost, läuft oder ist beendet. Seinen Zeitplan ändert ein Vorschlag nicht.");
                    f.stand(s.arg(kurz), s.arg(k));
                }
                continue;
            }
            if (alt && eingeplant(vorher, id)) {
                {
                    const QString s = tr("%1: Das Turnier steht schon im Zeitplan. Ein Vorschlag stellt einen vorhandenen Plan nicht um.");
                    f.stand(s.arg(kurz), s.arg(k));
                }
                continue;
            }
            if (!t->datum.empty() && t->datum != tag.toStdString()) {
                f.form(hier, QStringLiteral("Das Turnier hat ein anderes Datum als dieser Tag."));
                continue;
            }
            if (t->flaecheId != fid) {
                if (!alt && t->flaecheId == 0)
                    t->flaecheId = fid;
                else if (!alt) {
                    f.form(hier, QStringLiteral("Beim Turnier steht eine andere flaeche als hier."));
                    continue;
                } else
                    p.befunde << Vorbereitungsbefund{Art::Hinweis, k, titel, tr("Beim Turnier ist eine andere oder keine Fläche eingetragen."), {}, {}, false};
            }
            if (!planeTurnierEin(n, id, tag.toStdString(), fid))
                p.befunde << Vorbereitungsbefund{Art::Unklar, k, titel,
                                                 fuehrendesTurnier(n, *t)                    ? tr("Das Turnier wird in einem anderen mitgetanzt und hat keinen eigenen Platz im Zeitplan.")
                                                 : t->erwartetePaare < 2 && t->meldungen.size() < 2 ? tr("Nicht eingeplant: Ohne erwartete Paare oder Meldungen lässt sich die Dauer nicht berechnen.")
                                                                                             : tr("Nicht eingeplant: Für diese Zahl der Paare kennt das Regelwerk keine Rundenfolge."),
                                                 {}, {}, false};
        }
    }
    if (!p.fehler.isEmpty())
        return p;
    // Ein Tag, in dem doch nichts steht, bleibt nicht leer zurück.
    std::erase_if(n.zeitplan.tage, [&](const Zeitplantag &t) {
        return t.positionen.empty() && std::none_of(vorher.tage.begin(), vorher.tage.end(), [&](const Zeitplantag &x) { return x.tag == t.tag && x.flaecheId == t.flaecheId; });
    });
    for (Zeitplantag &t : n.zeitplan.tage)
        if (const auto x = std::find_if(vorher.tage.begin(), vorher.tage.end(), [&](const Zeitplantag &y) { return y.tag == t.tag && y.flaecheId == t.flaecheId; }); t.positionen.empty() && x != vorher.tage.end())
            t.beginn = x->beginn;
    for (const Zeitplantag &t : n.zeitplan.tage)
        for (const Zeitplanposition &x : t.positionen)
            if (x.id >= abPosition)
                p.neuePositionen << x.id;

    // --- Gesammelte Lücken ---
    const auto gesammelt = [&](const Sammlung &l, const QString &t) {
        if (!l.wo.isEmpty())
            p.befunde << Vorbereitungsbefund{Art::Unklar, l.wo.join(QStringLiteral(", ")), l.wer.join(QStringLiteral(", ")), t, {}, {}, false};
    };
    gesammelt(ohneBeginn, tr("Der Beginn fehlt."));
    gesammelt(ohnePaare, tr("Die erwartete Zahl der Paare fehlt. Ohne sie gibt es keinen Zeitplan, bis Meldungen da sind."));
    gesammelt(ohneFlaeche, tr("Die Fläche fehlt."));
    if (!plan.isEmpty()) {
        Sammlung l;
        for (const int id : std::as_const(p.neueTurniere))
            if (!geplant.contains(id))
                l << qMakePair(turnier.key(id), turnierwer(n, id));
        gesammelt(l, tr("Steht nicht im Zeitplan."));
    }
    if (std::any_of(p.neueTurniere.cbegin(), p.neueTurniere.cend(), [&](int id) { const auto it = std::find_if(n.turniere.begin(), n.turniere.end(), [id](const Turnier &t) { return t.id == id; }); return it != n.turniere.end() && it->datum < jetzt.substr(0, 10); }))
        p.befunde << Vorbereitungsbefund{Art::Hinweis, {}, {}, tr("Mindestens ein Turniertag liegt in der Vergangenheit."), {}, {}, false};
    if (dtv) {
        // Turniere kommen nur beim Anlegen einer Veranstaltung aus der ESV, nie nachträglich.
        const QString s = v.esv.veranstaltung
                              ? tr("Diese Veranstaltung stammt aus der ESV, die neuen Turniere nicht. Für sie gibt es dort keine Startliste, und ihre Ergebnisse lassen sich nicht an die ESV senden. Steht ein Turnier in der ESV und fehlt hier, "
                                   "legen Sie die Veranstaltung noch einmal aus der ESV an.")
                              : tr("Stehen diese Turniere in der ESV des DTV oder kommen sie noch dorthin, legen Sie stattdessen die ganze Veranstaltung mit „Aus der ESV …“ an. Nachträglich geht das nicht: Zu hier angelegten Turnieren gibt es keine "
                                   "Startliste aus der ESV, und ihre Ergebnisse lassen sich nicht dorthin senden.");
        p.befunde << Vorbereitungsbefund{Art::Hinweis, {}, {}, s, {}, {}, false};
        p.rueckfragen << s;
    }

    // --- Zeiten und Regeln ---
    if (p.neuePositionen.isEmpty())
        return p;
    const QSet<int> neu(p.neuePositionen.cbegin(), p.neuePositionen.cend());
    const Zeitplanrechnung r = berechneZeitplan(n);
    const auto schluessel = [&](int id) { const QString k = turnier.key(id); return k.isEmpty() ? bezug(id) : k; };
    for (const Zeitplantag &t : n.zeitplan.tage) {
        Vorbereitungstag x;
        x.zeilen = zeilen(n, t, r, [&](int id) { return neu.contains(id); });
        if (x.zeilen.isEmpty())
            continue;
        for (Vorbereitungszeile &y : x.zeilen)
            if (!y.wo.isEmpty())
                y.wo = schluessel(vorhanden(y.wo));
        x.tag = q(t.tag);
        x.flaeche = flaechenwer(n, t.flaecheId);
        x.flaechenbezug = flaechenbezug(t.flaecheId);
        x.ergaenzt = !neu.contains(t.positionen.front().id);
        x.beginn = x.zeilen.front().beginn;
        x.ende = endeDes(t, r);
        const QString wer = tr("%1, Fläche %2").arg(tagtext(x.tag), x.flaeche);
        if (x.ende.empty())
            p.befunde << Vorbereitungsbefund{Art::Unklar, x.tag, wer, tr("Der Beginn des Tages fehlt, deshalb gibt es keine Uhrzeiten."), {}, {}, false};
        else if (x.ende.substr(0, 10) > t.tag)
            p.befunde << Vorbereitungsbefund{Art::Unklar, x.tag, wer, tr("Der Plan reicht über Mitternacht, bis %1 Uhr.").arg(uhr(x.ende)), {}, {}, false};
        // Vorhandene Turniere, die noch nicht im Zeitplan stehen, kennt die Planrechnung nicht.
        for (const Turnier &y : v.turniere) {
            if (!t.flaecheId || y.flaecheId != t.flaecheId || y.datum != t.tag || !istUhrzeit(q(y.uhrzeit)) || eingeplant(n.zeitplan, y.id) || fuehrendesTurnier(v, y) || y.ablauf.zustand == Ablaufzustand::Ausgefallen)
                continue;
            const std::string start = y.datum + "T" + y.uhrzeit;
            if (std::any_of(x.zeilen.cbegin(), x.zeilen.cend(), [&](const Vorbereitungszeile &z) { return !z.beginn.empty() && z.beginn.substr(0, 16) <= start && start < z.ende.substr(0, 16); }))
                p.befunde << Vorbereitungsbefund{Art::Unklar, bezug(y.id), turnierwer(n, y.id), tr("Dieses vorhandene Turnier beginnt um %1 Uhr auf derselben Fläche. Der Vorschlag belegt sie dann schon.").arg(q(y.uhrzeit)), {}, {}, false};
        }
        p.tage << x;
    }
    // Reicht der Anhang in ein Turnier, dessen Verstoß schon vorher bestand, gehört er nicht zum Vorschlag.
    for (const Regelergebnis &e : pruefePlanregeln(n)) {
        // „Nicht vor“ steht nur drin, weil das Turnier einen Beginn hat: beide Sätze sagen dasselbe.
        for (const Planbefund &b : e.befunde) {
            if (!neu.contains(b.positionId))
                continue;
            const auto pos = findePosition(n.zeitplan, b.positionId);
            const QString runde = !pos || pos->art == Positionsart::FreierBlock ? QString() : pos->art == Positionsart::Siegerehrung ? tr("Siegerehrung") : anzeigePlanrunde(n, b.turnierId, pos->runde);
            const QString wer = b.turnierId ? turnierwer(n, b.turnierId) + (runde.isEmpty() ? QString() : QStringLiteral(", ") + runde) : pos ? q(pos->titel) : QString();
            const QString satz1 = kernmeldungOhnePersonen(q(b.text));
            p.befunde << Vorbereitungsbefund{b.verstoss ? Art::Verstoss : Art::Hinweis, b.turnierId ? schluessel(b.turnierId) : QString(), wer, kernText(b.text),
                                             runde.isEmpty() ? satz1 : runde + QStringLiteral(": ") + satz1, kernText(e.fundstelle), satz1.startsWith(QStringLiteral("[Meldung ausgeblendet"))};
        }
    }
    std::stable_sort(p.befunde.begin(), p.befunde.end(), [](const Vorbereitungsbefund &a, const Vorbereitungsbefund &b) { return a.art < b.art; });
    return p;
}

// --- Antworten an den Assistenten ----------------------------------------------------

QJsonObject vorbereitungRegeln(const Veranstaltung &v, const QString &verband, const QString &art)
{
    const auto felder = [](const QStringList &l) { return QJsonArray::fromStringList(hinaus(l)); };
    QJsonObject o;
    for (const Verband b : {Verband::DTV, Verband::WDSF}) {
        const QString kennung = QString::fromLatin1(verbandKennung(b));
        if (!verband.isEmpty() && verband != kennung)
            continue;
        const Regelwerk &r = regelnDerVeranstaltung(v, b);
        QJsonObject x;
        if (r.fehlt) {
            x["fehlt"] = "Das Regelwerk dieser Veranstaltung ist nicht geladen. Turniere dieses Verbands lassen sich nicht vorschlagen.";
            o[kennung] = x;
            continue;
        }
        const bool eigen = r.eigen();
        x["regelwerk"] = eigen ? QStringLiteral("eigene Regeldatei; Bezeichnungen, die nur dort stehen, fehlen hier") : q(r.anzeigename);
        QStringList alle;
        for (const Wettbewerbsart &w : r.wettbewerbsarten)
            alle << q(w.name);
        if (art.isEmpty()) {
            x["wettbewerbsarten"] = felder(alle);
            o[kennung] = x;
            continue;
        }
        const Wettbewerbsart *w = r.wettbewerbsart(art.toStdString());
        if (!w || !bekannterBegriff(art))
            continue;
        QJsonArray formen, arten, ohne;
        QJsonObject klassen;
        for (const Turnierform &f : w->turnierformen)
            if (bekannterBegriff(q(f.kuerzel)))
                formen.append(eigen ? QJsonObject{{"kuerzel", q(f.kuerzel)}} : QJsonObject{{"kuerzel", q(f.kuerzel)}, {"name", q(f.name)}});
        for (const Turnierart &a : w->turnierarten)
            if (bekannterBegriff(q(a.name)))
                arten.append(QJsonObject{{"name", q(a.name)}, {"taenze", eigen ? felder(namen(a.taenze)) : QJsonArray::fromStringList(namen(a.taenze))}});
        for (const Gruppenklassen &g : w->startklassenJeGruppe)
            if (bekannterBegriff(q(g.startgruppe)))
            { // mehrere Einträge je Turnierart: alle Klassen der Gruppe
                QJsonArray l = klassen[q(g.startgruppe)].toArray();
                for (const QJsonValue &k : felder(namen(g.klassen)))
                    if (!l.contains(k))
                        l.append(k);
                klassen[q(g.startgruppe)] = l;
            }
        for (const Klassentaenze &k : w->taenzeJeKlasse) {
            QJsonObject y{{"turnierart", q(k.turnierart)}, {"taenze_entfallen", eigen ? felder(namen(k.ohne)) : QJsonArray::fromStringList(namen(k.ohne))}};
            if (k.anzahl > 0)
                y["anzahl_taenze"] = k.anzahl; // so viele der übrigen Tänze
            if (!k.klasse.empty() && bekannterBegriff(q(k.klasse)))
                y["startklasse"] = q(k.klasse);
            if (!k.startgruppe.empty() && bekannterBegriff(q(k.startgruppe)))
                y["startgruppe"] = q(k.startgruppe);
            if (bekannterBegriff(q(k.turnierart)))
                ohne.append(y);
        }
        x["wettbewerbsart"] = art;
        x["turnierformen"] = formen;
        x["startgruppen"] = felder(namen(w->startgruppen));
        x["startklassen"] = felder(namen(w->startklassen));
        if (!klassen.isEmpty())
            x["startklassen_je_gruppe"] = klassen;
        x["turnierarten"] = arten;
        if (!ohne.isEmpty())
            x["weniger_taenze"] = ohne;
        if (b == Verband::DTV && art == QLatin1String("Einzel") && !eigen) {
            x["fundstellen"] = QJsonObject{{"startklassen_je_gruppe", "TSO F I 2.1"}, {"weniger_taenze", "TSO F I 3.2"}};
            x["klasse_e"] = "Je Turnier ein einzelner Tanz (TSO F I 3.2): unter taenze genau diesen nennen. Fehlt er in der Ausschreibung, unter offene_fragen fragen.";
        }
        o[kennung] = x;
    }
    if (o.isEmpty())
        o["hinweis"] = "Diese Wettbewerbsart kennt das geltende Regelwerk nicht. Ohne wettbewerbsart kommt die Liste.";
    return o;
}

namespace {

// Titel freier Blöcke sind Freitext; hinaus gehen nur die, die das Programm selbst anbietet.
QString blockOhneFreitext(const QString &t)
{
    static const QStringList bekannt = {QStringLiteral("Pause"), QStringLiteral("Umziehpause"), QStringLiteral("Ehrung"), QStringLiteral("Eintanzen"), QStringLiteral("Show"), QStringLiteral("Eigener Block")};
    return bekannt.contains(t) ? t : kWeg;
}

QString gemeldet(const Turnier &t)
{
    const auto n = t.meldungen.size();
    return n < 6 ? QStringLiteral("weniger als 6") : QString::number(n); // auch bei keiner: Sonst hieße „lässt sich nicht einplanen“ genau eine
}

} // namespace

Veranstaltung ohnePersonen(const Veranstaltung &v)
{
    Veranstaltung o = v;
    o.starter.clear();
    o.wertungsrichter.clear();
    for (Turnier &t : o.turniere) {
        t.wertungsrichterIds.clear();
        const std::size_t gemeldet = t.meldungen.size(), startend = nummernErsteRunde(t, t.ablauf.schritt > Ablaufschritt::Checkin).size();
        std::size_t zahl = gemeldet;
        if (gemeldet < 2 || (rechnetMitErwarteten(t) && gemeldet < 6))
            zahl = 0;
        else if (std::min(gemeldet, startend) < 6)
            zahl = 6;
        if (!t.runden.empty() && zahl >= 6 && std::min(gemeldet, startend) >= 6) { // die Runden bleiben, ihre Nummern auch; nur die Personen gehen
            for (std::size_t i = 0; i < t.meldungen.size(); ++i)
                t.meldungen[i].starterId = -(t.id * 1000 + static_cast<int>(i) + 1);
            continue;
        }
        t.runden.clear();
        t.meldungen.assign(zahl, Meldung{});
        for (std::size_t i = 0; i < zahl; ++i) {
            t.meldungen[i].starterId = -(t.id * 1000 + static_cast<int>(i) + 1);
            t.meldungen[i].startnummer = static_cast<int>(i) + 1;
            t.meldungen[i].anwesenheit = Anwesenheit::Anwesend;
        }
    }
    return o;
}

QJsonObject vorbereitungStand(const Veranstaltung &v)
{
    QJsonArray flaechen, turniere, plan;
    for (const Flaeche &f : v.flaechen) {
        QJsonObject x{{"kennung", bezug(f.id)}, {"platz_in_der_liste", flaechen.size() + 1}};
        if (f.laenge > 0) {
            x["laenge"] = f.laenge;
            x["breite"] = f.breite;
        }
        if (f.maxPaare > 0)
            x["max_paare"] = f.maxPaare;
        flaechen.append(x);
    }
    for (const Turnier &t : v.turniere) {
        const bool drin = eingeplant(v.zeitplan, t.id), fest = unberuehrbar(t), mit = fuehrendesTurnier(v, t);
        QJsonObject x{{"kennung", bezug(t.id)},
                      {"nummer", turniere.size() + 1},
                      {"turnier", turnierOhneTitel(t)},
                      {"meldungen", gemeldet(t)},
                      {"zeitplan", drin                                        ? "steht schon im Zeitplan"
                                   : fest                                      ? "nicht möglich: ausgelost, läuft oder beendet"
                                   : mit                                       ? "nicht möglich: wird in einem anderen mitgetanzt"
                                   : t.meldungen.size() < 2 && t.erwartetePaare < 2 ? "erst möglich, wenn Meldungen da sind oder der Anwender beim Turnier „Erwartete Paare“ einträgt"
                                                                               : "lässt sich einplanen"}};
        if (istTag(q(t.datum)))
            x["datum"] = q(t.datum);
        if (istUhrzeit(q(t.uhrzeit)))
            x["beginn"] = q(t.uhrzeit);
        if (t.flaecheId)
            x["flaeche"] = bezug(t.flaecheId);
        if (t.erwartetePaare)
            x["erwartete_paare"] = t.erwartetePaare;
        turniere.append(x);
    }
    const Zeitplanrechnung r = berechneZeitplan(ohnePersonen(v));
    for (const Zeitplantag &t : v.zeitplan.tage) {
        if (t.positionen.empty() || !istTag(q(t.tag)))
            continue;
        QJsonArray l;
        for (const Vorbereitungszeile &z : zeilen(v, t, r, [](int) { return true; })) {
            QJsonObject x = z.wo.isEmpty() ? QJsonObject{{"block", blockOhneFreitext(z.titel)}} : QJsonObject{{"turnier", z.wo}};
            if (!z.beginn.empty()) {
                x["von"] = uhr(z.beginn);
                x["bis"] = uhr(z.ende);
            }
            l.append(x);
        }
        QJsonObject x{{"tag", q(t.tag)}, {"eintraege", l}};
        if (t.flaecheId)
            x["flaeche"] = bezug(t.flaecheId);
        if (const QString e = uhr(endeDes(t, r)); !e.isEmpty())
            x["ende"] = e;
        plan.append(x);
    }
    QJsonObject o{{"flaechen", flaechen}, {"turniere", turniere}, {"zeitplan", plan}, {"aus_der_esv", v.esv.veranstaltung != 0}};
    if (istTag(q(v.datumVon)))
        o["von"] = q(v.datumVon);
    else
        o["datum_fehlt"] = "Die Veranstaltung hat noch kein Datum. Der Anwender trägt es unter „Veranstaltung“ ein.";
    if (istTag(q(v.datumBis)))
        o["bis"] = q(v.datumBis);
    if (!v.flaechen.empty())
        o["hinweis"] = "Kürzel von Flächen, eigene Titel und Namen von Blöcken zeigt Tanzturnier nicht. Meint der Anwender eine bestimmte Fläche, nach dem Platz in der Liste fragen.";
    return o;
}

QJsonObject vorbereitungErgebnis(const Vorbereitungsprobe &p)
{
    using Art = Vorbereitungsbefund::Art;
    QJsonArray listen[3], tage;
    for (const Vorbereitungsbefund &b : p.befunde) {
        if (b.nurMensch)
            continue;
        QJsonObject x{{"text", b.assistent.isEmpty() ? b.text : b.assistent}};
        if (!b.wo.isEmpty())
            x["wo"] = b.wo;
        if (!b.fundstelle.isEmpty())
            x["fundstelle"] = b.fundstelle;
        listen[static_cast<int>(b.art)].append(x);
    }
    for (const Vorbereitungstag &t : p.tage) {
        QJsonArray l;
        for (const Vorbereitungszeile &z : t.zeilen) {
            QJsonObject x = z.wo.isEmpty() ? QJsonObject{{"block", z.titel}} : QJsonObject{{"turnier", z.wo}, {"runden", z.runden}};
            if (z.erwartet) // sonst ist es bei wenigen Meldungen die Zahl aus ohnePersonen; Meldungen nennt vorbereitung_stand
                x["paare"] = z.paare;
            if (!z.beginn.empty()) {
                x["von"] = uhr(z.beginn);
                x["bis"] = uhr(z.ende);
            }
            l.append(x);
        }
        QJsonObject x{{"tag", t.tag}, {"eintraege", l}};
        if (!t.flaechenbezug.isEmpty())
            x["flaeche"] = t.flaechenbezug;
        if (!t.ende.empty())
            x["ende"] = uhr(t.ende);
        if (t.ergaenzt)
            x["angehaengt"] = true;
        tage.append(x);
    }
    QJsonObject o{{"neue_turniere", p.neueTurniere.size()}, {"neue_flaechen", p.neueFlaechen.size()}, {"zeitplan", tage}};
    if (!listen[static_cast<int>(Art::Verstoss)].isEmpty())
        o["verstoesse"] = listen[static_cast<int>(Art::Verstoss)];
    if (!listen[static_cast<int>(Art::Unklar)].isEmpty())
        o["unklar"] = listen[static_cast<int>(Art::Unklar)];
    if (!listen[static_cast<int>(Art::Hinweis)].isEmpty())
        o["hinweise"] = listen[static_cast<int>(Art::Hinweis)];
    return o;
}

// --- Übernehmen und Rückgängig ----------------------------------------------------------

namespace {

std::string jetztText() { return QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(); }

// Die Einträge mit diesen Kennungen, wie sie in der Datei stehen.
QJsonArray mitKennung(const QJsonArray &a, const QList<int> &ids)
{
    QJsonArray l;
    for (const QJsonValue &x : a)
        if (ids.contains(x["id"].toInt()))
            l.append(x);
    return l;
}
QJsonArray positionen(const QJsonObject &v)
{
    QJsonArray l;
    for (const QJsonValue &t : v["zeitplan"]["tage"].toArray())
        for (const QJsonValue &p : t["positionen"].toArray())
            l.append(p);
    return l;
}
QList<int> kennungen(const QJsonArray &a)
{
    QList<int> l;
    for (const QJsonValue &x : a)
        l << x["id"].toInt();
    return l;
}

bool nein(QString *fehler, const QString &grund)
{
    if (fehler)
        *fehler = grund;
    return false;
}

void nimmTeile(Veranstaltung &v, Veranstaltung &&kopie)
{
    v.flaechen = std::move(kopie.flaechen);
    v.turniere = std::move(kopie.turniere);
    v.zeitplan = std::move(kopie.zeitplan);
    v.assistentProtokoll = std::move(kopie.assistentProtokoll);
}

} // namespace

QJsonObject zugangAus(const Vorbereitungsprobe &p)
{
    const QJsonObject neu = nachJson(p.danach);
    return {{"flaechen", mitKennung(neu["flaechen"].toArray(), p.neueFlaechen)},
            {"turniere", mitKennung(neu["turniere"].toArray(), p.neueTurniere)},
            {"positionen", mitKennung(positionen(neu), p.neuePositionen)},
            {"leere_tage", p.leereTage}};
}

bool uebernimmVorbereitung(Veranstaltung &v, Vorbereitungsvorschlag &x, QString *fehler)
{
    if (x.stand != Vorbereitungsvorschlag::Stand::Offen)
        return nein(fehler, tr("Der Vorschlag ist schon übernommen."));
    Vorbereitungsprobe p = pruefeVorbereitung(v, x.inhalt, jetztText());
    if (p.formfehler) {
        Flugschreiber::vermerke(QStringLiteral("Vorschlag %1 abgelehnt: %2 Angaben passen nicht").arg(x.kennung).arg(p.fehler.size()));
        return nein(fehler, tr("Der Vorschlag passt nicht mehr zum Regelwerk oder zu den Turnieren dieser Veranstaltung. Bitten Sie den Assistenten um einen neuen."));
    }
    if (!p.fehler.isEmpty())
        return nein(fehler, tr("Die Veranstaltung hat sich seit dem Vorschlag geändert. Übernommen wurde nichts.") + QStringLiteral("\n\n") + p.fehler.join(QLatin1Char('\n')));
    Veranstaltung &kopie = p.danach;
    QStringList was;
    if (!p.neueTurniere.isEmpty())
        was << QStringLiteral("Turniere: %1").arg(p.neueTurniere.size());
    if (!p.neueFlaechen.isEmpty())
        was << QStringLiteral("Flächen: %1").arg(p.neueFlaechen.size());
    if (!p.neuePositionen.isEmpty())
        was << QStringLiteral("Zeitplan ergänzt");
    if (was.isEmpty())
        return nein(fehler, tr("Der Vorschlag enthält nichts, was sich übernehmen ließe."));
    kopie.assistentProtokoll.push_back({jetztText(), "Vorbereitung", "übernommen", was.join(QStringLiteral(", ")).toStdString()});
    if (const QString feld = gesperrteVorbereitung(v, kopie); !feld.isEmpty()) {
        Flugschreiber::vermerke(QStringLiteral("FEHLER Sperre des Assistenten: %1").arg(feld));
        return nein(fehler, tr("Der Vorschlag würde gesperrte Angaben ändern und wurde nicht übernommen."));
    }
    x.zugang = zugangAus(p);
    x.stand = Vorbereitungsvorschlag::Stand::Uebernommen;
    nimmTeile(v, std::move(kopie));
    return true;
}

bool nimmVorbereitungZurueck(Veranstaltung &v, const Vorbereitungsvorschlag &x, QString *fehler)
{
    const QJsonObject jetzt = nachJson(v);
    Vorbereitungszugang z{kennungen(x.zugang["flaechen"].toArray()), kennungen(x.zugang["turniere"].toArray()), kennungen(x.zugang["positionen"].toArray())};
    if (z.flaechen.isEmpty() && z.turniere.isEmpty() && z.positionen.isEmpty())
        return nein(fehler, tr("Hier ist nichts rückgängig zu machen."));
    const QString selbst = QLatin1Char(' ') + tr("Damit diese Arbeit nicht verloren geht, löschen Sie bei Bedarf selbst, was Sie nicht brauchen.");
    if (const QJsonArray da = mitKennung(jetzt["turniere"].toArray(), z.turniere); da != x.zugang["turniere"].toArray()) {
        for (const QJsonValue &t : x.zugang["turniere"].toArray())
            if (!da.contains(t)) {
                const QString wer = turnierwer(v, t["id"].toInt());
                return nein(fehler, (wer.isEmpty() ? tr("Ein übernommenes Turnier wurde seither gelöscht.") : tr("„%1“ wurde seit dem Übernehmen bearbeitet.").arg(wer)) + selbst);
            }
        return nein(fehler, tr("Die Turnierliste wurde seit dem Übernehmen umgestellt.") + selbst);
    }
    // Die Reihenfolge im Plan darf sich geändert haben, der Inhalt der Blöcke nicht.
    const QJsonArray plan = mitKennung(positionen(jetzt), z.positionen);
    for (const QJsonValue &a : x.zugang["positionen"].toArray())
        if (!plan.contains(a))
            return nein(fehler, tr("Der Zeitplan wurde seit dem Übernehmen bearbeitet.") + selbst);
    if (mitKennung(jetzt["flaechen"].toArray(), z.flaechen) != x.zugang["flaechen"].toArray())
        return nein(fehler, tr("Eine übernommene Fläche wurde seither bearbeitet.") + selbst);
    // Anderes, das inzwischen daran hängt.
    for (const Turnier &t : v.turniere) {
        if (z.turniere.contains(t.id))
            continue;
        if (z.flaechen.contains(t.flaecheId))
            return nein(fehler, tr("„%1“ findet auf einer der übernommenen Flächen statt.").arg(turnierwer(v, t.id)) + selbst);
        for (const int id : t.kombination.mitTurnierIds)
            if (z.turniere.contains(id))
                return nein(fehler, tr("„%1“ ist mit einem der übernommenen Turniere kombiniert.").arg(turnierwer(v, t.id)) + selbst);
    }
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &y : t.positionen)
            if (!z.positionen.contains(y.id) && (z.turniere.contains(y.turnierId) || z.flaechen.contains(t.flaecheId)))
                return nein(fehler, tr("Der Zeitplan wurde seit dem Übernehmen bearbeitet.") + selbst);

    Veranstaltung kopie = v;
    for (Zeitplantag &t : kopie.zeitplan.tage) {
        if (std::none_of(t.positionen.begin(), t.positionen.end(), [&](const Zeitplanposition &y) { return z.positionen.contains(y.id); }))
            continue;
        std::erase_if(t.positionen, [&](const Zeitplanposition &y) { return z.positionen.contains(y.id); });
        if (!t.positionen.empty())
            continue;
        const QJsonArray leer = x.zugang["leere_tage"].toArray();
        const auto da = std::find_if(leer.begin(), leer.end(), [&](const QJsonValue &y) { return y["tag"].toString() == q(t.tag) && y["flaeche"].toInt() == t.flaecheId; });
        if (da == leer.end())
            t.tag.clear(); // gleich weg
        else
            t.beginn = da->toObject()["beginn"].toString().toStdString();
    }
    std::erase_if(kopie.zeitplan.tage, [](const Zeitplantag &t) { return t.tag.empty() && t.positionen.empty(); });
    std::erase_if(kopie.turniere, [&](const Turnier &t) { return z.turniere.contains(t.id); });
    std::erase_if(kopie.flaechen, [&](const Flaeche &t) { return z.flaechen.contains(t.id); });
    kopie.assistentProtokoll.push_back({jetztText(), "Vorbereitung", "zurückgenommen", QStringLiteral("Turniere: %1, Flächen: %2").arg(z.turniere.size()).arg(z.flaechen.size()).toStdString()});
    if (const QString feld = gesperrteVorbereitung(v, kopie, &z); !feld.isEmpty()) {
        Flugschreiber::vermerke(QStringLiteral("FEHLER Sperre des Assistenten: %1").arg(feld));
        return nein(fehler, tr("Das lässt sich nicht rückgängig machen."));
    }
    nimmTeile(v, std::move(kopie));
    return true;
}

} // namespace tz
