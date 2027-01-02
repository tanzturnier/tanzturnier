// Videoausgabe, erste Schicht: aus Modell und Auswahl die Texte der
// Einblendung (siehe videoszene.h). Kein Zeichnen, keine Fenster.
//
// Schutz vor vorzeitiger Veröffentlichung: Qualifizierte und Ausgeschiedene
// nur, wenn die nächste Runde angelegt ist (der Schnitt allein genügt nicht: die
// Ablaufseite belegt ihn schon mit einem Vorschlag vor); Ergebnis und
// Siegerehrung nur, wenn die Endrunde vollständig und fehlerfrei ausgewertet
// ist. In allen anderen Fällen bleibt die Szene leer, mit Hinweis.
#include "videoszene_intern.h"

#include "anzeigenamen.h"
#include "flaggen.h"
#include "sprache.h"
#include "starterbezeichnung.h"
#include "videovorlage.h"

#include "kern/ajs.h"
#include "kern/begriffe.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/programm.h"
#include "kern/regelfassung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTime>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace tz {

namespace {

// Steht im Feld für Verein oder Landesverband ein Land, ist das die Nation.
std::optional<Verein> mitLandAusVereinsfeld(Verein verein)
{
    for (const auto feld : {&Verein::name, &Verein::ltv}) {
        if ((verein.*feld).size() < 3) // „SC“ im Vereinsfeld meint nicht die Seychellen
            continue;
        if (const QString land = laenderkennung(verein.*feld); !land.isEmpty()) {
            verein.nation = land.toStdString();
            if (feld == &Verein::ltv)
                verein.ltv.clear();
            return verein;
        }
    }
    return std::nullopt;
}

// Füllt Nation und Landesverband aus `x` auf; false, wenn sich beide widersprechen.
bool ergaenzeHerkunft(Verein &verein, const Verein &x)
{
    bool einig = true;
    for (const auto feld : {&Verein::nation, &Verein::ltv}) {
        if ((x.*feld).empty())
            continue;
        if ((verein.*feld).empty())
            verein.*feld = x.*feld;
        else if (verein.*feld != x.*feld)
            einig = false;
    }
    return einig;
}

// Wer neben dem Verein weder Nation noch Landesverband eingetragen hat (Turnierleitung und Protokoll
// oft): das Land aus dem Vereinsfeld selbst („Germany“), sonst die Angaben desselben Vereins an
// anderer Stelle der Veranstaltung. Widersprechen die sich, bleibt es leer.
// Ein Land im Feld für Verein oder Landesverband geht auch vor, wenn unter Nation nur „GER“ steht: Das
// trägt die Übernahme aus der ESV ein, wenn dort keine Nation vermerkt ist.
Verein mitHerkunft(const Veranstaltung &v, const Verein &verein)
{
    const QString nation = laenderkennung(verein.nation);
    const bool inDeutschland = !bundeslandkennung(verein.ltv).isEmpty();
    if (!inDeutschland && (nation.isEmpty() || nation == QLatin1String("GER")))
        if (const std::optional<Verein> mitLand = mitLandAusVereinsfeld(verein))
            return *mitLand;
    if (verein.name.empty() || !verein.nation.empty() || !verein.ltv.empty())
        return verein;
    Verein gefunden = verein;
    bool einig = true;
    const auto pruefe = [&](const Verein &x) {
        if (x.name == verein.name && !ergaenzeHerkunft(gefunden, x))
            einig = false;
    };
    pruefe(v.ausrichter);
    pruefe(v.veranstalter);
    for (const Starter &x : v.starter)
        pruefe(x.verein);
    for (const Wertungsrichter &x : v.wertungsrichter)
        pruefe(x.verein);
    for (const Funktionaer &x : v.funktionaere)
        pruefe(x.verein);
    return einig ? gefunden : verein;
}

// Name des Vereins; leer, wenn dort nur das Land steht, das ohnehin danebensteht.
QString vereinsname(const Verein &verein, const QString &flagge)
{
    const QString land = nationVon(flagge);
    return !land.isEmpty() && laenderkennung(verein.name) == land ? QString() : q(verein.name);
}

// Das freie Feld `funktion`; bekannte Begriffe auf Englisch, alles andere wie eingetragen.
QString freieFunktion(const Funktionaer &f)
{
    const QString text = q(f.funktion).trimmed();
    const std::string englisch = aktiveSprache() == Oberflaechensprache::Englisch ? englischerBegriff(text.toStdString()) : std::string();
    return englisch.empty() ? text : q(englisch);
}

// Nennt das freie Feld nur eine der Rollen, die das Turnier selbst vergibt?
bool istTurnierrolle(const std::string &funktion)
{
    static const QStringList rollen{
        QStringLiteral("Turnierleiter"), QStringLiteral("Turnierleiterin"), QStringLiteral("Turnierleitung"), QStringLiteral("Beisitzer"),
        QStringLiteral("Beisitzerin"), QStringLiteral("Beisitz"), QStringLiteral("Chairperson"), QStringLiteral("Chairman"),
        QStringLiteral("Protokoll"), QStringLiteral("Protokollführer"), QStringLiteral("Protokollführerin"), QStringLiteral("Auswerter"),
        QStringLiteral("Auswertung"), QStringLiteral("Musik/DJ"), QStringLiteral("Musik"), QStringLiteral("DJ"), QStringLiteral("Supervisor"),
        QStringLiteral("Tournament Director"), QStringLiteral("Assessor"), QStringLiteral("Scrutineer"), QStringLiteral("Music/DJ")};
    return rollen.contains(q(funktion).trimmed(), Qt::CaseInsensitive);
}

// Wer eine eigene Funktion eingetragen hat („MC“), wird damit genannt, auch wenn er im Turnier zugleich als
// Leitung geführt ist; sonst seine Rolle im Turnier.
// Englisch heißt die Aufgabe einer Person anders als das Gremium („Assessor“, nicht „Assessors“), daher eigene Quelltexte.
QString rolleVon(const Turnier &t, const Funktionaer &f)
{
    if (!q(f.funktion).trimmed().isEmpty() && !istTurnierrolle(f.funktion))
        return freieFunktion(f);
    const Rollen &r = t.rollen;
    if (r.turnierleiterId == f.id)
        return tr("Turnierleitung", "Aufgabe einer Person");
    if (std::find(r.beisitzerIds.begin(), r.beisitzerIds.end(), f.id) != r.beisitzerIds.end())
        return tr("Beisitz", "Aufgabe einer Person");
    if (r.chairmanId == f.id)
        return tr("Chairperson");
    if (std::find(r.protokollIds.begin(), r.protokollIds.end(), f.id) != r.protokollIds.end())
        return tr("Protokoll", "Aufgabe einer Person");
    if (std::find(r.musikIds.begin(), r.musikIds.end(), f.id) != r.musikIds.end())
        return tr("Musik/DJ");
    return freieFunktion(f);
}

QString datumText(const Veranstaltung &v)
{
    const QLocale de = anzeigeLocale();
    const QDate von = QDate::fromString(q(v.datumVon), Qt::ISODate);
    const QDate bis = QDate::fromString(q(v.datumBis), Qt::ISODate);
    if (!von.isValid())
        return QString();
    if (!bis.isValid() || bis == von)
        return de.toString(von, datumsmuster(QStringLiteral("d. MMMM yyyy")));
    return de.toString(von, von.year() != bis.year()  ? datumsmuster(QStringLiteral("d. MMMM yyyy"))
                            : von.month() != bis.month() ? datumsmuster(QStringLiteral("d. MMMM"))
                                                         : datumsmuster(QStringLiteral("d.")))
        + (aktiveSprache() == Oberflaechensprache::Englisch ? QStringLiteral(" – ") : QStringLiteral(" bis ")) + de.toString(bis, datumsmuster(QStringLiteral("d. MMMM yyyy")));
}

// Fläche des gewählten Turniers; ohne Turnier oder ohne Block dort die erste.
const Programmflaeche *flaecheZu(const Programm &p, const Veranstaltung &v, int turnier)
{
    if (gueltig(v.turniere, turnier)) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
        for (const Programmflaeche &f : p.flaechen)
            if (std::any_of(f.punkte.begin(), f.punkte.end(), [&](const Programmpunkt &x) { return x.turnierId == t.id; }))
                return &f;
        for (const Programmflaeche &f : p.flaechen)
            if (f.flaecheId == t.flaecheId)
                return &f;
    }
    return p.flaechen.empty() ? nullptr : &p.flaechen.front();
}

