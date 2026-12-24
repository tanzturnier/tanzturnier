// Videoausgabe, erste Schicht: aus Modell und Auswahl die Texte der
// Einblendung (siehe videoausgabe.h). Kein Zeichnen, keine Fenster.
//
// Schutz vor vorzeitiger Veröffentlichung: Qualifizierte und Ausgeschiedene
// nur, wenn die nächste Runde angelegt ist (der Schnitt allein genügt nicht: die
// Ablaufseite belegt ihn schon mit einem Vorschlag vor); Ergebnis und
// Siegerehrung nur, wenn die Endrunde vollständig und fehlerfrei ausgewertet
// ist. In allen anderen Fällen bleibt die Szene leer, mit Hinweis.
#include "flaggen.h"
#include "videoausgabe.h"
#include "starterbezeichnung.h"

#include "kern/programm.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/gesamtergebnis.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QLocale>
#include <QCoreApplication>
#include <QDateTime>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <QTime>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <vector>

namespace tz {

namespace {

QString q(const std::string &s)
{
    return QString::fromStdString(s);
}

QString tr(const char *text)
{
    return QCoreApplication::translate("tz::Videoszene", text);
}

Videoszene leereSzene(const QString &hinweis)
{
    Videoszene s;
    s.hinweis = hinweis;
    return s;
}

// Index in einen Container prüfen (int gegen size_t ohne Verengung).
template <typename C>
bool gueltig(const C &c, int i)
{
    return i >= 0 && static_cast<std::size_t>(i) < c.size();
}

QString vereinVon(const Starter &s)
{
    return q(s.verein.name);
}

// "Anna-Maria" → "A.-M.", "Anna Maria" → "A. M."
QString initialen(const QString &vorname)
{
    QString aus;
    bool anfang = true;
    for (const QChar c : vorname.simplified()) {
        if (c == QLatin1Char('-') || c == QLatin1Char(' ')) {
            aus += c;
            anfang = true;
        } else if (anfang) {
            aus += c;
            aus += QLatin1Char('.');
            anfang = false;
        }
    }
    return aus;
}

// Kürzere Fassungen von anzeigename(): Vornamen als Initialen, dann nur die
// Nachnamen. Leer bei Teams; dort gibt es nichts sinnvoll abzukürzen.
QStringList kurznamen(const Starter &s)
{
    if (s.art == StarterArt::Team && !s.teamname.empty())
        return {};
    auto name = [](const Person &p, bool mitInitialen) {
        const QString nach = q(p.nachname);
        const QString vor = q(p.vorname);
        if (nach.isEmpty() || vor.isEmpty())
            return nach.isEmpty() ? vor : nach;
        return mitInitialen ? initialen(vor) + QLatin1Char(' ') + nach : nach;
    };
    QStringList aus;
    for (const bool mitInitialen : {true, false}) {
        QStringList teile{name(s.partner, mitInitialen)};
        if (s.art != StarterArt::Einzel)
            teile << name(s.partnerin, mitInitialen);
        teile.removeAll(QString());
        aus << teile.join(QStringLiteral(" / "));
    }
    return aus;
}

// Flagge und Text der Herkunft in eine Bauchbinde.
void setzeHerkunft(Videoszene &s, const Verein &verein, const Turnier &t)
{
    s.flagge = flaggeFuer(verein, t);
    s.herkunftHinweis = unbekannteHerkunft(verein, t);
}

Videozeile zeileFuer(const Starter *st, const Turnier &t, Videoszene &s)
{
    Videozeile z;
    if (!st)
        return z;
    z.mitte = q(anzeigename(*st));
    z.mitteKurz = kurznamen(*st);
    z.rechts = vereinVon(*st);
    z.flagge = flaggeFuer(st->verein, t);
    z.rechtsUnten = flaggentext(z.flagge);
    if (s.herkunftHinweis.isEmpty())
        s.herkunftHinweis = unbekannteHerkunft(st->verein, t);
    return z;
}

// Rolle eines Funktionärs im Turnier; sonst sein freies Feld `funktion`.
QString rolleVon(const Turnier &t, const Funktionaer &f)
{
    const Rollen &r = t.rollen;
    if (r.turnierleiterId == f.id)
        return tr("Turnierleitung");
    if (std::find(r.beisitzerIds.begin(), r.beisitzerIds.end(), f.id) != r.beisitzerIds.end())
        return tr("Beisitz");
    if (r.chairmanId == f.id)
        return tr("Chairperson");
    if (r.protokollId == f.id)
        return tr("Protokoll");
    return q(f.funktion);
}

QString verbinde(const QString &a, const QString &b)
{
    if (a.isEmpty())
        return b;
    if (b.isEmpty())
        return a;
    return a + QStringLiteral(" · ") + b;
}

// Tanzplatz oder Summe: "2" bzw. "2,5" bei geteiltem Tanzplatz.
QString zahl(double x)
{
    return QString::number(x, 'f', x == std::floor(x) ? 0 : 1).replace(QLatin1Char('.'), QLatin1Char(','));
}

// Platzfeld einer Ergebniszeile: "1.", "8.–9.". Wer keinen Platz hat, bekommt ein
// graues „–“ und „ohne Platz“ in Worten; den Grund nennt die Einblendung nicht.
void setzePlatz(Videozeile &zeile, const Ergebniszeile &z)
{
    const bool ohne = z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz();
    zeile.links = ohne ? QStringLiteral("–") : q(platzText(z.platz));
    zeile.rang = ohne ? kOhnePlatz : z.platz.von;
    if (ohne)
        zeile.rechtsUnten = tr("ohne Platz");
}

// Zeilen ohne Platz ans Ende, sonst liest es sich wie ein fehlender Platz.
void ohnePlatzNachUnten(QList<Videozeile> &alle)
{
    std::stable_partition(alle.begin(), alle.end(), [](const Videozeile &z) { return z.rang != kOhnePlatz; });
}

// Zeilen seitenweise, gleichmäßig verteilt (neun als 5 + 4, nicht 8 + 1);
// false, wenn die Seite nicht existiert.
bool setzeSeite(Videoszene &s, const QList<Videozeile> &alle, int seite)
{
    const int n = static_cast<int>(alle.size());
    s.seiten = std::max(1, (n + kVideoZeilenJeSeite - 1) / kVideoZeilenJeSeite);
    if (seite < 0 || seite >= s.seiten)
        return false;
    const int grund = n / s.seiten;
    const int laenger = n % s.seiten; // so viele Seiten haben eine Zeile mehr
    const int von = seite * grund + std::min(seite, laenger);
    s.zeilen = alle.mid(von, grund + (seite < laenger ? 1 : 0));
    return true;
}

QString seitenText(const Videoszene &s, int seite)
{
    if (s.seiten <= 1)
        return QString();
    return tr("Seite %1 von %2").arg(seite + 1).arg(s.seiten);
}

// Startnummern mit Namen und Verein, seitenweise; große Felder als Nummernraster.
// false, wenn die Seite nicht existiert.
template <typename C>
bool setzeFeld(Videoszene &s, const Veranstaltung &v, const Turnier &t, const C &nummern, int seite)
{
    if (nummern.size() > static_cast<std::size_t>(kVideoNamenHoechstens)) {
        s.form = Videoform::Nummern;
        for (int nr : nummern)
            s.nummern << QString::number(nr);
        return true;
    }
    QList<Videozeile> alle;
    for (int nr : nummern) {
        Videozeile z = zeileFuer(starterMitNummer(v, t, nr), t, s);
        z.links = QString::number(nr);
        alle.append(z);
    }
    s.form = Videoform::Liste;
    return setzeSeite(s, alle, seite);
}

// Startnummern, die in der Runde disqualifiziert wurden.
bool disqualifiziert(const Runde &r, int nr)
{
    return std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &a) {
        return a.startnummer == nr && a.art == Ausfallart::Disqualifikation;
    });
}

