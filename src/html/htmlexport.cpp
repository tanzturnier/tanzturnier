// HTML-Ergebnisexport (siehe htmlexport.h). Alle Zahlen kommen aus dem Kern;
// hier wird nur dargestellt. Kleine Formatierhilfen (Rundennamen, Tanzkürzel,
// Zahlformat) gibt es gleichlautend in src/druck – dort hängen sie an Qt Gui,
// deshalb hier eine eigene, schmale Fassung.
#include "html/htmlexport.h"

#include "kern/equality.h"
#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/beschluss.h"
#include "kern/kombiniert.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/gesamtergebnis.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/programm.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QCryptographicHash>
#include <QSaveFile>

#include <array>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace tz {

namespace {

const QString kVerzeichnis = QStringLiteral(".tanzturnier-html"); // Liste der eigenen Dateien
const QString kStil = QStringLiteral("ergebnisse.css");
const QString kZeitplan = QStringLiteral("zeitplan.html");
const QString kEigenerStil = QStringLiteral("eigenes.css"); // CSS der Vorlage des Nutzers
const QStringList kBildEndungen = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                   QStringLiteral("gif"), QStringLiteral("svg"), QStringLiteral("webp")};

QString q(const std::string &s) { return QString::fromStdString(s); }
QString h(const QString &s) { return s.toHtmlEscaped(); } // < > & " – Attribute stehen immer in "…"
QString h(const std::string &s) { return h(q(s)); }

// Eigene Dateien eines früheren Exports erkennt das Verzeichnis; zusätzlich
// muss der Name zu diesem Muster passen, damit ein verändertes Verzeichnis
// keine fremden Dateien löschen lässt.
bool eigenerDateiname(const QString &name)
{
    static const QRegularExpression muster(QStringLiteral(
        "^(index\\.(html|txt)|ergebnisse\\.css|eigenes\\.css|logo\\.(png|jpg|jpeg|gif|svg|webp)"
        "|vorlage-[A-Za-z0-9._-]+\\.(png|jpg|jpeg|gif|svg|webp)|zeitplan\\.(html|txt)|turnier-\\d+(-[a-z0-9-]+)?\\.(html|txt))$"));
    return muster.match(name).hasMatch();
}