QString uhrzeitAus(const std::string &iso) { return q(iso.substr(std::min<std::size_t>(11, iso.size()), 5)); }

// Name des Turniers im Programmpunkt, sonst leer.
QString turnierImPunkt(const Veranstaltung &v, const Programmpunkt &x)
{
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
    return t == v.turniere.end() ? QString() : videoKlassenName(v, *t); // R4-TV-1: gemeinsam getanzt beide Klassen
}

Videoszene naechsterPunkt(const Veranstaltung &v, const Programmflaeche &f, const QString &wo)
{
    const auto x = std::find_if(f.punkte.begin(), f.punkte.end(),
                                [](const Programmpunkt &y) { return y.stand == Prognosezeit::Stand::Kommt; });
    if (x == f.punkte.end())
        return leereSzene(tr("Im Zeitplan kommt auf dieser Fläche nichts mehr."));
    const QString name = turnierImPunkt(v, *x);
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.kennung = uhrzeitAus(x->start);
    s.titel = name.isEmpty() ? q(x->text) : name;
    s.untertitel = verbinde(verbinde(tr("Als Nächstes"), name.isEmpty() ? QString() : q(x->text)), wo);
    return s;
}

Videoszene zeitplanliste(const Veranstaltung &v, const Programmflaeche &f, const QString &wo, int seite)
{
    QList<Videozeile> alle;
    for (const Programmpunkt &x : f.punkte) {
        if (x.stand == Prognosezeit::Stand::Beendet)
            continue;
        Videozeile z;
        const bool laeuft = x.stand == Prognosezeit::Stand::Laeuft;
        z.links = laeuft ? tr("Jetzt") : uhrzeitAus(x.start);
        z.mitte = turnierImPunkt(v, x);
        z.rechts = z.mitte.isEmpty() ? QString() : q(x.text);
        if (z.mitte.isEmpty())
            z.mitte = q(x.text);
        alle.append(z);
    }
    if (alle.isEmpty())
        return leereSzene(tr("Im Zeitplan kommt auf dieser Fläche nichts mehr."));
    Videoszene s;
    s.form = Videoform::Liste;
    s.titel = tr("Zeitplan");
    if (!setzeSeite(s, alle, seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.untertitel = verbinde(wo, seitenText(s, seite));
    return s;
}

Videoszene zeitplanSzene(const Veranstaltung &v, const Videowahl &w)
{
    const QDateTime jetzt = w.jetzt.isValid() ? w.jetzt : QDateTime::currentDateTime();
    const std::string zeit = jetzt.toString(Qt::ISODate).left(19).toStdString();
    const Programm p = berechneProgramm(v, programmtag(v, zeit), zeit, aktiveSprache() == Oberflaechensprache::Englisch);
    const Programmflaeche *f = flaecheZu(p, v, w.turnier);
    if (!f)
        return leereSzene(tr("Der Zeitplan ist noch nicht veröffentlicht."));
    // Fläche nur nennen, wenn es mehrere gibt; ein anderer Tag gehört immer dazu.
    QString wo = p.flaechen.size() > 1 && !f->name.empty() ? tr("Fläche %1").arg(q(f->name)) : QString();
    if (!p.prognose && p.tag != zeit.substr(0, 10))
        wo = verbinde(wo, anzeigeLocale().toString(QDate::fromString(q(p.tag), Qt::ISODate), datumsmuster(QStringLiteral("dddd, d. MMMM"))));
    return w.bild == Videobild::AlsNaechstes ? naechsterPunkt(v, *f, wo) : zeitplanliste(v, *f, wo, w.seite);
}

} // namespace

QString videobildName(Videobild b)
{
    switch (b) {
    case Videobild::Nichts: return tr("Nichts");
    case Videobild::Tanz: return tr("Tanz");
    case Videobild::Paar: return tr("Paar");
    case Videobild::Offizieller: return tr("Offizielle");
    case Videobild::Einteilung: return tr("Einteilung");
    case Videobild::Qualifizierte: return tr("Qualifizierte");
    case Videobild::Ausgeschiedene: return tr("Ausgeschiedene");
    case Videobild::Ergebnis: return tr("Ergebnis");
    case Videobild::Wertung: return tr("Wertung");
    case Videobild::Siegerehrung: return tr("Siegerehrung");
    case Videobild::Pause: return tr("Pause");
    case Videobild::Infotext: return tr("Infotext");
    case Videobild::Uhr: return tr("Uhr");
    case Videobild::Eroeffnung: return tr("Eröffnung");
    case Videobild::Wertungsgericht: return tr("Wertungsgericht");
    case Videobild::Zwischenstand: return tr("Zwischenstand");
    case Videobild::Podest: return tr("Podest");
    case Videobild::Zeitplan: return tr("Zeitplan");
    case Videobild::KissAndCry: return tr("Kiss and Cry");
    case Videobild::Tanzpunkte: return tr("Ergebnis nach Tanz");
    case Videobild::AlsNaechstes: return tr("Als Nächstes");
    }
    return QString();
}

QString videoRundenName(const Veranstaltung &v, const Turnier &t, int runde)
{
    if (gueltig(t.runden, runde)) {
        const Runde &r = t.runden[static_cast<std::size_t>(runde)];
        if (r.bezeichnung.empty() && istPlatzierungsrunde(r) && r.feldAus.runde >= 0 && r.feldAus.liste == Feldliste::Uebrige)
            return tr("Kleines Finale");
    }
    return anzeigeRunde(v, t, runde);
}

bool videoDurchgaenge(const Runde &r)
{
    return istPlatzierungsrunde(r) && !r.partner.empty();
}

int videoGruppen(const Turnier &t, const Runde &r)
{
    int n = 1;
    if (videoDurchgaenge(r)) { // auch mit gesperrtem Starter zählen wie gelost
        for (const auto &tanz : (r.voll ? *r.voll : r).partner)
            for (const Partnerzuteilung &p : tanz)
                n = std::max(n, p.gruppe);
    } else if (!hatSolotaenze(t, r)) { // Finale mit Solotänzen: eine Liste je Tanz
        for (const auto &g : r.auslosung.gruppen)
            n = std::max(n, static_cast<int>(g.size()));
    }
    return n;
}

bool Vorlagenzeiger::operator==(const Vorlagenzeiger &o) const
{
    return p == o.p || (p && o.p && *p == *o.p);
}

bool videoNachrangig(const Turnier &t, int runde)
{
    return gueltig(t.runden, runde) && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(runde)])
        && !t.runden[static_cast<std::size_t>(runde)].plaetze.anschliessendAn.empty();
}

