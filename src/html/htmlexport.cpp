// HTML-Ergebnisexport (siehe htmlexport.h). Alle Zahlen kommen aus dem Kern;
// hier wird nur dargestellt. Kleine Formatierhilfen (Rundennamen, Tanzkürzel,
// Zahlformat) gibt es gleichlautend in src/druck – dort hängen sie an Qt Gui,
// deshalb hier eine eigene, schmale Fassung.
#include "html/htmlexport.h"

#include "kern/ablauf.h"
#include "kern/equality.h"
#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/beschluss.h"
#include "kern/kombiniert.h"
#include "kern/namensform.h"
#include "kern/engine.h"
#include "kern/errechnetekombination.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/freigabe.h"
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
#include <functional>
#include <cmath>
#include <iterator>
#include <map>
#include <set>

namespace tz {

namespace {

const QString kVerzeichnis = QStringLiteral(".tanzturnier-html"); // Liste der eigenen Dateien
const QString kStil = QStringLiteral("ergebnisse.css");
const QString kZeitplan = QStringLiteral("zeitplan.html");
const QString kPaare = QStringLiteral("paare.html"); // alle Paare A–Z
const QString kVereine = QStringLiteral("vereine.html"); // dieselben nach Vereinen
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
        "|vorlage-[A-Za-z0-9._-]+\\.(png|jpg|jpeg|gif|svg|webp)|(zeitplan|paare|vereine|kombination-\\d+)\\.(html|txt)|turnier-\\d+(-[a-z0-9-]+)?\\.(html|txt))$"));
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
    QList<bool> gruppe;         // Zwischenüberschrift über die ganze Breite
    std::map<int, bool> rechts; // Spalte rechtsbündig (Zahlen)
};

std::vector<int> spaltenbreiten(const TextTabelle &t)
{
    std::vector<int> breite;
    for (int r = 0; r < t.zeilen.size(); ++r) {
        if (t.gruppe.value(r))
            continue;
        const QStringList &z = t.zeilen[r];
        for (int i = 0; i < z.size(); ++i) {
            if (static_cast<int>(breite.size()) <= i)
                breite.resize(static_cast<std::size_t>(i) + 1, 0);
            breite[static_cast<std::size_t>(i)] = std::max(breite[static_cast<std::size_t>(i)], static_cast<int>(z[i].size()));
        }
    }
    return breite;
}

QString textzeile(const TextTabelle &t, const QStringList &z, const std::vector<int> &breite)
{
    QString zeile;
    for (int i = 0; i < z.size(); ++i) {
        const int b = breite[static_cast<std::size_t>(i)];
        const auto it = t.rechts.find(i);
        const bool rechts = it != t.rechts.end() && it->second;
        zeile += (i ? QStringLiteral("  ") : QString()) + (rechts ? z[i].rightJustified(b) : z[i].leftJustified(b));
    }
    return zeile;
}

void schreibeTabelle(QStringList &aus, const TextTabelle &t)
{
    if (!t.titel.isEmpty())
        aus << QString() << t.titel;
    const std::vector<int> breite = spaltenbreiten(t);
    for (int r = 0; r < t.zeilen.size(); ++r) {
        if (t.gruppe.value(r)) {
            aus << QStringLiteral("— %1 —").arg(t.zeilen[r].join(u' '));
            continue;
        }
        aus << textzeile(t, t.zeilen[r], breite);
        if (t.kopfzeile.value(r) && (r + 1 >= t.kopfzeile.size() || !t.kopfzeile.value(r + 1))) {
            QStringList striche;
            for (int b : breite)
                striche << QString(b, u'-');
            aus << striche.join(QStringLiteral("  "));
        }
    }
    aus << QString();
}