// Turnier und Runde für die Zeile über einer Bauchbinde.
QString lage(const Turnier &t, int runde)
{
    return verbinde(videoTurnierName(t), videoRundenName(t, runde));
}

// Spaltenköpfe der Tänze; bis fünf Tänze ausgeschrieben, sonst die Kürzel.
void setzeSpalten(Videoszene &s, const std::vector<std::string> &taenze)
{
    for (const std::string &tanz : taenze) {
        const std::string kurz = tanzkuerzel(tanz);
        s.spalten << (taenze.size() <= 5 || kurz.empty() ? q(tanz) : q(kurz));
    }
    s.summenspalte = taenze.size() > 1;
    if (s.summenspalte)
        s.spalten << tr("Summe");
}

QString datumText(const Veranstaltung &v)
{
    const QLocale de(QLocale::German, QLocale::Germany);
    const QDate von = QDate::fromString(q(v.datumVon), Qt::ISODate);
    const QDate bis = QDate::fromString(q(v.datumBis), Qt::ISODate);
    if (!von.isValid())
        return QString();
    if (!bis.isValid() || bis == von)
        return de.toString(von, QStringLiteral("d. MMMM yyyy"));
    return de.toString(von, von.year() != bis.year()  ? QStringLiteral("d. MMMM yyyy")
                            : von.month() != bis.month() ? QStringLiteral("d. MMMM")
                                                         : QStringLiteral("d."))
        + QStringLiteral(" bis ") + de.toString(bis, QStringLiteral("d. MMMM yyyy"));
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

Videoszene zeitplanSzene(const Veranstaltung &v, const Videowahl &w)
{
    const QDateTime jetzt = w.jetzt.isValid() ? w.jetzt : QDateTime::currentDateTime();
    const std::string zeit = jetzt.toString(Qt::ISODate).left(19).toStdString();
    const Programm p = berechneProgramm(v, programmtag(v, zeit), zeit);
    const Programmflaeche *f = flaecheZu(p, v, w.turnier);
    if (!f)
        return leereSzene(tr("Der Zeitplan ist noch nicht veröffentlicht."));
    const auto uhr = [](const std::string &iso) { return q(iso.substr(std::min<std::size_t>(11, iso.size()), 5)); };
    const auto turnier = [&](const Programmpunkt &x) {
        const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
        return t == v.turniere.end() ? QString() : videoTurnierName(*t);
    };
    // Fläche nur nennen, wenn es mehrere gibt; ein anderer Tag gehört immer dazu.
    QString wo = p.flaechen.size() > 1 && !f->name.empty() ? tr("Fläche %1").arg(q(f->name)) : QString();
    if (!p.prognose && p.tag != zeit.substr(0, 10))
        wo = verbinde(wo, QLocale(QLocale::German).toString(QDate::fromString(q(p.tag), Qt::ISODate), QStringLiteral("dddd, d. MMMM")));

    Videoszene s;
    if (w.bild == Videobild::AlsNaechstes) {
        const auto x = std::find_if(f->punkte.begin(), f->punkte.end(),
                                    [](const Programmpunkt &y) { return y.stand == Prognosezeit::Stand::Kommt; });
        if (x == f->punkte.end())
            return leereSzene(tr("Im Zeitplan kommt auf dieser Fläche nichts mehr."));
        const QString name = turnier(*x);
        s.form = Videoform::Bauchbinde;
        s.kennung = uhr(x->start);
        s.titel = name.isEmpty() ? q(x->text) : name;
        s.untertitel = verbinde(verbinde(tr("Als Nächstes"), name.isEmpty() ? QString() : q(x->text)), wo);
        return s;
    }
    QList<Videozeile> alle;
    for (const Programmpunkt &x : f->punkte) {
        if (x.stand == Prognosezeit::Stand::Beendet)
            continue;
        Videozeile z;
        const bool laeuft = x.stand == Prognosezeit::Stand::Laeuft;
        z.links = laeuft ? tr("Jetzt") : uhr(x.start);
        z.mitte = turnier(x);
        z.rechts = z.mitte.isEmpty() ? QString() : q(x.text);
        if (z.mitte.isEmpty())
            z.mitte = q(x.text);
        alle.append(z);
    }
    if (alle.isEmpty())
        return leereSzene(tr("Im Zeitplan kommt auf dieser Fläche nichts mehr."));
    s.form = Videoform::Liste;
    s.titel = tr("Zeitplan");
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.untertitel = verbinde(wo, seitenText(s, w.seite));
    return s;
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
    case Videobild::AlsNaechstes: return tr("Als Nächstes");
    }
    return QString();
}