bool videoOffenePlaetze(const Runde &r)
{
    return r.einzelvortrag && erfassungsart(r) == Erfassungsart::Plaetze && r.wertungen.size() == 1;
}

bool videoWertungSteht(const Turnier &t, int runde)
{
    return endergebnisSteht(t) || (videoNachrangig(t, runde) && werteRunde(t, t.runden[static_cast<std::size_t>(runde)]).auswertbar);
}

bool videoIstEndstand(const Veranstaltung &v, const Videowahl &w)
{
    if (w.bild != Videobild::Zwischenstand || !gueltig(v.turniere, w.turnier))
        return false;
    const Turnier &t = v.turniere[static_cast<std::size_t>(w.turnier)];
    if (!gueltig(t.runden, w.runde))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(w.runde)];
    return r.einzelvortrag && istPlatzierungsrunde(r) && werteRunde(t, r).auswertbar;
}

QString videoStarterName(const Veranstaltung &v, const Turnier &t, int startnummer)
{
    const Starter *s = starterMitNummer(v, t, startnummer);
    return s ? q(anzeigename(*s)) : QString();
}

QString videoKlassenName(const Veranstaltung &v, const Turnier &t)
{
    const std::vector<const Turnier *> partner = partnerturniere(v, t);
    if (partner.empty())
        return videoTurnierName(t);
    // Unterscheiden sich nur Startgruppe oder Klasse: „Hauptgruppe C / B Standard“, sonst die Namen hintereinander.
    Turnier zusammen = t;
    for (auto feld : {&Turnier::startgruppe, &Turnier::startklasse}) {
        const auto anders = feld == &Turnier::startgruppe ? &Turnier::startklasse : &Turnier::startgruppe;
        std::vector<std::string> werte{t.*feld};
        bool passt = t.titel.empty();
        for (const Turnier *p : partner) {
            passt = passt && p->titel.empty() && p->*anders == t.*anders && p->turnierart == t.turnierart && artzusatz(*p) == artzusatz(t);
            if (std::find(werte.begin(), werte.end(), p->*feld) == werte.end())
                werte.push_back(p->*feld);
        }
        if (!passt || werte.size() < 2)
            continue;
        zusammen.*feld = werte.front();
        for (std::size_t i = 1; i < werte.size(); ++i)
            zusammen.*feld += " / " + werte[i];
        return videoTurnierName(zusammen);
    }
    QStringList namen{videoTurnierName(t)};
    for (const Turnier *p : partner)
        namen << videoTurnierName(*p);
    namen.removeDuplicates();
    return namen.join(QStringLiteral(" / "));
}