// Rechts bündig abschneiden, höchstens eine Leerzeile hintereinander.
QString ohneLeerraum(const QStringList &aus)
{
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

// Liest die Seite Tag für Tag und schreibt die Textzeilen.
class HtmlLeser
{
public:
    QString lies(const QString &html);

private:
    struct Tag {
        QString name, klasse, attribute;
        bool ist(const char *n) const { return name == QLatin1String(n); }
        bool istZelle() const { return ist("th") || ist("td"); }
    };

    QStringList aus_;
    QString puffer_;       // Text des laufenden Blocks
    bool sammeln_ = false; // Text gehört zu einem Block
    int nav_ = 0;          // Navigation: nicht übernehmen
    bool inTabelle_ = false, inListe_ = false, inZelle_ = false;
    bool zelleRechts_ = false;
    QString dt_;
    TextTabelle tab_;
    QStringList zeile_;
    bool zeileKopf_ = false, zeileGruppe_ = false;
    QString blockTag_;

    void beginne()
    {
        puffer_.clear();
        sammeln_ = true;
    }
    void tag(const Tag &t, bool schliessend);
    void oeffne(const Tag &t);
    void oeffneZelle(const Tag &t);
    void oeffneInListe(const Tag &t);
    void schliesse(const Tag &t);
    void schliesseZelle();
    void schliesseZeile(bool kopf, bool gruppe);
    void schliesseBlock(const Tag &t);
};

QString HtmlLeser::lies(const QString &html)
{
    static const QRegularExpression tags(QStringLiteral("<(/?)([a-zA-Z0-9]+)([^>]*)>"));
    static const QRegularExpression klasse(QStringLiteral("class=\"([^\"]*)\""));
    static const QRegularExpression leer(QStringLiteral("\\s+"));
    qsizetype pos = 0;
    const auto uebernimm = [&](qsizetype ende) {
        if (sammeln_ && nav_ == 0)
            puffer_ += entmaskiere(html.mid(pos, ende - pos).replace(leer, QStringLiteral(" ")));
    };
    for (auto it = tags.globalMatch(html); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        uebernimm(m.capturedStart());
        pos = m.capturedEnd();
        tag({m.captured(2).toLower(), klasse.match(m.captured(3)).captured(1), m.captured(3)}, !m.captured(1).isEmpty());
    }
    return ohneLeerraum(aus_);
}

void HtmlLeser::tag(const Tag &t, bool schliessend)
{
    if (t.ist("nav")) {
        nav_ += schliessend ? -1 : 1;
        return;
    }
    if (nav_ > 0)
        return;
    if (t.ist("br")) {
        if (sammeln_)
            puffer_ += QStringLiteral(" · ");
        return;
    }
    if (schliessend)
        schliesse(t);
    else
        oeffne(t);
}

void HtmlLeser::oeffne(const Tag &t)
{
    static const QStringList bloecke = {QStringLiteral("h1"), QStringLiteral("h2"), QStringLiteral("p"),
                                        QStringLiteral("caption"), QStringLiteral("dt"), QStringLiteral("dd")};
    if (bloecke.contains(t.name)) {
        blockTag_ = t.name;
        beginne();
    } else if (t.ist("table")) {
        inTabelle_ = true;
        tab_ = TextTabelle();
    } else if (t.ist("tr")) {
        zeile_.clear();
        zeileKopf_ = false;
        zeileGruppe_ = t.klasse == QLatin1String("gruppe");
    } else if (t.istZelle()) {
        oeffneZelle(t);
    } else if (t.ist("ul") && t.klasse == QLatin1String("turniere")) {
        inListe_ = true;
        tab_ = TextTabelle();
    } else if (inListe_) {
        oeffneInListe(t);
    }
}

void HtmlLeser::oeffneZelle(const Tag &t)
{
    const QStringList klassen = t.klasse.split(u' ');
    inZelle_ = true;
    zelleRechts_ = klassen.contains(QStringLiteral("zahl")) || klassen.contains(QStringLiteral("mitte"));
    if (t.ist("th") && !t.attribute.contains(QStringLiteral("scope=\"row\"")) && !zeileGruppe_)
        zeileKopf_ = true;
    beginne();
}

// Turnierliste der Übersicht: je Turnier eine Zeile, je Angabe ein <span>.
void HtmlLeser::oeffneInListe(const Tag &t)
{
    if (t.ist("li")) {
        zeile_.clear();
        return;
    }
    static const QStringList spalten = {QStringLiteral("zeit"), QStringLiteral("name"), QStringLiteral("info"), QStringLiteral("zustand")};
    if (t.ist("span") && std::any_of(spalten.begin(), spalten.end(), [&](const QString &s) { return t.klasse.startsWith(s); })) {
        inZelle_ = true;
        beginne();
    }
}

void HtmlLeser::schliesse(const Tag &t)
{
    if (t.istZelle() || (t.ist("span") && inListe_ && inZelle_)) {
        schliesseZelle();
    } else if (t.ist("tr") && inTabelle_) {
        schliesseZeile(zeileKopf_, zeileGruppe_);
    } else if (t.ist("li") && inListe_) {
        schliesseZeile(false, false);
    } else if (t.ist("table")) {
        schreibeTabelle(aus_, tab_);
        inTabelle_ = false;
    } else if (t.ist("ul") && inListe_) {
        schreibeTabelle(aus_, tab_);
        inListe_ = false;
    } else if (t.name == blockTag_ && sammeln_) {
        schliesseBlock(t);
    }
}

void HtmlLeser::schliesseZelle()
{
    if (!inZelle_)
        return;
    if (zelleRechts_ && inTabelle_)
        tab_.rechts[static_cast<int>(zeile_.size())] = true;
    zeile_ << puffer_.simplified();
    inZelle_ = false;
    sammeln_ = false;
}

void HtmlLeser::schliesseZeile(bool kopf, bool gruppe)
{
    tab_.zeilen << zeile_;
    tab_.kopfzeile << kopf;
    tab_.gruppe << gruppe;
}

void HtmlLeser::schliesseBlock(const Tag &t)
{
    const QString text = puffer_.simplified();
    sammeln_ = false;
    blockTag_.clear();
    if (t.ist("h1"))
        aus_ << QString() << text << QString(text.size(), u'=');
    else if (t.ist("h2"))
        aus_ << QString() << text << QString(text.size(), u'-');
    else if (t.ist("caption"))
        tab_.titel = text;
    else if (t.ist("dt"))
        dt_ = text;
    else if (t.ist("dd"))
        aus_ << dt_ + QStringLiteral(": ") + text;
    else if (!text.isEmpty())
        aus_ << text;
}

QString htmlZuText(const QString &html)
{
    return HtmlLeser().lies(html);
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

    // Gehört die Stichrunde zum Finale `ri`? Solche aus der Qualifikation stehen beim letzten.
    static bool zurRunde(const Turnier &t, const Stichrunde &st, int ri)
    {
        const int letzte = static_cast<int>(t.runden.size()) - 1;
        const bool finale = st.nachRunde >= 0 && st.nachRunde <= letzte && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(st.nachRunde)]);
        return finale ? st.nachRunde == ri : ri == letzte;
    }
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
            if (b.nochEine)
                x += QStringLiteral(" Still equal after the dance-off.");
            else if (b.platzEinsGeteilt && f.isEmpty())
                x += QStringLiteral(" Still equal after the dance-off: the place remains shared.");
            else if (b.platzEinsGeteilt)
                x += QStringLiteral(" Still equal after the dance-off: the place remains shared (assumption as %1).").arg(f);
            return x;
        }
        if (b.zweck == Stichrundenzweck::Schnitt) {
            const QString x = QStringLiteral("Redance at the cut (skating): rank %1. Qualified: %2")
                                  .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
            return x + (b.weiterGeteilt.empty() ? QStringLiteral(".") : QStringLiteral("; still equal: %1.").arg(nummern(b.weiterGeteilt)));
        }
        if (b.zweck == Stichrundenzweck::Qualifikation) {
            QString x = QStringLiteral("Placement round for qualification: %1. Qualified: %2")
                            .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
            if (!b.weiterGeteilt.empty())
                x += QStringLiteral("; still equal for the last place: %1").arg(nummern(b.weiterGeteilt));
            return x + u'.';
        }
        if (b.zweck == Stichrundenzweck::Relegation) {
            QString x = QStringLiteral("Placement round for relegation: rank %1. Place in the 1st division: %2")
                            .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
            if (!b.weiterGeteilt.empty())
                x += QStringLiteral("; still equal for the last place: %1").arg(nummern(b.weiterGeteilt));
            return x + u'.';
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
    // OP-6: Punkte der absoluten Wertung mit drei Stellen wie im Druck, sonst Platzziffern.
    QString endrundenzahl(const Runde &r, double x) const
    {
        if (!istAjsRunde(r) || ajsMitSkating(r.ajs.regeln))
            return zahl(x);
        const QString s = q(ajsPunkteText(static_cast<int>(std::lround(x * 1000))));
        return en_ ? QString(s).replace(u',', u'.') : s;
    }
    QString zahl(double x) const
    {
        if (x == std::floor(x))
            return QString::number(static_cast<long long>(x));
        QString s = QString::number(x, 'f', 3); // OP-6: AJS-Punkte haben bis zu drei Stellen
        while (s.endsWith(u'0'))
            s.chop(1);
        if (s.endsWith(u'.'))
            s.chop(1);
        return en_ ? s : s.replace(u'.', u',');
    }
    // Fachbegriff aus den Daten (Tanz, Turnierart); englisch wie in Druck und Feed, unbekannt wie erfasst.
    QString begriff(const std::string &deutsch) const
    {
        const std::string e = en_ ? englischerBegriff(deutsch) : std::string();
        return q(e.empty() ? deutsch : e);
    }
    QString tanzKuerzel(const std::string &tanz) const
    {
        const std::string kurz = en_ ? englischesTanzkuerzel(tanz) : tanzkuerzel(tanz);
        return kurz.empty() ? q(tanz).left(2).toUpper() : q(kurz);
    }
    QString turnierName(const Turnier &t) const
    {
        if (!t.titel.empty())
            return q(t.titel);
        QStringList teile;
        for (const auto &s : {artzusatz(t), t.startgruppe, t.startklasse, artImNamen(t)})
            if (!s.empty())
                teile << q(s);
        if (teile.isEmpty())
            return T("Turnier %1", "Competition %1").arg(t.id);
        const QString name = teile.join(u' ');
        return en_ ? q(englischeBezeichnung(name.toStdString())) : name;
    }
    // Rundenname des Kerns („Vorrunde“, „Halbfinale“, „Kleines Finale“).
    QString rundenName(const Turnier &t, int index) const
    {
        return q(en_ ? rundenNameEnglisch(t, index, regelnDesTurniers(v_, t)) : tz::rundenName(t, index)); // letzte vor der Endrunde: „Semi-final“
    }
    // „in der Vorrunde“, „im Halbfinale“, „im Großen Finale“.
    QString inRunde(const Turnier &t, int index) const
    {
        if (en_)
            return QStringLiteral("in the ") + rundenName(t, index);
        QString s = QStringLiteral("in ") + QString::fromStdString(rundeMitArtikel(tz::rundenName(t, index), true));
        return s.startsWith(QStringLiteral("in dem ")) ? QStringLiteral("im ") + s.mid(7) : s;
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
        if (!s)
            return {};
        // WDSF: Die Paare starten für ihre Nation; ohne Verein steht sie allein.
        const std::string &nation = s->verein.nation;
        if (verbandDesTurniers(t) == Verband::WDSF && !nation.empty() && nation != s->verein.name)
            return s->verein.name.empty() ? q(nation) : q(s->verein.name) + QStringLiteral(", ") + q(nation);
        return q(s->verein.name);
    }
    QString startgruppeLang(const QString &gruppe) const
    {
        struct Kuerzel { const char *kurz, *de, *en; };
        static const Kuerzel liste[] = {{"Hgr", "Hauptgruppe", "Adults"}, {"Mas", "Masters", "Masters"},    {"Sen", "Senioren", "Seniors"},
                                        {"Jug", "Jugend", "Youth"},       {"Jun", "Junioren", "Juniors"}, {"Kin", "Kinder", "Juveniles"}};
        const QString wort = gruppe.section(u' ', 0, 0), rest = gruppe.section(u' ', 1);
        const QString ohnePunkt = wort.endsWith(u'.') ? wort.chopped(1) : wort;
        for (const Kuerzel &k : liste)
            if (ohnePunkt == QLatin1String(k.kurz) || ohnePunkt == QString::fromUtf8(k.de))
                return T(k.de, k.en) + (rest.isEmpty() ? QString() : u' ' + rest);
        return gruppe;
    }
    QString paarKopf() const { return o_.vereine ? T("Paar / Verein", "Couple / Club") : T("Paar", "Couple"); }
    // Paar, darunter Verein und Vermerk: schmaler als eigene Spalten (Handy).
    // `ziel`: der Name führt dorthin (z. B. zu allen Wertungen des Paares).
    QString paarZelle(const Turnier &t, int nr, const QString &vermerk = QString(), const QString &ziel = QString()) const
    {
        QString s = h(paarName(t, nr));
        if (!ziel.isEmpty())
            s = QStringLiteral("<a href=\"") + ziel + QStringLiteral("\">") + s + QStringLiteral("</a>");
        const QString verein = o_.vereine ? vereinVon(t, nr) : QString();
        if (!verein.isEmpty())
            s += QStringLiteral("<br><span class=\"verein\">") + h(verein) + QStringLiteral("</span>");
        if (!vermerk.isEmpty())
            s += QStringLiteral("<br><span class=\"vermerk\">") + h(vermerk) + QStringLiteral("</span>");
        return QStringLiteral("<td class=\"paar\">") + s + QStringLiteral("</td>");
    }
    static QString vermerkVon(const std::map<int, QStringList> &vm, int nr)
    {
        const auto it = vm.find(nr);
        return it == vm.end() ? QString() : it->second.join(QStringLiteral("; "));
    }
    // Zwischenüberschrift in einer Tabelle, über alle Spalten.
    static QString gruppenzeile(const QString &text, int spalten)
    {
        return QStringLiteral("<tr class=\"gruppe\"><th colspan=\"%1\" scope=\"colgroup\"><span>").arg(spalten) + h(text)
               + QStringLiteral("</span></th></tr>\n");
    }
    // „7.–9.“, englisch ohne Ordnungspunkte „7–9“ wie im Druck.
    QString platz(const Platzbereich &p) const
    {
        const QString s = q(platzText(p));
        return en_ ? QString(s).remove(u'.') : s;
    }
    QString platzOderStrich(const Platzbereich &p) const { return p.ohnePlatz() ? QStringLiteral("–") : platz(p); }
    // Disqualifiziert mit Platz (WDSF: Letzter der Runde): „6. D“ wie in den anderen Ausgaben.
    QString platzZelle(const Ergebniszeile &z) const
    {
        const bool dq = z.status == Ergebnisstatus::Disqualifiziert && !z.platz.ohnePlatz();
        return platzOderStrich(z.platz) + (dq ? u' ' + T("D", "DQ") : QString());
    }
    // Eigener Kurzname oder nur Nachnamen: für Tabellen mit vielen Spalten (Handy).
    QString kurzName(const Turnier &t, int nr) const
    {
        const Starter *s = starterMitNummer(v_, t, nr);
        if (!s)
            return {};
        return q(schmalerName(*s)).replace(QStringLiteral(" / "), QStringLiteral("\u00a0/ "));
    }
    // Startnummer mit Nachnamen in einer stehenbleibenden Spalte.
    QString nummerMitName(const Turnier &t, int nr) const
    {
        return QStringLiteral("<th scope=\"row\" class=\"f1 nr\">") + QString::number(nr) + QStringLiteral(" <span class=\"kurz\">")
               + h(kurzName(t, nr)) + QStringLiteral("</span></th>");
    }
    QString hinweis(const QString &textHtml) const { return QStringLiteral("<p class=\"hinweis\">") + textHtml + QStringLiteral("</p>\n"); }
    // Aufklappbare Erklärung der Fachbegriffe (ohne Skript).
    QString erklaerung(const QStringList &absaetze) const
    {
        QString s = QStringLiteral("<details class=\"erklaerung\"><summary>") + T("So liest man diese Seite", "How to read this page")
                    + QStringLiteral("</summary>\n");
        for (const QString &a : absaetze)
            s += QStringLiteral("<p>") + h(a) + QStringLiteral("</p>\n");
        return s + QStringLiteral("</details>\n");
    }
    QString erklaerungKreuze() const
    {
        return T("In Vor- und Zwischenrunden kreuzt jeder Wertungsrichter in jedem Tanz die Paare an, die er in der nächsten "
                 "Runde sehen möchte. Die Paare mit den meisten Kreuzen kommen weiter. Gleich viele Kreuze ergeben einen "
                 "geteilten Platz, zum Beispiel 7.–9.",
                 "In the first and intermediate rounds each adjudicator marks, in every dance, the couples they want to see in the "
                 "next round. The couples with the most marks advance. Equal marks give a shared place, for example 7–9.");
    }
    QString erklaerungEndrunde() const
    {
        return T("In der Endrunde setzt jeder Wertungsrichter die Paare in jedem Tanz auf die Plätze 1, 2, 3 und so weiter. Den "
                 "Platz im Tanz entscheidet die Mehrheit der Wertungsrichter; 4,5 heißt: zwei Paare teilen sich Platz 4 und 5. "
                 "Die Plätze aller Tänze werden zusammengezählt, die kleinste Summe gewinnt.",
                 "In the final each adjudicator ranks the couples 1, 2, 3 and so on in every dance. The majority of adjudicators "
                 "decides the place in the dance; 4.5 means that two couples share places 4 and 5. The places of all dances are "
                 "added up, the lowest total wins.");
    }
    // Battle (TAF E.1.6, E.1.7.4): Setzliste nach Buchstaben, danach Stimmen statt Kreuzen und Plätzen.
    bool istBattle(const Turnier &t) const // am Ablauf: Crews und zwei Starter tanzen ohne K.-o.-Runden
    {
        const Ablaufbezug a = ablaufDesTurniers(t, regelnDesTurniers(v_, t), false);
        return a.ablauf && std::any_of(a.ablauf->phasen.begin(), a.ablauf->phasen.end(), [&](const Phase &p) {
            const Wertungsschema *w = a.daten->wertung(p.wertung);
            return w && w->auswertung && w->auswertung->kennung == kBuchstaben;
        });
    }
    QString erklaerungSetzliste() const
    {
        return T("In der Vorrunde gibt jeder Wertungsrichter Punkte und den Besten einen Buchstaben von A bis D. Es zählt zuerst die Summe "
                 "der Buchstaben, dann ihre Zahl, dann die Punkte. Daraus entsteht die Setzliste, die Besten kommen in die Battles.",
                 "In the first round each adjudicator gives points and awards the letters A to D to the best. The sum of the letters counts "
                 "first, then their number, then the points. This gives the seeding list, and the best go on to the battles.");
    }
    QString erklaerungBattle() const
    {
        return T("Im Battle treten zwei Paare gegeneinander an. Jeder Wertungsrichter hat eine Stimme, es entscheidet die Mehrheit "
                 "aller Wertungsrichter.",
                 "In a battle two couples compete against each other. Each adjudicator votes for one of them, and the majority of all "
                 "adjudicators decides.");
    }
    QString erklaerungKlassen(const Turnier &t) const
    {
        if (verbandDesTurniers(t) != Verband::TAF)
            return T("Hauptgruppe, Masters oder Jugend bezeichnet das Alter der Paare. Die Klassen steigen von D über C, B und "
                     "A bis S.",
                     "Adults, Masters or Youth describes the age of the couples. The classes rise from D through C, B and A to "
                     "S.");
        // TAF B.3, F.2.2; andere Klassen (New Star, Level 1, Kür …) haben eigene Namen.
        const QString alter = T("Mini Kids, Kinder, Junioren oder Erwachsene bezeichnet das Alter der Paare.",
                                "Mini Kids, Kinder (children), Junioren (juniors) or Erwachsene (adults) describes the age of the couples.");
        const std::string &k = t.startklasse;
        return k == "C" || k == "B" || k == "A" || k == "S"
                   ? alter + u' ' + T("Die Klassen steigen von C über B und A bis S.", "The classes rise from C through B and A to S.")
                   : alter;
    }
    QString tanzLegende(const std::vector<std::string> &taenze) const
    {
        QStringList l;
        for (const auto &d : taenze)
            l << tanzKuerzel(d) + QStringLiteral(" = ") + begriff(d);
        return l.isEmpty() ? QString() : hinweis(h(l.join(QStringLiteral(", "))));
    }
    // Datum und Uhrzeit unter der Überschrift der Unterseiten.
    QString unterzeile(const Turnier &t) const
    {
        const QString w = wann(t);
        return w.isEmpty() ? QString() : QStringLiteral("<p class=\"unterzeile\">") + h(w) + QStringLiteral("</p>\n");
    }
    QString wann(const Turnier &t) const
    {
        QString s = datum(t.datum);
        if (!t.uhrzeit.empty())
            s += (s.isEmpty() ? QString() : QStringLiteral(", ")) + q(t.uhrzeit) + (en_ ? QString() : QStringLiteral(" Uhr"));
        return s;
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
    static QString wertungenDatei(const Turnier &t) { return QStringLiteral("turnier-%1-wertungen.html").arg(t.id); }
    // Kleines und Großes Finale: die zuletzt getanzte behält den kurzen Namen.
    static QString endrundeDatei(const Turnier &t, int ri)
    {
        return ri + 1 == static_cast<int>(t.runden.size()) ? QStringLiteral("turnier-%1-endrunde.html").arg(t.id)
                                                           : QStringLiteral("turnier-%1-endrunde-%2.html").arg(t.id).arg(ri + 1);
    }

    // --- Lage des Turniers ----------------------------------------------------
    struct Lage : Freigabestand {
        std::string beginn;          // erste Runde ausgelost, aber noch nicht dran: erwarteter Beginn "HH:MM"
        bool seite = false;          // bekommt eine eigene Seite
        bool sichtbar = true;        // steht auf der Übersicht
        int phase = 0;               // 0 vor Start, 1 nach Start, 2 nach Ende (HtmlPhasen)
        bool wirdGeprueft = false;   // R4-MP-1: die Runde `laufend` passt nach einer Korrektur nicht mehr zum Feld der nächsten
    };
    Lage lage(const Turnier &t) const
    {
        // Kombiniertes Turnier (TSO F I 6.1): das Partnerturnier hat keine eigenen
        // Runden, sein Stand ist der des führenden Turniers.
        if (const Turnier *f = fuehrendesTurnier(v_, t)) {
            Lage l = lage(*f);
            l.laufend = -1;
            return l;
        }
        Lage l;
        static_cast<Freigabestand &>(l) = freigabestand(t, o_.ergebnisErstNachAbschluss);
        // „Nicht durchgeführte Turniere als ausgefallen kennzeichnen“: ohne
        // jede Runde und nicht begonnen → fällt aus (am Ende der Veranstaltung).
        if (o_.nichtDurchgefuehrteAlsAusgefallen && t.runden.empty() && l.zustand == Turnierzustand::NichtBegonnen)
            l.zustand = Turnierzustand::Ausgefallen;
        // Mit „Turnier beginnen“ läuft der Check-in, getanzt wird noch nicht: für die
        // Webseiten beginnt das Turnier mit der ersten Runde (Startliste bleibt stehen).
        if (l.zustand == Turnierzustand::Laeuft && t.runden.empty())
            l.zustand = Turnierzustand::NichtBegonnen;
        if (l.laufend == 0 && l.zustand != Turnierzustand::Abgeschlossen && l.zustand != Turnierzustand::Ausgefallen)
            l.beginn = beginnErwartet(t);
        // R4-MP-1 (OP-1): Die widersprüchliche Runde gilt auf allen Seiten wieder als offen.
        for (int ri = 0; ri + 1 < static_cast<int>(t.runden.size()) && (l.laufend < 0 || ri < l.laufend); ++ri)
            if (!folgefeldWarnung(t, ri, regelnDesTurniers(v_, t)).empty()) {
                l.laufend = ri;
                l.ergebnisFertig = false;
                l.wirdGeprueft = true;
            }
        l.phase = l.zustand == Turnierzustand::Abgeschlossen || l.ergebnisFertig ? 2
                  : t.runden.empty() && l.zustand == Turnierzustand::NichtBegonnen ? 0
                                                                                   : 1;
        l.sichtbar = !(l.zustand == Turnierzustand::Ausgefallen && o_.ausgefalleneNichtExportieren);
        l.seite = l.sichtbar
                  && (l.zustand == Turnierzustand::Ausgefallen || l.phase == 2 || o_.zwischenstaende);
        return l;
    }
    // Erste Runde ausgelost, aber laut Zeitplan (sonst laut Ausschreibung) noch
    // nicht dran: der erwartete Beginn "HH:MM", sonst leer.
    std::string beginnErwartet(const Turnier &t) const
    {
        if (jetzt_.size() < 16 || t.datum.empty() || !t.runden.front().beendet.empty() || kreuzeLiegenVor(t.runden.front()))
            return {};
        std::string start;
        const auto tage = programmtage(v_);
        if (std::find(tage.begin(), tage.end(), t.datum) != tage.end()) {
            const std::vector<Programmpunkt> punkte = programmpunkte(t);
            if (std::any_of(punkte.begin(), punkte.end(), [](const Programmpunkt &x) { return x.stand != Prognosezeit::Stand::Kommt; }))
                return {};
            for (const Programmpunkt &x : punkte)
                if (x.start.size() >= 16 && (start.empty() || x.start < start))
                    start = x.start;
        }
        if (start.empty() && t.uhrzeit.size() == 5)
            start = t.datum + "T" + t.uhrzeit;
        return start.size() >= 16 && start.substr(0, 16) > jetzt_.substr(0, 16) ? start.substr(11, 5) : std::string();
    }
    // Die Punkte des Turniers im veröffentlichten Zeitplan seines Tages, mit erwarteter Zeit.
    std::vector<Programmpunkt> programmpunkte(const Turnier &t) const
    {
        std::vector<Programmpunkt> punkte;
        for (const Programmflaeche &f : berechneProgramm(v_, t.datum, jetzt_, en_).flaechen)
            std::copy_if(f.punkte.begin(), f.punkte.end(), std::back_inserter(punkte), [&](const Programmpunkt &x) { return x.turnierId == t.id; });
        return punkte;
    }
    QString geprueftHinweis(const Lage &l) const
    {
        return l.wirdGeprueft ? hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked.")) : QString();
    }
    // Startnummern der offenen Runde (beide Finals zusammen).
    static std::vector<int> nochImTurnier(const Turnier &t, const Lage &l) { return tz::nochImTurnier(t, l.laufend); }
    // „Endrunde“, „Kleines Finale und Großes Finale“.
    QString laufendeRunde(const Turnier &t, const Lage &l) const
    {
        QStringList n;
        for (int i = l.laufend; i >= 0 && i < static_cast<int>(t.runden.size()); ++i)
            n << rundenName(t, i);
        return n.join(T(" und ", " and "));
    }
    QString endrundenTitel(const Turnier &t, int ri) const { return T("Wertungstabelle %1", "Marks: %1").arg(rundenName(t, ri)); }
    static bool zeigt(const Lage &l, const std::array<bool, 3> &phasen) { return phasen[static_cast<std::size_t>(l.phase)]; }
    // Manche Regelwerke lassen die Einzelwertungen nicht veröffentlichen (TAF F.2.7); dann nur auf ausdrücklichen Wunsch.
    bool einzelwertungen(const Turnier &t) const
    {
        return o_.wertungenJeWertungsrichter
               && (o_.wertungenAuchGegenRegel || regelnDesTurniers(v_, t).regeln.schalter.einzelwertungenVeroeffentlichen);
    }
    bool endrundentabelleZeigen(const Turnier &t, const Lage &l, const Runde &r) const
    {
        // AJS: keine Einzelwertungen veröffentlichen (Rules E.8.6.3, Annahme AJS-A6).
        return einzelwertungen(t) && !istAjsRunde(r) && zeigt(l, o_.phasen.endrundentabelle)
               && (l.ergebnisFertig || (l.laufend > 0 && &r < &t.runden[static_cast<std::size_t>(l.laufend)])) && werteRunde(t, r).auswertbar;
    }
    QString zustandsText(const Turnier &t, const Lage &l) const
    {
        switch (l.zustand) {
        case Turnierzustand::Ausgefallen: return T("fällt aus", "cancelled");
        case Turnierzustand::Abgeschlossen:
            if (l.wirdGeprueft)
                return T("abgeschlossen – Ergebnis wird geprüft", "finished – result being checked");
            if (l.laufend >= 0)
                return T("abgeschlossen – Ergebnis fehlt", "finished – result missing");
            return T("abgeschlossen", "finished");
        case Turnierzustand::NichtBegonnen:
            if (t.runden.empty())
                return T("noch nicht begonnen", "not started yet");
            [[fallthrough]];
        case Turnierzustand::Laeuft: break;
        }
        if (l.wirdGeprueft)
            return T("läuft – Ergebnis wird geprüft", "running – result being checked");
        if (l.ergebnisFertig)
            return T("läuft – Ergebnis der Endrunde liegt vor", "running – final result available");
        if (!l.beginn.empty())
            return T("Beginn voraussichtlich %1 Uhr", "expected to start at %1").arg(q(l.beginn));
        if (l.laufend >= 0)
            return T("läuft – %1", "running – %1").arg(laufendeRunde(t, l));
        return T("läuft", "running");
    }
    static QString zustandsKlasse(const Lage &l)
    {
        switch (l.zustand) {
        case Turnierzustand::Ausgefallen: return QStringLiteral("z-aus");
        case Turnierzustand::Abgeschlossen: return QStringLiteral("z-fertig");
        case Turnierzustand::Laeuft: return l.beginn.empty() ? QStringLiteral("z-laeuft") : QStringLiteral("z-offen");
        case Turnierzustand::NichtBegonnen: break;
        }
        return l.laufend >= 0 && l.beginn.empty() ? QStringLiteral("z-laeuft") : QStringLiteral("z-offen");
    }

    // Die eine Rangliste, aus der alle Seiten ihre Plätze nehmen: Endergebnis
    // oder Zwischenstand. So stimmen Rundenseiten und Ergebnis immer überein.
    Gesamtergebnis rangliste(const Turnier &t, const Lage &l) const
    {
        const Regelwerk &regeln = regelnDesTurniers(v_, t);
        return l.ergebnisFertig ? gesamtergebnisImTurnier(t, regeln) : zwischenergebnis(t, l.laufend, regeln);
    }
    static bool ranglisteVorhanden(const Turnier &t, const Lage &l) { return !t.runden.empty() && (l.ergebnisFertig || l.laufend >= 1); }
    // Vermerke je Startnummer, neutral (ohne Begründung, Verletzung als Aufgabe).
    // Was in der offenen Runde geschieht, erst mit ihrer Entscheidung: der Saal
    // erfährt es zuerst. „Aufstieg durch Beschluss“ nennt die Treppchenplätze
    // und steht deshalb nur neben dem freigegebenen Endergebnis.
    std::map<int, QStringList> vermerke(const Turnier &t, const Lage &l) const
    {
        std::map<int, QStringList> m;
        auto nochOffen = [&l](int ri) { return l.laufend >= 0 && ri >= l.laufend && l.zustand != Turnierzustand::Abgeschlossen; };
        for (const Ausfall &a : alleAusfaelle(t))
            if (!nochOffen(a.runde))
                m[a.startnummer] << ausfallvermerk(t, a);
        const auto disqualifizierte = [&](const auto &vermerke, std::size_t i) {
            for (const auto &x : vermerke)
                if (x.disqualifikation)
                    m[x.startnummer] << T("disqualifiziert", "disqualified") + QStringLiteral(" (%1)").arg(rundenName(t, static_cast<int>(i)));
        };
        for (std::size_t i = 0; i < t.runden.size() && !nochOffen(static_cast<int>(i)); ++i)
            disqualifizierte(t.runden[i].schrittvermerke, i);
        for (std::size_t i = 0; i < t.runden.size() && !nochOffen(static_cast<int>(i)); ++i)
            disqualifizierte(t.runden[i].trickvermerke, i);
        if (l.ergebnisFertig)
            for (int nr : aufsteigerDurchBeschluss(t))
                m[nr] << T("Aufstieg durch Beschluss", "Promoted by decision");
        return m;
    }
    QString ausfallvermerk(const Turnier &t, const Ausfall &a) const
    {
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
                s += u' ' + T("ab %1", "from %1").arg(begriff(taenze[static_cast<std::size_t>(a.abTanz)]));
        }
        return s + QStringLiteral(" (%1)").arg(rundenName(t, a.runde));
    }
    // TSO 2027 F I 7.2.4: nur erfasste und weiterhin zulässige Beschlüsse
    // (wie in der ESV-Datei; erfasst wird erst nach dem Endrundenergebnis).
    std::vector<int> aufsteigerDurchBeschluss(const Turnier &t) const
    {
        std::vector<int> nummern;
        if (std::none_of(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return m.beschluss.erfasst; }))
            return nummern;
        const Regelwerk &regeln = regelnDesTurniers(v_, t);
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
        for (const Meldung &m : t.meldungen)
            if (m.status != Meldestatus::Abgemeldet && beschlussWirksam(t, regeln, g, m.startnummer, beschlussangaben(v_, t)))
                nummern.push_back(m.startnummer);
        return nummern;
    }

    // --- Bausteine ------------------------------------------------------------
    QString seite(const QString &titel, const QString &brot, const QString &inhalt, const QString &datei, bool laeuft = false) const;
    QString tabelle(const QString &beschriftung, const QString &kopf, const QString &rumpf,
                    const QString &klasse = QString()) const
    {
        // Breite Tabellen scrollen waagerecht; der Rahmen ist fokussierbar,
        // damit er auch per Tastatur scrollt.
        // Lange Platzbereiche („100.–104.“) brauchen eine breitere erste Spalte.
        static const QRegularExpression breit(QStringLiteral("class=\"f1\">[^<]{9,}<"));
        const QString k = klasse + (rumpf.contains(breit) ? QStringLiteral(" platzbreit") : QString());
        return QStringLiteral("<div class=\"rahmen\" role=\"region\" tabindex=\"0\" aria-label=\"%1\">\n"
                              "<table class=\"liste%4\">\n<caption>%1</caption>\n<thead>\n%2</thead>\n<tbody>\n%3</tbody>\n"
                              "</table>\n</div>\n")
            .arg(h(beschriftung), kopf, rumpf, k.isEmpty() ? QString() : u' ' + k.trimmed());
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
    bool wertungenZeigen(const Turnier &t, const Lage &l) const;
    // Verweis auf ein Paar: Rangliste, sonst Startliste, sonst die Turnierseite.
    bool imTeilergebnis(const Turnier &fuehrend, int nr) const;
    QString paarVerweis(const Turnier &t, const Lage &l, int nr) const;

    // --- Seiten ---------------------------------------------------------------
    QString startseite(const std::map<int, Lage> &lagen) const;
    QString zeitplanseite() const;
    // Errechnete Kombination (TSO F I 6.8.3.2): erst wenn beide Turniere abgeschlossen
    // sind und ihr Ergebnis gezeigt wird. Wird eines wieder geöffnet, entfällt die Seite.
    static QString kombinationDatei(const ErrechneteKombination &k) { return QStringLiteral("kombination-%1.html").arg(k.id); }
    bool kombinationZeigen(const ErrechneteKombination &k, const std::map<int, Lage> &lagen) const;
    QString kombinationsseite(const ErrechneteKombination &k) const;
    QString paareseite(const std::map<int, Lage> &lagen, bool nachVereinen) const;
    QString wertungenseite(const Turnier &t, const Lage &l) const;
    QString naechsteRundeText(const Turnier &t) const;
    QString naechsteRunde(const Turnier &t) const;
    QString regelwerkZeile(const Turnier &t) const;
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

QString Exporter::seite(const QString &titel, const QString &brotHtml, const QString &inhalt, const QString &datei, bool laeuft) const
{
    const QString kopfTitel = this->kopfTitel();
    const QString unter = kopfUntertitel();
    QString stile;
    // Zwischenspeicher: nach jeder Runde sollen Handys die neue Fassung holen.
    stile += QStringLiteral("<meta http-equiv=\"Cache-Control\" content=\"no-cache\">\n");
    if (!o_.suchmaschinen)
        stile += QStringLiteral("<meta name=\"robots\" content=\"noindex\">\n");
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
    s += QStringLiteral("<div class=\"leiste\">\n") + brotHtml;
    s += QStringLiteral("<p class=\"stand\">") + T("Stand:", "As of:") + u' ' + h(stand_);
    if (laeuft)
        s += QStringLiteral(" <a href=\"") + datei + QStringLiteral("\">") + T("Neu laden", "Reload") + QStringLiteral("</a>");
    s += QStringLiteral("</p>\n</div>\n");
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
    punkt(htmlTurnierDatei(t), l.phase == 0 || !l.beginn.empty() || (fuehrendesTurnier(v_, t) && !l.ergebnisFertig) ? T("Übersicht", "Overview")
                               : l.laufend >= 0 && l.zustand != Turnierzustand::Abgeschlossen ? T("Zwischenstand", "Standings")
                                                                                              : T("Ergebnis", "Result"));
    if (!t.meldungen.empty() && zeigt(l, o_.phasen.startliste))
        punkt(startlisteDatei(t), T("Startliste", "Start list"));
    if (wertungenZeigen(t, l))
        punkt(wertungenDatei(t), T("Wertungen je Paar", "Marks per couple"));
    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        if (istAuswahlrunde(r)) {
            if (zeigt(l, o_.phasen.runden))
                punkt(rundeDatei(t, i), rundenName(t, i));
        } else if (endrundentabelleZeigen(t, l, r))
            punkt(endrundeDatei(t, i), endrundenTitel(t, i));
    }
    return QStringLiteral("<nav class=\"unterseiten\" aria-label=\"%1\"><ul>%2</ul></nav>\n")
               .arg(T("Seiten dieses Turniers", "Pages of this competition"), punkte.join(QString()))
           + equalityHinweis(t);
}