double leuchtdichte(const QString &hex)
{
    auto kanal = [&](int pos) {
        const double c = hex.mid(pos, 2).toInt(nullptr, 16) / 255.0;
        return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * kanal(1) + 0.7152 * kanal(3) + 0.0722 * kanal(5);
}

// --- Textfassung ------------------------------------------------------------
// Die Textdateien entstehen aus dem Inhalt (<main>) genau der HTML-Seiten, die
// der Export erzeugt. Damit gibt es keine zweite Entscheidung darüber, was
// veröffentlicht wird: was die Seite zurückhält, fehlt auch im Text. Gelesen
// wird nur das eigene, feste Markup der Seiten (Überschriften, Angabenlisten,
// Tabellen mit caption/th/td, Hinweise, Turnierliste der Übersicht).

QString entmaskiere(QString s)
{
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    s.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&")); // zuletzt
    return s;
}

struct TextTabelle {
    QString titel;
    QList<QStringList> zeilen;
    QList<bool> kopfzeile;
    std::map<int, bool> rechts; // Spalte rechtsbündig (Zahlen)
};

void schreibeTabelle(QStringList &aus, const TextTabelle &t)
{
    if (!t.titel.isEmpty())
        aus << QString() << t.titel;
    std::vector<int> breite;
    for (const QStringList &z : t.zeilen)
        for (int i = 0; i < z.size(); ++i) {
            if (static_cast<int>(breite.size()) <= i)
                breite.resize(static_cast<std::size_t>(i) + 1, 0);
            breite[static_cast<std::size_t>(i)] = std::max(breite[static_cast<std::size_t>(i)], static_cast<int>(z[i].size()));
        }
    for (int r = 0; r < t.zeilen.size(); ++r) {
        QString zeile;
        const QStringList &z = t.zeilen[r];
        for (int i = 0; i < z.size(); ++i) {
            const int b = breite[static_cast<std::size_t>(i)];
            const auto it = t.rechts.find(i);
            const bool re = it != t.rechts.end() && it->second;
            zeile += (i ? QStringLiteral("  ") : QString()) + (re ? z[i].rightJustified(b) : z[i].leftJustified(b));
        }
        aus << zeile;
        if (t.kopfzeile.value(r) && (r + 1 >= t.kopfzeile.size() || !t.kopfzeile.value(r + 1))) {
            QStringList striche;
            for (int b : breite)
                striche << QString(b, u'-');
            aus << striche.join(QStringLiteral("  "));
        }
    }
    aus << QString();
}

QString htmlZuText(const QString &html)
{
    static const QRegularExpression tag(QStringLiteral("<(/?)([a-zA-Z0-9]+)([^>]*)>"));
    static const QRegularExpression klasse(QStringLiteral("class=\"([^\"]*)\""));
    static const QRegularExpression leer(QStringLiteral("\\s+"));
    QStringList aus;
    QString puffer;          // Text des laufenden Blocks
    bool sammeln = false;    // Text gehört zu einem Block
    int nav = 0;             // Navigation: nicht übernehmen
    bool inTabelle = false, inDl = false, inListe = false, inZelle = false;
    bool zelleRechts = false;
    QString dt;
    TextTabelle tab;
    QStringList zeile;
    bool zeileKopf = false;
    QString blockTag;

    auto beginne = [&] {
        puffer.clear();
        sammeln = true;
    };
    auto text = [&] { return puffer.simplified(); };

    qsizetype pos = 0;
    auto it = tag.globalMatch(html);
    while (true) {
        const bool weiter = it.hasNext();
        const QRegularExpressionMatch m = weiter ? it.next() : QRegularExpressionMatch();
        const qsizetype ende = weiter ? m.capturedStart() : html.size();
        if (sammeln && nav == 0)
            puffer += entmaskiere(html.mid(pos, ende - pos).replace(leer, QStringLiteral(" ")));
        if (!weiter)
            break;
        pos = m.capturedEnd();
        const bool zu = !m.captured(1).isEmpty();
        const QString name = m.captured(2).toLower();
        const QString kl = klasse.match(m.captured(3)).captured(1);
        if (name == QLatin1String("nav")) {
            nav += zu ? -1 : 1;
            continue;
        }
        if (nav > 0)
            continue;
        if (name == QLatin1String("br")) {
            if (sammeln)
                puffer += QStringLiteral(" · ");
            continue;
        }
        if (!zu) {
            if (name == QLatin1String("h1") || name == QLatin1String("h2") || name == QLatin1String("p")
                || name == QLatin1String("caption") || name == QLatin1String("dt") || name == QLatin1String("dd")) {
                blockTag = name;
                beginne();
            } else if (name == QLatin1String("table")) {
                inTabelle = true;
                tab = TextTabelle();
            } else if (name == QLatin1String("tr")) {
                zeile.clear();
                zeileKopf = false;
            } else if (name == QLatin1String("th") || name == QLatin1String("td")) {
                inZelle = true;
                zelleRechts = kl.split(u' ').contains(QStringLiteral("zahl")) || kl.split(u' ').contains(QStringLiteral("mitte"));
                if (name == QLatin1String("th") && !m.captured(3).contains(QStringLiteral("scope=\"row\"")))
                    zeileKopf = true;
                beginne();
            } else if (name == QLatin1String("dl")) {
                inDl = true;
            } else if (name == QLatin1String("ul") && kl == QLatin1String("turniere")) {
                inListe = true;
                tab = TextTabelle();
            } else if (name == QLatin1String("li") && inListe) {
                zeile.clear();
            } else if (name == QLatin1String("span") && inListe
                       && (kl.startsWith(QLatin1String("zeit")) || kl.startsWith(QLatin1String("name"))
                           || kl.startsWith(QLatin1String("zustand")))) {
                inZelle = true;
                beginne();
            }
            continue;
        }
        // schließende Tags
        if (name == QLatin1String("th") || name == QLatin1String("td") || (name == QLatin1String("span") && inListe && inZelle)) {
            if (inZelle) {
                if (zelleRechts && inTabelle)
                    tab.rechts[static_cast<int>(zeile.size())] = true;
                zeile << text();
                inZelle = false;
                sammeln = false;
            }
        } else if (name == QLatin1String("tr") && inTabelle) {
            tab.zeilen << zeile;
            tab.kopfzeile << zeileKopf;
        } else if (name == QLatin1String("li") && inListe) {
            tab.zeilen << zeile;
            tab.kopfzeile << false;
        } else if (name == QLatin1String("table")) {
            schreibeTabelle(aus, tab);
            inTabelle = false;
        } else if (name == QLatin1String("ul") && inListe) {
            schreibeTabelle(aus, tab);
            inListe = false;
        } else if (name == blockTag && sammeln) {
            const QString t = text();
            sammeln = false;
            blockTag.clear();
            if (name == QLatin1String("h1"))
                aus << QString() << t << QString(t.size(), u'=');
            else if (name == QLatin1String("h2"))
                aus << QString() << t << QString(t.size(), u'-');
            else if (name == QLatin1String("caption"))
                tab.titel = t;
            else if (name == QLatin1String("dt"))
                dt = t;
            else if (name == QLatin1String("dd"))
                aus << dt + QStringLiteral(": ") + t;
            else if (!t.isEmpty())
                aus << t;
        } else if (name == QLatin1String("dl")) {
            inDl = false;
        } else if (name == QLatin1String("section")) {
            // nichts: Abstände setzen die Überschriften
        }
    }
    Q_UNUSED(inDl)
    // Rechts bündig abschneiden, höchstens eine Leerzeile hintereinander.
    QStringList fertig;
    for (QString z : aus) {
        while (z.endsWith(u' '))
            z.chop(1);
        if (z.isEmpty() && (fertig.isEmpty() || fertig.back().isEmpty()))
            continue;
        fertig << z;
    }
    while (!fertig.isEmpty() && fertig.back().isEmpty())
        fertig.removeLast();
    return fertig.join(u'\n');
}

class Exporter
{
public:
    Exporter(const Veranstaltung &v, const HtmlExportOptionen &o, const QDir &ziel, const std::set<QString> &alteDateien,
             const std::map<int, QString> &alteHashes)
        : v_(v), o_(o), en_(o.sprache == HtmlSprache::Englisch), html_(o.html || !o.text), text_(o.text), ziel_(ziel),
          alteDateien_(alteDateien), alteHashes_(alteHashes)
    {
    }

    std::map<QString, QByteArray> erzeuge(HtmlExportErgebnis &erg);
    const std::set<QString> &behalten() const { return behalten_; }
    const std::map<int, QString> &hashes() const { return neueHashes_; }

private:
    const Veranstaltung &v_;
    const HtmlExportOptionen &o_;
    bool en_;
    bool html_, text_; // Formate
    QString logo_; // Dateiname im Zielordner oder leer
    QString vorlageKopf_, vorlageFuss_; // Schnipsel des Nutzers (roh)
    bool eigenesCss_ = false;           // eigenes.css wird geschrieben und eingebunden
    bool standardStil_ = true;          // ergebnisse.css einbinden
    QString stand_;
    std::string jetzt_; // Zeitpunkt des Exports, ISO 8601
    std::map<QString, QByteArray> dateien_;
    QDir ziel_;
    std::set<QString> alteDateien_;
    std::map<int, QString> alteHashes_;
    std::set<QString> behalten_;      // eigene Dateien früherer Exporte, die stehen bleiben
    std::map<int, QString> neueHashes_;
    std::set<int> mitSeite_;          // Turnier-IDs mit Übersichtsseite im Zielordner

    bool imUmfang(const Turnier &t) const
    {
        switch (o_.umfang) {
        case HtmlUmfang::Veranstaltung: return true;
        case HtmlUmfang::Tag: return q(t.datum) == o_.tag;
        case HtmlUmfang::Turnier: {
            // Kombiniertes Turnier: die mitgeführten gehören dazu, ihr Stand ist der des führenden.
            const Turnier *f = fuehrendesTurnier(v_, t);
            return t.id == o_.turnierId || (f && f->id == o_.turnierId);
        }
        }
        return true;
    }

    // Feste Texte; auf den Seiten eines Turniers mit der Starterbezeichnung
    // seiner Wettbewerbsart (Schritt 8, kern/engine.h). Standard „Paar/Paare“
    // (Einzel) und die Übersicht über alle Turniere bleiben unverändert.
    QString T(const char *de, const char *en) const
    {
        const QString s = QString::fromUtf8(en_ ? en : de);
        if (bezeichnung_.standard())
            return s;
        return QString::fromStdString(mitStarterbezeichnung(s.toStdString(), bezeichnung_, en_));
    }
    mutable Starterbezeichnung bezeichnung_; // Turnier, dessen Seiten gerade entstehen
    // Setzt die Starterbezeichnung für die Dauer der Seiten eines Turniers.
    struct Bezeichnungsrahmen {
        const Exporter &e;
        Starterbezeichnung vorher;
        Bezeichnungsrahmen(const Exporter &ex, const Turnier &t)
            : e(ex), vorher(ex.bezeichnung_)
        {
            e.bezeichnung_ = starterbezeichnung(t, regelnDesTurniers(e.v_, t));
        }
        ~Bezeichnungsrahmen() { e.bezeichnung_ = vorher; }
        Bezeichnungsrahmen(const Bezeichnungsrahmen &) = delete;
        Bezeichnungsrahmen &operator=(const Bezeichnungsrahmen &) = delete;
    };

    // Ergebnissatz einer Stichrunde (leer ohne Ergebnis). Deutsch genau
    // stichrundenText; Englisch derselbe Wortlaut wie der Druck
    // (druck/uebersetzung.cpp, stichrundenSatz), Plätze ohne Ordnungspunkt.
    QString stichrundenVermerk(const Turnier &t, const Stichrunde &st) const
    {
        const Regelwerk &regeln = regelnDesTurniers(v_, t);
        if (!en_)
            return q(stichrundenText(t, st, regeln));
        const Stichrundenbericht b = stichrundenBericht(t, st, regeln);
        if (!b.vorhanden)
            return {};
        auto platz = [](const Platzbereich &p) { return q(platzText(p)).remove(u'.'); };
        auto nummern = [](const std::vector<int> &l) {
            QStringList n;
            for (int nr : l)
                n << QString::number(nr);
            return QStringLiteral("No. ") + n.join(QStringLiteral(", "));
        };
        QStringList reihe;
        for (const auto &[p, nr] : b.reihe)
            reihe << QStringLiteral("%1 No. %2").arg(platz(p)).arg(nr);
        const QString f = q(b.fundstelleGeteilt);
        if (b.zweck == Stichrundenzweck::PlatzEins) {
            QString x = (b.imErgebnis.von > 1 ? QStringLiteral("Dance-off for place %1 (skating): ").arg(b.imErgebnis.von) + QStringLiteral("%1.")
                                        : QStringLiteral("Dance-off for 1st place (skating): %1.")).arg(reihe.join(QStringLiteral(", ")));
            if (b.platzEinsGeteilt)
                x += QStringLiteral(" Still equal after the dance-off: the place remains shared (assumption as %1).").arg(f);
            return x;
        }
        QString x = QStringLiteral("Dance-off for championship qualification (skating): rank %1. Qualified: %2")
                        .arg(reihe.join(QStringLiteral(", ")),
                             b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
        if (!b.weiterGeteilt.empty())
            x += QStringLiteral("; still shared (%1): %2").arg(f, nummern(b.weiterGeteilt));
        x += QStringLiteral(". The shared place %1 remains in the result; the dance-off only decides the qualification "
                            "(%2 and the following clause).")
                 .arg(platz(b.imErgebnis), f);
        return x;
    }

    // --- Formatierung ---------------------------------------------------------
    QString datum(const std::string &iso) const
    {
        const QDate d = QDate::fromString(q(iso), Qt::ISODate);
        if (!d.isValid())
            return q(iso);
        return en_ ? QLocale(QLocale::English).toString(d, QStringLiteral("d MMM yyyy"))
                   : d.toString(QStringLiteral("dd.MM.yyyy"));
    }
    QString zahl(double x) const
    {
        if (x == std::floor(x))
            return QString::number(static_cast<long long>(x));
        QString s = QString::number(x, 'f', 1);
        return en_ ? s : s.replace(u'.', u',');
    }
    static QString tanzKuerzel(const std::string &tanz)
    {
        const std::string kurz = tanzkuerzel(tanz);
        return kurz.empty() ? q(tanz).left(2).toUpper() : q(kurz);
    }
    QString turnierName(const Turnier &t) const
    {
        if (!t.titel.empty())
            return q(t.titel);
        QStringList teile;
        for (const auto &s : {t.startgruppe, t.startklasse, t.turnierart})
            if (!s.empty())
                teile << q(s);
        if (!t.turnierform.empty())
            teile << QStringLiteral("(%1)").arg(q(t.turnierform));
        return teile.isEmpty() ? T("Turnier %1", "Competition %1").arg(t.id) : teile.join(u' ');
    }
    // Name nach der Lage im Turnier: erste Kreuzrunde = Vorrunde, jede weitere Zwischenrunde.
    QString rundenName(const Turnier &t, int index) const
    {
        if (index < 0 || index >= static_cast<int>(t.runden.size()))
            return {};
        if (istPlatzierungsrunde(t.runden[static_cast<std::size_t>(index)]))
            return T("Endrunde", "Final");
        if (index == 0)
            return T("Vorrunde", "First round");
        if (const std::string w = tz::rundenName(t, index); w == "Halbfinale" || w == "Viertelfinale") // WDSF
            return q(en_ ? englischerRundenname(w) : w);
        int nr = 0;
        for (int i = 1; i <= index; ++i)
            nr += istAuswahlrunde(t.runden[static_cast<std::size_t>(i)]) ? 1 : 0;
        return T("%1. Zwischenrunde", "Intermediate round %1").arg(nr);
    }
    QString paarName(const Turnier &t, int nr) const
    {
        const Starter *s = starterMitNummer(v_, t, nr);
        if (s && istEquality(*s)) // Equality-Paar (TSO 2027 Anhang 8), Legende unter der Seitennavigation
            return q(anzeigename(*s)) + QStringLiteral(" (%1)").arg(QLatin1String(kEqualityKennzeichen));
        return s ? q(anzeigename(*s)) : QString();
    }
    // Legende zum Equality-Kennzeichen; leer ohne Equality-Paar (Einzel bytegleich).
    QString equalityHinweis(const Turnier &t) const
    {
        if (!equalityImTurnierGemeldet(v_, t))
            return {};
        QString f = q(equalityFundstelle(v_, t));
        if (en_)
            f.replace(QStringLiteral("Anhang"), QStringLiteral("Annex"));
        return QStringLiteral("<p class=\"hinweis\">%1</p>\n")
            .arg(h(T("%1: Equality-Paar, ohne Aufstiegswertung (Pilot DVET, %2)",
                     "%1: equality couple, no promotion points or placings (DVET pilot, %2)")
                       .arg(QLatin1String(kEqualityKennzeichen), f)));
    }
    QString vereinVon(const Turnier &t, int nr) const
    {
        const Starter *s = starterMitNummer(v_, t, nr);
        return s ? q(s->verein.name) : QString();
    }
    QString paarKopf() const { return o_.vereine ? T("Paar / Verein", "Couple / Club") : T("Paar", "Couple"); }
    // Paar mit Verein in der zweiten Zeile: schmaler als zwei Spalten (Handy).
    QString paarZelle(const Turnier &t, int nr) const
    {
        QString s = h(paarName(t, nr));
        const QString verein = o_.vereine ? vereinVon(t, nr) : QString();
        if (!verein.isEmpty())
            s += QStringLiteral("<br><span class=\"verein\">%1</span>").arg(h(verein));
        return QStringLiteral("<td class=\"paar\">%1</td>").arg(s);
    }
    QStringList wrKennungen(const Turnier &t, const Runde &r, int anzahl, QStringList *namen = nullptr) const
    {
        const auto &ids = effektiveWertungsrichter(t, r);
        QStringList k;
        for (int i = 0; i < anzahl; ++i) {
            const Wertungsrichter *w = i < static_cast<int>(ids.size()) ? findeWertungsrichter(v_, ids[static_cast<std::size_t>(i)]) : nullptr;
            k << (w && !w->kennung.empty() ? q(w->kennung) : q(wrKennung(i)));
            if (namen)
                *namen << (w ? q(w->name) : QString());
        }
        return k;
    }

    // --- Dateinamen -----------------------------------------------------------
    static QString startlisteDatei(const Turnier &t) { return QStringLiteral("turnier-%1-startliste.html").arg(t.id); }
    static QString rundeDatei(const Turnier &t, int i) { return QStringLiteral("turnier-%1-runde-%2.html").arg(t.id).arg(i + 1); }
    static QString endrundeDatei(const Turnier &t) { return QStringLiteral("turnier-%1-endrunde.html").arg(t.id); }

    // --- Lage des Turniers ----------------------------------------------------
    struct Lage {
        Turnierzustand zustand = Turnierzustand::NichtBegonnen;
        bool ergebnisFertig = false; // letzte Runde ist eine auswertbare Endrunde (und nicht zurückgehalten)
        bool zurueckgehalten = false; // Endergebnis da, erscheint aber erst nach „Turnier abschließen“
        // Option „erst mit Turnier abschließen“ und noch nicht abgeschlossen: aus keiner
        // Endrunde (auch Kleines Finale) erscheint ein Ergebnis oder Vermerk.
        bool haelt = false;
        int standVor = -1;           // Zwischenstand gilt nach der Runde davor (sonst wie `laufend`)
        int laufend = -1;            // Index der noch nicht entschiedenen letzten Runde
        bool seite = false;          // bekommt eine eigene Seite
        bool sichtbar = true;        // steht auf der Übersicht
        int phase = 0;               // 0 vor Start, 1 nach Start, 2 nach Ende (HtmlPhasen)
    };
    Lage lage(const Turnier &t) const
    {
        // Kombiniertes Turnier (TSO F I 6.1): das Partnerturnier hat keine eigenen
        // Runden, sein Stand ist der des führenden Turniers.
        if (const Turnier *f = fuehrendesTurnier(v_, t)) {
            Lage l = lage(*f);
            l.laufend = -1;
            l.standVor = -1;
            return l;
        }
        Lage l;
        l.zustand = turnierstand(t).zustand;
        // „Nicht durchgeführte Turniere als ausgefallen kennzeichnen“: ohne
        // jede Runde und nicht begonnen → fällt aus (am Ende der Veranstaltung).
        if (o_.nichtDurchgefuehrteAlsAusgefallen && t.runden.empty() && l.zustand == Turnierzustand::NichtBegonnen)
            l.zustand = Turnierzustand::Ausgefallen;
        // Mit „Turnier beginnen“ läuft der Check-in, getanzt wird noch nicht: für die
        // Webseiten beginnt das Turnier mit der ersten Runde (Startliste bleibt stehen).
        if (l.zustand == Turnierzustand::Laeuft && t.runden.empty())
            l.zustand = Turnierzustand::NichtBegonnen;
        if (!t.runden.empty()) {
            l.ergebnisFertig = platzierungAusgewertet(t);
            l.haelt = o_.endergebnisErstNachAbschluss && l.zustand != Turnierzustand::Abgeschlossen;
            l.zurueckgehalten = l.ergebnisFertig && l.haelt;
            if (l.zurueckgehalten)
                l.ergebnisFertig = false;
            if (!l.ergebnisFertig)
                l.laufend = static_cast<int>(t.runden.size()) - 1;
            l.standVor = l.haelt ? std::min(l.laufend, ersteEndrunde(t)) : l.laufend;
        }
        l.phase = l.zustand == Turnierzustand::Abgeschlossen || l.ergebnisFertig ? 2
                  : t.runden.empty() && l.zustand == Turnierzustand::NichtBegonnen ? 0
                                                                                   : 1;
        l.sichtbar = !(l.zustand == Turnierzustand::Ausgefallen && o_.ausgefalleneNichtExportieren);
        l.seite = l.sichtbar
                  && (l.zustand == Turnierzustand::Ausgefallen || l.phase == 2 || o_.zwischenstaende);
        return l;
    }
    // Index der ersten Platzierungsrunde, sonst Zahl der Runden.
    static int ersteEndrunde(const Turnier &t)
    {
        return static_cast<int>(std::find_if(t.runden.begin(), t.runden.end(), istPlatzierungsrunde) - t.runden.begin());
    }
    static bool zeigt(const Lage &l, const std::array<bool, 3> &phasen) { return phasen[static_cast<std::size_t>(l.phase)]; }
    bool endrundentabelleZeigen(const Turnier &t, const Lage &l, const Runde &r) const
    {
        // AJS: keine Einzelwertungen veröffentlichen (Rules E.8.6.3, Annahme AJS-A6).
        return o_.wertungenJeWertungsrichter && !l.haelt && !istAjsRunde(r) && zeigt(l, o_.phasen.endrundentabelle)
               && werteRunde(t, r).auswertbar;
    }
    QString zustandsText(const Turnier &t, const Lage &l) const
    {
        switch (l.zustand) {
        case Turnierzustand::Ausgefallen: return T("fällt aus", "cancelled");
        case Turnierzustand::Abgeschlossen:
            if (l.laufend >= 0)
                return T(rundenName(t, l.laufend).endsWith(QStringLiteral("finale")) ? "abgeschlossen – Ergebnis des %1s liegt nicht vor"
                                                                                     : "abgeschlossen – Ergebnis der %1 liegt nicht vor",
                         "finished – no result for the %1")
                    .arg(rundenName(t, l.laufend));
            return T("abgeschlossen", "finished");
        case Turnierzustand::NichtBegonnen:
            if (t.runden.empty())
                return T("noch nicht begonnen", "not started yet");
            [[fallthrough]];
        case Turnierzustand::Laeuft: break;
        }
        if (l.ergebnisFertig)
            return T("läuft – Ergebnis der Endrunde liegt vor", "running – final result available");
        if (l.zurueckgehalten)
            return T("Endrunde getanzt – Ergebnis folgt nach dem Turnierende", "final danced – result follows after the end of the competition");
        if (l.standVor >= 1)
            return T("läuft – Zwischenstand nach %1", "running – standings after %1").arg(rundenName(t, l.standVor - 1));
        if (l.laufend >= 0)
            return T("läuft – %1", "running – %1").arg(rundenName(t, 0));
        return T("läuft", "running");
    }
    static QString zustandsKlasse(const Lage &l)
    {
        switch (l.zustand) {
        case Turnierzustand::Ausgefallen: return QStringLiteral("z-aus");
        case Turnierzustand::Abgeschlossen: return QStringLiteral("z-fertig");
        case Turnierzustand::Laeuft: return QStringLiteral("z-laeuft");
        case Turnierzustand::NichtBegonnen: break;
        }
        return l.laufend >= 0 ? QStringLiteral("z-laeuft") : QStringLiteral("z-offen");
    }

    // Zwischenstand bei laufender Runde `laufend`: wie gesamtergebnisImTurnier,
    // aber die laufende Runde zählt nur als Teilnehmerliste (alle gleichauf),
    // damit die Ausgeschiedenen früherer Runden die richtigen Plätze bekommen
    // (gesamtergebnisImTurnier lässt eine nicht auswertbare Endrunde weg und
    // würde ihre Paare nach den Kreuzen der Vorrunde platzieren). Die Plätze
    // der laufenden Runde selbst werden nicht gezeigt.
    // `haelt`: auch frühere Endrunden (Kleines Finale) zählen nur als Teilnehmerliste.
    static Gesamtergebnis zwischenergebnis(const Turnier &t, int laufend, bool haelt)
    {
        std::vector<Rundenteilnahme> runden;
        for (int i = 0; i <= laufend && i < static_cast<int>(t.runden.size()); ++i) {
            const Runde &r = t.runden[static_cast<std::size_t>(i)];
            Rundenteilnahme x;
            x.startnummern = r.startnummern;
            if (i == laufend || (haelt && istPlatzierungsrunde(r))) {
                x.kreuze.assign(r.startnummern.size(), 0);
            } else if (istPlatzierungsrunde(r)) {
                // Plätze wie in der Endrundenanzeige (AJS: geteilter Platz als Mittelwert).
                const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
                if (!e.auswertbar)
                    break;
                x.endrunde = true;
                for (const Endplatz &p : e.ergebnis.plaetze)
                    x.endplaetze.push_back(p.platz);
            } else {
                // Auswahlrunde: Rangschlüssel aus dem Baustein der Runde (kern/verfahren.h),
                // Kreuzsumme bzw. AJS-Gesamtpunkte statt Kreuze (Annahme AJS-A9).
                const Rundenergebnis e = werteRunde(t, r);
                if (!e.auswertbar)
                    break;
                x.richtung = e.richtung;
                for (const Rundenergebniszeile &z : e.starter) // Rückzug/DQ hinten wie im Gesamtergebnis
                    x.rangschluessel.push_back(z.letzter ? hintersterSchluessel(e.richtung) : z.rangschluessel);
            }
            uebernehmePhase(x, t, i); // Platzbereich paralleler Platzierungsphasen (Schritt 3)
            runden.push_back(x);
        }
        std::vector<int> dq = disqualifizierte(t);
        if (haelt) { // Disqualifikation in der Endrunde verriete die Reihenfolge der Zeilen
            Turnier vorher = t;
            vorher.runden.resize(static_cast<std::size_t>(ersteEndrunde(t)));
            dq = disqualifizierte(vorher);
        }
        return setzeGesamtergebnis(runden, dq, annahmen().endrundeDisqualifiziertBleibtLetzter);
    }

    // Vermerke je Startnummer, neutral (ohne Begründung, Verletzung als Aufgabe).
    std::map<int, QStringList> vermerke(const Turnier &t, bool haelt) const
    {
        std::map<int, QStringList> m;
        for (const Ausfall &a : alleAusfaelle(t)) {
            if (haelt && a.runde >= 0 && a.runde < static_cast<int>(t.runden.size())
                && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(a.runde)]))
                continue;
            QString s;
            switch (a.art) {
            case Ausfallart::NichtAngetreten: s = T("nicht angetreten", "did not start"); break;
            case Ausfallart::Aufgabe:
            case Ausfallart::Verletzung: s = T("Aufgabe", "withdrew"); break;
            case Ausfallart::Disqualifikation: s = T("disqualifiziert", "disqualified"); break;
            }
            if (a.abTanz > 0 && a.art != Ausfallart::Disqualifikation && a.runde < static_cast<int>(t.runden.size())) {
                const auto &taenze = effektiveTaenze(t, t.runden[static_cast<std::size_t>(a.runde)]);
                if (a.abTanz < static_cast<int>(taenze.size()))
                    s += u' ' + T("ab %1", "from %1").arg(q(taenze[static_cast<std::size_t>(a.abTanz)]));
            }
            s += QStringLiteral(" (%1)").arg(rundenName(t, a.runde));
            m[a.startnummer] << s;
        }
        // TSO 2027 F I 7.2.4: nur erfasste und weiterhin zulässige Beschlüsse
        // (wie in der ESV-Datei; erfasst wird erst nach dem Endrundenergebnis).
        bool beschluss = false;
        for (const Meldung &me : t.meldungen)
            beschluss |= me.beschluss.erfasst;
        if (beschluss && !haelt) { // gibt es nur für vordere Plätze
            const Regelwerk &regeln = regelnDesTurniers(v_, t);
            const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
            for (const Meldung &me : t.meldungen)
                if (me.status != Meldestatus::Abgemeldet
                    && beschlussWirksam(t, regeln, g, me.startnummer, startnummernOhneAufstieg(v_, t)))
                    m[me.startnummer] << T("Aufstieg durch Beschluss", "Promoted by decision");
        }
        return m;
    }

    // --- Bausteine ------------------------------------------------------------
    QString seite(const QString &titel, const QString &brot, const QString &inhalt) const;
    QString tabelle(const QString &beschriftung, const QString &kopf, const QString &rumpf,
                    const QString &klasse = QString()) const
    {
        // Breite Tabellen scrollen waagerecht; der Rahmen ist fokussierbar,
        // damit er auch per Tastatur scrollt.
        return QStringLiteral("<div class=\"rahmen\" role=\"region\" tabindex=\"0\" aria-label=\"%1\">\n"
                              "<table class=\"liste%4\">\n<caption>%1</caption>\n<thead>\n%2</thead>\n<tbody>\n%3</tbody>\n"
                              "</table>\n</div>\n")
            .arg(h(beschriftung), kopf, rumpf, klasse.isEmpty() ? QString() : u' ' + klasse);
    }
    static QString th(const QString &text, const QString &klasse = QString())
    {
        return QStringLiteral("<th scope=\"col\"%2>%1</th>").arg(text, klasse.isEmpty() ? QString() : QStringLiteral(" class=\"%1\"").arg(klasse));
    }
    static QString td(const QString &textHtml, const QString &klasse = QString())
    {
        return QStringLiteral("<td%2>%1</td>").arg(textHtml, klasse.isEmpty() ? QString() : QStringLiteral(" class=\"%1\"").arg(klasse));
    }
    QString brot(const Turnier *t, const QString &aktuell) const
    {
        QString s = QStringLiteral("<nav class=\"brot\" aria-label=\"%1\"><a href=\"index.html\">%2</a>")
                        .arg(T("Navigation", "Navigation"), T("Übersicht", "Overview"));
        if (t)
            s += QStringLiteral(" › <a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), h(turnierName(*t)));
        if (!aktuell.isEmpty())
            s += QStringLiteral(" › <span aria-current=\"page\">%1</span>").arg(h(aktuell));
        return s + QStringLiteral("</nav>\n");
    }
    QString unterseitenNav(const Turnier &t, const Lage &l, const QString &aktuell) const;

    // --- Seiten ---------------------------------------------------------------
    QString startseite(const std::map<int, Lage> &lagen) const;
    QString zeitplanseite() const;
    QString turnierseite(const Turnier &t, const Lage &l) const;
    QString startlistenseite(const Turnier &t, const Lage &l) const;
    QString kreuzrundenseite(const Turnier &t, const Lage &l, int ri) const;
    QString endrundenseite(const Turnier &t, const Lage &l, int ri) const;
    QString offizielle(const Turnier &t) const;
    QString kopfangaben(const Turnier &t, const Lage &l) const;
    QString stil() const;

    // --- Vorlage und Formate ----------------------------------------------------
    QString kopfTitel() const { return o_.titel.isEmpty() ? q(v_.titel) : o_.titel; }
    QString kopfUntertitel() const;
    QString veranstaltungsDatum() const;
    void bereiteVorlageVor(HtmlExportErgebnis &erg);
    QString setzePlatzhalter(const QString &roh, const QString &seitentitel) const;
    QString textSeite(const QString &html) const;
    // Legt eine erzeugte Seite in den gewählten Formaten ab (name: *.html).
    void legeAb(std::map<QString, QByteArray> &ziel, const QString &name, const QString &html) const;
};

QString Exporter::veranstaltungsDatum() const
{
    QString d = datum(v_.datumVon);
    if (!v_.datumBis.empty() && v_.datumBis != v_.datumVon)
        d += QStringLiteral(" – ") + datum(v_.datumBis);
    return d;
}

QString Exporter::kopfUntertitel() const
{
    if (!o_.untertitel.isEmpty())
        return o_.untertitel;
    QStringList teile;
    if (const QString d = veranstaltungsDatum(); !d.isEmpty())
        teile << d;
    if (!v_.turnierstaette.ort.empty())
        teile << q(v_.turnierstaette.ort);
    return teile.join(QStringLiteral(" · "));
}

// Ein Durchgang über den Text des Nutzers: Platzhalter {{name}} werden durch
// maskierte Werte ersetzt, alles andere bleibt roh. Kein Verketten von
// arg()/replace(), damit Daten (z. B. „%1“ oder „{{titel}}“ in einem Namen)
// nie erneut ausgewertet werden.
QString Exporter::setzePlatzhalter(const QString &roh, const QString &seitentitel) const
{
    static const QRegularExpression platzhalter(QStringLiteral("\\{\\{\\s*([a-z]+)\\s*\\}\\}"));
    const std::map<QString, QString> werte = {
        {QStringLiteral("titel"), kopfTitel()},
        {QStringLiteral("untertitel"), kopfUntertitel()},
        {QStringLiteral("seitentitel"), seitentitel.isEmpty() ? kopfTitel() : seitentitel},
        {QStringLiteral("datum"), veranstaltungsDatum()},
        {QStringLiteral("ort"), q(v_.turnierstaette.ort)},
        {QStringLiteral("veranstalter"), q(v_.veranstalter.name)},
        {QStringLiteral("ausrichter"), q(v_.ausrichter.name)},
        {QStringLiteral("stand"), stand_},
        {QStringLiteral("sprache"), en_ ? QStringLiteral("en") : QStringLiteral("de")},
        {QStringLiteral("startseite"), QStringLiteral("index.html")},
    };
    QString aus;
    qsizetype pos = 0;
    auto it = platzhalter.globalMatch(roh);
    while (it.hasNext()) {
        const auto m = it.next();
        aus += roh.mid(pos, m.capturedStart() - pos);
        const auto w = werte.find(m.captured(1));
        aus += w != werte.end() ? h(w->second) : m.captured(0); // unbekannt: unverändert
        pos = m.capturedEnd();
    }
    return aus + roh.mid(pos);
}

void Exporter::bereiteVorlageVor(HtmlExportErgebnis &erg)
{
    const HtmlVorlage &vl = o_.vorlage;
    if (!html_ || vl.leer())
        return;
    constexpr qint64 kMaxText = 512 * 1024, kMaxBild = 5 * 1024 * 1024;
    const QDir ordner(vl.ordner);
    if (!vl.ordner.isEmpty() && !ordner.exists())
        erg.hinweise << QStringLiteral("Vorlagenordner „%1“ nicht gefunden; Vorlage aus dem Ordner nicht übernommen.").arg(vl.ordner);
    auto lies = [&](const QString &pfad, bool pflicht) -> QString {
        QFile f(pfad);
        if (!f.exists()) {
            if (pflicht)
                erg.hinweise << QStringLiteral("Vorlage: Datei „%1“ nicht gefunden.").arg(QFileInfo(pfad).fileName());
            return {};
        }
        if (f.size() > kMaxText || !f.open(QIODevice::ReadOnly)) {
            erg.hinweise << QStringLiteral("Vorlage: Datei „%1“ nicht lesbar oder zu groß.").arg(QFileInfo(pfad).fileName());
            return {};
        }
        return QString::fromUtf8(f.readAll());
    };
    const bool mitOrdner = !vl.ordner.isEmpty() && ordner.exists();
    vorlageKopf_ = !vl.kopfHtml.trimmed().isEmpty() ? vl.kopfHtml
                   : mitOrdner                     ? lies(ordner.filePath(QStringLiteral("kopf.html")), false)
                                                   : QString();
    vorlageFuss_ = !vl.fussHtml.trimmed().isEmpty() ? vl.fussHtml
                   : mitOrdner                     ? lies(ordner.filePath(QStringLiteral("fuss.html")), false)
                                                   : QString();
    const QString css = !vl.cssDatei.isEmpty() ? lies(vl.cssDatei, true)
                        : mitOrdner            ? lies(ordner.filePath(QStringLiteral("stil.css")), false)
                                               : QString();
    if (!css.trimmed().isEmpty()) {
        dateien_[kEigenerStil] = css.toUtf8();
        eigenesCss_ = true;
    }
    if (vl.stilErsetzen) {
        if (eigenesCss_)
            standardStil_ = false;
        else
            erg.hinweise << QStringLiteral("Vorlage: kein eigenes CSS gefunden, der Standardstil bleibt eingebunden.");
    }
    if (mitOrdner) {
        static const QRegularExpression name(QStringLiteral("^[A-Za-z0-9._-]+$"));
        for (const QFileInfo &fi : ordner.entryInfoList(QDir::Files, QDir::Name)) {
            if (!kBildEndungen.contains(fi.suffix().toLower()))
                continue;
            if (!name.match(fi.fileName()).hasMatch()) {
                erg.hinweise << QStringLiteral("Vorlage: Bild „%1“ nicht übernommen (nur Buchstaben, Ziffern, Punkt, Binde- und Unterstrich im Namen).")
                                    .arg(fi.fileName());
                continue;
            }
            QFile f(fi.filePath());
            if (fi.size() > kMaxBild || !f.open(QIODevice::ReadOnly)) {
                erg.hinweise << QStringLiteral("Vorlage: Bild „%1“ nicht lesbar oder zu groß.").arg(fi.fileName());
                continue;
            }
            dateien_[QStringLiteral("vorlage-") + fi.fileName()] = f.readAll();
        }
    }
    static const QRegularExpression platzhalter(QStringLiteral("\\{\\{\\s*([a-z]+)\\s*\\}\\}"));
    QStringList bekannt;
    for (const auto &p : htmlVorlagenPlatzhalter())
        bekannt << p.first;
    QStringList unbekannt;
    for (const QString &roh : {vorlageKopf_, vorlageFuss_}) {
        auto it = platzhalter.globalMatch(roh);
        while (it.hasNext()) {
            const QString n = it.next().captured(1);
            if (!bekannt.contains(QStringLiteral("{{%1}}").arg(n)) && !unbekannt.contains(n))
                unbekannt << n;
        }
    }
    if (!unbekannt.isEmpty())
        erg.hinweise << QStringLiteral("Vorlage: unbekannte Platzhalter bleiben unverändert stehen: %1.")
                            .arg(unbekannt.join(QStringLiteral(", ")));
}

QString Exporter::textSeite(const QString &html) const
{
    const qsizetype a = html.indexOf(QStringLiteral("<main>"));
    const qsizetype e = html.indexOf(QStringLiteral("</main>"));
    const QString inhalt = a >= 0 && e > a ? html.mid(a + 6, e - a - 6) : html;
    QString s = kopfTitel() + u'\n';
    if (const QString u = kopfUntertitel(); !u.isEmpty())
        s += u + u'\n';
    QString rumpf = htmlZuText(inhalt);
    while (rumpf.startsWith(u'\n'))
        rumpf.remove(0, 1);
    s += u'\n' + rumpf + u'\n';
    s += u'\n' + T("Stand:", "As of:") + u' ' + stand_ + u'\n';
    return s;
}

void Exporter::legeAb(std::map<QString, QByteArray> &ziel, const QString &name, const QString &html) const
{
    if (html_)
        ziel[name] = html.toUtf8();
    if (text_) {
        QString txt = name;
        txt.chop(5); // ".html"
        // Mit Byte-Order-Mark: Browser und ältere Editoren erkennen UTF-8 auch,
        // wenn der Webserver keinen Zeichensatz mitschickt.
        ziel[txt + QStringLiteral(".txt")] = QByteArray("\xEF\xBB\xBF") + textSeite(html).toUtf8();
    }
}

QString Exporter::seite(const QString &titel, const QString &brotHtml, const QString &inhalt) const
{
    const QString kopfTitel = this->kopfTitel();
    const QString unter = kopfUntertitel();
    QString stile;
    if (standardStil_)
        stile += QStringLiteral("<link rel=\"stylesheet\" href=\"%1\">\n").arg(kStil);
    if (eigenesCss_)
        stile += QStringLiteral("<link rel=\"stylesheet\" href=\"%1\">\n").arg(kEigenerStil);
    QString s;
    s += QStringLiteral("<!DOCTYPE html>\n<html lang=\"%1\">\n<head>\n<meta charset=\"utf-8\">\n"
                        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
                        "<title>%2</title>\n%3</head>\n<body>\n")
             .arg(en_ ? QStringLiteral("en") : QStringLiteral("de"),
                  h(titel == kopfTitel || titel.isEmpty() ? kopfTitel : titel + QStringLiteral(" – ") + kopfTitel), stile);
    // Vorlage des Nutzers: roh, nur die Platzhalter werden (maskiert) ersetzt.
    if (!vorlageKopf_.isEmpty())
        s += QStringLiteral("<div class=\"vorlage-kopf\">\n") + setzePlatzhalter(vorlageKopf_, titel) + QStringLiteral("\n</div>\n");
    s += QStringLiteral("<header class=\"kopf\"><div class=\"kopf-innen\">");
    if (!logo_.isEmpty())
        s += QStringLiteral("<img class=\"logo\" src=\"%1\" alt=\"\">").arg(logo_);
    s += QStringLiteral("<div><p class=\"kopf-titel\"><a href=\"index.html\">%1</a></p>").arg(h(kopfTitel));
    if (!unter.isEmpty())
        s += QStringLiteral("<p class=\"kopf-unter\">%1</p>").arg(h(unter));
    s += QStringLiteral("</div></div></header>\n");
    s += brotHtml;
    s += QStringLiteral("<main>\n") + inhalt + QStringLiteral("</main>\n");
    if (!vorlageFuss_.isEmpty())
        s += QStringLiteral("<div class=\"vorlage-fuss\">\n") + setzePlatzhalter(vorlageFuss_, titel) + QStringLiteral("\n</div>\n");
    s += QStringLiteral("<footer class=\"fuss\">%1 %2</footer>\n</body>\n</html>\n").arg(T("Stand:", "As of:"), h(stand_));
    return s;
}

QString Exporter::unterseitenNav(const Turnier &t, const Lage &l, const QString &aktuell) const
{
    QStringList punkte;
    auto punkt = [&](const QString &datei, const QString &text) {
        punkte << (datei == aktuell ? QStringLiteral("<li><span aria-current=\"page\">%1</span></li>").arg(h(text))
                                    : QStringLiteral("<li><a href=\"%1\">%2</a></li>").arg(datei, h(text)));
    };
    punkt(htmlTurnierDatei(t), l.phase == 0 ? T("Übersicht", "Overview")
                               : l.laufend >= 0 && l.zustand != Turnierzustand::Abgeschlossen ? T("Zwischenstand", "Standings")
                                                                                              : T("Ergebnis", "Result"));
    if (!t.meldungen.empty() && zeigt(l, o_.phasen.startliste))
        punkt(startlisteDatei(t), T("Startliste", "Start list"));
    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        if (istAuswahlrunde(r)) {
            if (zeigt(l, o_.phasen.runden))
                punkt(rundeDatei(t, i), rundenName(t, i));
        } else if (endrundentabelleZeigen(t, l, r))
            punkt(endrundeDatei(t), T("Wertungstabelle Endrunde", "Final round marks"));
    }
    return QStringLiteral("<nav class=\"unterseiten\" aria-label=\"%1\"><ul>%2</ul></nav>\n")
               .arg(T("Seiten dieses Turniers", "Pages of this competition"), punkte.join(QString()))
           + equalityHinweis(t);
}