QString videoTurnierName(const Turnier &t)
{
    if (!t.titel.empty())
        return anzeigeBezeichnung(q(t.titel));
    QStringList teile;
    const std::string art = artzusatz(t), turnierart = artImNamen(t);
    for (const std::string *x : {&art, &t.startgruppe, &t.startklasse, &turnierart})
        if (!x->empty())
            teile << q(*x);
    return anzeigeBezeichnung(teile.join(QLatin1Char(' ')));
}

namespace {

const Turnier &getanzt(const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    return f ? *f : t;
}

} // namespace

bool videoErgebnisSteht(const Veranstaltung &v, const Turnier &t)
{
    return endergebnisSteht(getanzt(v, t));
}

bool videoStichrundeOffen(const Veranstaltung &v, const Turnier &t) { return stichrundeUmPlatzEinsOffen(getanzt(v, t)); }

namespace {

Videoszene pauseszene(const Veranstaltung &v, const Videowahl &w)
{
    Videoszene s;
    s.form = Videoform::Tafel;
    s.titel = tr("Pause");
    if (w.pauseBis.isValid())
        s.hervorgehoben = pauseVorbei(w.pauseBis, w.jetzt.isValid() ? w.jetzt.time() : QTime::currentTime())
            ? tr("Gleich geht es weiter")
            : tr("Weiter um %1 Uhr").arg(w.pauseBis.toString(QStringLiteral("HH:mm")));
    if (const QString mit = w.pauseMit.trimmed(); mit.isEmpty())
        s.untertitel = q(v.titel);
    else
        s.untertitel = w.pauseBis.isValid() ? tr("mit %1").arg(mit) : tr("Weiter mit %1").arg(mit);
    return s;
}

Videoszene eroeffnungsszene(const Veranstaltung &v, const Videowahl &w)
{
    if (v.titel.empty())
        return leereSzene(tr("Die Veranstaltung hat keinen Titel."));
    Videoszene s;
    s.form = Videoform::Tafel;
    s.titel = q(v.titel);
    if (gueltig(v.turniere, w.turnier))
        s.hervorgehoben = videoKlassenName(v, v.turniere[static_cast<std::size_t>(w.turnier)]);
    s.untertitel = verbinde(q(v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort), datumText(v));
    return s;
}

Videoszene infotextszene(const Videowahl &w)
{
    const QString a = w.text1.trimmed();
    const QString b = w.text2.trimmed();
    if (a.isEmpty() && b.isEmpty())
        return leereSzene(tr("Infotext: Beide Zeilen sind leer."));
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.titel = a.isEmpty() ? b : a;
    s.untertitel = a.isEmpty() ? QString() : b;
    return s;
}

// Bilder, die kein Turnier brauchen; ohne Wert, wenn `w.bild` eines braucht.
std::optional<Videoszene> freieSzene(const Veranstaltung &v, const Videowahl &w)
{
    Videoszene s;
    switch (w.bild) {
    case Videobild::Nichts:
        return s;
    case Videobild::Pause:
        return pauseszene(v, w);
    case Videobild::Uhr:
        s.form = Videoform::Uhr;
        s.titel = QTime::currentTime().toString(QStringLiteral("HH:mm"));
        return s;
    case Videobild::Eroeffnung:
        return eroeffnungsszene(v, w);
    case Videobild::Infotext:
        return infotextszene(w);
    case Videobild::Zeitplan:
    case Videobild::AlsNaechstes:
        return zeitplanSzene(v, w);
    default:
        return std::nullopt;
    }
}

// Formation: was zu hören ist und wer es einstudiert hat.
void setzeMusikUndTraining(Videoszene &s, const Starter &st)
{
    // Zu breit: lieber ein Teil weniger als „…“, zuerst der Trainer, dann die Musik.
    // Neben einem Logo steht immer nur die Musik, damit nicht jede Formation etwas anderes zeigt.
    const QString musik = st.musikthema.empty() ? QString() : tr("Musik: %1").arg(q(st.musikthema));
    const QString training = st.trainer.empty() ? QString() : tr("Training: %1").arg(q(st.trainer));
    QStringList fassungen{verbinde(verbinde(s.untertitel, musik), training), verbinde(s.untertitel, musik), s.untertitel};
    s.untertitelOhneLogo = !musik.isEmpty() && !training.isEmpty();
    fassungen << s.untertitelKurz;
    fassungen.removeDuplicates();
    s.untertitel = fassungen.takeFirst();
    s.untertitelKurz = fassungen;
}

// Jack & Jill: mit wem im gewählten Tanz getanzt wird. Im Finale tanzt jeder mit jedem, dann wird keiner genannt.
void setzePartner(Videoszene &s, const Veranstaltung &v, const Runde &r, const Videowahl &w)
{
    if (r.partner.empty())
        return;
    const auto &paarungen = r.partner[static_cast<std::size_t>(gueltig(r.partner, w.tanz) ? w.tanz : 0)];
    const auto seine = [&](const Partnerzuteilung &p) { return p.startnummer == w.startnummer; };
    const auto erste = std::find_if(paarungen.begin(), paarungen.end(), seine);
    const bool wechselt = videoDurchgaenge(r) && std::count_if(paarungen.begin(), paarungen.end(), seine) > 1;
    if (erste != paarungen.end() && !wechselt) {
        const QString mit = partnerText(v, w.turnier, erste->partner);
        s.untertitelKurz = QStringList{mit};
        s.untertitel = verbinde(mit, s.untertitel);
    }
}

// Einzelvorträge (Formation): der Wievielte tritt auf, in der gelosten Folge.
void setzeAuftritt(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const std::vector<int> folge = startfolge(t, r);
    if (const auto it = std::find(folge.begin(), folge.end(), w.startnummer); it != folge.end())
        s.oberzeile = verbinde(s.oberzeile, starterText(v, t, tr("Paar %1 von %2")).arg(it - folge.begin() + 1).arg(folge.size()));
    s.oberzeile = verbinde(s.oberzeile, bisherigeFuehrung(t, r, w.startnummer));
}

Videoszene paarszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    const Starter *st = w.startnummer > 0 ? starterMitNummer(v, t, w.startnummer) : nullptr;
    if (!st)
        return leereSzene(starterAbweichend(v, t) ? tr("Keine Startnummer gewählt.") : tr("Kein Paar gewählt."));
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.kennung = QString::number(w.startnummer);
    s.titel = q(anzeigename(*st));
    s.titelKurz = kurzfassungen(*st);
    setzeHerkunft(s, st->verein, t);
    setzeUntertitel(s, QString(), vereinVon(*st));
    if (st->art == StarterArt::Team)
        setzeMusikUndTraining(s, *st);
    const Runde *r = gueltig(t.runden, w.runde) ? &t.runden[static_cast<std::size_t>(w.runde)] : nullptr;
    if (r)
        setzePartner(s, v, *r, w);
    s.oberzeile = lage(v, t, w.runde, w.startnummer);
    if (r && r->einzelvortrag)
        setzeAuftritt(s, v, t, *r, w);
    return s;
}