// Eine Runde mit veröffentlichten Einzelwertungen genügt für „Wertungen je Paar“.
bool Exporter::wertungenZeigen(const Turnier &t, const Lage &l) const
{
    if (!einzelwertungen(t) || l.phase == 0 || !zeigt(l, o_.phasen.ergebnis) || !(ranglisteVorhanden(t, l) || l.wirdGeprueft))
        return false;
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (istAjsRunde(r))
            continue; // keine Einzelwertungen (Rules E.8.6.3, Annahme AJS-A6)
        if (istAuswahlrunde(r) ? zeigt(l, o_.phasen.runden) && rundeEntschieden(t, l, ri) && kreuzeLiegenVor(r)
                               : endrundentabelleZeigen(t, l, r))
            return true;
    }
    return false;
}

// Wer nicht angetreten ist, steht in keinem Teilergebnis.
bool Exporter::imTeilergebnis(const Turnier &fuehrend, int nr) const
{
    const std::vector<Teilergebnis> l = teilergebnisse(v_, fuehrend);
    return std::any_of(l.begin(), l.end(), [nr](const Teilergebnis &te) {
        return std::any_of(te.zeilen.begin(), te.zeilen.end(), [nr](const Teilzeile &z) { return z.startnummer == nr; });
    });
}

QString Exporter::paarVerweis(const Turnier &t, const Lage &l, int nr) const
{
    // R4-DTV-2: Vor dem Start stünde die Startnummer sonst in der Adresse des Verweises.
    const bool verdeckt = startnummernVerdeckt(v_, t);
    const bool gestartet = std::any_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) {
        return std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end();
    });
    if (gestartet && !fuehrendesTurnier(v_, t) && zeigt(l, o_.phasen.ergebnis) && ranglisteVorhanden(t, l))
        return htmlTurnierDatei(t) + QStringLiteral("#t%1-nr-%2").arg(t.id).arg(nr);
    if (const Turnier *f = fuehrendesTurnier(v_, t); f && l.ergebnisFertig && zeigt(l, o_.phasen.ergebnis) && imTeilergebnis(*f, nr))
        return htmlTurnierDatei(t) + QStringLiteral("#t%1-teil-%2").arg(t.id).arg(nr);
    const QString sl = startlisteDatei(t);
    if (zeigt(l, o_.phasen.startliste) && (imUmfang(t) || behalten_.count(sl)))
        return verdeckt ? sl : sl + QStringLiteral("#t%1-sl-%2").arg(t.id).arg(nr);
    return htmlTurnierDatei(t);
}

// Nächster Punkt des veröffentlichten Zeitplans („Endrunde, voraussichtlich
// 14:35 Uhr“); leer ohne veröffentlichten Zeitplan.
QString Exporter::naechsteRundeText(const Turnier &t) const
{
    const auto tage = programmtage(v_);
    if (t.datum.empty() || std::find(tage.begin(), tage.end(), t.datum) == tage.end())
        return {};
    const Programm p = berechneProgramm(v_, t.datum, jetzt_, en_);
    const Programmpunkt *naechster = nullptr;
    for (const Programmflaeche &f : p.flaechen)
        for (const Programmpunkt &x : f.punkte)
            if (x.turnierId == t.id && x.stand == Prognosezeit::Stand::Kommt && x.start.size() >= 16
                && (!naechster || x.start < naechster->start))
                naechster = &x;
    if (!naechster)
        return {};
    const QString uhr = q(naechster->start.substr(11, 5));
    return q(naechster->text) + QStringLiteral(", ")
           + (p.prognose ? T("voraussichtlich %1 Uhr", "expected at %1") : T("geplant %1 Uhr", "scheduled for %1")).arg(uhr);
}

QString Exporter::naechsteRunde(const Turnier &t) const
{
    const QString text = naechsteRundeText(t);
    return text.isEmpty() ? QString()
                          : h(text) + QStringLiteral(" (<a href=\"") + kZeitplan + QStringLiteral("\">") + T("Zeitplan", "Schedule") + QStringLiteral("</a>)");
}

QString Exporter::kopfangaben(const Turnier &t, const Lage &l) const
{
    QString dl = QStringLiteral("<dl class=\"angaben\">\n");
    auto zeile = [&](const QString &k, const QString &wertHtml) {
        if (!wertHtml.isEmpty())
            dl += QStringLiteral("<div><dt>") + h(k) + QStringLiteral("</dt><dd>") + wertHtml + QStringLiteral("</dd></div>\n");
    };
    zeile(T("Stand", "Status"), QStringLiteral("<span class=\"zustand ") + zustandsKlasse(l) + QStringLiteral("\">") + h(zustandsText(t, l))
                                    + QStringLiteral("</span>"));
    if (l.zustand != Turnierzustand::Abgeschlossen && l.zustand != Turnierzustand::Ausgefallen)
        zeile(T("Als Nächstes", "Next"), naechsteRunde(t));
    zeile(T("Datum", "Date"), h(wann(t)));
    // Startgruppe und -klasse ausgeschrieben: „Hgr. B“ versteht nur, wer selbst tanzt.
    QStringList klasse;
    if (!t.startgruppe.empty())
        klasse << startgruppeLang(q(t.startgruppe));
    if (!t.startklasse.empty())
        klasse << (t.startklasse.size() == 1 ? T("Klasse %1", "class %1").arg(q(t.startklasse)) : q(t.startklasse));
    if (!t.turnierart.empty())
        klasse << begriff(t.turnierart);
    zeile(T("Klasse", "Class"), h(klasse.join(QStringLiteral(", "))));
    const Turnierform *form = nullptr;
    for (const Wettbewerbsart &w : regelnDesTurniers(v_, t).wettbewerbsarten)
        if (!form)
            form = w.turnierform(t.turnierform);
    zeile(T("Turnierform", "Type"), h(form && !en_ ? q(form->name) : begriff(t.turnierform)));
    QStringList taenze;
    for (const auto &d : t.taenze)
        taenze << begriff(d);
    zeile(T("Tänze", "Dances"), h(taenze.join(QStringLiteral(", "))));
    int gemeldet = 0;
    // Kombination: Die Meldungen des mitgeführten Turniers liegen beim führenden.
    const Turnier *fuehrend = fuehrendesTurnier(v_, t);
    for (const auto &m : t.meldungen)
        gemeldet += m.status != Meldestatus::Abgemeldet ? 1 : 0;
    if (fuehrend)
        for (const auto &m : fuehrend->meldungen)
            gemeldet += m.ursprungTurnierId == t.id && m.status != Meldestatus::Abgemeldet ? 1 : 0;
    QString paare = gemeldet ? QString::number(gemeldet) : QString();
    if (!t.runden.empty())
        paare = T("%1 gemeldet, %2 gestartet", "%1 entered, %2 started").arg(gemeldet).arg(gestartetePaare(t, t.runden.front()));
    zeile(T("Paare", "Couples"), h(paare));
    return dl + QStringLiteral("</dl>\n");
}

// Regelwerk am Ende der Seite: für das Publikum nebensächlich, eine
// angepasste Fassung muss aber erkennbar sein (ADR 2026-12-19).
QString Exporter::regelwerkZeile(const Turnier &t) const
{
    const QString name = q(regelwerkDesTurniers(v_, t).name);
    return name.isEmpty() ? QString() : hinweis(T("Regelwerk:", "Rules:") + QStringLiteral(" <span>") + h(name) + QStringLiteral("</span>"));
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
    rolle(verbandDesTurniers(t) == Verband::TAF ? T("Supervisor", "Supervisor") : T("Turnierleiter", "Tournament Director"), t.rollen.turnierleiterId);
    for (int id : t.rollen.beisitzerIds)
        rolle(T("Beisitzer", "Assessor"), id);
    for (int id : t.rollen.protokollIds)
        rolle(T("Protokoll", "Scrutineer"), id);
    rolle(T("Chairperson", "Chairperson"), t.rollen.chairmanId); // TSO D 6
    for (int id : t.rollen.musikIds)
        rolle(T("Musik/DJ", "Music/DJ"), id);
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
        const auto &aus = t.ablauf.ajsAusgefallen; // absolute Wertung: bleibt in seiner Gruppe stehen
        const bool weg = std::find(aus.begin(), aus.end(), w->id) != aus.end();
        wr += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                  .arg(h(w->kennung.empty() ? wrKennung(static_cast<int>(i)) : w->kennung),
                       td(weg ? T("%1 (ausgefallen)", "%1 (withdrawn)").arg(h(w->name)) : h(w->name)),
                       o_.vereine ? td(h(w->verein.name)) : QString());
    }
    // Ersetzte und ausgefallene: ihre Kennung steht noch in den Tabellen der früheren Runden.
    for (int id : ehemaligeWertungsrichter(t))
        if (const Wertungsrichter *w = findeWertungsrichter(v_, id))
            wr += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                      .arg(h(w->kennung), td((wertungsrichterErsetzt(t, id) ? T("%1 (ersetzt)", "%1 (replaced)") : T("%1 (ausgefallen)", "%1 (withdrawn)")).arg(h(w->name))),
                           o_.vereine ? td(h(w->verein.name)) : QString());
    if (!wr.isEmpty())
        s += tabelle(T("Wertungsrichter", "Adjudicators"),
                     QStringLiteral("<tr>%1%2%3</tr>\n").arg(th(T("Kennung", "Code")), th(T("Name", "Name")),
                                                          o_.vereine ? th(T("Verein", "Club")) : QString()),
                     wr);
    if (s.isEmpty())
        return {};
    return QStringLiteral("<section aria-labelledby=\"offizielle\">\n<h2 id=\"offizielle\">%1</h2>\n").arg(T("Turnierleitung und Wertungsrichter", "Officials and adjudicators"))
           + s + QStringLiteral("</section>\n");
}

QString Exporter::startseite(const std::map<int, Lage> &lagen) const
{
    // Der Name der Veranstaltung steht schon im Seitenkopf.
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(T("Turniere und Ergebnisse", "Competitions and results"));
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

    const auto tage = turniereNachTagen(v_);
    QStringList wege;
    auto weg = [&](const QString &ziel, const QString &text) {
        wege << QStringLiteral("<li><a href=\"") + ziel + QStringLiteral("\">") + h(text) + QStringLiteral("</a></li>");
    };
    if (!programmtage(v_).empty())
        weg(kZeitplan, T("Zeitplan", "Schedule"));
    if (dateien_.count(kPaare) > 0)
        weg(kPaare, T("Alle Paare A–Z", "All couples A–Z"));
    if (dateien_.count(kVereine) > 0)
        weg(kVereine, T("Nach Vereinen", "By club"));
    for (const ErrechneteKombination &k : v_.errechneteKombinationen)
        if (dateien_.count(kombinationDatei(k)) > 0)
            weg(kombinationDatei(k), q(kombinationstitel(v_, k)));
    auto sichtbar = [&](const std::vector<int> &indizes) {
        return std::any_of(indizes.begin(), indizes.end(), [&](int i) { return lagen.at(i).sichtbar; });
    };
    if (tage.size() > 1)
        for (const auto &[tag, indizes] : tage)
            if (!tag.empty() && sichtbar(indizes))
                weg(QStringLiteral("index.html#tag-") + h(q(tag)), datum(tag));
    if (!wege.isEmpty())
        s += QStringLiteral("<nav class=\"unterseiten\" aria-label=\"%1\"><ul>").arg(T("Weitere Seiten", "More pages")) + wege.join(QString())
             + QStringLiteral("</ul></nav>\n");
    if (v_.turniere.empty())
        s += QStringLiteral("<p class=\"leer\">%1</p>\n").arg(T("Noch keine Turniere angelegt.", "No competitions yet."));
    bool laeuft = false;
    for (const auto &[tag, indizes] : tage) {
        if (!sichtbar(indizes))
            continue;
        s += QStringLiteral("<section>\n<h2 id=\"tag-%2\">%1</h2>\n<ul class=\"turniere\">\n")
                 .arg(h(tag.empty() ? T("Ohne Datum", "No date") : datum(tag)), h(tag.empty() ? QStringLiteral("ohne") : q(tag)));
        for (int i : indizes) {
            if (!lagen.at(i).sichtbar)
                continue;
            const Turnier &t = v_.turniere[static_cast<std::size_t>(i)];
            const Lage &l = lagen.at(i);
            laeuft |= l.zustand != Turnierzustand::Abgeschlossen && l.zustand != Turnierzustand::Ausgefallen;
            // Zweite Zeile: Zahl der Starter und, wenn freigegeben, der Sieger.
            QStringList info;
            const Turnier *fuehrend = fuehrendesTurnier(v_, t);
            if (l.zustand != Turnierzustand::Ausgefallen) {
                if (fuehrend) {
                    // gemeinsam getanzt: gestartet wird im führenden Turnier
                } else if (!t.runden.empty())
                    info << T("%1 am Start", "%1 started").arg(gestartetePaare(t, t.runden.front()));
                else if (const auto n = std::count_if(t.meldungen.begin(), t.meldungen.end(),
                                                      [](const Meldung &m) { return m.status != Meldestatus::Abgemeldet; }))
                    info << T("%1 gemeldet", "%1 entered").arg(n);
                if (l.ergebnisFertig && zeigt(l, o_.phasen.ergebnis)) {
                    QStringList sieger;
                    const Turnierendstand stand = endstandDesTurniers(v_, t); // auch gemeinsam getanzt: der Sieger dieses Turniers
                    const Turnier &getanzt = *stand.getanzt;
                    for (const Ergebniszeile &z : stand.ergebnis.zeilen)
                        if (z.platz.von == 1) {
                            const QString verein = o_.vereine ? vereinVon(getanzt, z.startnummer) : QString();
                            sieger << paarName(getanzt, z.startnummer) + (verein.isEmpty() ? QString() : QStringLiteral(" (") + verein + u')');
                        }
                    if (!sieger.isEmpty() && sieger.size() <= 2)
                        info << T("Platz 1:", "1st place:") + u' ' + sieger.join(T(" und ", " and "));
                }
            }
            QString innen = QStringLiteral("<span class=\"zeit\">") + h(t.uhrzeit) + QStringLiteral("</span> <span class=\"name\">")
                            + h(turnierName(t)) + QStringLiteral("</span> <span class=\"zustand ") + zustandsKlasse(l) + QStringLiteral("\">")
                            + h(zustandsText(t, l)) + QStringLiteral("</span>");
            if (!info.isEmpty())
                innen += QStringLiteral(" <span class=\"info\">") + h(info.join(QStringLiteral(" · "))) + QStringLiteral("</span>");
            s += mitSeite_.count(t.id) ? QStringLiteral("<li><a href=\"") + htmlTurnierDatei(t) + QStringLiteral("\">") + innen + QStringLiteral("</a></li>\n")
                                       : QStringLiteral("<li><span class=\"ohne-seite\">") + innen + QStringLiteral("</span></li>\n");
        }
        s += QStringLiteral("</ul>\n</section>\n");
    }
    return seite(QString(), QString(), s, QStringLiteral("index.html"), laeuft);
}