QString Exporter::kopfangaben(const Turnier &t, const Lage &l) const
{
    QString dl = QStringLiteral("<dl class=\"angaben\">\n");
    auto zeile = [&](const QString &k, const QString &wertHtml) {
        if (!wertHtml.isEmpty())
            dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(h(k), wertHtml);
    };
    QString wann = datum(t.datum);
    if (!t.uhrzeit.empty())
        wann += (wann.isEmpty() ? QString() : QStringLiteral(", ")) + q(t.uhrzeit);
    zeile(T("Datum", "Date"), h(wann));
    QStringList klasse;
    for (const auto &s : {t.startgruppe, t.startklasse, t.turnierart})
        if (!s.empty())
            klasse << q(s);
    zeile(T("Klasse", "Class"), h(klasse.join(u' ')));
    zeile(T("Turnierform", "Type"), h(t.turnierform));
    zeile(T("Regelwerk", "Rules"), h(regelwerkDesTurniers(v_, t).name)); // ADR 2026-12-19
    QStringList taenze;
    for (const auto &d : t.taenze)
        taenze << q(d);
    zeile(T("Tänze", "Dances"), h(taenze.join(QStringLiteral(", "))));
    int gemeldet = 0;
    for (const auto &m : t.meldungen)
        gemeldet += m.status != Meldestatus::Abgemeldet ? 1 : 0;
    QString paare = gemeldet ? QString::number(gemeldet) : QString();
    if (!t.runden.empty())
        paare = T("%1 gemeldet, %2 gestartet", "%1 entered, %2 started").arg(gemeldet).arg(t.runden.front().startnummern.size());
    zeile(T("Paare", "Couples"), h(paare));
    zeile(T("Stand", "Status"), QStringLiteral("<span class=\"zustand %1\">%2</span>").arg(zustandsKlasse(l), h(zustandsText(t, l))));
    return dl + QStringLiteral("</dl>\n");
}