Videoszene offiziellenszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    Videoszene s;
    if (w.offizieller > 0) {
        const Funktionaer *f = findeFunktionaer(v, w.offizieller);
        if (!f)
            return leereSzene(tr("Kein Offizieller gewählt."));
        s.form = Videoform::Bauchbinde;
        s.titel = q(f->name);
        const Verein verein = mitHerkunft(v, f->verein);
        setzeHerkunft(s, verein, t);
        setzeUntertitel(s, rolleVon(t, *f), vereinsname(verein, s.flagge));
        return s;
    }
    if (w.offizieller < 0) {
        const Wertungsrichter *wr = findeWertungsrichter(v, -w.offizieller);
        if (!wr)
            return leereSzene(tr("Kein Wertungsrichter gewählt."));
        s.form = Videoform::Bauchbinde;
        s.titel = q(wr->name);
        const Verein verein = mitHerkunft(v, wr->verein);
        setzeHerkunft(s, verein, t);
        // Ohne den Buchstaben: Der sagt nur in der Liste des Wertungsgerichts etwas.
        setzeUntertitel(s, tr("Wertungsgericht", "Aufgabe einer Person"), vereinsname(verein, s.flagge));
        return s;
    }
    return leereSzene(tr("Kein Offizieller gewählt."));
}