QString videoRundenName(const Turnier &t, int runde)
{
    if (gueltig(t.runden, runde)) {
        const Runde &r = t.runden[static_cast<std::size_t>(runde)];
        if (istPlatzierungsrunde(r) && r.feldAus.runde >= 0 && r.feldAus.liste == Feldliste::Uebrige)
            return tr("Kleines Finale");
    }
    return q(rundenName(t, runde));
}

QString videoStarterName(const Veranstaltung &v, const Turnier &t, int startnummer)
{
    const Starter *s = starterMitNummer(v, t, startnummer);
    return s ? q(anzeigename(*s)) : QString();
}

QString videoTurnierName(const Turnier &t)
{
    if (!t.titel.empty())
        return q(t.titel);
    QStringList teile;
    for (const std::string *x : {&t.startgruppe, &t.startklasse, &t.turnierart})
        if (!x->empty())
            teile << q(*x);
    return teile.join(QLatin1Char(' '));
}

bool videoErgebnisSteht(const Turnier &t)
{
    return platzierungAusgewertet(t) && !videoStichrundeOffen(t);
}

bool videoStichrundeOffen(const Turnier &t)
{
    // Leeres Regelwerk: geprüft werden nur die Eingaben, wie in wendeStichrundenAn.
    const bool offen = std::any_of(t.stichrunden.begin(), t.stichrunden.end(), [&t](const Stichrunde &s) {
        return s.zweck == Stichrundenzweck::PlatzEins
            && (!werteStichrundeImTurnier(t, s, Regelwerk()).auswertbar || stichrundeUeberholt(t, s));
    });
    if (!offen || !platzierungAusgewertet(t))
        return false;
    // Hat eine Korrektur den Gleichstand aufgelöst, hält die alte Stichrunde nichts mehr auf.
    const Gesamtergebnis g = gesamtergebnisImTurnier(t);
    return std::any_of(g.zeilen.begin(), g.zeilen.end(),
                       [](const Ergebniszeile &z) { return z.platz.von == 1 && z.platz.bis > 1; });
}