QString Exporter::offizielle(const Turnier &t) const
{
    QString s;
    QString rumpf;
    auto rolle = [&](const QString &titel, int id) {
        const Funktionaer *f = findeFunktionaer(v_, id);
        if (!f)
            return;
        rumpf += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                     .arg(h(titel), td(h(f->name)), o_.vereine ? td(h(f->verein.name)) : QString());
    };
    rolle(T("Turnierleiter", "Tournament Director"), t.rollen.turnierleiterId);
    for (int id : t.rollen.beisitzerIds)
        rolle(T("Beisitzer", "Assessor"), id);
    rolle(T("Protokoll", "Scrutineer"), t.rollen.protokollId);
    rolle(T("Chairperson", "Chairperson"), t.rollen.chairmanId); // TSO D 6
    if (!rumpf.isEmpty())
        s += tabelle(T("Turnierleitung", "Officials"),
                     QStringLiteral("<tr>%1%2%3</tr>\n").arg(th(T("Aufgabe", "Role")), th(T("Name", "Name")),
                                                          o_.vereine ? th(T("Verein", "Club")) : QString()),
                     rumpf);
    QString wr;
    for (std::size_t i = 0; i < t.wertungsrichterIds.size(); ++i) {
        const Wertungsrichter *w = findeWertungsrichter(v_, t.wertungsrichterIds[i]);
        if (!w)
            continue;
        wr += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                  .arg(h(w->kennung.empty() ? wrKennung(static_cast<int>(i)) : w->kennung), td(h(w->name)),
                       o_.vereine ? td(h(w->verein.name)) : QString());
    }
    // Ersetzte und ausgefallene: ihre Kennung steht noch in den Tabellen der früheren Runden.
    for (int id : ehemaligeWertungsrichter(t))
        if (const Wertungsrichter *w = findeWertungsrichter(v_, id))
            wr += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                      .arg(h(w->kennung), td(T("%1 (ausgefallen)", "%1 (withdrawn)").arg(h(w->name))),
                           o_.vereine ? td(h(w->verein.name)) : QString());
    if (!wr.isEmpty())
        s += tabelle(T("Wertungsrichter", "Adjudicators"),
                     QStringLiteral("<tr>%1%2%3</tr>\n").arg(th(T("Kennung", "Code")), th(T("Name", "Name")),
                                                          o_.vereine ? th(T("Verein", "Club")) : QString()),
                     wr);
    if (s.isEmpty())
        return {};
    return QStringLiteral("<section aria-labelledby=\"offizielle\">\n<h2 id=\"offizielle\">%1</h2>\n").arg(T("Offizielle", "Officials"))
           + s + QStringLiteral("</section>\n");
}

QString Exporter::startseite(const std::map<int, Lage> &lagen) const
{
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(h(o_.titel.isEmpty() ? q(v_.titel) : o_.titel));
    QString dl;
    auto zeile = [&](const QString &k, const QString &w) {
        if (!w.trimmed().isEmpty())
            dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(h(k), h(w));
    };
    QStringList ort;
    for (const auto &x : {v_.turnierstaette.name, v_.turnierstaette.anschrift})
        if (!x.empty())
            ort << q(x);
    if (!v_.turnierstaette.plz.empty() || !v_.turnierstaette.ort.empty())
        ort << (q(v_.turnierstaette.plz) + u' ' + q(v_.turnierstaette.ort)).trimmed();
    zeile(T("Turnierstätte", "Venue"), ort.join(QStringLiteral(", ")));
    zeile(T("Veranstalter", "Organiser"), q(v_.veranstalter.name));
    zeile(T("Ausrichter", "Host"), q(v_.ausrichter.name));
    if (!dl.isEmpty())
        s += QStringLiteral("<dl class=\"angaben\">\n") + dl + QStringLiteral("</dl>\n");

    if (!programmtage(v_).empty())
        s += QStringLiteral("<p><a href=\"%1\">%2</a></p>\n").arg(kZeitplan, T("Zeitplan", "Schedule"));
    if (v_.turniere.empty())
        s += QStringLiteral("<p class=\"leer\">%1</p>\n").arg(T("Noch keine Turniere angelegt.", "No competitions yet."));
    for (const auto &[tag, indizes] : turniereNachTagen(v_)) {
        s += QStringLiteral("<section>\n<h2>%1</h2>\n<ul class=\"turniere\">\n")
                 .arg(h(tag.empty() ? T("Ohne Datum", "No date") : datum(tag)));
        for (int i : indizes) {
            if (!lagen.at(i).sichtbar)
                continue;
            const Turnier &t = v_.turniere[static_cast<std::size_t>(i)];
            const Lage &l = lagen.at(i);
            const QString innen = QStringLiteral("<span class=\"zeit\">%1</span> <span class=\"name\">%2</span> "
                                                 "<span class=\"zustand %3\">%4</span>")
                                      .arg(h(t.uhrzeit), h(turnierName(t)), zustandsKlasse(l), h(zustandsText(t, l)));
            s += mitSeite_.count(t.id) ? QStringLiteral("<li><a href=\"%1\">%2</a></li>\n").arg(htmlTurnierDatei(t), innen)
                         : QStringLiteral("<li><span class=\"ohne-seite\">%1</span></li>\n").arg(innen);
        }
        s += QStringLiteral("</ul>\n</section>\n");
    }
    return seite(QString(), QString(), s);
}