// Alle Paare mit ihren Turnieren und dem Stand: der kürzeste Weg vom Handy zum
// eigenen Ergebnis. Nach Nachname (jedes Paar unter beiden Namen) oder nach
// Vereinen. Wie die Übersicht bei jedem Export neu.
QString Exporter::paareseite(const std::map<int, Lage> &lagen, bool nachVereinen) const
{
    if (nachVereinen && !o_.vereine)
        return {};
    struct Eintrag {
        const Starter *s = nullptr;
        QStringList turniere; // fertige Verweise mit Stand
    };
    std::map<int, Eintrag> nachId;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i) {
        const Turnier &t = v_.turniere[i];
        const Lage &l = lagen.at(static_cast<int>(i));
        const bool faelltAus = l.zustand == Turnierzustand::Ausgefallen;
        if (!mitSeite_.count(t.id) || !l.sichtbar
            || (!faelltAus && l.phase == 0 && !zeigt(l, o_.phasen.startliste)))
            continue;
        // Stand je Paar aus derselben Rangliste wie die Turnierseite.
        std::map<int, QString> stand;
        const Turnier *f = fuehrendesTurnier(v_, t);
        const bool kombiniert = !t.kombination.mitTurnierIds.empty();
        const QString naechste = l.wirdGeprueft || l.zustand == Turnierzustand::Abgeschlossen || faelltAus || !l.beginn.empty() ? QString() : naechsteRundeText(t);
        const QString nochDabei = l.wirdGeprueft ? T("Ergebnis wird geprüft", "result being checked")
                                                 : T("noch im Turnier", "still competing") + (naechste.isEmpty() ? QString() : QStringLiteral(": ") + naechste);
        // Kombination: Die Paare aller Teile sind im führenden gemeldet; ihr Platz
        // ist der in ihrem eigenen Turnier, nicht der gemeinsame.
        std::map<int, const Turnier *> herkunft;
        if (kombiniert)
            for (const Meldung &m : t.meldungen)
                for (const Turnier &x : v_.turniere)
                    if (x.id == (m.ursprungTurnierId ? m.ursprungTurnierId : t.id))
                        herkunft[m.startnummer] = &x;
        if (!f && zeigt(l, o_.phasen.ergebnis) && ranglisteVorhanden(t, l)) {
            const std::vector<int> offen = nochImTurnier(t, l);
            for (const Ergebniszeile &z : rangliste(t, l).zeilen) {
                const bool noch = std::find(offen.begin(), offen.end(), z.startnummer) != offen.end();
                stand[z.startnummer] = noch ? (l.zustand == Turnierzustand::Abgeschlossen && !l.wirdGeprueft ? QString() : nochDabei)
                                       : z.platz.ohnePlatz() ? QString()
                                       : kombiniert          ? T("gemeinsam Platz %1", "joint rank %1").arg(platz(z.platz))
                                                             : T("Platz %1", "Rank %1").arg(platz(z.platz));
            }
        }
        std::set<int> imTeil;
        if (kombiniert && zeigt(l, o_.phasen.ergebnis) && l.ergebnisFertig) {
            for (const Teilergebnis &te : teilergebnisse(v_, t))
                for (const Teilzeile &z : te.zeilen) {
                    imTeil.insert(z.startnummer);
                    if (!z.turnier.ohnePlatz())
                        stand[z.startnummer] = T("Platz %1", "Rank %1").arg(platz(z.turnier));
                }
        }
        // „läuft – Vorrunde, geplant 15:00 Uhr“ statt die Runde zweimal zu nennen.
        const auto mitNaechster = [](const QString &zustand, const QString &n) {
            const QString runde = n.section(QStringLiteral(", "), 0, 0);
            return n.isEmpty()              ? zustand
                   : zustand.endsWith(runde) ? zustand + n.mid(runde.size())
                                             : zustand + QStringLiteral(" (") + n + u')';
        };
        const QString sonst = faelltAus             ? T("fällt aus", "cancelled")
                              : l.wirdGeprueft || !l.beginn.empty() ? zustandsText(t, l)
                              : l.phase == 0    ? wann(t)
                              : l.phase == 1    ? mitNaechster(zustandsText(t, l), naechste)
                                                : QString();
        for (const Meldung &m : t.meldungen) {
            const Starter *s = m.status == Meldestatus::Abgemeldet ? nullptr : starterMitNummer(v_, t, m.startnummer);
            if (!s)
                continue;
            Eintrag &e = nachId[s->id];
            e.s = s;
            const auto it = stand.find(m.startnummer);
            const QString text = it == stand.end() ? sonst : it->second;
            const auto her = herkunft.find(m.startnummer);
            const Turnier &eigenes = her == herkunft.end() ? t : *her->second;
            QString verweis = faelltAus ? htmlTurnierDatei(t) : paarVerweis(t, l, m.startnummer);
            if (imTeil.count(m.startnummer)) // sonst nicht angetreten: Startliste
                verweis = htmlTurnierDatei(mitSeite_.count(eigenes.id) ? eigenes : t) + QStringLiteral("#t%1-teil-%2").arg(eigenes.id).arg(m.startnummer);
            e.turniere << (startnummernVerdeckt(v_, t) ? QStringLiteral("<a href=\"") // R2-DTV-1
                          : QStringLiteral("<strong>") + QString::number(m.startnummer) + QStringLiteral("</strong> <a href=\""))
                              + verweis + QStringLiteral("\">") + h(turnierName(eigenes)) + QStringLiteral("</a>")
                              + (text.isEmpty() ? QString() : QStringLiteral(" <span class=\"verein\">") + h(text) + QStringLiteral("</span>"));
        }
    }
    auto schluesselAus = [](QString k) {
        k = k.toLower().normalized(QString::NormalizationForm_D);
        k.remove(QRegularExpression(QStringLiteral("\\p{Mn}")));
        return k.replace(QStringLiteral("ß"), QStringLiteral("ss"));
    };
    // Nachname zuerst, weil danach sortiert ist.
    auto person = [](const Person &p) { return p.nachname.empty() ? q(p.vorname) : p.vorname.empty() ? q(p.nachname) : q(p.nachname) + QStringLiteral(", ") + q(p.vorname); };
    struct Zeile {
        QString gruppe, schluessel, name; // gruppe: Schlüssel des Vereins oder leer
        const Eintrag *e;
    };
    std::vector<Zeile> liste;
    for (const auto &[id, e] : nachId) {
        const Starter &s = *e.s;
        const QString verein = q(s.verein.name);
        if (nachVereinen && verein.isEmpty())
            continue;
        const QString gruppe = nachVereinen ? schluesselAus(verein) : QString();
        const bool paar = s.art != StarterArt::Team && !s.partner.nachname.empty();
        const bool zwei = paar && s.art == StarterArt::Paar && !s.partnerin.nachname.empty();
        const QString a = paar ? person(s.partner) : q(anzeigename(s));
        const QString b = zwei ? person(s.partnerin) : QString();
        liste.push_back({gruppe, schluesselAus(a), zwei ? a + QStringLiteral(" / ") + b : a, &e});
        if (zwei && !nachVereinen)
            liste.push_back({gruppe, schluesselAus(b), b + QStringLiteral(" / ") + a, &e});
    }
    if (liste.empty())
        return {};
    std::stable_sort(liste.begin(), liste.end(), [](const Zeile &a, const Zeile &b) {
        return std::tie(a.gruppe, a.schluessel) < std::tie(b.gruppe, b.schluessel);
    });
    const QString titel = nachVereinen ? T("Paare nach Vereinen", "Couples by club") : T("Alle Paare A–Z", "All couples A–Z");
    const QString datei = nachVereinen ? kVereine : kPaare;
    QString rumpf, letzte;
    QStringList buchstaben;
    for (std::size_t i = 0; i < liste.size(); ++i) {
        const Zeile &z = liste[i];
        const QString &ordnung = nachVereinen ? z.gruppe : z.schluessel;
        const QChar b = ordnung.isEmpty() ? QChar(u'#') : ordnung.at(0).toUpper();
        const QString buchstabe = b.unicode() < 128 && b.isLetter() ? QString(b) : QStringLiteral("#");
        QString id;
        if (!buchstaben.contains(buchstabe)) {
            buchstaben << buchstabe;
            id = QStringLiteral(" id=\"b-%1\"").arg(buchstabe == QStringLiteral("#") ? QStringLiteral("andere") : buchstabe);
        }
        if (nachVereinen && (i == 0 || z.gruppe != letzte)) {
            const auto anzahl = std::count_if(liste.begin(), liste.end(), [&](const Zeile &x) { return x.gruppe == z.gruppe; });
            rumpf += gruppenzeile(q(z.e->s->verein.name) + QStringLiteral(" (%1)").arg(anzahl), 2);
        }
        letzte = z.gruppe;
        QString zelle = h(z.name);
        if (!nachVereinen && o_.vereine && !z.e->s->verein.name.empty())
            zelle += QStringLiteral("<br><span class=\"verein\">") + h(z.e->s->verein.name) + QStringLiteral("</span>");
        rumpf += QStringLiteral("<tr") + id + QStringLiteral("><td class=\"paar\">") + zelle + QStringLiteral("</td><td class=\"ziele\">")
                 + z.e->turniere.join(QStringLiteral("<br>")) + QStringLiteral("</td></tr>\n");
    }
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(titel);
    if (!nachVereinen)
        s += hinweis(T("Jedes Paar steht unter beiden Nachnamen.", "Each couple is listed under both surnames."));
    if (liste.size() > 20 && buchstaben.size() > 2) {
        s += QStringLiteral("<nav class=\"unterseiten buchstaben\" aria-label=\"%1\"><ul>").arg(T("Anfangsbuchstabe", "Initial letter"));
        for (const QString &b : buchstaben)
            s += QStringLiteral("<li><a href=\"") + datei + QStringLiteral("#b-") + (b == QStringLiteral("#") ? QStringLiteral("andere") : b) + QStringLiteral("\">") + b
                 + QStringLiteral("</a></li>");
        s += QStringLiteral("</ul></nav>\n");
    }
    s += tabelle(titel, QStringLiteral("<tr>") + th(nachVereinen ? T("Paar", "Couple") : paarKopf(), QStringLiteral("paar")) + th(T("Nr., Turnier und Stand", "No., competition and status")) + QStringLiteral("</tr>\n"), rumpf);
    const bool laeuft = std::any_of(lagen.begin(), lagen.end(), [](const auto &x) {
        return x.second.zustand != Turnierzustand::Abgeschlossen && x.second.zustand != Turnierzustand::Ausgefallen;
    });
    return seite(titel, brot(nullptr, titel), s, datei, laeuft);
}