Videoszene wertungsgerichtsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    Videoszene s;
    const std::vector<int> &wr = gueltig(t.runden, w.runde)
        ? effektiveWertungsrichter(t, t.runden[static_cast<std::size_t>(w.runde)])
        : t.wertungsrichterIds;
    QList<Videozeile> alle;
    for (int id : wr) {
        const Wertungsrichter *x = findeWertungsrichter(v, id);
        if (!x)
            continue;
        Videozeile z;
        z.links = q(x->kennung);
        z.mitte = q(x->name);
        const Verein verein = mitHerkunft(v, x->verein);
        z.flagge = flaggeFuer(verein, t);
        z.rechts = vereinsname(verein, z.flagge);
        z.rechtsUnten = flaggentext(z.flagge);
        z.nation = nationVon(z.flagge);
        if (z.rechts.isEmpty())
            std::swap(z.rechts, z.rechtsUnten);
        if (s.herkunftHinweis.isEmpty())
            s.herkunftHinweis = unbekannteHerkunft(verein, t);
        alle.append(z);
    }
    if (alle.isEmpty())
        return leereSzene(tr("Dem Turnier sind keine Wertungsrichter zugeteilt."));
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Wertungsgericht");
    s.untertitel = verbinde(lage(v, t, w.runde), seitenText(s, w.seite));
    return s;
}