QString Exporter::turnierseite(const Turnier &t, const Lage &l) const
{
    const QString name = turnierName(t);
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(h(name));
    s += kopfangaben(t, l);
    if (l.zustand == Turnierzustand::Ausgefallen) {
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(T("Dieses Turnier fällt aus.", "This competition has been cancelled."));
        return seite(name, brot(nullptr, name), s);
    }
    s += unterseitenNav(t, l, htmlTurnierDatei(t));

    // Kombiniertes Turnier (TSO F I 6.1/6.2, 7.1.10): Teillisten je
    // Ursprungsturnier aus dem gemeinsamen Ergebnis, erst mit dem Endergebnis.
    auto teilTabellen = [&](const Turnier &fuehrend, int nurTurnier) {
        QString x = QStringLiteral("<section aria-labelledby=\"teilergebnis\">\n<h2 id=\"teilergebnis\">%1</h2>\n")
                        .arg(T("Teilergebnisse (kombiniertes Turnier)", "Partial results (combined competition)"));
        for (const Teilergebnis &te : teilergebnisse(v_, fuehrend)) {
            if (nurTurnier && te.turnierId != nurTurnier)
                continue;
            const QString kopf = QStringLiteral("<tr>%1%2%3%4</tr>\n")
                                     .arg(th(T("Platz", "Rank"), QStringLiteral("f1")), th(T("Gesamt", "Overall"), QStringLiteral("zahl")),
                                          th(T("Nr.", "No."), QStringLiteral("f2 zahl")), th(paarKopf(), QStringLiteral("paar")));
            QString rumpf;
            for (const Teilzeile &z : te.zeilen)
                rumpf += QStringLiteral("<tr id=\"t%1-teil-%2\">%3%4<th scope=\"row\" class=\"f2 zahl\">%2</th>%5</tr>\n")
                             .arg(te.turnierId)
                             .arg(z.startnummer)
                             .arg(td(h(z.turnier.ohnePlatz() ? QStringLiteral("–") : q(platzText(z.turnier))), QStringLiteral("f1")),
                                  td(h(z.gesamt.ohnePlatz() ? QStringLiteral("–") : q(platzText(z.gesamt))), QStringLiteral("zahl")),
                                  paarZelle(fuehrend, z.startnummer));
            QString teilName;
            for (const Turnier &u : v_.turniere)
                if (u.id == te.turnierId)
                    teilName = turnierName(u);
            x += tabelle(T("Teilergebnis %1", "Partial result %1").arg(h(teilName)), kopf, rumpf);
            x += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(h((te.lautGesamt ? T("Plätze laut Gesamtergebnis (%1).", "Places as in the overall result (%1).")
                                           : T("Plätze nach der Platzierung in der eigenen Startgruppe bzw. Startklasse, neu "
                                               "durchnummeriert; geteilte Plätze bleiben geteilt (%1).",
                                               "Places by ranking within the own age group or class, renumbered; shared "
                                               "places stay shared (%1)."))
                                .arg(q(te.fundstelle))));
        }
        return x + QStringLiteral("</section>\n");
    };
    if (const Turnier *f = fuehrendesTurnier(v_, t)) {
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(h(T("Kombiniertes Turnier: gemeinsam getanzt in „%1“, Plätze getrennt je Ursprungsturnier.",
                          "Combined competition: danced together in “%1”, places determined separately for each original "
                          "competition.")
                            .arg(turnierName(*f))));
        if (zeigt(l, o_.phasen.ergebnis) && l.ergebnisFertig)
            s += teilTabellen(*f, t.id);
        if (zeigt(l, o_.phasen.deckblatt))
            s += offizielle(t);
        return seite(name, brot(nullptr, name), s);
    }

    const auto vm = vermerke(t, l.haelt);
    auto vermerkVon = [&](int nr) {
        const auto it = vm.find(nr);
        return it == vm.end() ? QString() : it->second.join(QStringLiteral("; "));
    };

    // Rangliste über alle Runden. Bei laufendem Turnier stehen die Paare der
    // noch nicht entschiedenen Runde ohne Platz („noch im Turnier“); Plätze
    // gibt es nur für Paare, die in einer entschiedenen Runde ausgeschieden sind.
    // Als abgeschlossen markiert, aber die letzte Runde ist nicht auswertbar
    // (z. B. Import): nichts „läuft“, die Paare dieser Runde stehen ohne Platz.
    const bool beendet = l.zustand == Turnierzustand::Abgeschlossen;
    const bool zwischenstand = !l.ergebnisFertig;
    const bool ergebnisZeigen = zeigt(l, o_.phasen.ergebnis);
    if (!ergebnisZeigen) {
        if (l.phase == 0 && !t.meldungen.empty() && zeigt(l, o_.phasen.startliste))
            s += QStringLiteral("<p class=\"hinweis\">%1 <a href=\"%2\">%3</a></p>\n")
                     .arg(T("Das Turnier hat noch nicht begonnen.", "The competition has not started yet."), startlisteDatei(t),
                          T("Zur Startliste", "Go to the start list"));
    } else if (!t.runden.empty() && (l.ergebnisFertig || l.standVor >= 1)) {
        const Gesamtergebnis g = zwischenstand ? zwischenergebnis(t, l.laufend, l.haelt)
                                               : gesamtergebnisImTurnier(t, regelnDesTurniers(v_, t));
        std::vector<int> imTurnier;
        for (int ri = std::max(0, l.haelt ? l.standVor : l.laufend); zwischenstand && ri <= l.laufend; ++ri) {
            const auto &nr = t.runden[static_cast<std::size_t>(ri)].startnummern;
            imTurnier.insert(imTurnier.end(), nr.begin(), nr.end());
        }
        // C 16.2.2 (TSO 2027): Zahl der geschlagenen Teilnehmenden je Paar.
        QString kopf = QStringLiteral("<tr>%1%2%3%4%5%6%7</tr>\n")
                           .arg(th(T("Platz", "Rank"), QStringLiteral("f1")), th(T("Nr.", "No."), QStringLiteral("f2 zahl")),
                                th(paarKopf(), QStringLiteral("paar")), QString(),
                                th(T("Erreicht", "Reached")),
                                th(QStringLiteral("<abbr title=\"%1\">%2</abbr>")
                                       .arg(T("Zahl der geschlagenen Teilnehmenden", "Number of competitors beaten"),
                                            T("Geschl.", "Beaten")),
                                   QStringLiteral("zahl")),
                                th(T("Vermerk", "Note")));
        QString rumpf;
        for (const Ergebniszeile &z : g.zeilen) {
            const bool noch = std::find(imTurnier.begin(), imTurnier.end(), z.startnummer) != imTurnier.end();
            const QString platz = noch || z.platz.ohnePlatz() ? QStringLiteral("–") : q(platzText(z.platz));
            const QString runde = !noch ? rundenName(t, z.letzteRunde)
                                  : beendet ? T("%1 ohne Ergebnis", "%1 without result").arg(rundenName(t, l.laufend))
                                  : l.zurueckgehalten ? T("Endrunde", "Final")
                                                      : T("noch im Turnier", "still competing");
            const QString geschlagen = noch || z.geschlagen < 0 ? QStringLiteral("–") : QString::number(z.geschlagen);
            rumpf += QStringLiteral("<tr id=\"t%1-nr-%2\">%3<th scope=\"row\" class=\"f2 zahl\">%2</th>%4%5%6%7%8</tr>\n")
                         .arg(t.id)
                         .arg(z.startnummer)
                         .arg(td(h(platz), QStringLiteral("f1")), paarZelle(t, z.startnummer),
                              QString(), td(h(runde)), td(geschlagen, QStringLiteral("zahl")),
                              td(h(vermerkVon(z.startnummer))));
        }
        s += QStringLiteral("<section aria-labelledby=\"rangliste\">\n<h2 id=\"rangliste\">%1</h2>\n")
                 .arg(!zwischenstand ? T("Ergebnis", "Result")
                      : beendet      ? T("Ergebnis (unvollständig)", "Result (incomplete)")
                                     : T("Zwischenstand nach %1", "Standings after %1").arg(h(rundenName(t, l.standVor - 1))));
        s += tabelle(T("Rangliste", "Ranking"), kopf, rumpf);
        if (zwischenstand)
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(beendet ? h(T(rundenName(t, l.laufend).endsWith(QStringLiteral("finale"))
                                            ? "Für das %1 liegt kein auswertbares Ergebnis vor; seine Paare stehen ohne Platz."
                                            : "Für die %1 liegt kein auswertbares Ergebnis vor; ihre Paare stehen ohne Platz.",
                                        "No valid result is available for the %1; its couples are listed without a rank.")
                                          .arg(rundenName(t, l.laufend)))
                     : l.zurueckgehalten
                         ? T("Paare ohne Platz haben die Endrunde getanzt; ihr Ergebnis folgt nach dem Turnierende.",
                             "Couples without a rank have danced the final; their result follows after the end of the competition.")
                                  : T("Vorläufig: Paare ohne Platz tanzen noch.", "Provisional: couples without a rank are still competing."));
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Gleich viele Kreuze ergeben denselben Platzbereich.", "Couples with equal marks share a range of places."));
        QStringList ohneKreuze;
        for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri)
            if (istAuswahlrunde(t.runden[static_cast<std::size_t>(ri)]) && ri + 1 < static_cast<int>(t.runden.size())
                && !kreuzeLiegenVor(t.runden[static_cast<std::size_t>(ri)]))
                ohneKreuze << rundenName(t, ri);
        if (!ohneKreuze.isEmpty())
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(h(T("Kreuze liegen nicht vor (%1): angegeben ist der gemeinsame Platzbereich der dort ausgeschiedenen Paare.",
                              "Marks are not available (%1): the shared range of places of the couples eliminated there is given.")
                                .arg(ohneKreuze.join(QStringLiteral(", ")))));
        s += QStringLiteral("</section>\n");
        if (!zwischenstand && t.kombination.gesetzt())
            s += teilTabellen(t, 0);
    } else if (l.laufend >= 0 && !l.zurueckgehalten) {
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(beendet ? h(T("Für die %1 liegt kein auswertbares Ergebnis vor.", "No valid result is available for the %1.").arg(rundenName(t, 0)))
                              : h(T("%1 läuft; ein Zwischenstand liegt noch nicht vor.", "%1 in progress; no standings yet.").arg(rundenName(t, 0))));
    } else if (t.runden.empty()) {
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(T("Das Turnier hat noch nicht begonnen.", "The competition has not started yet."));
    }

    // Endrunde mit Plätzen je Tanz.
    for (int ri = static_cast<int>(t.runden.size()) - 1; ergebnisZeigen && ri >= 0; --ri) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (!istPlatzierungsrunde(r))
            continue;
        s += QStringLiteral("<section aria-labelledby=\"endrunde\">\n<h2 id=\"endrunde\">%1</h2>\n").arg(T("Endrunde", "Final"));
        if (l.zurueckgehalten) {
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n</section>\n")
                     .arg(T("Das Ergebnis der Endrunde folgt nach dem Turnierende.", "The result of the final follows after the end of the competition."));
            break;
        }
        const Endrundenauswertung e = l.haelt ? Endrundenauswertung{} : werteEndrundeImTurnier(t, r); // haelt: „läuft“
        if (!e.auswertbar) {
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n</section>\n")
                     .arg(beendet ? T("Das Ergebnis der Endrunde liegt nicht vor.", "The result of the final is not available.")
                                  : T("Die Endrunde läuft; das Ergebnis liegt noch nicht vor.", "The final is in progress; no result yet."));
            break;
        }
        const auto &taenze = effektiveTaenze(t, r);
        QString kopf = QStringLiteral("<tr>%1%2%3").arg(th(T("Platz", "Rank"), QStringLiteral("f1")),
                                                     th(T("Nr.", "No."), QStringLiteral("f2 zahl")), th(paarKopf(), QStringLiteral("paar")));
        for (const auto &d : taenze)
            kopf += QStringLiteral("<th scope=\"col\" class=\"zahl\"><abbr title=\"%1\">%2</abbr></th>").arg(h(d), h(tanzKuerzel(d)));
        kopf += th(T("Summe", "Total"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regelnDesTurniers(v_, t));
        QString rumpf;
        for (const Ergebniszeile &z : g.zeilen) {
            if (z.letzteRunde != ri)
                continue;
            const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
            if (it == r.startnummern.end())
                continue;
            const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
            QString zeile = QStringLiteral("<tr id=\"t%1-er-%2\">").arg(t.id).arg(z.startnummer);
            zeile += td(h(z.platz.ohnePlatz() ? QStringLiteral("–") : q(platzText(z.platz))), QStringLiteral("f1"));
            zeile += QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(z.startnummer);
            zeile += paarZelle(t, z.startnummer);
            for (std::size_t d = 0; d < e.ergebnis.tanzplaetze.size(); ++d)
                zeile += td(h(zahl(e.ergebnis.tanzplaetze[d][i])), QStringLiteral("zahl"));
            zeile += td(h(zahl(e.ergebnis.plaetze[i].summe)), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
            rumpf += zeile;
        }
        s += tabelle(T("Plätze je Tanz", "Places per dance"), kopf, rumpf, QStringLiteral("eng"));
        QStringList legende;
        for (const auto &d : taenze)
            legende << tanzKuerzel(d) + QStringLiteral(" = ") + q(d);
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(h(legende.join(QStringLiteral(", "))));
        bool r10 = false, r11 = false, geteilt = false;
        for (const auto &p : e.ergebnis.plaetze) {
            r10 |= p.regel == 10;
            r11 |= p.regel == 11;
            geteilt |= p.geteilt;
        }
        if (r10 || r11)
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(T("Bei gleicher Summe nach Skating-Regel 10/11 entschieden (siehe Wertungstabelle).",
                            "Ties in the total decided by skating rules 10/11 (see marks)."));
        if (geteilt)
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(T("Geteilter Platz: auch Regel 11 trennt die Paare nicht.", "Shared place: rule 11 does not separate the couples."));
        // Stichrunden (kern/stichrunde.h): Ergebnis als Vermerk. Deutsch der Satz
        // des Kerns (unverändert), Englisch aus stichrundenBericht wie im Druck.
        for (const Stichrunde &st : t.stichrunden)
            if (const QString x = stichrundenVermerk(t, st); !x.isEmpty())
                s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(h(x));
        s += QStringLiteral("</section>\n");
        break;
    }

    if (zeigt(l, o_.phasen.deckblatt))
        s += offizielle(t);
    return seite(name, brot(nullptr, name), s);
}

QString Exporter::startlistenseite(const Turnier &t, const Lage &l) const
{
    const QString titel = T("Startliste", "Start list");
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t)), h(titel));
    s += unterseitenNav(t, l, startlisteDatei(t));
    std::vector<const Meldung *> ml;
    for (const auto &m : t.meldungen)
        ml.push_back(&m);
    std::stable_sort(ml.begin(), ml.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
    QString rumpf;
    int abgemeldet = 0;
    for (const Meldung *m : ml) {
        QString vermerk;
        if (m->status == Meldestatus::Abgemeldet) {
            vermerk = T("abgemeldet", "withdrawn");
            ++abgemeldet;
        } else if (m->anwesenheit == Anwesenheit::FehltEntschuldigt || m->anwesenheit == Anwesenheit::FehltUnentschuldigt) {
            vermerk = T("nicht anwesend", "absent");
        } else if (m->status == Meldestatus::Nachgemeldet) {
            vermerk = T("nachgemeldet", "late entry");
        }
        rumpf += QStringLiteral("<tr id=\"t%1-sl-%2\"><th scope=\"row\" class=\"f1 zahl\">%2</th>%3%4%5</tr>\n")
                     .arg(t.id)
                     .arg(m->startnummer)
                     .arg(paarZelle(t, m->startnummer), QString(),
                          td(h(vermerk)));
    }
    s += tabelle(titel,
                 QStringLiteral("<tr>%1%2%3%4</tr>\n").arg(th(T("Nr.", "No."), QStringLiteral("f1 zahl")), th(paarKopf(), QStringLiteral("paar")), QString(),
                                                        th(T("Vermerk", "Note"))),
                 rumpf);
    s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
             .arg(T("%1 Meldungen, davon %2 abgemeldet.", "%1 entries, %2 withdrawn.").arg(ml.size()).arg(abgemeldet));
    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s);
}