QString Exporter::turnierseite(const Turnier &t, const Lage &l) const
{
    const QString name = turnierName(t);
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(h(name));
    s += kopfangaben(t, l);
    const bool laeuft = l.zustand != Turnierzustand::Abgeschlossen;
    if (l.zustand == Turnierzustand::Ausgefallen) {
        s += hinweis(T("Dieses Turnier fällt aus.", "This competition has been cancelled."));
        return seite(name, brot(nullptr, name), s, htmlTurnierDatei(t));
    }
    s += unterseitenNav(t, l, htmlTurnierDatei(t)) + geprueftHinweis(l);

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
                             .arg(td(h(platzOderStrich(z.turnier)), QStringLiteral("f1")),
                                  td(h(platzOderStrich(z.gesamt)), QStringLiteral("zahl")),
                                  paarZelle(fuehrend, z.startnummer));
            QString teilName;
            for (const Turnier &u : v_.turniere)
                if (u.id == te.turnierId)
                    teilName = turnierName(u);
            x += tabelle(T("Teilergebnis %1", "Partial result %1").arg(teilName), kopf, rumpf);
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
        if (lage(*f).seite && (imUmfang(*f) || behalten_.count(htmlTurnierDatei(*f))))
            s += QStringLiteral("<p><a href=\"") + htmlTurnierDatei(*f) + QStringLiteral("\">")
                 + h(T("Zu „%1“ mit allen Runden", "Go to “%1” with all rounds").arg(turnierName(*f))) + QStringLiteral("</a></p>\n");
        if (zeigt(l, o_.phasen.ergebnis) && l.ergebnisFertig)
            s += teilTabellen(*f, t.id);
        if (zeigt(l, o_.phasen.deckblatt))
            s += offizielle(t);
        return seite(name, brot(nullptr, name), s + regelwerkZeile(t), htmlTurnierDatei(t), laeuft);
    }

    // Führendes Turnier: Die Rangliste enthält auch die Paare der anderen Startgruppe oder -klasse.
    QStringList partner;
    for (const Turnier &u : v_.turniere)
        if (std::find(t.kombination.mitTurnierIds.begin(), t.kombination.mitTurnierIds.end(), u.id) != t.kombination.mitTurnierIds.end())
            partner << turnierName(u);
    const QString gemeinsamMit = partner.join(QStringLiteral(" / "));
    if (!partner.isEmpty()) {
        QString x = h(T("Kombiniertes Turnier: gemeinsam getanzt mit „%1“.", "Combined competition: danced together with “%1”.").arg(gemeinsamMit));
        if (zeigt(l, o_.phasen.ergebnis) && l.ergebnisFertig)
            x += u' ' + h(T("Das Gesamtergebnis führt alle Paare; die Plätze dieses Turniers:", "The overall result lists all couples; the places of this competition:"))
                 + QStringLiteral(" <a href=\"") + htmlTurnierDatei(t) + QStringLiteral("#teilergebnis\">") + T("Teilergebnisse", "Partial results") + QStringLiteral("</a>");
        s += hinweis(x);
    }

    const auto vm = vermerke(t, l);
    const bool mitWertungen = html_ && wertungenZeigen(t, l);
    auto zuDenWertungen = [&](int nr) {
        return mitWertungen ? wertungenDatei(t) + QStringLiteral("#t%1-w-%2").arg(t.id).arg(nr) : QString();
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
    } else if (ranglisteVorhanden(t, l)) {
        const Gesamtergebnis g = zwischenstand ? rangliste(t, l) : nachKlassen(t, rangliste(t, l)); // Sichtung: nicht nach dem Rechenwert
        const std::vector<int> imTurnier = nochImTurnier(t, l);
        const std::map<int, std::string> klassen = sichtungsklassen(t); // Sichtung: Klasse statt Platz
        // Gegliedert nach der erreichten Runde. Letzte Spalte C 16.2.2 (TSO
        // 2027): Zahl der geschlagenen Teilnehmenden je Paar.
        const QString kopf = QStringLiteral("<tr>") + th(istSichtung(t) ? T("Klasse", "Class") : T("Platz", "Rank"), QStringLiteral("f1")) + th(T("Nr.", "No."), QStringLiteral("f2 zahl"))
                             + th(paarKopf(), QStringLiteral("paar")) + th(T("Paare geschlagen", "Couples beaten"), QStringLiteral("zahl umbruch"))
                             + QStringLiteral("</tr>\n");
        QString rumpf, gruppe;
        for (const Ergebniszeile &z : g.zeilen) {
            const bool noch = std::find(imTurnier.begin(), imTurnier.end(), z.startnummer) != imTurnier.end();
            const bool endrunde = z.letzteRunde >= 0 && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(z.letzteRunde)]);
            const QString titel = !noch ? (endrunde ? rundenName(t, z.letzteRunde)
                                                    : T("ausgeschieden %1", "eliminated %1").arg(inRunde(t, z.letzteRunde)))
                                  : l.wirdGeprueft ? T("Ergebnis wird geprüft", "result being checked")
                                  : beendet ? T("%1 ohne Ergebnis", "%1 without result").arg(rundenName(t, l.laufend))
                                            : T("noch im Turnier", "still competing");
            if (titel != gruppe)
                rumpf += gruppenzeile(titel, 4);
            gruppe = titel;
            const auto klasse = klassen.find(z.startnummer);
            const QString platz = noch ? QStringLiteral("–") : klasse != klassen.end() ? q(klasse->second) : platzZelle(z);
            const QString geschlagen = noch || z.geschlagen < 0 ? QStringLiteral("–") : QString::number(z.geschlagen);
            const QString podest = !zwischenstand && !z.platz.ohnePlatz() && z.platz.von <= 3
                                       ? QStringLiteral(" class=\"platz%1\"").arg(z.platz.von)
                                       : QString();
            rumpf += QStringLiteral("<tr id=\"t%1-nr-%2\"%3>").arg(t.id).arg(z.startnummer).arg(podest) + td(h(platz), QStringLiteral("f1"))
                     + QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(z.startnummer)
                     + paarZelle(t, z.startnummer, vermerkVon(vm, z.startnummer), zuDenWertungen(z.startnummer))
                     + td(geschlagen, QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
        }
        s += QStringLiteral("<section aria-labelledby=\"rangliste\">\n<h2 id=\"rangliste\">%1</h2>\n")
                 .arg(!zwischenstand ? (partner.isEmpty() ? T("Ergebnis", "Result")
                                                          : h(T("Gesamtergebnis (gemeinsam mit „%1“)", "Overall result (together with “%1”)").arg(gemeinsamMit)))
                      : beendet && !l.wirdGeprueft ? T("Ergebnis (unvollständig)", "Result (incomplete)")
                                     : T("Zwischenstand nach %1", "Standings after %1").arg(h(rundenName(t, l.laufend - 1))));
        s += tabelle(T("Rangliste", "Ranking"), kopf, rumpf);
        if (zwischenstand && !l.wirdGeprueft)
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(beendet ? h(T("%1: Es liegt kein auswertbares Ergebnis vor; die Paare stehen ohne Platz.",
                                        "No valid result is available for the %1; its couples are listed without a rank.")
                                          .arg(rundenName(t, l.laufend)))
                                  : T("Vorläufig: Paare ohne Platz tanzen noch.", "Provisional: couples without a rank are still competing."));
        if (mitWertungen)
            s += hinweis(T("Ein Klick auf den Namen zeigt alle Wertungen dazu.", "Select a couple to see all of its marks."));
        QStringList ohneKreuze;
        for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri)
            if (istAuswahlrunde(t.runden[static_cast<std::size_t>(ri)]) && ri + 1 < static_cast<int>(t.runden.size())
                && !(istAjsRunde(t.runden[static_cast<std::size_t>(ri)]) && ajsMitSkating(t.runden[static_cast<std::size_t>(ri)].ajs.regeln))
                && !(istAjsRunde(t.runden[static_cast<std::size_t>(ri)]) && ajsBuchstaben(t.runden[static_cast<std::size_t>(ri)].ajs.regeln)) // einzelne Plätze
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
    } else if (l.laufend >= 0 && !l.wirdGeprueft) {
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(beendet ? h(T("%1: Es liegt kein auswertbares Ergebnis vor.", "No valid result is available for the %1.").arg(rundenName(t, 0)))
                              : h(T(l.beginn.empty() ? "%1 läuft; ein Zwischenstand liegt noch nicht vor." : "Das Turnier hat noch nicht begonnen. Zuerst: %1.",
                                l.beginn.empty() ? "%1 in progress; no standings yet." : "The competition has not started yet. First: %1.")
                                  .arg(laufendeRunde(t, l))));
    } else if (t.runden.empty()) {
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(T("Das Turnier hat noch nicht begonnen.", "The competition has not started yet."));
    }

    // Endrunde mit Plätzen je Tanz; Großes vor Kleinem Finale.
    for (int ri = static_cast<int>(t.runden.size()) - 1; ergebnisZeigen && !l.wirdGeprueft && ri >= 0; --ri) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (!istPlatzierungsrunde(r))
            continue;
        if (istSichtung(t) && l.ergebnisFertig)
            continue; // Plätze und Punkte bleiben intern (TAF K.2, D.9.2), die Klassen stehen oben
        const QString anker = ri + 1 == static_cast<int>(t.runden.size()) ? QStringLiteral("endrunde") : QStringLiteral("endrunde-%1").arg(ri + 1);
        s += QStringLiteral("<section aria-labelledby=\"%1\">\n<h2 id=\"%1\">").arg(anker)
             + h(l.ergebnisFertig ? rundenName(t, ri) : laufendeRunde(t, l)) + QStringLiteral("</h2>\n");
        const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
        if (!l.ergebnisFertig || !e.auswertbar) {
            // Ob die Endrunde schon ausgewertet ist, verrät die Seite nicht.
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n</section>\n")
                     .arg(beendet ? T("Das Ergebnis liegt nicht vor.", "The result is not available.")
                          : l.wartetAufAbschluss
                              ? T("Das Ergebnis steht hier, sobald das Turnier abgeschlossen ist.",
                                  "The result will be shown here once the competition is closed.")
                              : T("Das Ergebnis liegt noch nicht vor.", "No result yet."));
            break;
        }
        const auto &taenze = effektiveTaenze(t, r);
        QString kopf = QStringLiteral("<tr>%1%2%3").arg(th(T("Platz", "Rank"), QStringLiteral("f1")),
                                                     th(T("Nr.", "No."), QStringLiteral("f2 zahl")), th(T("Paar", "Couple"), QStringLiteral("kurz")));
        kopf += th(T("Summe", "Total"), QStringLiteral("zahl"));
        for (const auto &d : taenze)
            kopf += QStringLiteral("<th scope=\"col\" class=\"zahl\"><abbr title=\"%1\">%2</abbr></th>").arg(h(begriff(d)), h(tanzKuerzel(d)));
        kopf += QStringLiteral("</tr>\n");
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, regelnDesTurniers(v_, t));
        QString rumpf;
        bool mitD = false;
        for (const Ergebniszeile &z : g.zeilen) {
            if (z.letzteRunde != ri)
                continue;
            const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
            if (it == r.startnummern.end())
                continue;
            const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
            QString zeile = QStringLiteral("<tr id=\"t%1-er-%2\">").arg(t.id).arg(z.startnummer);
            const bool dq = z.status == Ergebnisstatus::Disqualifiziert && !z.platz.ohnePlatz(); // WDSF: Letzter der Runde
            mitD |= dq;
            zeile += td(h(platzZelle(z)), QStringLiteral("f1"));
            zeile += QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(z.startnummer);
            zeile += td(h(kurzName(t, z.startnummer)), QStringLiteral("kurz"));
            const auto oderLeer = [this](double x) { return x > 0 ? zahl(x) : QString(); }; // vor der Runde zurückgezogen
            zeile += td(h(e.ergebnis.plaetze[i].summe > 0 ? endrundenzahl(r, e.ergebnis.plaetze[i].summe) : QString()), QStringLiteral("zahl"));
            for (std::size_t d = 0; d < taenze.size(); ++d)
                zeile += td(h(oderLeer(e.ergebnis.tanzplaetze[d][i])), QStringLiteral("zahl"));
            zeile += QStringLiteral("</tr>\n");
            rumpf += zeile;
        }
        s += tabelle(T("Plätze je Tanz", "Places per dance"), kopf, rumpf, QStringLiteral("eng"));
        if (mitD)
            s += hinweis(T("D = disqualifiziert, letzter Platz der Runde; die übrigen Paare rücken auf.",
                           "DQ = disqualified, last place of the round; the other couples move up."));
        s += tanzLegende(taenze);
        if (istAjsRunde(r) && ajsMitSkating(r.ajs.regeln))
            s += hinweis(T("Absolute Wertung (WDSF): Die Punkte werden je Wertungsrichter und Kriterium zu Plätzen, gewertet nach dem Skatingsystem. Einzelwertungen werden nicht veröffentlicht.",
                           "Absolute judging system (WDSF): scores become places per adjudicator and criterion, evaluated by the skating system. Individual marks are not published."));
        else if (istAjsRunde(r))
            s += hinweis(T("Absolute Wertung (WDSF): veröffentlicht werden Platz und Punkte, nicht die Einzelwertungen.",
                           "Absolute judging system (WDSF): places and points are published, not the individual marks."));
        bool r10 = false, r11 = false, geteilt = false;
        for (const auto &p : e.ergebnis.plaetze) {
            r10 |= p.regel == 10;
            r11 |= p.regel == 11;
        }
        // Geteilt nur, was es im Ergebnis noch ist (eine Stichrunde trennt).
        for (const Ergebniszeile &z : g.zeilen)
            geteilt |= z.letzteRunde == ri && z.platz.bis > z.platz.von;
        if (r10 || r11)
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(istAjsRunde(r) && ajsMitSkating(r.ajs.regeln) ? T("Bei gleicher Summe nach Skating-Regel 10/11 entschieden.", "Ties in the total decided by skating rules 10/11.")
                                         : T("Bei gleicher Summe nach Skating-Regel 10/11 entschieden (siehe Wertungstabelle).",
                                             "Ties in the total decided by skating rules 10/11 (see marks)."));
        if (geteilt)
            s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                     .arg(T("Geteilter Platz: auch Regel 11 trennt die Paare nicht.", "Shared place: rule 11 does not separate the couples."));
        // Stichrunden (kern/stichrunde.h): Ergebnis als Vermerk. Deutsch der Satz
        // des Kerns (unverändert), Englisch aus stichrundenBericht wie im Druck.
        for (const Stichrunde &st : t.stichrunden)
            if (const QString x = zurRunde(t, st, ri) ? stichrundenVermerk(t, st) : QString(); !x.isEmpty())
                s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(h(x));
        s += QStringLiteral("</section>\n");
    }

    const bool battle = istBattle(t);
    if (ergebnisZeigen && !t.runden.empty() && !istAjsRunde(t.runden.back()))
        s += erklaerung({battle ? erklaerungSetzliste() : erklaerungKreuze(), battle ? erklaerungBattle() : erklaerungEndrunde(),
                         T("%1 sagt, wie viele Paare dieses Turniers schlechter platziert sind.",
                           "%1 is the number of couples in this competition ranked behind the couple.")
                             .arg(T("„", "“") + T("Paare geschlagen", "Couples beaten") + T("“", "”")), // der Spaltenkopf, auch mit „Crews“
                         erklaerungKlassen(t)});
    if (zeigt(l, o_.phasen.deckblatt))
        s += offizielle(t);
    return seite(name, brot(nullptr, name), s + regelwerkZeile(t), htmlTurnierDatei(t), laeuft);
}

QString Exporter::startlistenseite(const Turnier &t, const Lage &l) const
{
    const QString titel = T("Startliste", "Start list");
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t)), h(titel));
    s += unterzeile(t) + unterseitenNav(t, l, startlisteDatei(t));
    std::vector<const Meldung *> ml;
    for (const auto &m : t.meldungen)
        ml.push_back(&m);
    // R2-DTV-1: Bei DM, Deutschland-Cup und Rangliste stehen vor dem Start keine Startnummern im Netz.
    const bool verdeckt = startnummernVerdeckt(v_, t);
    std::stable_sort(ml.begin(), ml.end(), [&](const Meldung *a, const Meldung *b) {
        if (!verdeckt)
            return a->startnummer < b->startnummer;
        const Starter *x = findeStarter(v_, a->starterId), *y = findeStarter(v_, b->starterId);
        return x && y && std::tie(x->partner.nachname, x->partner.vorname) < std::tie(y->partner.nachname, y->partner.vorname);
    });
    QString rumpf;
    int anzahl = 0;
    for (const Meldung *m : ml) {
        QString vermerk;
        if (m->status == Meldestatus::Abgemeldet)
            continue; // öffentlich steht nur, wer gemeldet ist
        ++anzahl;
        if (m->anwesenheit == Anwesenheit::FehltEntschuldigt || m->anwesenheit == Anwesenheit::FehltUnentschuldigt) {
            vermerk = T("nicht am Start", "not starting");
        } else if (m->status == Meldestatus::Nachgemeldet) {
            vermerk = T("nachgemeldet", "late entry");
        }
        if (verdeckt)
            rumpf += QStringLiteral("<tr>%1</tr>\n").arg(paarZelle(t, m->startnummer, vermerk));
        else
            rumpf += QStringLiteral("<tr id=\"t%1-sl-%2\"><th scope=\"row\" class=\"f1 zahl\">%2</th>%3</tr>\n")
                         .arg(t.id)
                         .arg(m->startnummer)
                         .arg(paarZelle(t, m->startnummer, vermerk));
    }
    s += tabelle(titel,
                 QStringLiteral("<tr>%1%2</tr>\n").arg(verdeckt ? QString() : th(T("Nr.", "No."), QStringLiteral("f1 zahl")), th(paarKopf(), QStringLiteral("paar"))),
                 rumpf);
    s += hinweis(T("%1 Paare gemeldet.", "%1 couples entered.").arg(anzahl));
    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s, startlisteDatei(t), l.phase < 2);
}