Videoszene baueSzene(const Veranstaltung &v, const Videowahl &w)
{
    if (videoIstEndstand(v, w)) { // nach dem letzten Auftritt steht dort die Wertung
        Videowahl ende = w;
        ende.bild = Videobild::Wertung;
        return baueSzene(v, ende);
    }
    if (const std::optional<Videoszene> frei = freieSzene(v, w))
        return *frei;
    if (!gueltig(v.turniere, w.turnier))
        return leereSzene(tr("Kein Turnier gewählt."));
    const Turnier &t = v.turniere[static_cast<std::size_t>(w.turnier)];
    if (istSichtung(t))
        if (const std::optional<Videoszene> sichtung = sichtungsszene(v, t, w))
            return *sichtung;

    switch (w.bild) {
    case Videobild::Paar:
        return paarszene(v, t, w);
    case Videobild::Offizieller:
        return offiziellenszene(v, t, w);
    case Videobild::Wertungsgericht:
        return wertungsgerichtsszene(v, t, w);
    case Videobild::Ergebnis:
    case Videobild::Podest:
    case Videobild::Siegerehrung:
        return ergebnisszene(v, t, w);
    case Videobild::Wertung:
        return wertungsszene(v, t, w);
    default:
        break;
    }

    if (!gueltig(t.runden, w.runde))
        return leereSzene(tr("Keine Runde gewählt."));
    const Runde &r = t.runden[static_cast<std::size_t>(w.runde)];

    switch (w.bild) {
    case Videobild::KissAndCry:
        return punkteszene(v, t, r, w);
    case Videobild::Tanzpunkte:
        return tanzpunkteszene(v, t, r, w);
    case Videobild::Zwischenstand:
        return zwischenstandszene(v, t, r, w);
    case Videobild::Tanz:
        return tanzszene(v, t, r, w);
    case Videobild::Einteilung:
        return einteilungsszene(v, t, r, w);
    case Videobild::Qualifizierte:
    case Videobild::Ausgeschiedene:
        if (const QString sperre = weiterkommenssperre(v, t, r, w); !sperre.isEmpty())
            return leereSzene(sperre);
        return w.bild == Videobild::Qualifizierte ? qualifiziertenszene(v, t, r, w) : ausgeschiedenenszene(v, t, w);
    default:
        break;
    }
    return leereSzene(tr("Diese Einblendung ist nicht verfügbar."));
}

} // namespace

// Dazu, was eigene Vorlagen brauchen: welche Einblendung es ist und Platzhalter,
// die nicht in jeder Szene stehen.
QString videoRundeTanz(const Veranstaltung &v, const Turnier &t, int runde, int tanz)
{
    if (!gueltig(t.runden, runde))
        return {};
    const QString name = videoRundenName(v, t, runde);
    const auto n = effektiveTaenze(t, t.runden[static_cast<std::size_t>(runde)]).size();
    return n > 1 ? verbinde(name, tr("Tanz %1 von %2").arg(tanz + 1).arg(n)) : name;
}

bool videoEnglisch(const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; }