QString Exporter::kreuzrundenseite(const Turnier &t, const Lage &l, int ri) const
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const QString titel = rundenName(t, ri);
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t)), h(titel));
    s += unterseitenNav(t, l, rundeDatei(t, ri));

    const bool weiterBekannt = ri + 1 < static_cast<int>(t.runden.size());
    const std::vector<int> naechste = weiterBekannt ? t.runden[static_cast<std::size_t>(rundeDerGewaehlten(t, ri))].startnummern : std::vector<int>{};
    auto kommtWeiter = [&](int nr) { return std::find(naechste.begin(), naechste.end(), nr) != naechste.end(); };
    // Noch in der Eingabe (keine nächste Runde, Zettel fehlen): keine
    // Teilsummen veröffentlichen. Importierte Runden ohne erfasste Zettel
    // haben eine nächste Runde und gelten als fertig.
    const bool inEingabe = kreuzeLiegenVor(r) && !weiterBekannt && !kreuzrundeUnvollstaendig(t, r).empty();
    const bool kreuze = kreuzeLiegenVor(r) && !inEingabe;
    const std::vector<int> summen = kreuzsummenDerRunde(r);

    QString dl = QStringLiteral("<dl class=\"angaben\">\n");
    dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(T("Paare", "Couples")).arg(r.startnummern.size());
    if (r.zuQualifizieren > 0)
        dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n")
                  .arg(T("Kreuzvorgabe", "Marks required"), T("%1 je Wertungsrichter und Tanz", "%1 per adjudicator and dance").arg(r.zuQualifizieren));
    if (weiterBekannt) {
        const QString ziel = rundenName(t, rundeDerGewaehlten(t, ri));
        QString weiter = T("%1 Paare in %2", "%1 couples to the %2").arg(naechste.size())
                             .arg(en_ ? ziel : QString::fromStdString(rundeMitArtikel(ziel.toStdString())));
        if (kreuze) {
            int grenze = -1;
            for (std::size_t i = 0; i < r.startnummern.size() && i < summen.size(); ++i)
                if (kommtWeiter(r.startnummern[i]) && (grenze < 0 || summen[i] < grenze))
                    grenze = summen[i];
            if (grenze >= 0)
                weiter += T(" (ab %1 Kreuzen)", " (from %1 marks)").arg(grenze);
        }
        dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(T("Weiter", "Qualified"), h(weiter));
    } else {
        dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n")
                  .arg(T("Weiter", "Qualified"), T("steht noch nicht fest", "not decided yet"));
    }
    s += dl + QStringLiteral("</dl>\n");

    std::vector<std::size_t> ordnung(r.startnummern.size());
    for (std::size_t i = 0; i < ordnung.size(); ++i)
        ordnung[i] = i;
    auto summeVon = [&](std::size_t i) { return i < summen.size() ? summen[i] : 0; };
    std::stable_sort(ordnung.begin(), ordnung.end(), [&](std::size_t a, std::size_t b) {
        if (kreuze && summeVon(a) != summeVon(b))
            return summeVon(a) > summeVon(b);
        return r.startnummern[a] < r.startnummern[b];
    });

    const bool nurSummen = r.eingabeart == Eingabeart::Kreuzsumme;
    const auto ew = effektiveKreuze(r);
    const auto &taenze = effektiveTaenze(t, r);
    const bool jeTanz = kreuze && !nurSummen;

    QString kopf = QStringLiteral("<tr>%1%2").arg(th(T("Nr.", "No."), QStringLiteral("f1 zahl")), th(paarKopf(), QStringLiteral("paar")));
    if (jeTanz)
        for (const auto &d : taenze)
            kopf += QStringLiteral("<th scope=\"col\" class=\"zahl\"><abbr title=\"%1\">%2</abbr></th>").arg(h(d), h(tanzKuerzel(d)));
    if (kreuze)
        kopf += th(T("Summe", "Total"), QStringLiteral("zahl"));
    if (weiterBekannt)
        kopf += th(T("Weiter", "Qualified"));
    kopf += QStringLiteral("</tr>\n");
    QString rumpf;
    for (std::size_t i : ordnung) {
        const int nr = r.startnummern[i];
        QString z = QStringLiteral("<tr id=\"t%1-r%2-%3\"%4><th scope=\"row\" class=\"f1 zahl\">%3</th>")
                        .arg(t.id)
                        .arg(ri + 1)
                        .arg(nr)
                        .arg(weiterBekannt && kommtWeiter(nr) ? QStringLiteral(" class=\"weiter\"") : QString());
        z += paarZelle(t, nr);
        if (jeTanz)
            for (std::size_t d = 0; d < taenze.size(); ++d) {
                int k = 0;
                if (d < ew.size() && i < ew[d].size())
                    for (int x : ew[d][i])
                        k += x ? 1 : 0;
                z += td(QString::number(k), QStringLiteral("zahl"));
            }
        if (kreuze)
            z += td(QString::number(summeVon(i)), QStringLiteral("zahl"));
        if (weiterBekannt)
            z += kommtWeiter(nr) ? QStringLiteral("<td>%1</td>").arg(T("ja", "yes")) : td(QString());
        rumpf += z + QStringLiteral("</tr>\n");
    }
    s += QStringLiteral("<section aria-labelledby=\"kreuze\">\n<h2 id=\"kreuze\">%1</h2>\n")
             .arg(kreuze ? T("Kreuze", "Marks") : T("Teilnehmer", "Couples"));
    if (inEingabe)
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Die Runde läuft; die Kreuze erscheinen nach der Auswertung.", "Round in progress; marks will be shown once it is evaluated."));
    else if (!kreuze)
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(T("Die Wertungen dieser Runde liegen nicht vor.", "The marks of this round are not available."));
    s += tabelle(kreuze ? T("Kreuze je Paar", "Marks per couple") : T("Paare der Runde", "Couples of the round"), kopf, rumpf, QStringLiteral("eng"));
    if (kreuze && nurSummen)
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Erfasst wurde nur die Kreuzsumme je Paar; Einzelkreuze liegen nicht vor.",
                        "Only the total per couple was recorded; individual marks are not available."));
    if (!r.ausfaelle.empty())
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz.",
                        "Couples who dropped out receive no marks from the affected dance on."));
    s += QStringLiteral("</section>\n");

    // Einzelkreuze je Wertungsrichter.
    if (jeTanz && o_.wertungenJeWertungsrichter && !ew.empty()) {
        const int wr = ew[0].empty() ? 0 : static_cast<int>(ew[0][0].size());
        QStringList namen;
        const QStringList kennung = wrKennungen(t, r, wr, &namen);
        std::vector<std::size_t> nachNr(r.startnummern.size());
        for (std::size_t i = 0; i < nachNr.size(); ++i)
            nachNr[i] = i;
        std::sort(nachNr.begin(), nachNr.end(), [&](std::size_t a, std::size_t b) { return r.startnummern[a] < r.startnummern[b]; });
        s += QStringLiteral("<section aria-labelledby=\"einzel\">\n<h2 id=\"einzel\">%1</h2>\n")
                 .arg(T("Kreuze je Wertungsrichter", "Marks per adjudicator"));
        for (std::size_t d = 0; d < ew.size() && d < taenze.size(); ++d) {
            QString k = QStringLiteral("<tr>%1").arg(th(T("Nr.", "No."), QStringLiteral("f1 zahl")));
            for (int w = 0; w < wr; ++w)
                k += QStringLiteral("<th scope=\"col\" class=\"mitte\"><abbr title=\"%1\">%2</abbr></th>")
                         .arg(h(namen[w].isEmpty() ? kennung[w] : namen[w]), h(kennung[w]));
            k += th(T("Summe", "Total"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
            QString b;
            std::vector<int> jeWr(static_cast<std::size_t>(wr), 0);
            for (std::size_t i : nachNr) {
                QString z = QStringLiteral("<tr><th scope=\"row\" class=\"f1 zahl\">%1</th>").arg(r.startnummern[i]);
                int summe = 0;
                for (int w = 0; w < wr; ++w) {
                    const bool x = i < ew[d].size() && w < static_cast<int>(ew[d][i].size()) && ew[d][i][static_cast<std::size_t>(w)];
                    z += x ? QStringLiteral("<td class=\"mitte\">×</td>") : QStringLiteral("<td class=\"mitte\"></td>");
                    summe += x;
                    jeWr[static_cast<std::size_t>(w)] += x;
                }
                b += z + td(QString::number(summe), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
            }
            QString fuss = QStringLiteral("<tr class=\"summe\"><th scope=\"row\" class=\"f1\">Σ</th>");
            int gesamt = 0;
            for (int w = 0; w < wr; ++w) {
                fuss += td(QString::number(jeWr[static_cast<std::size_t>(w)]), QStringLiteral("mitte"));
                gesamt += jeWr[static_cast<std::size_t>(w)];
            }
            b += fuss + td(QString::number(gesamt), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
            s += tabelle(q(taenze[d]), k, b, QStringLiteral("eng"));
        }
        QStringList wrNamen;
        for (int w = 0; w < wr; ++w)
            wrNamen << (namen[w].isEmpty() ? kennung[w] : kennung[w] + u' ' + namen[w]);
        s += QStringLiteral("<p class=\"hinweis\">%1 %2</p>\n</section>\n").arg(T("Wertungsrichter:", "Adjudicators:"), h(wrNamen.join(QStringLiteral(", "))));
    }

    // Ausgeschiedene Paare dieser Runde.
    const auto aus = ausgeschiedenePaare(t, ri);
    if (!aus.empty()) {
        QString k = QStringLiteral("<tr>%1%2%3%4%5</tr>\n")
                        .arg(th(T("Platz", "Rank"), QStringLiteral("f1")), th(T("Nr.", "No."), QStringLiteral("f2 zahl")),
                             th(paarKopf(), QStringLiteral("paar")), QString(),
                             th(istAjsRunde(t.runden[static_cast<std::size_t>(ri)]) ? T("Punkte", "Points") : T("Kreuze", "Marks"),
                                QStringLiteral("zahl")));
        QString b;
        for (const auto &p : aus)
            b += QStringLiteral("<tr id=\"t%1-aus%2-%3\">%4<th scope=\"row\" class=\"f2 zahl\">%3</th>%5%6%7</tr>\n")
                     .arg(t.id)
                     .arg(ri + 1)
                     .arg(p.startnummer)
                     .arg(td(h(q(platzText({p.platzVon, p.platzBis}))), QStringLiteral("f1")), paarZelle(t, p.startnummer),
                          QString(),
                          td(p.ohneKreuze ? QStringLiteral("–")
                             : istAjsRunde(t.runden[static_cast<std::size_t>(ri)]) ? q(ajsPunkteText(p.kreuze)) // nur Punkte (Annahme AJS-A6)
                                                                                   : QString::number(p.kreuze),
                             QStringLiteral("zahl")));
        s += QStringLiteral("<section aria-labelledby=\"ausgeschieden\">\n<h2 id=\"ausgeschieden\">%1</h2>\n")
                 .arg(T("Ausgeschiedene Paare", "Eliminated couples"));
        s += tabelle(T(titel.endsWith(QStringLiteral("finale")) ? "Ausgeschieden im %1" : "Ausgeschieden in der %1", "Eliminated in the %1").arg(titel), k, b);
        if (aus.front().ohneKreuze)
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(T("Kreuze liegen nicht vor; angegeben ist der gemeinsame Platzbereich der Runde.",
                            "Marks are not available; the shared range of places of the round is given."));
        s += QStringLiteral("</section>\n");
    }
    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s);
}

QString Exporter::endrundenseite(const Turnier &t, const Lage &l, int ri) const
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    const QString titel = T("Wertungstabelle Endrunde", "Final round marks");
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t)), h(titel));
    s += unterseitenNav(t, l, endrundeDatei(t));
    const auto &taenze = effektiveTaenze(t, r);
    const auto &w = e.wertungen; // effektiv: Ausfälle und Lift eingetragen
    const int n = static_cast<int>(r.startnummern.size());
    const int wr = n && !w.empty() && !w[0].empty() ? static_cast<int>(w[0][0].size()) : 0;
    const int mehrheit = wr / 2 + 1;
    QStringList namen;
    const QStringList kennung = wrKennungen(t, r, wr, &namen);
    std::vector<int> nachNr(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        nachNr[static_cast<std::size_t>(i)] = i;
    std::sort(nachNr.begin(), nachNr.end(), [&](int a, int b) { return r.startnummern[static_cast<std::size_t>(a)] < r.startnummern[static_cast<std::size_t>(b)]; });

    for (std::size_t ti = 0; ti < w.size() && ti < taenze.size(); ++ti) {
        const auto &wt = w[ti];
        const auto &plaetze = e.ergebnis.tanzplaetze[ti];
        // Skating-Zwischenwerte: Anzahl der Wertungsrichter, die das Paar auf
        // Platz c oder besser gesetzt haben, und die Summe dieser Plätze.
        // Gezeigt bis zur entscheidenden Spalte (wie in der Druckfassung).
        std::vector<std::vector<int>> anzahl(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), 0)), summe = anzahl;
        for (int i = 0; i < n; ++i)
            for (int c = 1; c <= n; ++c)
                for (int k = 0; k < wr; ++k)
                    if (wt[i][k] <= c) {
                        ++anzahl[i][c - 1];
                        summe[i][c - 1] += wt[i][k];
                    }
        std::vector<int> bis(static_cast<std::size_t>(n), n);
        for (int i = 0; i < n; ++i) {
            int erste = n;
            for (int c = 1; c <= n; ++c)
                if (anzahl[i][c - 1] >= mehrheit) {
                    erste = c;
                    break;
                }
            bis[i] = std::min(n, std::max(erste, static_cast<int>(std::ceil(plaetze[i]))));
        }
        QString k = QStringLiteral("<tr>%1").arg(th(T("Nr.", "No."), QStringLiteral("f1 zahl")));
        for (int x = 0; x < wr; ++x)
            k += QStringLiteral("<th scope=\"col\" class=\"mitte\"><abbr title=\"%1\">%2</abbr></th>")
                     .arg(h(namen[x].isEmpty() ? kennung[x] : namen[x]), h(kennung[x]));
        for (int c = 1; c <= n; ++c)
            k += th(c == 1 ? QStringLiteral("1") : QStringLiteral("1–%1").arg(c), QStringLiteral("mitte skat"));
        k += th(T("Platz", "Place"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
        QString b;
        for (int i : nachNr) {
            QString z = QStringLiteral("<tr id=\"t%1-d%2-%3\"><th scope=\"row\" class=\"f1 zahl\">%3</th>")
                            .arg(t.id)
                            .arg(ti + 1)
                            .arg(r.startnummern[static_cast<std::size_t>(i)]);
            for (int x = 0; x < wr; ++x)
                z += td(QString::number(wt[i][x]), QStringLiteral("mitte"));
            for (int c = 1; c <= n; ++c) {
                if (c > bis[i]) {
                    z += td(QString(), QStringLiteral("mitte skat"));
                    continue;
                }
                const int a = anzahl[i][c - 1];
                bool gleich = false;
                for (int j = 0; j < n && a >= mehrheit; ++j)
                    if (j != i && c <= bis[j] && anzahl[j][c - 1] == a)
                        gleich = true;
                z += td(gleich ? QStringLiteral("%1 (%2)").arg(a).arg(summe[i][c - 1]) : a == 0 ? QStringLiteral("–") : QString::number(a),
                        QStringLiteral("mitte skat"));
            }
            b += z + td(h(zahl(plaetze[i]) + u'.'), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
        }
        s += tabelle(q(taenze[ti]), k, b, QStringLiteral("eng"));
    }

    // Gesamt: Summe der Tanzplätze, Platz, entscheidende Regel.
    QString k = QStringLiteral("<tr>%1%2").arg(th(T("Nr.", "No."), QStringLiteral("f1 zahl")), th(T("Paar", "Couple"), QStringLiteral("paar")));
    for (const auto &d : taenze)
        k += QStringLiteral("<th scope=\"col\" class=\"zahl\"><abbr title=\"%1\">%2</abbr></th>").arg(h(d), h(tanzKuerzel(d)));
    k += th(T("Summe", "Total"), QStringLiteral("zahl")) + th(T("Platz", "Place"), QStringLiteral("zahl")) + th(T("Regel", "Rule"))
         + QStringLiteral("</tr>\n");
    // Disqualifizierte hinter den platzierten Paaren (C 19.1), Plätze unverändert.
    std::vector<int> nachPlatz;
    for (std::size_t i : endrundenAnzeigefolge(t, r, e.ergebnis.plaetze))
        nachPlatz.push_back(static_cast<int>(i));
    std::vector<double> endplaetze;
    for (const auto &p : e.ergebnis.plaetze)
        endplaetze.push_back(p.platz);
    const auto bereiche = plaetzeAusEndrunde(endplaetze);
    // Platz wie in der Rangliste (Disqualifikation: ohne Platz, Aufrücken nach
    // den Annahmen des Kerns); nur ohne Eintrag dort der Platz der Endrunde.
    const Gesamtergebnis gesamt = gesamtergebnisImTurnier(t, regelnDesTurniers(v_, t));
    auto platzImGesamt = [&](int nr, const Platzbereich &ersatz) {
        for (const Ergebniszeile &z : gesamt.zeilen)
            if (z.startnummer == nr && z.letzteRunde == ri)
                return z.status == Ergebnisstatus::Disqualifiziert ? QStringLiteral("D")
                       : z.platz.ohnePlatz()                       ? QStringLiteral("–")
                                                                   : q(platzText(z.platz));
        return q(platzText(ersatz));
    };
    QString b;
    for (int i : nachPlatz) {
        const auto ui = static_cast<std::size_t>(i);
        const Endplatz &p = e.ergebnis.plaetze[ui];
        QString z = QStringLiteral("<tr id=\"t%1-g-%2\"><th scope=\"row\" class=\"f1 zahl\">%2</th>").arg(t.id).arg(r.startnummern[ui]);
        z += td(h(paarName(t, r.startnummern[ui])), QStringLiteral("paar"));
        for (const auto &tp : e.ergebnis.tanzplaetze)
            z += td(h(zahl(tp[ui])), QStringLiteral("zahl"));
        QString regel = p.regel == 9 ? QString() : QStringLiteral("R%1").arg(p.regel);
        if (p.geteilt)
            regel += (regel.isEmpty() ? QString() : QStringLiteral(" ")) + T("geteilt", "shared");
        z += td(h(zahl(p.summe)), QStringLiteral("zahl")) + td(h(platzImGesamt(r.startnummern[ui], bereiche[ui])), QStringLiteral("zahl")) + td(h(regel));
        b += z + QStringLiteral("</tr>\n");
    }
    s += tabelle(T("Gesamt", "Overall"), k, b, QStringLiteral("eng"));
    QStringList liste;
    for (int x = 0; x < wr; ++x)
        liste << (namen[x].isEmpty() ? kennung[x] : kennung[x] + u' ' + namen[x]);
    s += QStringLiteral("<p class=\"hinweis\">%1 %2</p>\n").arg(T("Wertungsrichter:", "Adjudicators:"), h(liste.join(QStringLiteral(", "))));
    s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
             .arg(T("Spalten 1, 1–2, …: Anzahl der Wertungsrichter, die das Paar auf diesen oder einen besseren Platz "
                    "gesetzt haben (Mehrheit: %1); in Klammern die Summe dieser Plätze bei gleicher Mehrheit. "
                    "Gesamtplatz nach Skating-System (Regeln 9–11).",
                    "Columns 1, 1–2, …: number of adjudicators placing the couple there or better (majority: %1); "
                    "in brackets the sum of those places for equal majorities. Overall place by the skating system "
                    "(rules 9–11).")
                      .arg(mehrheit));
    if (!r.ausfaelle.empty() || !r.lifts.empty())
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Ausfall oder Lift: das Paar erhält ab dem betroffenen Tanz von jedem Wertungsrichter die schlechteste Wertung.",
                        "Drop-out or lift: the couple receives the lowest mark from every adjudicator from the affected dance on."));
    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s);
}