QString Exporter::kreuzrundenseite(const Turnier &t, const Lage &l, int ri) const
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const QString titel = rundenName(t, ri);
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t)), h(titel));
    s += unterzeile(t) + unterseitenNav(t, l, rundeDatei(t, ri));
    if (feldZurueckgehalten(t, ri, regelnDesTurniers(v_, t)) || (l.wirdGeprueft && ri > l.laufend)) // OP-1: auch das Feld selbst
        return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel),
                     s + hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked.")), rundeDatei(t, ri), true);

    // OP-1: Passt das gespeicherte Feld nicht mehr zu den Wertungen, nennt die Seite kein „weiter“.
    const bool widerspruch = !folgefeldWarnung(t, ri, regelnDesTurniers(v_, t)).empty();
    if (widerspruch)
        s += hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked."));
    const bool weiterBekannt = !widerspruch && ri + 1 < static_cast<int>(t.runden.size());
    const std::vector<int> naechste = weiterBekannt ? feldDerGewaehlten(t, ri) : std::vector<int>{};
    // Folgt eine Hoffnungsrunde, ein Kleines Finale oder eine Platzierungsrunde, tanzen die Übrigen dort noch.
    const bool hoffnung = folgtHoffnungsrunde(t, ri);
    const std::vector<int> zweite = rundenDerUebrigen(t, ri);
    const auto rundeImSatz = [&](int folge) {
        const QString name = folge >= 0 ? rundenName(t, folge) : T("nächste Runde", "next round");
        return en_ ? name : QString::fromStdString(rundeMitArtikel(name.toStdString()));
    };
    const auto zielname = [&] { return rundeImSatz(rundeDerGewaehlten(t, ri)); };
    auto kommtWeiter = [&](int nr) { return std::find(naechste.begin(), naechste.end(), nr) != naechste.end(); };
    // Gruppe in der Tabelle: 0 weiter, dann je Runde der Übrigen eine, zuletzt die Ausgeschiedenen.
    const int gruppeAus = static_cast<int>(zweite.size()) + 1;
    auto gruppeVon = [&](int nr) {
        if (kommtWeiter(nr))
            return 0;
        for (std::size_t g = 0; g < zweite.size(); ++g)
            if (const auto &feld = t.runden[static_cast<std::size_t>(zweite[g])].startnummern; std::find(feld.begin(), feld.end(), nr) != feld.end())
                return static_cast<int>(g) + 1;
        return gruppeAus;
    };
    // Bis die nächste Runde feststeht, keine Kreuze und keine Teilsummen –
    // auch dann nicht, wenn schon alle Zettel eingegeben sind.
    const bool ajs = istAjsRunde(r);
    std::vector<int> summen = wertungskreuze(t, r); // entscheidet; beim Diamond Cup mit der Runde davor
    const bool summiert = !ajs && !r.kreuzeAusRunden.empty();
    const bool punkte = ajs && !ajsMitSkating(r.ajs.regeln); // AJS 24 zählt Kreuze
    const bool battle = r.begegnungen; // K.-o.: Stimmen je Paarung (TAF E.1.7.4)
    const auto kreuzwort = [&] { return battle ? T("Stimmen", "Votes") : T("Kreuze", "Marks"); };
    std::vector<bool> hinten(r.startnummern.size(), false); // AJS: Rückzug/DQ, ohne Punkte
    bool liegenVor = kreuzeLiegenVor(r);
    if (ajs) {
        // AJS: Punkte statt Kreuze, keine Einzelwertungen (Annahme AJS-A6/A9).
        const Rundenergebnis e = werteRunde(t, r);
        liegenVor = e.auswertbar && e.starter.size() == r.startnummern.size();
        summen.assign(r.startnummern.size(), 0);
        for (std::size_t i = 0; liegenVor && i < e.starter.size(); ++i) {
            summen[i] = e.starter[i].letzter ? 0 : e.starter[i].rangschluessel;
            hinten[i] = e.starter[i].letzter;
        }
    }
    const bool offen = !rundeEntschieden(t, l, ri);
    const bool kreuze = liegenVor && !offen;

    QString dl = QStringLiteral("<dl class=\"angaben\">\n");
    dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(T("Paare", "Couples")).arg(gestartetePaare(t, r));
    if (r.zuQualifizieren > 0 && !battle && !(ajs && ajsBuchstaben(r.ajs.regeln)))
        dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n")
                  .arg(T("Kreuzvorgabe", "Marks required"), (ajs && !punkte ? T("%1 je Wertungsrichter, Tanz und Kriterium", "%1 per adjudicator, dance and criterion")
                                      : T("%1 je Wertungsrichter und Tanz", "%1 per adjudicator and dance")).arg(r.zuQualifizieren));
    if (weiterBekannt) {
        QString weiter = T("%1 Paare in %2", "%1 couples to the %2").arg(naechste.size()).arg(zielname());
        const auto von = std::count_if(naechste.begin(), naechste.end(), [&](int nr) {
            return std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end();
        });
        if (von < static_cast<std::ptrdiff_t>(naechste.size())) // gesetzte Paare, Nachrücker
            weiter += T(", davon %1 aus dieser Runde", ", %1 of them from this round").arg(von);
        if (kreuze && !punkte && !battle) {
            int grenze = -1;
            for (std::size_t i = 0; i < r.startnummern.size() && i < summen.size(); ++i)
                if (kommtWeiter(r.startnummern[i]) && (grenze < 0 || summen[i] < grenze))
                    grenze = summen[i];
            if (grenze >= 0)
                weiter += T(" (ab %1 Kreuzen)", " (from %1 marks)").arg(grenze);
        }
        if (const std::size_t direkt = direktQualifizierte(t, ri).size(); direkt > 0)
            weiter += T(", dazu %1 direkt qualifiziert", ", plus %1 qualified directly").arg(direkt);
        if (hoffnung)
            weiter += T(", %1 in die Hoffnungsrunde", ", %1 to the redance").arg(t.runden[static_cast<std::size_t>(ri) + 1].startnummern.size());
        else
            for (int j : zweite)
                weiter += T(", %1 in %2", ", %1 to the %2").arg(t.runden[static_cast<std::size_t>(j)].startnummern.size()).arg(rundeImSatz(j));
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
        if (const int x = gruppeVon(r.startnummern[a]), y = gruppeVon(r.startnummern[b]); weiterBekannt && x != y)
            return x < y;
        if (kreuze && summeVon(a) != summeVon(b))
            return summeVon(a) > summeVon(b);
        return r.startnummern[a] < r.startnummern[b];
    });

    const bool nurSummen = r.eingabeart == Eingabeart::Kreuzsumme;
    const auto ew = effektiveKreuze(r);
    const auto &taenze = effektiveTaenze(t, r);
    const bool jeTanz = kreuze && !nurSummen && !ajs;

    // Plätze aus der gemeinsamen Rangliste: gleiche Zahlen wie auf der Turnierseite.
    std::map<int, Platzbereich> plaetze;
    if (weiterBekannt && ranglisteVorhanden(t, l))
        for (const Ergebniszeile &z : rangliste(t, l).zeilen)
            if (z.letzteRunde == ri)
                plaetze[z.startnummer] = z.platz;
    const auto vm = vermerke(t, l);

    // Summe und Ausgang vor den Tänzen: auf dem Handy ohne Wischen sichtbar.
    const bool platzSpalte = weiterBekannt && !plaetze.empty();
    QString kopf = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 zahl")) + th(paarKopf(), QStringLiteral("paar"));
    if (kreuze)
        kopf += th(punkte ? T("Punkte", "Points") : kreuzwort(), QStringLiteral("zahl"));
    if (platzSpalte)
        kopf += th(T("Platz", "Rank"), QStringLiteral("ausgang"));
    if (jeTanz)
        for (const auto &d : taenze)
            kopf += QStringLiteral("<th scope=\"col\" class=\"zahl\"><abbr title=\"%1\">%2</abbr></th>").arg(h(begriff(d)), h(tanzKuerzel(d)));
    kopf += QStringLiteral("</tr>\n");
    const int spalten = 2 + (kreuze ? 1 : 0) + (platzSpalte ? 1 : 0) + (jeTanz ? static_cast<int>(taenze.size()) : 0);
    QString rumpf;
    int letzteGruppe = -1;
    for (std::size_t i : ordnung) {
        const int nr = r.startnummern[i];
        const bool weiter = weiterBekannt && kommtWeiter(nr);
        const int gruppe = gruppeVon(nr);
        const int zweiteRunde = gruppe > 0 && gruppe < gruppeAus ? zweite[static_cast<std::size_t>(gruppe) - 1] : -1;
        if (weiterBekannt && letzteGruppe != gruppe) {
            letzteGruppe = gruppe;
            rumpf += gruppenzeile(weiter               ? T("weiter in %1", "advanced to the %1").arg(zielname())
                                  : zweiteRunde < 0    ? T("ausgeschieden", "eliminated")
                                  : hoffnung           ? T("in der Hoffnungsrunde", "in the redance")
                                                       : T("weiter in %1", "advanced to the %1").arg(rundeImSatz(zweiteRunde)),
                                  spalten);
        }
        QString z = QStringLiteral("<tr id=\"t%1-r%2-%3\"%4><th scope=\"row\" class=\"f1 zahl\">%3</th>")
                        .arg(t.id)
                        .arg(ri + 1)
                        .arg(nr)
                        .arg(!weiterBekannt || zweiteRunde >= 0 ? QString() : weiter ? QStringLiteral(" class=\"weiter\"") : QStringLiteral(" class=\"aus\""));
        z += paarZelle(t, nr, weiter ? QString() : vermerkVon(vm, nr));
        if (kreuze)
            z += td(ajs ? (hinten[i] ? QStringLiteral("–") : punkte ? h(ajsPunkteText(summeVon(i))) : QString::number(summeVon(i))) : q(wertungskreuzeText(t, r, nr)), QStringLiteral("zahl"));
        if (platzSpalte) {
            const auto p = plaetze.find(nr);
            z += td(weiter ? T("weiter", "advanced") : zweiteRunde >= 0 ? h(rundenName(t, zweiteRunde)) : p == plaetze.end() ? QStringLiteral("–") : h(platzOderStrich(p->second)),
                    QStringLiteral("ausgang"));
        }
        if (jeTanz)
            for (std::size_t d = 0; d < taenze.size(); ++d) {
                int k = 0;
                if (d < ew.size() && i < ew[d].size())
                    for (int x : ew[d][i])
                        k += x ? 1 : 0;
                z += td(QString::number(k), QStringLiteral("zahl"));
            }
        rumpf += z + QStringLiteral("</tr>\n");
    }
    s += QStringLiteral("<section aria-labelledby=\"kreuze\">\n<h2 id=\"kreuze\">%1</h2>\n")
             .arg(!kreuze ? T("Teilnehmer", "Couples") : punkte ? T("Punkte", "Points") : kreuzwort());
    if (offen)
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Die Wertungen stehen hier, sobald die nächste Runde feststeht.",
                        "The marks will be shown here once the next round has been decided."));
    else if (!kreuze)
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(T("Die Wertungen dieser Runde liegen nicht vor.", "The marks of this round are not available."));
    if (kreuze && summiert)
        s += hinweis(T("Für Weiterkommen und Platz zählen die Kreuze aus %1 Runden zusammen. In Klammern stehen die der einzelnen Runden.",
                       "The marks of %1 rounds count together for qualifying and ranking. The marks of each round are given in brackets.")
                         .arg(r.kreuzeAusRunden.size() + 1));
    s += tabelle(kreuze ? punkte ? T("Punkte je Paar", "Points per couple") : battle ? T("Stimmen je Paar", "Votes per couple") : T("Kreuze je Paar", "Marks per couple") : T("Paare der Runde", "Couples of the round"), kopf, rumpf, QStringLiteral("eng"));
    if (weiterBekannt && !liegenVor && letzteGruppe == gruppeAus)
        s += hinweis(T("Die ausgeschiedenen Paare teilen sich den Platzbereich der Runde.",
                       "The eliminated couples share the range of places of the round."));
    if (jeTanz)
        s += tanzLegende(taenze);
    if (kreuze && !ajs)
        s += erklaerung({battle ? erklaerungBattle() : erklaerungKreuze()});
    if (kreuze && nurSummen && !ajs)
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Erfasst wurde nur die Kreuzsumme je Paar; Einzelkreuze liegen nicht vor.",
                        "Only the total per couple was recorded; individual marks are not available."));
    if (!r.ausfaelle.empty())
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(battle ? T("Ausgefallene Paare erhalten keine Stimme.", "Couples who dropped out receive no votes.")
                             : T("Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz.",
                                 "Couples who dropped out receive no marks from the affected dance on."));
    s += QStringLiteral("</section>\n");

    // Einzelkreuze je Wertungsrichter.
    if (jeTanz && einzelwertungen(t) && !ew.empty()) {
        const int wr = ew[0].empty() ? 0 : static_cast<int>(ew[0][0].size());
        QStringList namen;
        const QStringList kennung = wrKennungen(t, r, wr, &namen);
        std::vector<std::size_t> nachNr(r.startnummern.size());
        for (std::size_t i = 0; i < nachNr.size(); ++i)
            nachNr[i] = i;
        std::sort(nachNr.begin(), nachNr.end(), [&](std::size_t a, std::size_t b) { return r.startnummern[a] < r.startnummern[b]; });
        s += QStringLiteral("<section aria-labelledby=\"einzel\">\n<h2 id=\"einzel\">%1</h2>\n")
                 .arg(battle ? T("Stimmen je Wertungsrichter", "Votes per adjudicator") : T("Kreuze je Wertungsrichter", "Marks per adjudicator"));
        for (std::size_t d = 0; d < ew.size() && d < taenze.size(); ++d) {
            QString k = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 nr"));
            for (int w = 0; w < wr; ++w)
                k += QStringLiteral("<th scope=\"col\" class=\"mitte\"><abbr title=\"%1\">%2</abbr></th>")
                         .arg(h(namen[w].isEmpty() ? kennung[w] : namen[w]), h(kennung[w]));
            k += th(T("Summe", "Total"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
            QString b;
            std::vector<int> jeWr(static_cast<std::size_t>(wr), 0);
            for (std::size_t i : nachNr) {
                QString z = QStringLiteral("<tr>") + nummerMitName(t, r.startnummern[i]);
                int summe = 0;
                for (int w = 0; w < wr; ++w) {
                    const bool x = i < ew[d].size() && w < static_cast<int>(ew[d][i].size()) && ew[d][i][static_cast<std::size_t>(w)];
                    z += x ? QStringLiteral("<td class=\"mitte\">×</td>") : QStringLiteral("<td class=\"mitte\"></td>");
                    summe += x;
                    jeWr[static_cast<std::size_t>(w)] += x;
                }
                b += z + td(QString::number(summe), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
            }
            QString fuss = QStringLiteral("<tr class=\"summe\"><th scope=\"row\" class=\"f1 nr\">") + T("Summe", "Total") + QStringLiteral("</th>");
            int gesamt = 0;
            for (int w = 0; w < wr; ++w) {
                fuss += td(QString::number(jeWr[static_cast<std::size_t>(w)]), QStringLiteral("mitte"));
                gesamt += jeWr[static_cast<std::size_t>(w)];
            }
            b += fuss + td(QString::number(gesamt), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
            s += tabelle(begriff(taenze[d]), k, b, QStringLiteral("eng"));
        }
        QStringList wrNamen;
        for (int w = 0; w < wr; ++w)
            wrNamen << (namen[w].isEmpty() ? kennung[w] : kennung[w] + QStringLiteral(": ") + namen[w]);
        s += QStringLiteral("<p class=\"hinweis\">%1 %2</p>\n</section>\n").arg(T("Wertungsrichter:", "Adjudicators:"), h(wrNamen.join(QStringLiteral("; "))));
    }

    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s, rundeDatei(t, ri), offen);
}

// Alle Wertungen eines Paares über alle Runden auf einen Blick, je Paar eine
// kleine Tabelle in der Reihenfolge der Rangliste. Gezeigt wird je Runde nur,
// was auch ihre eigene Seite zeigt.
QString Exporter::wertungenseite(const Turnier &t, const Lage &l) const
{
    const QString titel = T("Wertungen je Paar", "Marks per couple");
    QString s = QStringLiteral("<h1>") + h(turnierName(t)) + QStringLiteral(" – ") + h(titel) + QStringLiteral("</h1>\n");
    s += unterzeile(t) + unterseitenNav(t, l, wertungenDatei(t)) + geprueftHinweis(l);

    struct Sicht {
        int ri;
        bool endrunde;
        QStringList kennung;
        std::vector<std::vector<std::vector<int>>> w;
        std::vector<int> summen;
        std::vector<int> rang; // wonach entschieden wurde: summen, beim Diamond Cup mit der Runde davor
        Endrundenauswertung e;
    };
    std::vector<Sicht> sichten;
    std::vector<std::string> taenze;
    for (int ri = static_cast<int>(t.runden.size()) - 1; ri >= 0; --ri) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (istAjsRunde(r))
            continue;
        Sicht x;
        x.ri = ri;
        x.endrunde = !istAuswahlrunde(r);
        if (x.endrunde) {
            if (!endrundentabelleZeigen(t, l, r))
                continue;
            x.e = werteEndrundeImTurnier(t, r);
            if (!x.e.auswertbar)
                continue;
            x.w = x.e.wertungen;
        } else {
            if (!zeigt(l, o_.phasen.runden) || !rundeEntschieden(t, l, ri) || !kreuzeLiegenVor(r))
                continue;
            x.summen = kreuzsummenDerRunde(r);
            x.rang = wertungskreuze(t, r);
            if (r.eingabeart == Eingabeart::Einzelkreuze)
                x.w = effektiveKreuze(r);
        }
        const int wr = !x.w.empty() && !x.w[0].empty() ? static_cast<int>(x.w[0][0].size()) : 0;
        x.kennung = wrKennungen(t, r, wr);
        for (const auto &d : effektiveTaenze(t, r))
            if (std::find(taenze.begin(), taenze.end(), d) == taenze.end())
                taenze.push_back(d);
        sichten.push_back(std::move(x));
    }
    auto kurz = [&](int ri) {
        const QString lang = rundenName(t, ri);
        const bool finale = istPlatzierungsrunde(t.runden[static_cast<std::size_t>(ri)]);
        const QString nr = lang.section(u'.', 0, 0);
        QString anfang; // „Semi-final“ → „SF“
        for (const QString &wort : lang.split(QRegularExpression(QStringLiteral("[ -]")), Qt::SkipEmptyParts))
            anfang += wort.at(0).toUpper();
        return lang == T("Endrunde", "Final")                                    ? T("ER", "F")
               : ri == 0 && !finale                                              ? T("VR", "1R")
               : lang.endsWith(QStringLiteral(". Zwischenrunde"))                ? nr + QStringLiteral(". ZR")
               : lang.startsWith(QStringLiteral("Intermediate round "))          ? lang.mid(19) + QStringLiteral("I")
               : lang.contains(QStringLiteral("Zwischenrunde"))                  ? QStringLiteral("ZR")
               : lang == QStringLiteral("Halbfinale")                            ? QStringLiteral("HF")
               : lang == QStringLiteral("Viertelfinale")                         ? QStringLiteral("VF")
               : lang == QStringLiteral("Hoffnungsrunde")                        ? QStringLiteral("HR")
               : lang == QStringLiteral("Kleines Finale")                        ? QStringLiteral("KF")
               : lang == QStringLiteral("Großes Finale")                         ? QStringLiteral("GF")
               : en_                                                             ? anfang
                                                                                 : lang.left(6);
    };
    auto kurzeRunde = [&](int ri) {
        return QStringLiteral("<abbr title=\"") + h(rundenName(t, ri)) + QStringLiteral("\">") + h(kurz(ri)) + QStringLiteral("</abbr>");
    };
    // Wie viele Kreuze zum Weiterkommen nötig waren (kleinste Summe unter den Weitergekommenen).
    auto noetig = [&](const Sicht &x) {
        if (x.endrunde || x.ri + 1 >= static_cast<int>(t.runden.size()))
            return -1;
        const Runde &r = t.runden[static_cast<std::size_t>(x.ri)];
        if (r.begegnungen)
            return -1; // je Paarung, keine gemeinsame Grenze
        const std::vector<int> weiter = feldDerGewaehlten(t, x.ri);
        int grenze = -1;
        for (std::size_t i = 0; i < r.startnummern.size() && i < x.rang.size(); ++i)
            if (std::find(weiter.begin(), weiter.end(), r.startnummern[i]) != weiter.end() && (grenze < 0 || x.rang[i] < grenze))
                grenze = x.rang[i];
        return grenze;
    };
    const bool battle = istBattle(t);
    s += hinweis(battle ? T("K.-o.-Runden: Zahl der Stimmen, darunter die Wertungsrichter, von denen sie kommen („alle“ = jeder). "
                            "Battle um Platz 1 oder 3: Platz, darunter die Wertungsrichter und ihre Plätze.",
                            "Knock-out rounds: number of votes, below the adjudicators who voted for the couple (“all” = every one). "
                            "Battle for place 1 or 3: place, below the adjudicators and the places they gave.")
                        : T("Kreuzrunden: Zahl der Kreuze, darunter die Wertungsrichter, von denen sie kommen („alle“ = jeder). "
                   "Endrunde: Platz im Tanz, darunter die Wertungsrichter und ihre Plätze. Kreuze: viele sind gut. Plätze: eine kleine Summe ist gut.",
                   "Preliminary rounds: number of marks, below the adjudicators who marked the couple (“all” = every one). Final: place in the dance, below "
                   "the adjudicators and the places they gave. Marks: more is better. Places: a lower total is better."));
    // Wer hinter den Kennungen steht: alle Wertungsrichter, auch ersetzte.
    QStringList wr;
    std::vector<int> ids = t.wertungsrichterIds;
    for (int id : ehemaligeWertungsrichter(t))
        ids.push_back(id);
    for (std::size_t i = 0; i < ids.size(); ++i)
        if (const Wertungsrichter *w = findeWertungsrichter(v_, ids[i]))
            wr << (w->kennung.empty() ? q(wrKennung(static_cast<int>(i))) : q(w->kennung)) + QStringLiteral(": ") + q(w->name);
    if (!wr.isEmpty())
        s += hinweis(T("Wertungsrichter:", "Adjudicators:") + u' ' + h(wr.join(QStringLiteral("; "))));
    QStringList kuerzel;
    for (const Sicht &x : sichten)
        kuerzel.prepend(kurz(x.ri) + QStringLiteral(" = ") + rundenName(t, x.ri));
    s += hinweis(h(kuerzel.join(QStringLiteral(", ")))) + tanzLegende(taenze);
    const auto vm = vermerke(t, l);
    const Gesamtergebnis g = rangliste(t, l);
    const std::vector<int> imTurnier = nochImTurnier(t, l);
    for (const Ergebniszeile &z : g.zeilen) {
        const bool noch = std::find(imTurnier.begin(), imTurnier.end(), z.startnummer) != imTurnier.end();
        const QString stelle = noch && l.wirdGeprueft ? T("Ergebnis wird geprüft", "result being checked")
                               : noch ? (l.zustand == Turnierzustand::Abgeschlossen ? QStringLiteral("–") : T("noch im Turnier", "still competing"))
                               : z.platz.ohnePlatz() ? T("ohne Platz", "without rank")
                                                     : T("Platz %1", "Rank %1").arg(platz(z.platz));
        QString rumpf;
        for (const Sicht &x : sichten) {
            const Runde &r = t.runden[static_cast<std::size_t>(x.ri)];
            const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
            if (it == r.startnummern.end())
                continue;
            const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
            const auto &rt = effektiveTaenze(t, r);
            QString zeile = QStringLiteral("<tr><th scope=\"row\">") + kurzeRunde(x.ri) + QStringLiteral("</th>");
            // Nur mehrstellige Angaben brauchen einen Abstand (spart Breite).
            const bool lang = x.endrunde ? r.startnummern.size() > 9
                                         : std::any_of(x.kennung.begin(), x.kennung.end(), [](const QString &k) { return k.size() > 1; });
            const bool einKennzeichen = std::all_of(x.kennung.begin(), x.kennung.end(), [](const QString &k) { return k.size() == 1; });
            for (const auto &tanz : taenze) {
                const auto d = static_cast<std::size_t>(std::find(rt.begin(), rt.end(), tanz) - rt.begin());
                if (d >= x.w.size() || i >= x.w[d].size()) {
                    zeile += td(QString(), QStringLiteral("mitte"));
                    continue;
                }
                QStringList einzeln;
                int kreuze = 0;
                for (std::size_t w = 0; w < x.w[d][i].size(); ++w) {
                    const int wert = x.w[d][i][w];
                    if (x.endrunde)
                        einzeln << QString::number(wert);
                    else if (wert) {
                        einzeln << x.kennung.value(static_cast<int>(w));
                        ++kreuze;
                    }
                }
                const bool alle = !x.endrunde && kreuze > 1 && kreuze == static_cast<int>(x.w[d][i].size());
                zeile += td(QStringLiteral("<strong>") + (x.endrunde ? h(zahl(x.e.ergebnis.tanzplaetze[d][i])) : QString::number(kreuze))
                                + QStringLiteral("</strong><br>")
                                + (x.endrunde && !lang && einKennzeichen ? QStringLiteral("<span class=\"einzeln wr\">") + h(x.kennung.join(QString()))
                                                                               + QStringLiteral("</span><br>")
                                                                         : QString())
                                + QStringLiteral("<span class=\"einzeln\">") + (alle ? T("alle", "all") : h(einzeln.join(lang ? QStringLiteral(" ") : QString())))
                                + QStringLiteral("</span>"),
                            QStringLiteral("mitte"));
            }
            zeile += td((x.endrunde ? h(endrundenzahl(t.runden[static_cast<std::size_t>(x.ri)], x.e.ergebnis.plaetze[i].summe)) : QString::number(i < x.summen.size() ? x.summen[i] : 0))
                            + QStringLiteral("<br><span class=\"einzeln\">") + (x.endrunde ? T("Plätze", "places") : battle ? T("Stimmen", "votes") : T("Kreuze", "marks"))
                            + (!x.endrunde && !r.kreuzeAusRunden.empty() && i < x.rang.size() ? QStringLiteral("<br>") + T("zusammen %1", "total %1").arg(x.rang[i]) : QString()) + QStringLiteral("</span>"),
                        QStringLiteral("zahl"));
            rumpf += zeile + QStringLiteral("</tr>\n");
            const int summe = i < x.rang.size() ? x.rang[i] : 0;
            if (const int grenze = noch || z.letzteRunde != x.ri ? -1 : noetig(x); grenze > summe)
                rumpf += QStringLiteral("<tr class=\"aus\"><td colspan=\"%1\">").arg(taenze.size() + 2)
                         + h((r.kreuzeAusRunden.empty() ? T("Ausgeschieden %1: %2 Kreuze, zum Weiterkommen waren %3 nötig.", "Eliminated %1: %2 marks, %3 were needed to advance.")
                                                        : T("Ausgeschieden %1: zusammen %2 Kreuze, zum Weiterkommen waren %3 nötig.", "Eliminated %1: %2 marks in total, %3 were needed to advance."))
                                 .arg(inRunde(t, x.ri)).arg(summe).arg(grenze))
                         + QStringLiteral("</td></tr>\n");
        }
        s += QStringLiteral("<table class=\"liste karte\" id=\"t%1-w-%2\">\n<caption>").arg(t.id).arg(z.startnummer);
        s += h(stelle) + QStringLiteral(" · ") + T("Nr. %1", "No. %1").arg(z.startnummer) + QStringLiteral(" · ") + h(paarName(t, z.startnummer));
        if (const QString v = o_.vereine ? vereinVon(t, z.startnummer) : QString(); !v.isEmpty())
            s += QStringLiteral(" <span class=\"verein\">") + h(v) + QStringLiteral("</span>");
        if (const QString v = vermerkVon(vm, z.startnummer); !v.isEmpty())
            s += QStringLiteral(" <span class=\"vermerk\">(") + h(v) + QStringLiteral(")</span>");
        s += QStringLiteral("</caption>\n");
        if (rumpf.isEmpty()) {
            rumpf = QStringLiteral("<tr><td colspan=\"%1\">").arg(taenze.size() + 2) + T("Wertungen liegen nicht vor.", "Marks are not available.")
                    + QStringLiteral("</td></tr>\n");
        } else {
            s += QStringLiteral("<thead>\n<tr>") + th(T("Runde", "Round"));
            for (const auto &d : taenze)
                s += QStringLiteral("<th scope=\"col\" class=\"mitte\"><abbr title=\"") + h(begriff(d)) + QStringLiteral("\">") + h(tanzKuerzel(d))
                     + QStringLiteral("</abbr></th>");
            s += th(T("Summe", "Total"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n</thead>\n");
        }
        s += QStringLiteral("<tbody>\n") + rumpf + QStringLiteral("</tbody>\n</table>\n");
    }
    s += erklaerung(battle ? QStringList{erklaerungBattle()} : QStringList{erklaerungKreuze(), erklaerungEndrunde()});
    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s, wertungenDatei(t), !l.ergebnisFertig);
}

QString Exporter::endrundenseite(const Turnier &t, const Lage &l, int ri) const
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    const QString titel = endrundenTitel(t, ri);
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t)), h(titel));
    s += unterzeile(t) + unterseitenNav(t, l, endrundeDatei(t, ri));
    if (feldZurueckgehalten(t, ri, regelnDesTurniers(v_, t))) // OP-1
        return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel),
                     s + hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked.")), endrundeDatei(t, ri));
    const auto &taenze = effektiveTaenze(t, r);
    const auto &w = e.wertungen; // effektiv: Ausfälle und Lift eingetragen
    const int n = static_cast<int>(r.startnummern.size());
    const int wr = n && !w.empty() && !w[0].empty() ? static_cast<int>(w[0][0].size()) : 0;
    const int mehrheit = wr / 2 + 1;
    QStringList namen;
    const QStringList kennung = wrKennungen(t, r, wr, &namen);
    std::vector<int> nachNr; // ohne Paare, die nie auf der Fläche standen
    for (int i = 0; i < n; ++i)
        if (!nieGestartet(t, r.startnummern[static_cast<std::size_t>(i)]))
            nachNr.push_back(i);
    std::sort(nachNr.begin(), nachNr.end(), [&](int a, int b) { return r.startnummern[static_cast<std::size_t>(a)] < r.startnummern[static_cast<std::size_t>(b)]; });

    const int feld = static_cast<int>(nachNr.size());
    for (std::size_t ti = 0; ti < w.size() && ti < taenze.size(); ++ti) {
        const auto &wt = w[ti];
        const auto &plaetze = e.ergebnis.tanzplaetze[ti];
        // Skating-Zwischenwerte: Anzahl der Wertungsrichter, die das Paar auf
        // Platz c oder besser gesetzt haben, und die Summe dieser Plätze.
        // Gezeigt genau bis zur entscheidenden Spalte (Regeln 5 bis 8).
        std::vector<std::vector<int>> anzahl(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), 0)), summe = anzahl;
        for (int i : nachNr)
            for (int c = 1; c <= feld; ++c)
                for (int k = 0; k < wr; ++k)
                    if (wt[i][k] <= c) {
                        ++anzahl[i][c - 1];
                        summe[i][c - 1] += wt[i][k];
                    }
        std::vector<int> bis(static_cast<std::size_t>(n), feld);
        std::vector<std::vector<bool>> mitSumme(static_cast<std::size_t>(n), std::vector<bool>(static_cast<std::size_t>(n), false));
        // Paare mit Mehrheit in Spalte c trennen: mehr Wertungen, dann kleinere
        // Summe; wer auch dann gleichauf ist, geht zusammen in die nächste Spalte.
        std::function<void(const std::vector<int> &, int)> trenne = [&](const std::vector<int> &gruppe, int c) {
            std::map<std::pair<int, int>, std::vector<int>> gleiche;
            std::map<int, int> jeAnzahl;
            for (int i : gruppe) {
                bis[i] = c;
                gleiche[{-anzahl[i][c - 1], summe[i][c - 1]}].push_back(i);
                ++jeAnzahl[anzahl[i][c - 1]];
            }
            for (int i : gruppe)
                mitSumme[i][c - 1] = jeAnzahl[anzahl[i][c - 1]] > 1;
            for (const auto &[wert, g] : gleiche)
                if (g.size() > 1 && c < feld)
                    trenne(g, c + 1);
        };
        std::vector<int> uebrig(nachNr);
        for (int c = 1; c <= feld && !uebrig.empty(); ++c) {
            std::vector<int> gruppe, rest;
            for (int i : uebrig)
                (anzahl[i][c - 1] >= mehrheit ? gruppe : rest).push_back(i);
            if (!gruppe.empty())
                trenne(gruppe, c);
            uebrig = rest;
        }
        QString k = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 nr"));
        for (int x = 0; x < wr; ++x)
            k += QStringLiteral("<th scope=\"col\" class=\"mitte\"><abbr title=\"%1\">%2</abbr></th>")
                     .arg(h(namen[x].isEmpty() ? kennung[x] : namen[x]), h(kennung[x]));
        // Der Platz gleich hinter den Wertungen, der Rechenweg danach.
        k += th(T("Platz", "Place"), QStringLiteral("zahl platz"));
        for (int c = 1; c <= feld; ++c)
            k += th(c == 1 ? QStringLiteral("1") : QStringLiteral("1–%1").arg(c), QStringLiteral("mitte skat"));
        k += QStringLiteral("</tr>\n");
        QString b;
        for (int i : nachNr) {
            const int nr = r.startnummern[static_cast<std::size_t>(i)];
            QString z = QStringLiteral("<tr id=\"t%1-d%2-%3\">").arg(t.id).arg(ti + 1).arg(nr) + nummerMitName(t, nr);
            for (int x = 0; x < wr; ++x)
                z += td(QString::number(wt[i][x]), QStringLiteral("mitte"));
            z += td(h(zahl(plaetze[i])), QStringLiteral("zahl platz"));
            for (int c = 1; c <= feld; ++c) {
                if (c > bis[i]) {
                    z += td(QStringLiteral("·"), QStringLiteral("mitte skat fertig"));
                    continue;
                }
                const int a = anzahl[i][c - 1];
                z += td(mitSumme[i][c - 1] ? QStringLiteral("%1 (%2)").arg(a).arg(summe[i][c - 1]) : a == 0 ? QStringLiteral("–") : QString::number(a),
                        QStringLiteral("mitte skat"));
            }
            b += z + QStringLiteral("</tr>\n");
        }
        s += tabelle(begriff(taenze[ti]), k, b, QStringLiteral("eng"));
    }

    // Gesamt: Summe der Tanzplätze, Platz, entscheidende Regel.
    QString k = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 nr")) + th(T("Platz", "Place"), QStringLiteral("zahl platz"))
                + th(T("Summe", "Total"), QStringLiteral("zahl"));
    for (const auto &d : taenze)
        k += QStringLiteral("<th scope=\"col\" class=\"zahl\"><abbr title=\"%1\">%2</abbr></th>").arg(h(begriff(d)), h(tanzKuerzel(d)));
    k += th(T("Regel", "Rule")) + QStringLiteral("</tr>\n");
    // Disqualifizierte hinter den platzierten Paaren (C 19.1), Plätze unverändert.
    std::vector<int> nachPlatz;
    for (std::size_t i : endrundenAnzeigefolge(t, r, e.ergebnis.plaetze))
        nachPlatz.push_back(static_cast<int>(i));
    std::vector<double> endplaetze;
    for (int i : nachPlatz)
        endplaetze.push_back(e.ergebnis.plaetze[static_cast<std::size_t>(i)].platz);
    std::vector<Platzbereich> bereiche(static_cast<std::size_t>(n));
    {
        const auto l = plaetzeAusEndrunde(endplaetze);
        for (std::size_t k = 0; k < l.size(); ++k)
            bereiche[static_cast<std::size_t>(nachPlatz[k])] = l[k];
    }
    // Platz wie in der Rangliste (Disqualifikation: ohne Platz, Aufrücken nach
    // den Annahmen des Kerns); nur ohne Eintrag dort der Platz der Endrunde.
    const Gesamtergebnis gesamt = gesamtergebnisImTurnier(t, regelnDesTurniers(v_, t));
    auto platzImGesamt = [&](int nr, const Platzbereich &ersatz) {
        for (const Ergebniszeile &z : gesamt.zeilen)
            if (z.startnummer == nr && z.letzteRunde == ri)
                return platzZelle(z);
        return platz(ersatz);
    };
    QString b;
    for (int i : nachPlatz) {
        const auto ui = static_cast<std::size_t>(i);
        const Endplatz &p = e.ergebnis.plaetze[ui];
        const int nr = r.startnummern[ui];
        QString z = QStringLiteral("<tr id=\"t%1-g-%2\">").arg(t.id).arg(nr) + nummerMitName(t, nr);
        z += td(h(platzImGesamt(nr, bereiche[ui])), QStringLiteral("zahl platz")) + td(h(zahl(p.summe)), QStringLiteral("zahl"));
        for (const auto &tp : e.ergebnis.tanzplaetze)
            z += td(h(zahl(tp[ui])), QStringLiteral("zahl"));
        QString regel = p.regel == 9 ? QString() : QStringLiteral("R%1").arg(p.regel);
        const Ergebniszeile *g = nullptr;
        for (const Ergebniszeile &x : gesamt.zeilen)
            if (x.startnummer == nr && x.letzteRunde == ri)
                g = &x;
        if (g && g->status == Ergebnisstatus::Disqualifiziert)
            regel = T("disqualifiziert", "disqualified");
        else if (p.geteilt && g && g->platz.von == g->platz.bis && !t.stichrunden.empty())
            regel += (regel.isEmpty() ? QString() : QStringLiteral(", ")) + T("Stichrunde", "dance-off");
        else if (p.geteilt)
            regel += (regel.isEmpty() ? QString() : QStringLiteral(" ")) + T("geteilt", "shared");
        z += td(h(regel));
        b += z + QStringLiteral("</tr>\n");
    }
    s += tabelle(T("Gesamt", "Overall"), k, b, QStringLiteral("eng"));
    s += tanzLegende(taenze);
    // Gleiche Summe: mit den Zahlen von Regel 10 zeigen, wer warum vorn liegt.
    std::map<double, std::vector<std::size_t>> nachSumme;
    for (int i : nachPlatz)
        if (e.ergebnis.plaetze[static_cast<std::size_t>(i)].regel >= 10)
            nachSumme[e.ergebnis.plaetze[static_cast<std::size_t>(i)].summe].push_back(static_cast<std::size_t>(i));
    for (const auto &[summe, gleich] : nachSumme) {
        if (gleich.size() < 2)
            continue;
        int platz = n;
        for (std::size_t i : gleich)
            platz = std::min(platz, bereiche[i].von);
        QStringList teile;
        bool r11 = false;
        for (std::size_t i : gleich) {
            int anzahl = 0;
            double sum = 0;
            for (const auto &tp : e.ergebnis.tanzplaetze)
                if (tp[i] <= platz) {
                    ++anzahl;
                    sum += tp[i];
                }
            teile << T("Nr. %1: %2-mal (Summe %3)", "No. %1: %2 times (total %3)").arg(r.startnummern[i]).arg(anzahl).arg(zahl(sum));
            r11 |= e.ergebnis.plaetze[i].regel == 11;
        }
        QString x = T("Gleiche Summe %1, Regel 10 zählt die Tanzplätze %2 und besser – %3.",
                      "Equal total %1, rule 10 counts dance places %2 and better – %3.")
                        .arg(zahl(summe), QString::number(platz), teile.join(QStringLiteral(", ")));
        if (r11)
            x += u' ' + T("Wo auch das gleich ist, entscheiden alle Wertungen aller Tänze zusammen (Regel 11).",
                          "Where this is equal too, all marks of all dances together decide (rule 11).");
        s += hinweis(h(x));
    }
    for (const Stichrunde &st : t.stichrunden)
        if (const QString x = zurRunde(t, st, ri) ? stichrundenVermerk(t, st) : QString(); !x.isEmpty())
            s += hinweis(h(x));
    QStringList liste;
    for (int x = 0; x < wr; ++x)
        liste << (namen[x].isEmpty() ? kennung[x] : kennung[x] + u' ' + namen[x]);
    s += QStringLiteral("<p class=\"hinweis\">%1 %2</p>\n").arg(T("Wertungsrichter:", "Adjudicators:"), h(liste.join(QStringLiteral("; "))));
    s += erklaerung(
        {istBattle(t) ? erklaerungBattle() : erklaerungEndrunde(),
         T("Die Spalten 1, 1–2, 1–3 zeigen den Rechenweg: wie viele Wertungsrichter diesen oder einen besseren Platz vergeben "
           "haben. Wer zuerst die Mehrheit (%1) erreicht, bekommt den Platz. In Klammern steht bei gleicher Mehrheit die "
           "Summe dieser Plätze: die kleinere gewinnt. Ist auch sie gleich, entscheidet die nächste Spalte. Ein Strich heißt: kein "
           "Wertungsrichter, ein Punkt: schon entschieden.",
           "The columns 1, 1–2, 1–3 show the calculation: how many adjudicators placed the couple there or better. The first couple "
           "to reach the majority (%1) gets the place. For equal majorities the sum of those places is given in brackets: the lower "
           "one wins. If it is equal too, the next column decides. A dash means no adjudicator, a dot: already decided.")
             .arg(mehrheit),
         T("R10 und R11: Bei gleicher Summe entscheidet zuerst, wer mehr der umstrittenen oder besseren Tanzplätze hat (Skating-Regel "
           "10), danach zählen alle Wertungen zusammen (Regel 11). „Geteilt“: auch Regel 11 trennt die Paare nicht.",
           "R10 and R11: for equal totals the couple with more dance places at or above the contested place wins (skating rule 10), "
           "then all marks count together (rule 11). “Shared”: rule 11 does not separate the couples either.")});
    if (!r.ausfaelle.empty() || !r.lifts.empty())
        s += QStringLiteral("<p class=\"hinweis\">%1</p>\n")
                 .arg(T("Ausfall oder Lift: Ab dem betroffenen Tanz gilt von jedem Wertungsrichter die schlechteste Wertung.",
                        "Drop-out or lift: the couple receives the lowest mark from every adjudicator from the affected dance on."));
    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s, endrundeDatei(t, ri));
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
               ".leiste{max-width:64rem;margin:0 auto;padding:.15rem 1rem;display:flex;flex-wrap:wrap;justify-content:space-between;gap:0 1rem;font-size:.9rem;color:var(--leise)}\n"
               ".brot a,.brot span,.stand a{display:inline-block;padding:.65rem .15rem}\n"
               ".stand{margin:0 0 0 auto;padding:.65rem 0}\n"
               ".stand a{padding:.65rem .3rem;margin:-.65rem 0}\n"
               "main{max-width:64rem;margin:0 auto;padding:0 1rem 1.5rem}\n"
               "h1{font-size:1.45rem;margin:.3rem 0 .5rem;overflow-wrap:break-word}\n"
               "h2{font-size:1.15rem;margin:1.4rem 0 .4rem;border-bottom:2px solid var(--akzent);padding-bottom:.15rem;scroll-margin-top:.5rem}\n"
               ".unterzeile{margin:-.3rem 0 .6rem;color:var(--leise)}\n"
               ".angaben{display:grid;grid-template-columns:repeat(auto-fit,minmax(17rem,1fr));gap:.25rem 1rem;margin:.5rem 0 1rem}\n"
               ".angaben div{display:flex;gap:.5rem}\n"
               ".angaben dt{font-weight:600;flex:0 0 7.5rem}\n"
               ".angaben dd{margin:0}\n"
               ".turniere{list-style:none;margin:0;padding:0}\n"
               ".turniere li{border-bottom:1px solid var(--rand)}\n"
               ".turniere a,.turniere .ohne-seite{display:flex;flex-wrap:wrap;gap:.1rem .75rem;align-items:baseline;padding:.7rem .25rem;min-height:2.75rem}\n"
               ".turniere a{text-decoration:none}\n"
               ".turniere a .name{text-decoration:underline}\n"
               ".turniere .zeit{font-variant-numeric:tabular-nums;color:var(--leise);min-width:3rem}\n"
               ".turniere .name{font-weight:600;flex:1 1 10rem}\n"
               ".turniere .info{flex:1 0 100%;padding-left:3.75rem;color:var(--text);font-size:.92rem}\n"
               ".zustand{font-size:.85rem;border-radius:1rem;padding:.05rem .6rem;border:1px solid currentColor}\n"
               ".z-fertig{color:#1e5e2c}.z-laeuft{color:#8a4b00;font-weight:600}.z-aus{color:#9b1c1c}.z-offen{color:var(--leise)}\n"
               ".unterseiten ul{list-style:none;display:flex;flex-wrap:wrap;gap:.4rem;padding:0;margin:.5rem 0 1rem}\n"
               ".unterseiten a,.unterseiten span{display:inline-flex;align-items:center;min-height:2.75rem;padding:.3rem .8rem;border:1px solid var(--akzent);border-radius:.3rem;text-decoration:none}\n"
               ".unterseiten span{background:var(--akzent);color:var(--auf-akzent)}\n"
               ".buchstaben a{min-width:2.75rem;justify-content:center;padding:.3rem}\n"
               // Schatten am Rand zeigen, dass die Tabelle seitlich weitergeht (nur CSS).
               ".rahmen{overflow-x:auto;margin:.4rem 0 .6rem;border:1px solid var(--rand);border-radius:.3rem;"
               "background:linear-gradient(to right,#fff 40%,rgba(255,255,255,0)) 0 0/2.5rem 100% no-repeat local,"
               "linear-gradient(to left,#fff 40%,rgba(255,255,255,0)) 100% 0/2.5rem 100% no-repeat local,"
               "linear-gradient(to right,rgba(0,0,0,.28),rgba(0,0,0,0)) 0 0/.8rem 100% no-repeat scroll,"
               "linear-gradient(to left,rgba(0,0,0,.28),rgba(0,0,0,0)) 100% 0/.8rem 100% no-repeat scroll #fff}\n"
               "table.liste{--p:4.5rem;border-collapse:separate;border-spacing:0;width:100%;font-variant-numeric:tabular-nums}\n"
               "table.platzbreit{--p:6.5rem}\n"
               "table.eng{width:auto;min-width:100%}\n"
               "caption{text-align:left;font-weight:600;padding:.4rem .6rem;background:var(--kopf)}\n"
               "th,td{padding:.4rem .55rem;text-align:left;vertical-align:top;border-bottom:1px solid var(--rand)}\n"
               "thead th{background:var(--kopf);white-space:nowrap;vertical-align:bottom}\n"
               "thead th.umbruch{white-space:normal;width:5.5rem}td.erwartet{white-space:normal;min-width:4.6rem}td.erwartet .verein{white-space:nowrap}td.programm{hyphens:auto;overflow-wrap:anywhere;min-width:5.5rem}\n"
               "tbody tr:nth-child(even)>*{background-color:rgba(29,60,90,.05)}\n"
               "tbody th{font-weight:600}\n"
               ".zahl{text-align:right;white-space:nowrap}\n"
               ".mitte{text-align:center;white-space:nowrap}table.karte .mitte{padding:.3rem 0}table.karte th:first-child{width:3.1rem}table.karte th:last-child{width:3.3rem;padding-left:0}table.karte thead th{font-size:.84rem}.fertig{opacity:.5}\n"
               ".skat{color:var(--leise)}\n"
               ".platz{font-weight:700}\n"
               ".ausgang{white-space:nowrap}\n"
               "td.f1{white-space:nowrap}\n"
               ".f1{position:sticky;left:0;z-index:1}\n"
               ".f1:not(.zahl):not(.nr){width:var(--p);min-width:var(--p);max-width:var(--p)}\n"
               ".f2{position:sticky;left:var(--p);z-index:1;border-right:1px solid var(--rand)}\n"
               "th.f1.zahl{min-width:3.2rem;border-right:1px solid var(--rand)}\n"
               "th.f1.nr{min-width:7.5rem;max-width:9rem;border-right:1px solid var(--rand)}\n"
               // Stehenbleibende Spalten müssen decken, sonst scheint der Inhalt durch.
               "tbody .f1,tbody .f2{background-color:#fff}\n"
               "tbody tr:nth-child(even)>.f1,tbody tr:nth-child(even)>.f2{background-color:var(--zebra)}\n"
               ".kurz{font-weight:400;font-size:.85em;hyphens:auto}\n"
               "th.nr .kurz{display:block;color:var(--leise);line-height:1.25}\n"
               "td.kurz,th.kurz{min-width:6rem}th.kurz{font-weight:600;font-size:1em}\n"
               "td.paar,th.paar{min-width:9.5rem}\n"
               "td.paar a{display:inline-block;padding:.15rem 0}\n"
               "td.ziele{line-height:2}td.ziele a{padding:.4rem 0}\n"
               "tbody tr.gruppe>th{background-color:var(--kopf);font-size:.9rem;padding-top:.5rem;border-top:1px solid var(--rand)}\n"
               "tr.gruppe span{position:sticky;left:.55rem}\n"
               "tr.weiter>*{font-weight:600}tr.weiter .verein{font-weight:400}\n"
               "tr.aus>*{color:var(--leise)}\n"
               "tr.summe>*{border-top:2px solid var(--rand);font-weight:600}\n"
               "tbody tr.platz1>*{font-weight:700}tr.platz1 .verein,tr.platz1 .vermerk{font-weight:400}\n"
               "tbody tr.platz1>.f1{background-color:#f6dd8d}tbody tr.platz2>.f1{background-color:#dfe3e8}tbody tr.platz3>.f1{background-color:#ecc9a6}\n"
               "tbody tr:target>*,tbody tr:target>.f1,tbody tr:target>.f2{background-color:#fff1a8}\n"
               "table.karte{width:100%;table-layout:fixed;margin:0 0 1rem;border:1px solid var(--rand);border-radius:.3rem;scroll-margin-top:.5rem}\n"
               "table.karte th,table.karte td{padding:.3rem .3rem}table.karte caption{border-radius:.3rem .3rem 0 0}\n"
               "table.karte .verein,table.karte .vermerk{font-weight:400}table.karte:target caption{background:#fff1a8}\n"
               ".einzeln{font-size:.68rem;color:var(--leise);overflow-wrap:anywhere;white-space:normal;font-family:ui-monospace,Menlo,Consolas,\"DejaVu Sans Mono\",monospace}.einzeln.wr{opacity:.75}\n"
               ".verein{color:var(--leise);font-size:.9em}\n"
               ".vermerk{font-size:.9em;color:#8a4b00}\n"
               "abbr{text-decoration:none}\n"
               ".hinweis{color:var(--leise);font-size:.92rem;margin:.3rem 0}\n"
               ".erklaerung{margin:.8rem 0;border:1px solid var(--rand);border-radius:.3rem;padding:0 .7rem}\n"
               ".erklaerung summary{cursor:pointer;font-weight:600;padding:.65rem 0}\n"
               ".erklaerung p{margin:0 0 .7rem;max-width:44rem}\n"
               ".leer{color:var(--leise)}\n"
               ".fuss{max-width:64rem;margin:0 auto;padding:1rem;font-size:.85rem;color:var(--leise);border-top:1px solid var(--rand)}\n"
               "@media (max-width:40rem){body{font-size:.95rem}main{padding:0 .7rem 1.5rem}.leiste{padding:.15rem .7rem}th,td{padding:.35rem .4rem}.angaben dt{flex-basis:7rem}"
               "table.liste{--p:4.1rem}table.platzbreit{--p:6.2rem}table.eng th,table.eng td{padding:.35rem .22rem}table.eng{--p:3.2rem}table.eng .kurz{min-width:3.8rem}.turniere .zustand{margin-left:3.75rem}.turniere .name{flex-basis:14rem}}\n"
               "@media print{.kopf{background:none;color:#000;border-bottom:2px solid #000}.brot,.unterseiten,.erklaerung,.stand a{display:none}"
               ".rahmen{overflow:visible;border:none;background:none}.f1,.f2{position:static}a{color:#000;text-decoration:none}"
               "th,td{background:none!important}section{break-inside:auto}tr,table.karte{break-inside:avoid}h2,caption,thead,.unterzeile{break-after:avoid}}\n")
        .arg(akzent, aufAkzent, link);
}