namespace {

// Land am Ende der Ortsangabe: „Stuttgart, Germany“, „Stuttgart (GER)“, „Stuttgart GER“.
struct Ortsangabe {
    QString ort, land; // Kürzel; leer, wenn keins dabeisteht
};

Ortsangabe zerlegeOrt(const QString &text)
{
    static const QRegularExpression mitZeichen(QStringLiteral("^(.*\\S)\\s*(?:[,/|(]|\\s[-–])\\s*([^,/|()]+?)\\s*\\)?$"));
    static const QRegularExpression mitKuerzel(QStringLiteral("^(.*\\S)\\s+([A-Z]{3})$"));
    const QString ganz = text.trimmed();
    for (const QRegularExpression *muster : {&mitZeichen, &mitKuerzel})
        if (const QRegularExpressionMatch m = muster->match(ganz); m.hasMatch() && m.capturedView(2).size() > 2)
            if (const QString land = laenderkennung(m.captured(2).toStdString()); !land.isEmpty())
                return {m.captured(1), land};
    return {ganz, ganz.size() > 3 ? laenderkennung(ganz.toStdString()) : QString()}; // „Luxemburg“ ist beides
}

// Runde und Tanz nur, wo die Einblendung selbst davon abhängt: Sonst gälte ein
// Bild als neu, bloß weil im Steuerfenster eine andere Runde gewählt ist.
void setzeRundenfelder(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Videowahl &w, const QString &disziplin)
{
    const bool jeTanz = s.bild == Videobild::Tanz || s.bild == Videobild::KissAndCry || s.bild == Videobild::Tanzpunkte;
    const bool jeRunde = jeTanz || s.bild == Videobild::Einteilung || s.bild == Videobild::Qualifizierte
        || s.bild == Videobild::Ausgeschiedene || s.bild == Videobild::Wertungsgericht;
    if (!jeRunde || !gueltig(t.runden, w.runde))
        return;
    const Runde &r = t.runden[static_cast<std::size_t>(w.runde)];
    const QString runde = videoRundenName(v, t, w.runde);
    s.felder.insert(QStringLiteral("runde"), runde);
    if (s.form == Videoform::Nummern) { // „Standard / Vorrunde“, dahinter, was die Unterzeile sonst noch sagt
        const QString vorn = verbinde(videoKlassenName(v, t), runde);
        s.felder.insert(QStringLiteral("disziplinRunde"),
                        (disziplin.isEmpty() ? QString() : disziplin + QStringLiteral(" / ")) + runde + (s.untertitel.startsWith(vorn) ? s.untertitel.sliced(vorn.size()) : QString()));
    }
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (jeTanz && gueltig(taenze, w.tanz))
        s.felder.insert(QStringLiteral("tanz"), anzeigeTanz(taenze[static_cast<std::size_t>(w.tanz)]));
    if (s.bild == Videobild::Tanzpunkte && s.felder.contains(QStringLiteral("tanz")))
        s.felder.insert(QStringLiteral("disziplinTitel"), s.felder.value(QStringLiteral("tanz")));
    if (s.bild == Videobild::Tanz) // beim Einzelvortrag ist die Runde schon der Titel
        s.felder.insert(QStringLiteral("rundeTanz"), r.einzelvortrag ? videoKlassenName(v, t) : videoRundeTanz(v, t, w.runde, w.tanz));
}

// Felder, die vom gewählten Turnier abhängen; `land` steht in der Ortsangabe.
void setzeTurnierfelder(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Videowahl &w, QString land)
{
    // Ergebnisse gelten je Turnier, ein Paar läuft unter seiner Klasse, alles Übrige unter allen.
    const bool jeTurnier = w.bild == Videobild::Ergebnis || w.bild == Videobild::Podest || w.bild == Videobild::Siegerehrung || w.bild == Videobild::Wertung;
    const bool jePaar = w.startnummer > 0 && (w.bild == Videobild::Paar || w.bild == Videobild::KissAndCry);
    s.felder.insert(QStringLiteral("turnier"), jePaar      ? videoTurnierName(turnierDesPaars(v, t, w.startnummer))
                                               : jeTurnier ? videoTurnierName(t)
                                                           : videoKlassenName(v, t));
    const QString disziplin = anzeigeBezeichnung(q(t.turnierart));
    // Land des Austragungsorts: das der Ortsangabe, sonst das des Ausrichters oder Veranstalters.
    for (const Verein *x : {&v.ausrichter, &v.veranstalter})
        if (land.isEmpty())
            land = nationVon(flaggeFuer(*x, t));
    if (!land.isEmpty())
        s.felder.insert(QStringLiteral("ortNation"), land);
    setzeRundenfelder(s, v, t, w, disziplin);
    if (!disziplin.isEmpty()) // Kopf der WDSF-Listen: „Latin / Cha Cha Cha“, sonst die Überschrift statt des Tanzes
        s.felder.insert(QStringLiteral("disziplinTitel"), disziplin + QStringLiteral(" / ") + s.felder.value(QStringLiteral("disziplinTitel")));
}

Videoszene baueInSprache(const Veranstaltung &v, const Videowahl &w)
{
    Videoszene s = baueSzene(v, w);
    if (s.form == Videoform::Leer)
        return s;
    s.bild = videoIstEndstand(v, w) ? Videobild::Wertung : w.bild; // dort steht dann die Wertung
    s.felder.insert(QStringLiteral("veranstaltung"), q(v.titel));
    s.felder.insert(QStringLiteral("disziplinTitel"), s.titel);
    // Das Land hat neben dem Ort ein eigenes Feld und steht darum nicht auch noch hinter der Stadt.
    const Ortsangabe wo = zerlegeOrt(q(v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort));
    s.felder.insert(QStringLiteral("ort"), wo.ort);
    if (const QString nation = nationVon(s.flagge); !nation.isEmpty())
        s.felder.insert(QStringLiteral("nation"), nation);
    if (w.startnummer > 0 && (s.bild == Videobild::Paar || s.bild == Videobild::KissAndCry))
        s.felder.insert(QStringLiteral("startnummer"), QString::number(w.startnummer));
    if (gueltig(v.turniere, w.turnier))
        setzeTurnierfelder(s, v, v.turniere[static_cast<std::size_t>(w.turnier)], w, wo.land);
    return s;
}

} // namespace

Videoszene baueVideoszene(const Veranstaltung &alle, const Videowahl &w)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    const bool englisch = gueltig(v.turniere, w.turnier) && videoEnglisch(v.turniere[static_cast<std::size_t>(w.turnier)])
        && aktiveSprache() != Oberflaechensprache::Englisch;
    if (!englisch)
        return baueInSprache(v, w);
    Videoszene s;
    {
        const Englischbereich bereich;
        s = baueInSprache(v, w);
    }
    if (s.form == Videoform::Leer || !s.herkunftHinweis.isEmpty()) { // das liest der Bediener
        const Videoszene hier = baueInSprache(v, w);
        s.hinweis = hier.hinweis;
        s.herkunftHinweis = hier.herkunftHinweis;
    }
    return s;
}

} // namespace tz