QString Exporter::stil() const
{
    static const QRegularExpression hex(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    QString akzent;
    switch (o_.farbschema) {
    case HtmlFarbschema::Blau: akzent = QStringLiteral("#1d4f7a"); break;
    case HtmlFarbschema::Gruen: akzent = QStringLiteral("#1f5f3a"); break;
    case HtmlFarbschema::Rot: akzent = QStringLiteral("#8c1c24"); break;
    case HtmlFarbschema::Grau: akzent = QStringLiteral("#3d4650"); break;
    case HtmlFarbschema::Eigene:
        akzent = hex.match(o_.farbe).hasMatch() ? o_.farbe.toLower() : QStringLiteral("#1d4f7a");
        break;
    }
    const double L = leuchtdichte(akzent);
    // Schrift auf der Akzentfläche nach Kontrast; Links nur in der Akzentfarbe,
    // wenn sie auf Weiß mindestens 4,5:1 erreicht.
    const QString aufAkzent = L > 0.179 ? QStringLiteral("#111111") : QStringLiteral("#ffffff");
    const QString link = 1.05 / (L + 0.05) >= 4.5 ? akzent : QStringLiteral("#1a1a1a");
    return QStringLiteral(
               ":root{--akzent:%1;--auf-akzent:%2;--link:%3;--rand:#c9d1d9;--zebra:#f3f5f7;--kopf:#e8ecf0;--text:#1a1a1a;--leise:#4a5560}\n"
               "*{box-sizing:border-box}\n"
               "html{-webkit-text-size-adjust:100%;text-size-adjust:100%}\n"
               "body{margin:0;font-family:system-ui,-apple-system,\"Segoe UI\",Roboto,\"Helvetica Neue\",Arial,sans-serif;"
               "font-size:1rem;line-height:1.45;color:var(--text);background:#fff}\n"
               "a{color:var(--link)}\n"
               "a:focus-visible,.rahmen:focus-visible{outline:3px solid var(--akzent);outline-offset:2px}\n"
               ".kopf{background:var(--akzent);color:var(--auf-akzent)}\n"
               ".kopf-innen{max-width:64rem;margin:0 auto;padding:.75rem 1rem;display:flex;gap:.75rem;align-items:center}\n"
               ".kopf a{color:inherit;text-decoration:none}\n"
               ".kopf-titel{margin:0;font-size:1.25rem;font-weight:700}\n"
               ".kopf-unter{margin:.1rem 0 0;font-size:.95rem}\n"
               ".logo{max-height:3rem;max-width:8rem;background:#fff;border-radius:.25rem;padding:.15rem}\n"
               ".brot{max-width:64rem;margin:0 auto;padding:.5rem 1rem;font-size:.9rem;color:var(--leise)}\n"
               "main{max-width:64rem;margin:0 auto;padding:0 1rem 1.5rem}\n"
               "h1{font-size:1.45rem;margin:.6rem 0 .5rem}\n"
               "h2{font-size:1.15rem;margin:1.4rem 0 .4rem;border-bottom:2px solid var(--akzent);padding-bottom:.15rem}\n"
               ".angaben{display:grid;grid-template-columns:repeat(auto-fit,minmax(12rem,1fr));gap:.25rem 1rem;margin:.5rem 0 1rem}\n"
               ".angaben div{display:flex;gap:.5rem}\n"
               ".angaben dt{font-weight:600;flex:0 0 7.5rem}\n"
               ".angaben dd{margin:0}\n"
               ".turniere{list-style:none;margin:0;padding:0}\n"
               ".turniere li{border-bottom:1px solid var(--rand)}\n"
               ".turniere a,.turniere .ohne-seite{display:flex;flex-wrap:wrap;gap:.25rem .75rem;align-items:baseline;padding:.7rem .25rem;min-height:2.75rem}\n"
               ".turniere a{text-decoration:none}\n"
               ".turniere a .name{text-decoration:underline}\n"
               ".turniere .zeit{font-variant-numeric:tabular-nums;color:var(--leise);min-width:3rem}\n"
               ".turniere .name{font-weight:600;flex:1 1 14rem}\n"
               ".zustand{font-size:.85rem;border-radius:1rem;padding:.05rem .6rem;border:1px solid currentColor}\n"
               ".z-fertig{color:#1e5e2c}.z-laeuft{color:#8a4b00}.z-aus{color:#9b1c1c}.z-offen{color:var(--leise)}\n"
               ".unterseiten ul{list-style:none;display:flex;flex-wrap:wrap;gap:.4rem;padding:0;margin:.5rem 0 1rem}\n"
               ".unterseiten a,.unterseiten span{display:inline-block;padding:.45rem .8rem;border:1px solid var(--akzent);border-radius:.3rem;text-decoration:none}\n"
               ".unterseiten span{background:var(--akzent);color:var(--auf-akzent)}\n"
               ".rahmen{overflow-x:auto;margin:.4rem 0 .6rem;border:1px solid var(--rand);border-radius:.3rem}\n"
               "table.liste{border-collapse:separate;border-spacing:0;width:100%;font-variant-numeric:tabular-nums}\n"
               "table.eng{width:auto;min-width:100%}\n"
               "caption{text-align:left;font-weight:600;padding:.4rem .6rem;background:var(--kopf)}\n"
               "th,td{padding:.4rem .55rem;text-align:left;vertical-align:top;border-bottom:1px solid var(--rand);background:#fff}\n"
               "thead th{background:var(--kopf);white-space:nowrap}\n"
               "tbody tr:nth-child(even)>*{background:var(--zebra)}\n"
               "tbody th{font-weight:600}\n"
               ".zahl{text-align:right;white-space:nowrap}\n"
               ".mitte{text-align:center;white-space:nowrap}\n"
               ".skat{color:var(--leise)}\n"
               "td.f1{white-space:nowrap}\n"
               ".f1{position:sticky;left:0;z-index:1}\n"
               ".f1:not(.zahl){width:6rem;min-width:6rem;max-width:6rem}\n"
               ".f2{position:sticky;left:6rem;z-index:1;border-right:1px solid var(--rand)}\n"
               "th.f1.zahl{min-width:3.4rem;border-right:1px solid var(--rand)}\n"
               "td.paar,th.paar{min-width:10.5rem}\n"
               "tr.weiter>*{font-weight:600}\n"
               "tr.summe>*{border-top:2px solid var(--rand);font-weight:600}\n"
               ".verein{color:var(--leise);font-size:.9em}\n"
               "abbr{text-decoration:none}\n"
               ".hinweis{color:var(--leise);font-size:.92rem;margin:.3rem 0}\n"
               ".leer{color:var(--leise)}\n"
               ".fuss{max-width:64rem;margin:0 auto;padding:1rem;font-size:.85rem;color:var(--leise);border-top:1px solid var(--rand)}\n"
               "@media (max-width:40rem){body{font-size:.95rem}th,td{padding:.35rem .4rem}.angaben dt{flex-basis:7rem}}\n"
               "@media print{.kopf{background:none;color:#000;border-bottom:2px solid #000}.brot,.unterseiten{display:none}"
               ".rahmen{overflow:visible;border:none}.f1,.f2{position:static}a{color:#000;text-decoration:none}"
               "th,td{background:none!important}section{break-inside:auto}tr{break-inside:avoid}}\n")
        .arg(akzent, aufAkzent, link);
}

// Veröffentlichter Zeitplan. Am Turniertag daneben die voraussichtlichen
// Zeiten; sie gelten nur für den Augenblick des Exports, daher der Stand oben.
QString Exporter::zeitplanseite() const
{
    const auto uhr = [](const std::string &iso) { return iso.size() >= 16 ? q(iso.substr(11, 5)) : QStringLiteral("–"); };
    const QString titel = T("Zeitplan", "Schedule");
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(h(titel));
    for (const std::string &tag : programmtage(v_)) {
        const Programm p = berechneProgramm(v_, tag, jetzt_, en_);
        s += QStringLiteral("<section>\n<h2>%1</h2>\n").arg(h(datum(tag)));
        if (p.prognose)
            s += QStringLiteral("<p><strong>%1</strong> %2</p>\n")
                     .arg(h(T("Stand %1 Uhr.", "As of %1.").arg(uhr(jetzt_))),
                          h(T("Die voraussichtlichen Zeiten können sich seitdem geändert haben.",
                              "Expected times may have changed since then.")));
        for (const Programmflaeche &f : p.flaechen) {
            QString kopf = QStringLiteral("<tr>") + th(T("Geplant", "Scheduled"), QStringLiteral("zahl"));
            if (p.prognose)
                kopf += th(T("Voraussichtlich", "Expected"), QStringLiteral("zahl"));
            kopf += th(T("Turnier", "Competition")) + th(T("Programm", "Programme")) + QStringLiteral("</tr>\n");
            QString rumpf;
            for (const Programmpunkt &x : f.punkte) {
                const auto t = std::find_if(v_.turniere.begin(), v_.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
                QString name = t == v_.turniere.end() ? QString() : h(turnierName(*t));
                if (t != v_.turniere.end() && mitSeite_.count(t->id))
                    name = QStringLiteral("<a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), name);
                rumpf += QStringLiteral("<tr>") + td(uhr(x.geplant), QStringLiteral("zahl"));
                if (p.prognose)
                    rumpf += td(h(x.stand == Prognosezeit::Stand::Beendet ? T("beendet", "finished")
                                  : x.stand == Prognosezeit::Stand::Laeuft ? T("läuft seit %1", "running since %1").arg(uhr(x.start))
                                                                           : uhr(x.start)),
                                QStringLiteral("zahl"));
                rumpf += td(name) + td(h(x.text)) + QStringLiteral("</tr>\n");
            }
            s += tabelle(f.name.empty() ? titel : T("Fläche %1", "Floor %1").arg(q(f.name)), kopf, rumpf);
        }
        s += QStringLiteral("</section>\n");
    }
    return seite(titel, brot(nullptr, titel), s);
}

std::map<QString, QByteArray> Exporter::erzeuge(HtmlExportErgebnis &erg)
{
    const QDateTime zeit = o_.zeitstempel.isValid() ? o_.zeitstempel : QDateTime::currentDateTime();
    stand_ = en_ ? QLocale(QLocale::English).toString(zeit, QStringLiteral("d MMM yyyy, HH:mm"))
                 : zeit.toString(QStringLiteral("dd.MM.yyyy, HH:mm 'Uhr'"));

    jetzt_ = zeit.toString(Qt::ISODate).left(19).toStdString();

    if (html_ && !o_.logoPfad.isEmpty()) {
        const QFileInfo fi(o_.logoPfad);
        const QString endung = fi.suffix().toLower();
        QFile f(o_.logoPfad);
        if (!kBildEndungen.contains(endung))
            erg.hinweise << QStringLiteral("Logo nicht übernommen: Dateityp „%1“ wird nicht unterstützt.").arg(endung);
        else if (!f.open(QIODevice::ReadOnly))
            erg.hinweise << QStringLiteral("Logo nicht übernommen: Datei nicht lesbar.");
        else {
            logo_ = QStringLiteral("logo.") + endung;
            dateien_[logo_] = f.readAll();
        }
    }

    std::map<int, Lage> lagen;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i)
        lagen[static_cast<int>(i)] = lage(v_.turniere[i]);

    bereiteVorlageVor(erg);
    if (html_ && standardStil_)
        dateien_[kStil] = stil().toUtf8();
    std::set<int> ids;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i) {
        const Turnier &t = v_.turniere[i];
        const Lage &l = lagen[static_cast<int>(i)];
        if (!ids.insert(t.id).second) {
            erg.fehler << QStringLiteral("Turnier-ID %1 ist doppelt vergeben; nur das erste Turnier wurde exportiert.").arg(t.id);
            continue;
        }
        const QString prefix = QStringLiteral("turnier-%1").arg(t.id);
        auto alteDesTurniers = [&] {
            QStringList l2;
            for (const QString &a : alteDateien_)
                if (a == prefix + QStringLiteral(".html") || a == prefix + QStringLiteral(".txt") || a.startsWith(prefix + u'-'))
                    l2 << a;
            return l2;
        };
        // Außerhalb des Umfangs: frühere Seiten bleiben unverändert stehen.
        if (!imUmfang(t)) {
            for (const QString &a : alteDesTurniers())
                if (QFile::exists(ziel_.filePath(a)))
                    behalten_.insert(a);
            if (behalten_.count(htmlTurnierDatei(t)))
                mitSeite_.insert(t.id);
            if (alteHashes_.count(t.id))
                neueHashes_[t.id] = alteHashes_.at(t.id);
            continue;
        }
        if (!l.seite) {
            if (l.zustand != Turnierzustand::Ausgefallen)
                erg.hinweise << QStringLiteral("„%1“: noch nicht abgeschlossen, keine Seite (Option „nur abgeschlossene Turniere“).")
                                    .arg(turnierName(t));
            continue;
        }
        // Jede Seite in den gewählten Formaten; der Text entsteht aus derselben
        // Seite und zeigt damit nie mehr als sie.
        std::map<QString, QByteArray> seiten;
        {
            const Bezeichnungsrahmen bezeichnungsrahmen(*this, t);
            legeAb(seiten, htmlTurnierDatei(t), turnierseite(t, l));
            if (l.zustand != Turnierzustand::Ausgefallen) {
                if (!t.meldungen.empty() && zeigt(l, o_.phasen.startliste))
                    legeAb(seiten, startlisteDatei(t), startlistenseite(t, l));
                for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
                    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
                    if (istAuswahlrunde(r)) {
                        if (zeigt(l, o_.phasen.runden))
                            legeAb(seiten, rundeDatei(t, ri), kreuzrundenseite(t, l, ri));
                    } else if (endrundentabelleZeigen(t, l, r)) {
                        legeAb(seiten, endrundeDatei(t), endrundenseite(t, l, ri));
                    }
                }
            }
        }
        // Inhalts-Hash ohne Zeitstempel: Grundlage für „nur geänderte Turniere“.
        QCryptographicHash hash(QCryptographicHash::Sha256);
        for (const auto &[name, inhalt] : seiten) {
            hash.addData(name.toUtf8());
            hash.addData(QString::fromUtf8(inhalt).remove(stand_).toUtf8());
        }
        const QString hex = QString::fromLatin1(hash.result().toHex());
        neueHashes_[t.id] = hex;
        mitSeite_.insert(t.id);
        bool unveraendert = o_.nurGeaenderte && alteHashes_.count(t.id) && alteHashes_.at(t.id) == hex;
        for (const auto &[name, inhalt] : seiten)
            unveraendert = unveraendert && QFile::exists(ziel_.filePath(name));
        if (unveraendert) {
            for (const auto &[name, inhalt] : seiten)
                behalten_.insert(name);
            erg.hinweise << QStringLiteral("„%1“: unverändert, nicht neu geschrieben.").arg(turnierName(t));
            continue;
        }
        for (auto &[name, inhalt] : seiten)
            dateien_[name] = std::move(inhalt);
    }
    // Zeitplan wie die Übersicht bei jedem Export, unabhängig vom Umfang.
    if (!programmtage(v_).empty())
        legeAb(dateien_, kZeitplan, zeitplanseite());
    // Die Übersicht zuletzt und immer: sie verlinkt nur vorhandene Turnierseiten.
    legeAb(dateien_, QStringLiteral("index.html"), startseite(lagen));
    return dateien_;
}

} // namespace