// Veröffentlichter Zeitplan. Am Turniertag daneben die voraussichtlichen
// Zeiten; sie gelten nur für den Augenblick des Exports, daher der Stand oben.
QString Exporter::zeitplanseite() const
{
    const auto uhr = [](const std::string &iso) { return iso.size() >= 16 ? q(iso.substr(11, 5)) : QStringLiteral("–"); };
    // „ (+32 min)“ ab fünf Minuten Abweichung vom Plan.
    const auto abweichung = [&](const Programmpunkt &x) {
        const QDateTime soll = QDateTime::fromString(q(x.geplant), Qt::ISODate), ist = QDateTime::fromString(q(x.start), Qt::ISODate);
        const qint64 m = soll.isValid() && ist.isValid() ? soll.secsTo(ist) / 60 : 0;
        return std::abs(m) < 5 ? QString() : QStringLiteral(" <span class=\"verein\">%1%2 min</span>").arg(m > 0 ? QStringLiteral("+") : QStringLiteral("−")).arg(std::abs(m));
    };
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
        QString jetztAnker;
        for (const Programmflaeche &f : p.flaechen) {
            if (p.prognose && f.verspaetungBekannt) {
                const int m = std::abs(f.verspaetung);
                const QString wo = f.name.empty() ? QString() : T("Fläche %1: ", "Floor %1: ").arg(q(f.name));
                s += QStringLiteral("<p>") + h(wo + (m < 5 ? T("Zurzeit im Zeitplan.", "Currently on schedule.")
                                                 : f.verspaetung > 0 ? T("Zurzeit etwa %1 Minuten später als geplant.", "Currently about %1 minutes behind schedule.").arg(m)
                                                                     : T("Zurzeit etwa %1 Minuten früher als geplant.", "Currently about %1 minutes ahead of schedule.").arg(m)))
                     + QStringLiteral("</p>\n");
            }
            const auto naechster = std::find_if(f.punkte.begin(), f.punkte.end(), [](const Programmpunkt &x) { return x.stand != Prognosezeit::Stand::Beendet; });
            if (p.prognose && naechster != f.punkte.end() && naechster - f.punkte.begin() > 3) {
                jetztAnker = QStringLiteral("jetzt-%1").arg(f.flaecheId);
                s += QStringLiteral("<p><a href=\"") + kZeitplan + u'#' + jetztAnker + QStringLiteral("\">") + T("Zur aktuellen Stelle", "Go to the current item")
                     + QStringLiteral("</a></p>\n");
            }
            QString kopf = QStringLiteral("<tr>") + th(T("Geplant", "Scheduled"), QStringLiteral("zahl"));
            if (p.prognose)
                kopf += th(T("Erwartet", "Expected"), QStringLiteral("zahl"));
            kopf += th(T("Turnier", "Competition")) + th(T("Programm", "Programme")) + QStringLiteral("</tr>\n");
            QString rumpf;
            for (const Programmpunkt &x : f.punkte) {
                const auto t = std::find_if(v_.turniere.begin(), v_.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
                QString name = t == v_.turniere.end() ? QString() : h(turnierName(*t));
                if (t != v_.turniere.end() && mitSeite_.count(t->id))
                    name = QStringLiteral("<a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), name);
                rumpf += !jetztAnker.isEmpty() && &x == &*naechster ? QStringLiteral("<tr id=\"%1\">").arg(jetztAnker) : QStringLiteral("<tr>");
                rumpf += td(uhr(x.geplant), QStringLiteral("zahl"));
                if (p.prognose)
                    rumpf += td((x.stand == Prognosezeit::Stand::Beendet ? T("beendet", "finished")
                                  : x.stand == Prognosezeit::Stand::Laeuft ? T("läuft seit %1", "running since %1").arg(uhr(x.start))
                                                                           : uhr(x.start) + abweichung(x)),
                                QStringLiteral("zahl erwartet"));
                rumpf += td(name) + td(h(x.text), QStringLiteral("programm")) + QStringLiteral("</tr>\n");
            }
            s += tabelle(f.name.empty() ? titel : T("Fläche %1", "Floor %1").arg(q(f.name)), kopf, rumpf);
        }
        QStringList aus;
        for (const Turnier &t : v_.turniere)
            if (t.datum == tag && !o_.ausgefalleneNichtExportieren && turnierstand(t).zustand == Turnierzustand::Ausgefallen)
                aus << turnierName(t) + (t.uhrzeit.empty() ? QString() : QStringLiteral(" (%1)").arg(q(t.uhrzeit) + (en_ ? QString() : QStringLiteral(" Uhr"))));
        if (!aus.isEmpty())
            s += QStringLiteral("<p>") + h(T("Fällt aus: %1.", "Cancelled: %1.").arg(aus.join(QStringLiteral(", ")))) + QStringLiteral("</p>\n");
        s += QStringLiteral("</section>\n");
    }
    return seite(titel, brot(nullptr, titel), s, kZeitplan, true);
}

bool Exporter::kombinationZeigen(const ErrechneteKombination &k, const std::map<int, Lage> &lagen) const
{
    int fertig = 0;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i)
        if (const int id = v_.turniere[i].id; id == k.standardId || id == k.lateinId) {
            const Lage &l = lagen.at(static_cast<int>(i));
            fertig += l.sichtbar && l.ergebnisFertig && zeigt(l, o_.phasen.ergebnis) ? 1 : 0;
        }
    return fertig == 2 && errechneteKombination(v_, k).hindernis.empty();
}