Videoszene baueVideoszene(const Veranstaltung &v, const Videowahl &w)
{
    Videoszene s;
    switch (w.bild) {
    case Videobild::Nichts:
        return s;
    case Videobild::Pause:
        s.form = Videoform::Tafel;
        s.titel = tr("Pause");
        if (w.pauseBis.isValid())
            s.hervorgehoben = tr("Weiter um %1 Uhr").arg(w.pauseBis.toString(QStringLiteral("HH:mm")));
        if (const QString mit = w.pauseMit.trimmed(); mit.isEmpty())
            s.untertitel = q(v.titel);
        else
            s.untertitel = w.pauseBis.isValid() ? tr("mit %1").arg(mit) : tr("Weiter mit %1").arg(mit);
        return s;
    case Videobild::Uhr:
        s.form = Videoform::Uhr;
        s.titel = QTime::currentTime().toString(QStringLiteral("HH:mm"));
        return s;
    case Videobild::Eroeffnung:
        if (v.titel.empty())
            return leereSzene(tr("Die Veranstaltung hat keinen Titel."));
        s.form = Videoform::Tafel;
        s.titel = q(v.titel);
        if (gueltig(v.turniere, w.turnier))
            s.hervorgehoben = videoTurnierName(v.turniere[static_cast<std::size_t>(w.turnier)]);
        s.untertitel = verbinde(q(v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort), datumText(v));
        return s;
    case Videobild::Infotext: {
        const QString a = w.text1.trimmed();
        const QString b = w.text2.trimmed();
        if (a.isEmpty() && b.isEmpty())
            return leereSzene(tr("Infotext: Beide Zeilen sind leer."));
        s.form = Videoform::Bauchbinde;
        s.titel = a.isEmpty() ? b : a;
        s.untertitel = a.isEmpty() ? QString() : b;
        return s;
    }
    case Videobild::Zeitplan:
    case Videobild::AlsNaechstes:
        return zeitplanSzene(v, w);
    default:
        break;
    }

    if (!gueltig(v.turniere, w.turnier))
        return leereSzene(tr("Kein Turnier gewählt."));
    const Turnier &t = v.turniere[static_cast<std::size_t>(w.turnier)];
    // Starterbezeichnung der Wettbewerbsart (Schritt 8); Sätze mit Genus
    // abweichend über die Startnummer, Einzel unverändert.
    const bool abweichend = starterAbweichend(v, t);

    switch (w.bild) {
    case Videobild::Paar: {
        const Starter *st = w.startnummer > 0 ? starterMitNummer(v, t, w.startnummer) : nullptr;
        if (!st)
            return leereSzene(abweichend ? tr("Keine Startnummer gewählt.") : tr("Kein Paar gewählt."));
        s.form = Videoform::Bauchbinde;
        s.kennung = QString::number(w.startnummer);
        s.titel = q(anzeigename(*st));
        s.titelKurz = kurznamen(*st);
        setzeHerkunft(s, st->verein, t);
        s.untertitel = verbinde(vereinVon(*st), flaggentext(s.flagge));
        s.oberzeile = lage(t, w.runde);
        return s;
    }
    case Videobild::Offizieller: {
        if (w.offizieller > 0) {
            const Funktionaer *f = findeFunktionaer(v, w.offizieller);
            if (!f)
                return leereSzene(tr("Kein Offizieller gewählt."));
            s.form = Videoform::Bauchbinde;
            s.titel = q(f->name);
            setzeHerkunft(s, f->verein, t);
            s.untertitel = verbinde(verbinde(rolleVon(t, *f), q(f->verein.name)), flaggentext(s.flagge));
            return s;
        }
        if (w.offizieller < 0) {
            const Wertungsrichter *wr = findeWertungsrichter(v, -w.offizieller);
            if (!wr)
                return leereSzene(tr("Kein Wertungsrichter gewählt."));
            s.form = Videoform::Bauchbinde;
            s.kennung = q(wr->kennung);
            s.titel = q(wr->name);
            setzeHerkunft(s, wr->verein, t);
            s.untertitel = verbinde(verbinde(tr("Wertungsgericht"), q(wr->verein.name)), flaggentext(s.flagge));
            return s;
        }
        return leereSzene(tr("Kein Offizieller gewählt."));
    }
    case Videobild::Wertungsgericht: {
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
            z.rechts = q(x->verein.name);
            z.flagge = flaggeFuer(x->verein, t);
            z.rechtsUnten = flaggentext(z.flagge);
            if (s.herkunftHinweis.isEmpty())
                s.herkunftHinweis = unbekannteHerkunft(x->verein, t);
            alle.append(z);
        }
        if (alle.isEmpty())
            return leereSzene(tr("Dem Turnier sind keine Wertungsrichter zugeteilt."));
        s.form = Videoform::Liste;
        if (!setzeSeite(s, alle, w.seite))
            return leereSzene(tr("Diese Seite gibt es nicht."));
        s.titel = tr("Wertungsgericht");
        s.untertitel = verbinde(lage(t, w.runde), seitenText(s, w.seite));
        return s;
    }
    case Videobild::Ergebnis:
    case Videobild::Podest:
    case Videobild::Siegerehrung: {
        if (videoStichrundeOffen(t))
            return leereSzene(tr("Die Stichrunde um Platz 1 ist noch nicht ausgewertet."));
        if (!videoErgebnisSteht(t))
            return leereSzene(tr("Das Ergebnis steht erst nach der vollständigen und fehlerfreien Auswertung "
                                 "der Endrunde."));
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        if (g.zeilen.empty())
            return leereSzene(tr("Das Gesamtergebnis ist leer."));
        if (w.bild == Videobild::Siegerehrung) {
            if (!gueltig(g.zeilen, w.platz))
                return leereSzene(tr("Kein Platz gewählt."));
            const Ergebniszeile &z = g.zeilen[static_cast<std::size_t>(w.platz)];
            if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz())
                return leereSzene(abweichend ? tr("Diese Startnummer hat keinen Platz.") : tr("Dieses Paar hat keinen Platz."));
            const Starter *st = starterMitNummer(v, t, z.startnummer);
            s.form = Videoform::Bauchbinde;
            s.kennung = q(platzText(z.platz));
            s.rang = z.platz.von;
            s.sieger = z.platz.von == 1; // auch bei geteiltem ersten Platz
            s.titel = st ? q(anzeigename(*st)) : tr("Startnummer %1").arg(z.startnummer);
            s.titelKurz = st ? kurznamen(*st) : QStringList();
            if (st)
                setzeHerkunft(s, st->verein, t);
            // Wofür, steht über dem Balken; darunter, woher das Paar kommt.
            s.oberzeile = verbinde(s.sieger ? tr("Sieger") : QString(), videoTurnierName(t));
            s.untertitel = st ? verbinde(vereinVon(*st), flaggentext(s.flagge)) : QString();
            return s;
        }
        if (w.bild == Videobild::Podest) {
            for (const Ergebniszeile &z : g.zeilen) {
                if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz() || z.platz.von > 3)
                    continue;
                const Starter *st = starterMitNummer(v, t, z.startnummer);
                Videozeile zeile = zeileFuer(st, t, s);
                setzePlatz(zeile, z);
                if (!st)
                    zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
                s.zeilen.append(zeile);
            }
            if (s.zeilen.size() > 4)
                return leereSzene(tr("Mehr als vier auf den ersten drei Plätzen; dafür „Ergebnis“ wählen."));
            s.form = Videoform::Podest;
            s.titel = tr("Siegerehrung");
            s.untertitel = videoTurnierName(t);
            return s;
        }
        QList<Videozeile> alle;
        for (const Ergebniszeile &z : g.zeilen) {
            const Starter *st = starterMitNummer(v, t, z.startnummer);
            Videozeile zeile = zeileFuer(st, t, s);
            setzePlatz(zeile, z);
            if (!st)
                zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
            alle.append(zeile);
        }
        ohnePlatzNachUnten(alle);
        s.form = Videoform::Liste;
        if (!setzeSeite(s, alle, w.seite))
            return leereSzene(tr("Diese Seite gibt es nicht."));
        s.titel = tr("Ergebnis");
        s.untertitel = verbinde(videoTurnierName(t), seitenText(s, w.seite));
        return s;
    }
    case Videobild::Wertung: {
        if (videoStichrundeOffen(t))
            return leereSzene(tr("Die Stichrunde um Platz 1 ist noch nicht ausgewertet."));
        if (!videoErgebnisSteht(t))
            return leereSzene(tr("Die Wertung wird erst nach der vollständigen und fehlerfreien Auswertung "
                                 "der Endrunde gezeigt."));
        // Die gewählte Endrunde (z. B. Kleines Finale), sonst die letzte.
        auto mitPlaetzen = [&](int i) {
            return gueltig(t.runden, i) && erfassungsart(t.runden[static_cast<std::size_t>(i)]) == Erfassungsart::Plaetze;
        };
        const int ri = mitPlaetzen(w.runde) ? w.runde : static_cast<int>(t.runden.size()) - 1;
        if (!mitPlaetzen(ri))
            return leereSzene(tr("Plätze je Tanz gibt es nur in Endrunden mit Platzwertung, nicht bei absoluter Wertung."));
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
        if (!e.auswertbar)
            return leereSzene(tr("Diese Endrunde ist noch nicht vollständig ausgewertet."));
        setzeSpalten(s, effektiveTaenze(t, r));
        // Plätze und Folge wie in der Ergebnisliste (Disqualifikation, Stichrunde).
        QList<Videozeile> alle;
        bool gleichstand = false;
        bool stichrunde = false;
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        for (const Ergebniszeile &z : g.zeilen) {
            const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
            if (z.letzteRunde != ri || it == r.startnummern.end())
                continue;
            const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
            const Endplatz &p = e.ergebnis.plaetze[i];
            Videozeile zeile = zeileFuer(starterMitNummer(v, t, z.startnummer), t, s);
            setzePlatz(zeile, z);
            if (zeile.mitte.isEmpty())
                zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
            // Ohne Platz auch keine Zahlen: Tanzsiege oder die niedrigste Summe
            // widersprächen sonst dem Platz am Ende. Kein Grund, nur neutral.
            if (zeile.rang == kOhnePlatz) {
                zeile.rechts = tr("ohne Platz");
                zeile.rechtsUnten.clear();
                alle.append(zeile);
                continue;
            }
            for (const std::vector<double> &tanz : e.ergebnis.tanzplaetze)
                zeile.werte << zahl(tanz[i]);
            if (s.summenspalte)
                zeile.werte << zahl(p.summe);
            stichrunde = stichrunde || z.nachStichrunde;
            gleichstand = gleichstand || (p.regel > 9 && !p.geteilt);
            alle.append(zeile);
        }
        if (alle.isEmpty())
            return leereSzene(tr("Das Gesamtergebnis ist leer."));
        ohnePlatzNachUnten(alle);
        s.form = Videoform::Liste;
        if (!setzeSeite(s, alle, w.seite))
            return leereSzene(tr("Diese Seite gibt es nicht."));
        s.titel = tr("Wertung %1").arg(videoRundenName(t, ri));
        // Für Zuschauer: wie die Zahlen zu lesen sind.
        const QString erklaerung = !s.summenspalte ? QString()
            : stichrunde                           ? tr("Niedrigste Summe gewinnt, Platz 1 nach Stichrunde")
            : gleichstand                          ? tr("Niedrigste Summe gewinnt, bei Gleichstand die Skatingregel")
                                                   : tr("Niedrigste Summe gewinnt");
        s.untertitel = verbinde(verbinde(videoTurnierName(t), erklaerung), seitenText(s, w.seite));
        return s;
    }
    default:
        break;
    }

    if (!gueltig(t.runden, w.runde))
        return leereSzene(tr("Keine Runde gewählt."));
    const Runde &r = t.runden[static_cast<std::size_t>(w.runde)];
    const QString rname = videoRundenName(t, w.runde);
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);

    switch (w.bild) {
    case Videobild::Zwischenstand: {
        if (erfassungsart(r) != Erfassungsart::Plaetze)
            return leereSzene(tr("Einen Zwischenstand gibt es nur in Endrunden mit Platzwertung."));
        if (werteEndrundeImTurnier(t, r).vollstaendig)
            return leereSzene(tr("Alle Tänze sind gewertet; dafür „Wertung“ wählen."));
        // Dieselbe Rechnung wie am Ende, nur mit den Tänzen, die schon vollständig sind.
        for (std::size_t k = std::min(taenze.size(), r.wertungen.size()); k > 0; --k) {
            if (k == taenze.size())
                continue;
            Runde teil = r;
            teil.taenze.assign(taenze.begin(), taenze.begin() + static_cast<std::ptrdiff_t>(k));
            teil.wertungen.resize(k);
            std::erase_if(teil.ausfaelle, [k](const Rundenausfall &a) { return a.abTanz >= static_cast<int>(k); });
            const Endrundenauswertung e = werteEndrundeImTurnier(t, teil);
            if (!e.auswertbar)
                continue;
            setzeSpalten(s, teil.taenze);
            std::vector<std::size_t> folge(r.startnummern.size());
            for (std::size_t i = 0; i < folge.size(); ++i)
                folge[i] = i;
            std::stable_sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) {
                return e.ergebnis.plaetze[a].summe != e.ergebnis.plaetze[b].summe
                    ? e.ergebnis.plaetze[a].summe < e.ergebnis.plaetze[b].summe
                    : r.startnummern[a] < r.startnummern[b];
            });
            QList<Videozeile> alle;
            for (std::size_t i : folge) {
                const int nr = r.startnummern[i];
                Videozeile z = zeileFuer(starterMitNummer(v, t, nr), t, s);
                z.links = QString::number(nr);
                if (z.mitte.isEmpty())
                    z.mitte = tr("Startnummer %1").arg(nr);
                if (disqualifiziert(r, nr)) {
                    z.rang = kOhnePlatz;
                    z.rechts = tr("ohne Platz");
                    z.rechtsUnten.clear();
                } else {
                    for (const std::vector<double> &tanz : e.ergebnis.tanzplaetze)
                        z.werte << zahl(tanz[i]);
                    if (s.summenspalte)
                        z.werte << zahl(e.ergebnis.plaetze[i].summe);
                }
                alle.append(z);
            }
            ohnePlatzNachUnten(alle);
            s.form = Videoform::Liste;
            if (!setzeSeite(s, alle, w.seite))
                return leereSzene(tr("Diese Seite gibt es nicht."));
            s.titel = tr("Zwischenstand nach Tanz %1 von %2").arg(k).arg(taenze.size());
            s.untertitel = verbinde(verbinde(verbinde(videoTurnierName(t), rname), tr("Plätze je Tanz")), seitenText(s, w.seite));
            return s;
        }
        return leereSzene(tr("Noch kein Tanz dieser Endrunde ist vollständig gewertet."));
    }
    case Videobild::Tanz:
        if (!gueltig(taenze, w.tanz))
            return leereSzene(tr("Kein Tanz gewählt."));
        s.form = Videoform::Bauchbinde;
        s.titel = q(taenze[static_cast<std::size_t>(w.tanz)]);
        // Worum es geht: Fortschritt und Feld.
        s.untertitel = verbinde(verbinde(videoTurnierName(t), rname),
                                tr("Tanz %1 von %2").arg(w.tanz + 1).arg(static_cast<int>(taenze.size())));
        if (const int n = static_cast<int>(r.startnummern.size()); n > 1) {
            s.untertitel = verbinde(s.untertitel, starterText(v, t, tr("%1 Paare").arg(n)));
            // Worum es geht. „Ziel“, denn über den Schnitt entscheidet die Turnierleitung.
            if (istAuswahlrunde(r) && r.zuQualifizieren > 0 && r.zuQualifizieren < n)
                s.untertitel = verbinde(s.untertitel, tr("Ziel: %1 weiter").arg(r.zuQualifizieren));
        }
        return s;
    case Videobild::Einteilung: {
        const Rundenauslosung &a = r.auslosung;
        if (a.herkunft == Losherkunft::Keine || a.gruppen.empty())
            return leereSzene(tr("Für diese Runde gibt es keine Auslosung."));
        const int ti = a.jeTanz ? w.tanz : 0;
        if (!gueltig(a.gruppen, ti) || (a.jeTanz && !gueltig(taenze, w.tanz)))
            return leereSzene(tr("Kein Tanz gewählt."));
        const auto &gruppen = a.gruppen[static_cast<std::size_t>(ti)];
        if (!gueltig(gruppen, w.gruppe))
            return leereSzene(tr("Diese Gruppe gibt es nicht."));
        const auto &gruppe = gruppen[static_cast<std::size_t>(w.gruppe)];
        if (gruppe.empty())
            return leereSzene(tr("Die Gruppe ist leer."));
        if (!setzeFeld(s, v, t, gruppe, w.seite))
            return leereSzene(tr("Diese Seite gibt es nicht."));
        const QString tanz = gueltig(taenze, w.tanz) ? q(taenze[static_cast<std::size_t>(w.tanz)]) : QString();
        s.titel = verbinde(tanz, tr("Gruppe %1 von %2").arg(w.gruppe + 1).arg(static_cast<int>(gruppen.size())));
        s.untertitel = verbinde(verbinde(videoTurnierName(t), rname), seitenText(s, w.seite));
        return s;
    }
    case Videobild::Qualifizierte:
    case Videobild::Ausgeschiedene: {
        if (istPlatzierungsrunde(r))
            return leereSzene(tr("Nach der Endrunde gibt es keine Qualifikation; dafür „Ergebnis“ wählen."));
        // Erst die angelegte nächste Runde ist die Entscheidung des Turnierleiters.
        // `r.schnitt` taugt dafür nicht: die Ablaufseite belegt ihn beim Anzeigen
        // des Schritts Qualifikation mit dem Vorschlag vor.
        if (static_cast<std::size_t>(w.runde) + 1 >= t.runden.size())
            return leereSzene(tr("Die Entscheidung über die nächste Runde steht noch aus. Gezeigt wird erst, "
                                 "wenn die nächste Runde angelegt ist."));
        if (istHoffnungsrunde(t, w.runde + 1))
            return leereSzene(tr("Nach dieser Runde folgt eine Hoffnungsrunde; Qualifizierte und Ausgeschiedene "
                                 "erst aus der Hoffnungsrunde zeigen."));
        if (folgerundeOhneBeste(t, w.runde))
            return leereSzene(tr("In der nächsten Runde fehlen noch die Besten dieser Runde, vermutlich ist es eine "
                                 "Hoffnungsrunde. Gezeigt wird erst, wenn auch die Runde danach angelegt ist."));
        const std::vector<int> spaeter = weitergekommene(t, w.runde);
        std::set<int> weiter(spaeter.begin(), spaeter.end());
        std::size_t feld = r.startnummern.size();
        // Nach der Hoffnungsrunde alle zeigen, auch die direkt aus der Runde davor Qualifizierten.
        if (istHoffnungsrunde(t, w.runde)) {
            const std::vector<int> &davor = t.runden[static_cast<std::size_t>(w.runde) - 1].startnummern;
            feld = davor.size();
            for (int nr : weitergekommene(t, w.runde - 1))
                if (std::find(r.startnummern.begin(), r.startnummern.end(), nr) == r.startnummern.end())
                    weiter.insert(nr);
        }
        if (w.bild == Videobild::Qualifizierte) {
            if (weiter.empty())
                return leereSzene(starterText(v, t, tr("Keine qualifizierten Paare.")));
            if (!setzeFeld(s, v, t, weiter, w.seite)) // std::set: aufsteigend
                return leereSzene(tr("Diese Seite gibt es nicht."));
            s.titel = tr("Qualifiziert für die %1").arg(q(rundenName(t, w.runde + 1)));
            s.untertitel = verbinde(verbinde(verbinde(videoTurnierName(t), rname), tr("%1 von %2 weiter")
                                        .arg(static_cast<int>(weiter.size())).arg(static_cast<int>(feld))), seitenText(s, w.seite));
            return s;
        }
        const std::vector<AusgeschiedenesPaar> raus = ausgeschiedenePaare(t, w.runde);
        if (raus.empty())
            return leereSzene(tr("In dieser Runde ist niemand ausgeschieden."));
        QList<Videozeile> alle;
        for (const AusgeschiedenesPaar &a : raus) {
            Videozeile z = zeileFuer(starterMitNummer(v, t, a.startnummer), t, s);
            z.links = QString::number(a.startnummer);
            if (a.platzVon > 0) // erreichter Platz statt des Lands; dafür steht die Flagge
                z.rechtsUnten = a.platzBis > a.platzVon ? tr("Platz %1–%2").arg(a.platzVon).arg(a.platzBis) : tr("Platz %1").arg(a.platzVon);
            alle.append(z);
        }
        s.form = Videoform::Liste;
        if (!setzeSeite(s, alle, w.seite))
            return leereSzene(tr("Diese Seite gibt es nicht."));
        s.titel = tr("Ausgeschieden in der %1").arg(rname);
        s.untertitel = verbinde(videoTurnierName(t), seitenText(s, w.seite));
        return s;
    }
    default:
        break;
    }
    return leereSzene(tr("Diese Einblendung ist nicht verfügbar."));
}

} // namespace tz