namespace {
template <class P> auto phasenzeilen(P &p) { return std::array{&p.deckblatt, &p.startliste, &p.ergebnis, &p.runden, &p.endrundentabelle}; }
} // namespace

QString htmlPhasenText(const HtmlPhasen &p)
{
    QStringList l;
    for (const auto *zeile : phasenzeilen(p)) {
        QString s;
        for (bool an : *zeile)
            s += an ? u'1' : u'0';
        l << s;
    }
    return l.join(u'/');
}

HtmlPhasen htmlPhasenAusText(const QString &text)
{
    static const QRegularExpression muster(QStringLiteral("^[01]{3}(/[01]{3}){4}$"));
    HtmlPhasen p;
    if (!muster.match(text).hasMatch())
        return p;
    const QStringList l = text.split(u'/');
    qsizetype z = 0;
    for (auto *zeile : phasenzeilen(p)) {
        for (std::size_t i = 0; i < 3; ++i)
            (*zeile)[i] = l.at(z).at(static_cast<qsizetype>(i)) == u'1';
        ++z;
    }
    return p;
}

QString htmlTurnierDatei(const Turnier &t) { return QStringLiteral("turnier-%1.html").arg(t.id); }

QList<QPair<QString, QString>> htmlVorlagenPlatzhalter(HtmlSprache sprache)
{
    const bool en = sprache == HtmlSprache::Englisch;
    auto T = [en](const char *de, const char *e) { return QString::fromUtf8(en ? e : de); };
    return {
        {QStringLiteral("{{titel}}"), T("Titel des Exports (sonst der Veranstaltung)", "Title of the export (or of the event)")},
        {QStringLiteral("{{untertitel}}"), T("Untertitel (sonst Datum und Ort)", "Subtitle (or date and venue)")},
        {QStringLiteral("{{seitentitel}}"), T("Titel der jeweiligen Seite", "Title of the current page")},
        {QStringLiteral("{{datum}}"), T("Datum der Veranstaltung", "Date of the event")},
        {QStringLiteral("{{ort}}"), T("Ort der Turnierstätte", "Town of the venue")},
        {QStringLiteral("{{veranstalter}}"), T("Veranstalter", "Organiser")},
        {QStringLiteral("{{ausrichter}}"), T("Ausrichter", "Host")},
        {QStringLiteral("{{stand}}"), T("Zeitpunkt des Exports", "Time of the export")},
        {QStringLiteral("{{sprache}}"), T("Sprachkürzel de oder en", "Language code de or en")},
        {QStringLiteral("{{startseite}}"), T("Link zur Übersicht (index.html)", "Link to the overview (index.html)")},
    };
}

HtmlExportPlan planeHtmlExport(const Veranstaltung &v, const QString &zielordner, const HtmlExportOptionen &optionen)
{
    HtmlExportPlan plan;
    plan.zielordner = zielordner;
    if (zielordner.isEmpty()) {
        plan.fehler << QStringLiteral("Zielordner „%1“ kann nicht angelegt werden.").arg(zielordner);
        return plan;
    }
    const QDir ziel(zielordner);

    // Zustand des letzten Exports: eigene Dateien und Inhalts-Hash je Turnier.
    // Zeilen „datei <name>“ und „hash <turnier-id> <sha256>“.
    std::set<QString> vorher;
    std::map<int, QString> hashes;
    {
        QFile f(ziel.filePath(kVerzeichnis));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            for (const QString &zeile : QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts)) {
                const QStringList teile = zeile.trimmed().split(u' ', Qt::SkipEmptyParts);
                if (teile.size() == 2 && teile[0] == QStringLiteral("datei"))
                    vorher.insert(teile[1]);
                else if (teile.size() == 1) // ältere Fassung: nur der Dateiname
                    vorher.insert(teile[0]);
                else if (teile.size() == 3 && teile[0] == QStringLiteral("hash"))
                    hashes[teile[1].toInt()] = teile[2];
            }
    }

    HtmlExportErgebnis meldungen;
    Exporter ex(v, optionen, ziel, vorher, hashes);
    plan.dateien = ex.erzeuge(meldungen);
    plan.fehler = meldungen.fehler;
    plan.hinweise = meldungen.hinweise;
    plan.behalten = QStringList(ex.behalten().begin(), ex.behalten().end());
    for (const QString &name : vorher)
        if (!plan.dateien.count(name) && !ex.behalten().count(name) && eigenerDateiname(name))
            plan.veraltet << name;

    std::set<QString> namen = ex.behalten();
    for (const auto &[name, inhalt] : plan.dateien)
        namen.insert(name);
    QString text;
    for (const QString &name : namen)
        text += QStringLiteral("datei %1\n").arg(name);
    for (const auto &[id, h] : ex.hashes())
        text += QStringLiteral("hash %1 %2\n").arg(id).arg(h);
    plan.verzeichnis = text.toUtf8();
    return plan;
}

QString LokalerOrdner::beschreibung() const { return QStringLiteral("lokaler Ordner"); }

HtmlExportErgebnis LokalerOrdner::uebernimm(const HtmlExportPlan &plan)
{
    HtmlExportErgebnis erg;
    erg.fehler = plan.fehler;
    erg.hinweise = plan.hinweise;
    const QDir ziel(plan.zielordner);
    if (plan.zielordner.isEmpty())
        return erg; // Fehler steht schon im Plan
    if (!QDir().mkpath(ziel.absolutePath())) {
        erg.fehler << QStringLiteral("Zielordner „%1“ kann nicht angelegt werden.").arg(plan.zielordner);
        return erg;
    }
    for (const auto &[name, inhalt] : plan.dateien) {
        QSaveFile f(ziel.filePath(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(inhalt) != inhalt.size() || !f.commit()) {
            erg.fehler << QStringLiteral("„%1“ konnte nicht geschrieben werden: %2").arg(name, f.errorString());
            continue;
        }
        erg.dateien << name;
    }
    erg.behalten = plan.behalten;
    for (const QString &name : plan.veraltet)
        if (eigenerDateiname(name) && QFile::exists(ziel.filePath(name)) && QFile::remove(ziel.filePath(name)))
            erg.entfernt << name;
    {
        QSaveFile f(ziel.filePath(kVerzeichnis));
        if (!f.open(QIODevice::WriteOnly) || f.write(plan.verzeichnis) != plan.verzeichnis.size() || !f.commit())
            erg.fehler << QStringLiteral("Verzeichnis der Exportdateien konnte nicht geschrieben werden: %1").arg(f.errorString());
    }
    erg.ok = erg.fehler.isEmpty();
    return erg;
}

HtmlExportErgebnis exportiereHtml(const Veranstaltung &v, const QString &zielordner, const HtmlExportOptionen &optionen)
{
    LokalerOrdner ordner;
    return ordner.uebernimm(planeHtmlExport(v, zielordner, optionen));
}

HtmlExportOptionen liveExportOptionen(HtmlExportOptionen gespeichert, int turnierId)
{
    gespeichert.umfang = HtmlUmfang::Turnier;
    gespeichert.turnierId = turnierId;
    gespeichert.tag.clear();
    gespeichert.nurGeaenderte = true;
    gespeichert.zeitstempel = QDateTime();
    return gespeichert;
}

} // namespace tz