// Plätze im Turnier und bereinigt in einer Zelle: „4. → 2.“ (schmal, Handy).
QString Exporter::kombinationsseite(const ErrechneteKombination &k) const
{
    const auto turnier = [this](int id) -> const Turnier & {
        return *std::find_if(v_.turniere.begin(), v_.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    };
    const Turnier &std_ = turnier(k.standardId), &lat = turnier(k.lateinId);
    const Bezeichnungsrahmen bezeichnungsrahmen(*this, std_);
    const Kombinationsergebnis e = errechneteKombination(v_, k);
    const QString titel = q(kombinationstitel(v_, k));
    QString s = QStringLiteral("<h1>%1</h1>\n<dl class=\"angaben\">\n").arg(h(titel));
    for (const auto &[art, t] : {std::pair{T("Standard", "Standard"), &std_}, std::pair{T("Latein", "Latin"), &lat}})
        s += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n")
                 .arg(h(art), mitSeite_.count(t->id) ? QStringLiteral("<a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), h(turnierName(*t)))
                                                     : h(turnierName(*t)));
    s += QStringLiteral("</dl>\n");
    const auto nummern = [](const auto &z) {
        return z.nummerStandard == z.nummerLatein ? QString::number(z.nummerStandard)
                                                  : QStringLiteral("%1 / %2").arg(z.nummerStandard).arg(z.nummerLatein);
    };
    const auto plaetze = [this](const Platzbereich &im, const Platzbereich &bereinigt) {
        return platzOderStrich(im) + QStringLiteral(" → ") + platzOderStrich(bereinigt);
    };
    const QString kopf = QStringLiteral("<tr>") + th(T("Platz", "Rank"), QStringLiteral("f1")) + th(T("Nr.", "No."), QStringLiteral("f2 zahl"))
                         + th(paarKopf(), QStringLiteral("paar")) + th(T("Standard", "Standard"), QStringLiteral("zahl"))
                         + th(T("Latein", "Latin"), QStringLiteral("zahl")) + th(T("Summe", "Total"), QStringLiteral("zahl"))
                         + QStringLiteral("</tr>\n");
    QString rumpf;
    bool zweiNummern = false;
    for (const Kombinationszeile &z : e.zeilen) {
        zweiNummern = zweiNummern || z.nummerStandard != z.nummerLatein;
        QString summe = QString::number(z.p.doppelteSumme / 2);
        if (z.p.doppelteSumme % 2)
            summe += en_ ? QStringLiteral(".5") : QStringLiteral(",5");
        rumpf += QStringLiteral("<tr%1>").arg(z.p.platz.von <= 3 ? QStringLiteral(" class=\"platz%1\"").arg(z.p.platz.von) : QString())
                 + td(h(platzOderStrich(z.p.platz)), QStringLiteral("f1"))
                 + QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(nummern(z)) + paarZelle(std_, z.nummerStandard)
                 + td(plaetze(z.p.platzStandard, z.p.bereinigtStandard), QStringLiteral("zahl"))
                 + td(plaetze(z.p.platzLatein, z.p.bereinigtLatein), QStringLiteral("zahl")) + td(summe, QStringLiteral("zahl"))
                 + QStringLiteral("</tr>\n");
    }
    s += equalityHinweis(std_);
    s += tabelle(T("Ergebnis der errechneten Kombination", "Calculated combined result"), kopf, rumpf);
    const auto absatz = [&s](const QString &text) { s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(h(text)); };
    absatz(T("Errechnet nach %1 aus den beiden Turnieren: Platz im Turnier → Platz nur unter den Paaren, die in beiden gestartet "
             "sind. Diese bereinigten Plätze werden addiert, die kleinste Summe gewinnt; gleiche Summe = geteilter Platz.",
             "Calculated according to %1 from both competitions: place in the competition → place among the couples who started in "
             "both. These adjusted places are added, the lowest total wins; equal total = shared place.").arg(q(e.fundstelle)));
    if (e.mitMittelwert)
        absatz(T("Geteilte bereinigte Plätze gehen mit ihrem Mittelwert in die Summe ein.",
                 "Shared adjusted places count towards the total with their average."));
    if (zweiNummern)
        absatz(T("Nr. = Startnummer im Standard- und im Lateinturnier, wo sie verschieden sind.",
                 "No. = start number in the Standard and in the Latin competition where they differ."));
    return seite(titel, brot(nullptr, titel), s, kombinationDatei(k));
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
                if (wertungenZeigen(t, l))
                    legeAb(seiten, wertungenDatei(t), wertungenseite(t, l));
                for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
                    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
                    if (istAuswahlrunde(r)) {
                        if (zeigt(l, o_.phasen.runden))
                            legeAb(seiten, rundeDatei(t, ri), kreuzrundenseite(t, l, ri));
                    } else if (endrundentabelleZeigen(t, l, r)) {
                        legeAb(seiten, endrundeDatei(t, ri), endrundenseite(t, l, ri));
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
    // Wie die Übersicht bei jedem Export, damit neue Meldungen auftauchen.
    for (const bool vereine : {false, true})
        if (const QString paare = o_.paarlisten ? paareseite(lagen, vereine) : QString(); !paare.isEmpty())
            legeAb(dateien_, vereine ? kVereine : kPaare, paare);
    // Hängt an zwei Turnieren: ebenfalls bei jedem Export, unabhängig vom Umfang.
    for (const ErrechneteKombination &k : v_.errechneteKombinationen)
        if (kombinationZeigen(k, lagen))
            legeAb(dateien_, kombinationDatei(k), kombinationsseite(k));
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

HtmlExportPlan planeHtmlExport(const Veranstaltung &alle, const QString &zielordner, const HtmlExportOptionen &optionen)
{
    const Regelkataloglesung lesung; // darf in einem Arbeits-Thread laufen
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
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
