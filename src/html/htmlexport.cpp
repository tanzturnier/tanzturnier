// HTML-Ergebnisexport (siehe htmlexport.h). Alle Zahlen kommen aus dem Kern;
// hier wird nur dargestellt. Kleine Formatierhilfen (Rundennamen, Tanzkürzel,
// Zahlformat) gibt es gleichlautend in src/druck – dort hängen sie an Qt Gui,
// deshalb hier eine eigene, schmale Fassung.
#include "html/htmlexport.h"

#include "html/seitenbau.h"
#include "html/seitenlogik.h"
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
#include <numeric>
#include <tuple>
#include <iterator>
#include <map>
#include <set>

namespace tz {

using namespace htmlseiten;

namespace {

const QString kVerzeichnis = QStringLiteral(".tanzturnier-html"); // Liste der eigenen Dateien
const QStringList kBildEndungen = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                   QStringLiteral("gif"), QStringLiteral("svg"), QStringLiteral("webp")};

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

// --- Turnierseite ---

// Übersicht eines Turniers: Angaben, Rangliste, Plätze der Endrunde.
class Turnierseite : private Seitenbau
{
public:
    Turnierseite(const Seitenbau &bau, const Turnier &t, const Lage &l);
    QString html() const;

private:
    const Turnier &t_;
    const Lage &l_;
    // Als abgeschlossen markiert, aber die letzte Runde ist nicht auswertbar
    // (z. B. Import): nichts „läuft“, die Paare dieser Runde stehen ohne Platz.
    bool beendet_;
    bool zwischenstand_, ergebnisZeigen_;
    bool mitWertungen_;     // Verweise auf „Wertungen je Paar“
    QString gemeinsamMit_;  // führendes Turnier einer Kombination: Namen der mitgeführten

    QString teiltabelle(const Turnier &fuehrend, const Teilergebnis &te) const;
    QString teiltabellen(const Turnier &fuehrend, int nurTurnier) const;
    QString mitgefuehrt(const Turnier &fuehrend) const;
    QString gemeinsamHinweis() const;
    QString ranglistenteil() const;
    QString ranglistentabelle() const;
    QString ranglistentitel() const;
    QString ranglistenhinweise() const;
    QString gruppentitel(const Ergebniszeile &z, bool noch) const;
    QString rangzeile(const Ergebniszeile &z, const QString &platz, bool noch, const QString &vermerk) const;
    bool kreuzeFehlen(int ri) const;
    QString endrunden() const;
    QString endrundentabelle(int ri, const Endrundenauswertung &e) const;
    QString endrundenzeile(const Runde &r, const Endrundenauswertung &e, const Ergebniszeile &z, std::size_t i) const;
    QString endrundenhinweise(int ri, const Endrundenauswertung &e, const Gesamtergebnis &g) const;
    QString erklaerungen() const;
};

Turnierseite::Turnierseite(const Seitenbau &bau, const Turnier &t, const Lage &l)
    : Seitenbau(bau), t_(t), l_(l), beendet_(l.zustand == Turnierzustand::Abgeschlossen), zwischenstand_(!l.ergebnisFertig),
      ergebnisZeigen_(zeigt(l, o_.phasen.ergebnis)), mitWertungen_(html_ && wertungenZeigen(t, l))
{
    // Führendes Turnier: Die Rangliste enthält auch die Paare der anderen Startgruppe oder -klasse.
    QStringList partner;
    for (const Turnier &u : v_.turniere)
        if (std::find(t.kombination.mitTurnierIds.begin(), t.kombination.mitTurnierIds.end(), u.id) != t.kombination.mitTurnierIds.end())
            partner << turnierName(u);
    gemeinsamMit_ = partner.join(QStringLiteral(" / "));
}

QString Turnierseite::html() const
{
    const QString name = turnierName(t_);
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(h(name));
    s += kopfangaben(t_, l_);
    if (l_.zustand == Turnierzustand::Ausgefallen) {
        s += hinweis(T("Dieses Turnier fällt aus.", "This competition has been cancelled."));
        return seite(name, brot(nullptr, name), s, htmlTurnierDatei(t_));
    }
    s += unterseitenNav(t_, l_, htmlTurnierDatei(t_)) + geprueftHinweis(l_);
    if (const Turnier *f = fuehrendesTurnier(v_, t_))
        s += mitgefuehrt(*f);
    else
        s += gemeinsamHinweis() + ranglistenteil() + endrunden() + erklaerungen();
    if (zeigt(l_, o_.phasen.deckblatt))
        s += offizielle(t_);
    return seite(name, brot(nullptr, name), s + regelwerkZeile(t_), htmlTurnierDatei(t_), !beendet_);
}

// --- Kombiniertes Turnier -----------------------------------------------------
// TSO F I 6.1/6.2, 7.1.10: Teillisten je Ursprungsturnier aus dem gemeinsamen
// Ergebnis, erst mit dem Endergebnis.

QString Turnierseite::teiltabelle(const Turnier &fuehrend, const Teilergebnis &te) const
{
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
    return tabelle(T("Teilergebnis %1", "Partial result %1").arg(teilName), kopf, rumpf)
           + hinweis(h((te.lautGesamt ? T("Plätze laut Gesamtergebnis (%1).", "Places as in the overall result (%1).")
                                      : T("Plätze nach der Platzierung in der eigenen Startgruppe bzw. Startklasse, neu "
                                          "durchnummeriert; geteilte Plätze bleiben geteilt (%1).",
                                          "Places by ranking within the own age group or class, renumbered; shared "
                                          "places stay shared (%1)."))
                           .arg(q(te.fundstelle))));
}

// `nurTurnier`: 0 = alle.
QString Turnierseite::teiltabellen(const Turnier &fuehrend, int nurTurnier) const
{
    QString x = QStringLiteral("<section aria-labelledby=\"teilergebnis\">\n<h2 id=\"teilergebnis\">%1</h2>\n")
                    .arg(T("Teilergebnisse (kombiniertes Turnier)", "Partial results (combined competition)"));
    for (const Teilergebnis &te : teilergebnisse(v_, fuehrend))
        if (!nurTurnier || te.turnierId == nurTurnier)
            x += teiltabelle(fuehrend, te);
    return x + QStringLiteral("</section>\n");
}

QString Turnierseite::mitgefuehrt(const Turnier &fuehrend) const
{
    QString s = hinweis(h(T("Kombiniertes Turnier: gemeinsam getanzt in „%1“, Plätze getrennt je Ursprungsturnier.",
                            "Combined competition: danced together in “%1”, places determined separately for each original "
                            "competition.")
                              .arg(turnierName(fuehrend))));
    if (lage(fuehrend).seite && (imUmfang(fuehrend) || x_.behalten.count(htmlTurnierDatei(fuehrend))))
        s += QStringLiteral("<p><a href=\"") + htmlTurnierDatei(fuehrend) + QStringLiteral("\">")
             + h(T("Zu „%1“ mit allen Runden", "Go to “%1” with all rounds").arg(turnierName(fuehrend))) + QStringLiteral("</a></p>\n");
    if (ergebnisZeigen_ && l_.ergebnisFertig)
        s += teiltabellen(fuehrend, t_.id);
    return s;
}

QString Turnierseite::gemeinsamHinweis() const
{
    if (gemeinsamMit_.isEmpty())
        return {};
    QString x = h(T("Kombiniertes Turnier: gemeinsam getanzt mit „%1“.", "Combined competition: danced together with “%1”.").arg(gemeinsamMit_));
    if (ergebnisZeigen_ && l_.ergebnisFertig)
        x += u' ' + h(T("Das Gesamtergebnis führt alle Paare; die Plätze dieses Turniers:", "The overall result lists all couples; the places of this competition:"))
             + QStringLiteral(" <a href=\"") + htmlTurnierDatei(t_) + QStringLiteral("#teilergebnis\">") + T("Teilergebnisse", "Partial results") + QStringLiteral("</a>");
    return hinweis(x);
}

// --- Rangliste ----------------------------------------------------------------
// Rangliste über alle Runden. Bei laufendem Turnier stehen die Paare der
// noch nicht entschiedenen Runde ohne Platz („noch im Turnier“); Plätze
// gibt es nur für Paare, die in einer entschiedenen Runde ausgeschieden sind.

QString Turnierseite::ranglistenteil() const
{
    const QString nichtBegonnen = T("Das Turnier hat noch nicht begonnen.", "The competition has not started yet.");
    if (!ergebnisZeigen_) {
        if (l_.phase != 0 || t_.meldungen.empty() || !zeigt(l_, o_.phasen.startliste))
            return {};
        return QStringLiteral("<p class=\"hinweis\">%1 <a href=\"%2\">%3</a></p>\n")
            .arg(nichtBegonnen, startlisteDatei(t_), T("Zur Startliste", "Go to the start list"));
    }
    if (ranglisteVorhanden(t_, l_))
        return ranglistentabelle();
    if (l_.laufend >= 0 && !l_.wirdGeprueft) {
        if (beendet_)
            return hinweis(h(T("%1: Es liegt kein auswertbares Ergebnis vor.", "No valid result is available for the %1.").arg(rundenName(t_, 0))));
        return hinweis(h((l_.beginn.empty() ? T("%1 läuft; ein Zwischenstand liegt noch nicht vor.", "%1 in progress; no standings yet.")
                                            : T("Das Turnier hat noch nicht begonnen. Zuerst: %1.", "The competition has not started yet. First: %1."))
                             .arg(laufendeRunde(t_, l_))));
    }
    return t_.runden.empty() ? hinweis(nichtBegonnen) : QString();
}

QString Turnierseite::gruppentitel(const Ergebniszeile &z, bool noch) const
{
    if (!noch) {
        const bool endrunde = z.letzteRunde >= 0 && istPlatzierungsrunde(t_.runden[static_cast<std::size_t>(z.letzteRunde)]);
        return endrunde ? rundenName(t_, z.letzteRunde) : T("ausgeschieden %1", "eliminated %1").arg(inRunde(t_, z.letzteRunde));
    }
    if (l_.wirdGeprueft)
        return T("Ergebnis wird geprüft", "result being checked");
    return beendet_ ? T("%1 ohne Ergebnis", "%1 without result").arg(rundenName(t_, l_.laufend)) : T("noch im Turnier", "still competing");
}

QString Turnierseite::rangzeile(const Ergebniszeile &z, const QString &platz, bool noch, const QString &vermerk) const
{
    const QString geschlagen = noch || z.geschlagen < 0 ? QStringLiteral("–") : QString::number(z.geschlagen);
    const QString podest = !zwischenstand_ && !z.platz.ohnePlatz() && z.platz.von <= 3
                               ? QStringLiteral(" class=\"platz%1\"").arg(z.platz.von)
                               : QString();
    const QString wertungen = mitWertungen_ ? wertungenDatei(t_) + QStringLiteral("#t%1-w-%2").arg(t_.id).arg(z.startnummer) : QString();
    return QStringLiteral("<tr id=\"t%1-nr-%2\"%3>").arg(t_.id).arg(z.startnummer).arg(podest) + td(h(platz), QStringLiteral("f1"))
           + QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(z.startnummer) + paarZelle(t_, z.startnummer, vermerk, wertungen)
           + td(geschlagen, QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
}

QString Turnierseite::ranglistentitel() const
{
    if (!zwischenstand_)
        return gemeinsamMit_.isEmpty() ? T("Ergebnis", "Result")
                                       : h(T("Gesamtergebnis (gemeinsam mit „%1“)", "Overall result (together with “%1”)").arg(gemeinsamMit_));
    return beendet_ && !l_.wirdGeprueft ? T("Ergebnis (unvollständig)", "Result (incomplete)")
                                        : T("Zwischenstand nach %1", "Standings after %1").arg(h(rundenName(t_, l_.laufend - 1)));
}

QString Turnierseite::ranglistentabelle() const
{
    const auto vm = vermerke(t_, l_);
    const Gesamtergebnis g = zwischenstand_ ? rangliste(t_, l_) : nachKlassen(t_, rangliste(t_, l_)); // Sichtung: nicht nach dem Rechenwert
    const std::vector<int> imTurnier = nochImTurnier(t_, l_);
    const std::map<int, std::string> klassen = sichtungsklassen(t_); // Sichtung: Klasse statt Platz
    // Gegliedert nach der erreichten Runde. Letzte Spalte C 16.2.2 (TSO
    // 2027): Zahl der geschlagenen Teilnehmenden je Paar.
    const QString kopf = QStringLiteral("<tr>") + th(istSichtung(t_) ? T("Klasse", "Class") : T("Platz", "Rank"), QStringLiteral("f1")) + th(T("Nr.", "No."), QStringLiteral("f2 zahl"))
                         + th(paarKopf(), QStringLiteral("paar")) + th(T("Paare geschlagen", "Couples beaten"), QStringLiteral("zahl umbruch"))
                         + QStringLiteral("</tr>\n");
    QString rumpf, gruppe;
    for (const Ergebniszeile &z : g.zeilen) {
        const bool noch = std::find(imTurnier.begin(), imTurnier.end(), z.startnummer) != imTurnier.end();
        const QString titel = gruppentitel(z, noch);
        if (titel != gruppe)
            rumpf += gruppenzeile(titel, 4);
        gruppe = titel;
        const auto klasse = klassen.find(z.startnummer);
        const QString platz = noch ? QStringLiteral("–") : klasse != klassen.end() ? q(klasse->second) : platzZelle(z);
        rumpf += rangzeile(z, platz, noch, vermerkVon(vm, z.startnummer));
    }
    return QStringLiteral("<section aria-labelledby=\"rangliste\">\n<h2 id=\"rangliste\">%1</h2>\n").arg(ranglistentitel())
           + tabelle(T("Rangliste", "Ranking"), kopf, rumpf) + ranglistenhinweise() + QStringLiteral("</section>\n")
           + (!zwischenstand_ && t_.kombination.gesetzt() ? teiltabellen(t_, 0) : QString());
}

// Ausgeschieden wurde in dieser Runde, aber nur der gemeinsame Platzbereich ist bekannt.
bool Turnierseite::kreuzeFehlen(int ri) const
{
    const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
    if (!istAuswahlrunde(r) || ri + 1 >= static_cast<int>(t_.runden.size()) || kreuzeLiegenVor(r))
        return false;
    return !istAjsRunde(r) || (!ajsMitSkating(r.ajs.regeln) && !ajsBuchstaben(r.ajs.regeln)); // dort einzelne Plätze
}

QString Turnierseite::ranglistenhinweise() const
{
    QString s;
    if (zwischenstand_ && !l_.wirdGeprueft)
        s += hinweis(beendet_ ? h(T("%1: Es liegt kein auswertbares Ergebnis vor; die Paare stehen ohne Platz.",
                                    "No valid result is available for the %1; its couples are listed without a rank.")
                                      .arg(rundenName(t_, l_.laufend)))
                              : T("Vorläufig: Paare ohne Platz tanzen noch.", "Provisional: couples without a rank are still competing."));
    if (mitWertungen_)
        s += hinweis(T("Ein Klick auf den Namen zeigt alle Wertungen dazu.", "Select a couple to see all of its marks."));
    QStringList ohneKreuze;
    for (int ri = 0; ri < static_cast<int>(t_.runden.size()); ++ri)
        if (kreuzeFehlen(ri))
            ohneKreuze << rundenName(t_, ri);
    if (!ohneKreuze.isEmpty())
        s += hinweis(h(T("Kreuze liegen nicht vor (%1): angegeben ist der gemeinsame Platzbereich der dort ausgeschiedenen Paare.",
                         "Marks are not available (%1): the shared range of places of the couples eliminated there is given.")
                           .arg(ohneKreuze.join(QStringLiteral(", ")))));
    return s;
}

// --- Endrunde -----------------------------------------------------------------

// Endrunde mit Plätzen je Tanz; Großes vor Kleinem Finale.
QString Turnierseite::endrunden() const
{
    if (!ergebnisZeigen_ || l_.wirdGeprueft)
        return {};
    if (istSichtung(t_) && l_.ergebnisFertig)
        return {}; // Plätze und Punkte bleiben intern (TAF K.2, D.9.2), die Klassen stehen oben
    QString s;
    for (int ri = static_cast<int>(t_.runden.size()) - 1; ri >= 0; --ri) {
        const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
        if (!istPlatzierungsrunde(r))
            continue;
        const QString anker = ri + 1 == static_cast<int>(t_.runden.size()) ? QStringLiteral("endrunde") : QStringLiteral("endrunde-%1").arg(ri + 1);
        s += QStringLiteral("<section aria-labelledby=\"%1\">\n<h2 id=\"%1\">").arg(anker)
             + h(l_.ergebnisFertig ? rundenName(t_, ri) : laufendeRunde(t_, l_)) + QStringLiteral("</h2>\n");
        const Endrundenauswertung e = werteEndrundeImTurnier(t_, r);
        if (!l_.ergebnisFertig || !e.auswertbar) {
            // Ob die Endrunde schon ausgewertet ist, verrät die Seite nicht.
            return s + QStringLiteral("<p class=\"hinweis\">%1</p>\n</section>\n")
                           .arg(beendet_ ? T("Das Ergebnis liegt nicht vor.", "The result is not available.")
                                : l_.wartetAufAbschluss ? T("Das Ergebnis steht hier, sobald das Turnier abgeschlossen ist.",
                                                            "The result will be shown here once the competition is closed.")
                                                        : T("Das Ergebnis liegt noch nicht vor.", "No result yet."));
        }
        s += endrundentabelle(ri, e) + QStringLiteral("</section>\n");
    }
    return s;
}

QString Turnierseite::endrundenzeile(const Runde &r, const Endrundenauswertung &e, const Ergebniszeile &z, std::size_t i) const
{
    QString zeile = QStringLiteral("<tr id=\"t%1-er-%2\">").arg(t_.id).arg(z.startnummer);
    zeile += td(h(platzZelle(z)), QStringLiteral("f1"));
    zeile += QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(z.startnummer);
    zeile += td(h(kurzName(t_, z.startnummer)), QStringLiteral("kurz"));
    // Leer: vor der Runde zurückgezogen.
    const double summe = e.ergebnis.plaetze[i].summe;
    zeile += td(h(summe > 0 ? endrundenzahl(r, summe) : QString()), QStringLiteral("zahl"));
    for (std::size_t d = 0; d < effektiveTaenze(t_, r).size(); ++d) {
        const double platz = e.ergebnis.tanzplaetze[d][i];
        zeile += td(h(platz > 0 ? zahl(platz) : QString()), QStringLiteral("zahl"));
    }
    return zeile + QStringLiteral("</tr>\n");
}

QString Turnierseite::endrundentabelle(int ri, const Endrundenauswertung &e) const
{
    const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
    const auto &taenze = effektiveTaenze(t_, r);
    const QString kopf = QStringLiteral("<tr>") + th(T("Platz", "Rank"), QStringLiteral("f1")) + th(T("Nr.", "No."), QStringLiteral("f2 zahl"))
                         + th(T("Paar", "Couple"), QStringLiteral("kurz")) + th(T("Summe", "Total"), QStringLiteral("zahl"))
                         + tanzspalten(taenze, QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
    const Gesamtergebnis g = gesamtergebnisImTurnier(t_, regelnDesTurniers(v_, t_));
    QString rumpf;
    bool mitD = false;
    for (const Ergebniszeile &z : g.zeilen) {
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
        if (z.letzteRunde != ri || it == r.startnummern.end())
            continue;
        mitD |= z.status == Ergebnisstatus::Disqualifiziert && !z.platz.ohnePlatz(); // WDSF: Letzter der Runde
        rumpf += endrundenzeile(r, e, z, static_cast<std::size_t>(it - r.startnummern.begin()));
    }
    QString s = tabelle(T("Plätze je Tanz", "Places per dance"), kopf, rumpf, QStringLiteral("eng"));
    if (mitD)
        s += hinweis(T("D = disqualifiziert, letzter Platz der Runde; die übrigen Paare rücken auf.",
                       "DQ = disqualified, last place of the round; the other couples move up."));
    return s + tanzLegende(taenze) + endrundenhinweise(ri, e, g);
}

QString Turnierseite::endrundenhinweise(int ri, const Endrundenauswertung &e, const Gesamtergebnis &g) const
{
    const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
    const bool ajs = istAjsRunde(r), ajsSkating = ajs && ajsMitSkating(r.ajs.regeln);
    QString s;
    if (ajsSkating)
        s += hinweis(T("Absolute Wertung (WDSF): Die Punkte werden je Wertungsrichter und Kriterium zu Plätzen, gewertet nach dem Skatingsystem. Einzelwertungen werden nicht veröffentlicht.",
                       "Absolute judging system (WDSF): scores become places per adjudicator and criterion, evaluated by the skating system. Individual marks are not published."));
    else if (ajs)
        s += hinweis(T("Absolute Wertung (WDSF): veröffentlicht werden Platz und Punkte, nicht die Einzelwertungen.",
                       "Absolute judging system (WDSF): places and points are published, not the individual marks."));
    if (std::any_of(e.ergebnis.plaetze.begin(), e.ergebnis.plaetze.end(), [](const Endplatz &p) { return p.regel == 10 || p.regel == 11; }))
        s += hinweis(ajsSkating ? T("Bei gleicher Summe nach Skating-Regel 10/11 entschieden.", "Ties in the total decided by skating rules 10/11.")
                                : T("Bei gleicher Summe nach Skating-Regel 10/11 entschieden (siehe Wertungstabelle).",
                                    "Ties in the total decided by skating rules 10/11 (see marks)."));
    // Geteilt nur, was es im Ergebnis noch ist (eine Stichrunde trennt).
    if (std::any_of(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &z) { return z.letzteRunde == ri && z.platz.bis > z.platz.von; }))
        s += hinweis(T("Geteilter Platz: auch Regel 11 trennt die Paare nicht.", "Shared place: rule 11 does not separate the couples."));
    return s + stichrundenHinweise(t_, ri);
}

QString Turnierseite::erklaerungen() const
{
    if (!ergebnisZeigen_ || t_.runden.empty() || istAjsRunde(t_.runden.back()))
        return {};
    const bool battle = istBattle(t_);
    return erklaerung({battle ? erklaerungSetzliste() : erklaerungKreuze(), battle ? erklaerungBattle() : erklaerungEndrunde(),
                       T("%1 sagt, wie viele Paare dieses Turniers schlechter platziert sind.",
                         "%1 is the number of couples in this competition ranked behind the couple.")
                           .arg(T("„", "“") + T("Paare geschlagen", "Couples beaten") + T("“", "”")), // der Spaltenkopf, auch mit „Crews“
                       erklaerungKlassen(t_)});
}

// --- Kreuzrundenseite ---

// Vorrunde bis Halbfinale: wer weiter ist, mit Kreuzen (Punkten, Stimmen).
class Kreuzrundenseite : private Seitenbau
{
public:
    Kreuzrundenseite(const Seitenbau &bau, const Turnier &t, const Lage &l, int ri);
    QString html();

private:
    const Turnier &t_;
    const Lage &l_;
    const int ri_;
    const Runde &r_;
    bool widerspruch_ = false; // OP-1: das gespeicherte Feld passt nicht mehr zu den Wertungen
    bool weiterBekannt_ = false;
    std::vector<int> naechste_; // Feld der Gewählten
    std::vector<int> zweite_;   // Runden, in denen die Übrigen noch tanzen
    bool hoffnung_ = false;
    bool ajs_ = false, punkte_ = false; // AJS 24 zählt Kreuze, AJS 3.0 Punkte
    bool battle_ = false;               // K.-o.: Stimmen je Paarung (TAF E.1.7.4)
    std::vector<int> summen_;           // entscheidet; beim Diamond Cup mit der Runde davor
    std::vector<bool> hinten_;          // AJS: Rückzug/DQ, ohne Punkte
    bool liegenVor_ = false, offen_ = false;
    bool kreuze_ = false; // Kreuze oder Punkte werden gezeigt
    bool jeTanz_ = false; // Spalten je Tanz aus den Einzelkreuzen
    bool platzspalte_ = false;
    std::map<int, Platzbereich> plaetze_;
    std::vector<std::vector<std::vector<int>>> einzeln_; // Kreuze je Tanz, Paar und Wertungsrichter

    void bereiteVor();
    void uebernimmPunkte();
    bool kommtWeiter(int nr) const;
    // Gruppe in der Tabelle: 0 weiter, dann je Runde der Übrigen eine, zuletzt die Ausgeschiedenen.
    int gruppeVon(int nr) const;
    int gruppeAus() const { return static_cast<int>(zweite_.size()) + 1; }
    int summeVon(std::size_t i) const { return i < summen_.size() ? summen_[i] : 0; }
    QString rundeImSatz(int folge) const;
    QString zielname() const;
    QString kreuzwort() const { return battle_ ? T("Stimmen", "Votes") : T("Kreuze", "Marks"); }
    QString angaben() const;
    QString weiterText() const;
    std::vector<std::size_t> ordnung() const;
    QString paartabelle() const;
    QString tabellentitel() const;
    QString tabellenkopf() const;
    QString gruppentext(int gruppe) const;
    QString paarzeile(std::size_t i, const std::map<int, QStringList> &vm) const;
    QString kreuzzelle(std::size_t i) const;
    QString ausgangzelle(int nr, int gruppe) const;
    QString kreuzabschnitt() const;
    QString kreuzhinweise() const;
    QString einzelkreuze() const;
    QString einzeltabelle(const std::vector<std::vector<int>> &kreuze, const std::vector<std::size_t> &nachNr, const QStringList &kennung) const;
};

bool enthaelt(const std::vector<int> &nummern, int nr)
{
    return std::find(nummern.begin(), nummern.end(), nr) != nummern.end();
}

// Ein Eintrag der Angabenliste; `w` ist fertiges HTML.
QString angabe(const QString &k, const QString &w)
{
    return QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(k, w);
}

Kreuzrundenseite::Kreuzrundenseite(const Seitenbau &bau, const Turnier &t, const Lage &l, int ri)
    : Seitenbau(bau), t_(t), l_(l), ri_(ri), r_(t.runden[static_cast<std::size_t>(ri)])
{
}

QString Kreuzrundenseite::html()
{
    const QString titel = rundenName(t_, ri_);
    const QString seitentitel = turnierName(t_) + QStringLiteral(" – ") + titel;
    const QString wirdGeprueft = hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked."));
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t_)), h(titel));
    s += unterzeile(t_) + unterseitenNav(t_, l_, rundeDatei(t_, ri_));
    if (feldZurueckgehalten(t_, ri_, regelnDesTurniers(v_, t_)) || (l_.wirdGeprueft && ri_ > l_.laufend)) // OP-1: auch das Feld selbst
        return seite(seitentitel, brot(&t_, titel), s + wirdGeprueft, rundeDatei(t_, ri_), true);

    bereiteVor();
    if (widerspruch_)
        s += wirdGeprueft;
    s += angaben() + kreuzabschnitt() + einzelkreuze();
    return seite(seitentitel, brot(&t_, titel), s, rundeDatei(t_, ri_), offen_);
}

void Kreuzrundenseite::bereiteVor()
{
    // OP-1: Passt das gespeicherte Feld nicht mehr zu den Wertungen, nennt die Seite kein „weiter“.
    widerspruch_ = !folgefeldWarnung(t_, ri_, regelnDesTurniers(v_, t_)).empty();
    weiterBekannt_ = !widerspruch_ && ri_ + 1 < static_cast<int>(t_.runden.size());
    if (weiterBekannt_)
        naechste_ = feldDerGewaehlten(t_, ri_);
    // Folgt eine Hoffnungsrunde, ein Kleines Finale oder eine Platzierungsrunde, tanzen die Übrigen dort noch.
    hoffnung_ = folgtHoffnungsrunde(t_, ri_);
    zweite_ = rundenDerUebrigen(t_, ri_);
    ajs_ = istAjsRunde(r_);
    punkte_ = ajs_ && !ajsMitSkating(r_.ajs.regeln);
    battle_ = r_.begegnungen;
    summen_ = wertungskreuze(t_, r_);
    hinten_.assign(r_.startnummern.size(), false);
    liegenVor_ = kreuzeLiegenVor(r_);
    if (ajs_)
        uebernimmPunkte();
    // Bis die nächste Runde feststeht, keine Kreuze und keine Teilsummen –
    // auch dann nicht, wenn schon alle Zettel eingegeben sind.
    offen_ = !rundeEntschieden(t_, l_, ri_);
    kreuze_ = liegenVor_ && !offen_;
    einzeln_ = effektiveKreuze(r_);
    jeTanz_ = kreuze_ && r_.eingabeart != Eingabeart::Kreuzsumme && !ajs_;
    // Plätze aus der gemeinsamen Rangliste: gleiche Zahlen wie auf der Turnierseite.
    if (weiterBekannt_ && ranglisteVorhanden(t_, l_))
        for (const Ergebniszeile &z : rangliste(t_, l_).zeilen)
            if (z.letzteRunde == ri_)
                plaetze_[z.startnummer] = z.platz;
    platzspalte_ = weiterBekannt_ && !plaetze_.empty();
}

// AJS: Punkte statt Kreuze, keine Einzelwertungen (Annahme AJS-A6/A9).
void Kreuzrundenseite::uebernimmPunkte()
{
    const Rundenergebnis e = werteRunde(t_, r_);
    liegenVor_ = e.auswertbar && e.starter.size() == r_.startnummern.size();
    summen_.assign(r_.startnummern.size(), 0);
    for (std::size_t i = 0; liegenVor_ && i < e.starter.size(); ++i) {
        summen_[i] = e.starter[i].letzter ? 0 : e.starter[i].rangschluessel;
        hinten_[i] = e.starter[i].letzter;
    }
}

bool Kreuzrundenseite::kommtWeiter(int nr) const
{
    return enthaelt(naechste_, nr);
}

int Kreuzrundenseite::gruppeVon(int nr) const
{
    if (kommtWeiter(nr))
        return 0;
    for (std::size_t g = 0; g < zweite_.size(); ++g)
        if (enthaelt(t_.runden[static_cast<std::size_t>(zweite_[g])].startnummern, nr))
            return static_cast<int>(g) + 1;
    return gruppeAus();
}

QString Kreuzrundenseite::rundeImSatz(int folge) const
{
    const QString name = folge >= 0 ? rundenName(t_, folge) : T("nächste Runde", "next round");
    return en_ ? name : QString::fromStdString(rundeMitArtikel(name.toStdString()));
}

QString Kreuzrundenseite::zielname() const
{
    return rundeImSatz(rundeDerGewaehlten(t_, ri_));
}

QString Kreuzrundenseite::angaben() const
{
    QString dl = angabe(T("Paare", "Couples"), QString::number(gestartetePaare(t_, r_)));
    if (r_.zuQualifizieren > 0 && !battle_ && !(ajs_ && ajsBuchstaben(r_.ajs.regeln)))
        dl += angabe(T("Kreuzvorgabe", "Marks required"),
                     (ajs_ && !punkte_ ? T("%1 je Wertungsrichter, Tanz und Kriterium", "%1 per adjudicator, dance and criterion")
                                       : T("%1 je Wertungsrichter und Tanz", "%1 per adjudicator and dance"))
                         .arg(r_.zuQualifizieren));
    dl += angabe(T("Weiter", "Qualified"), weiterBekannt_ ? h(weiterText()) : T("steht noch nicht fest", "not decided yet"));
    return QStringLiteral("<dl class=\"angaben\">\n") + dl + QStringLiteral("</dl>\n");
}

QString Kreuzrundenseite::weiterText() const
{
    QString weiter = T("%1 Paare in %2", "%1 couples to the %2").arg(naechste_.size()).arg(zielname());
    const auto von = std::count_if(naechste_.begin(), naechste_.end(), [&](int nr) { return enthaelt(r_.startnummern, nr); });
    if (von < static_cast<std::ptrdiff_t>(naechste_.size())) // gesetzte Paare, Nachrücker
        weiter += T(", davon %1 aus dieser Runde", ", %1 of them from this round").arg(von);
    if (kreuze_ && !punkte_ && !battle_)
        if (const int grenze = kleinsteSumme(r_.startnummern, summen_, naechste_); grenze >= 0)
            weiter += T(" (ab %1 Kreuzen)", " (from %1 marks)").arg(grenze);
    if (const std::size_t direkt = direktQualifizierte(t_, ri_).size(); direkt > 0)
        weiter += T(", dazu %1 direkt qualifiziert", ", plus %1 qualified directly").arg(direkt);
    if (hoffnung_)
        return weiter + T(", %1 in die Hoffnungsrunde", ", %1 to the redance").arg(t_.runden[static_cast<std::size_t>(ri_) + 1].startnummern.size());
    for (int j : zweite_)
        weiter += T(", %1 in %2", ", %1 to the %2").arg(t_.runden[static_cast<std::size_t>(j)].startnummern.size()).arg(rundeImSatz(j));
    return weiter;
}

// --- Tabelle der Paare ----------------------------------------------------------

std::vector<std::size_t> Kreuzrundenseite::ordnung() const
{
    std::vector<std::size_t> o(r_.startnummern.size());
    std::iota(o.begin(), o.end(), std::size_t{0});
    std::stable_sort(o.begin(), o.end(), [&](std::size_t a, std::size_t b) {
        if (const int x = gruppeVon(r_.startnummern[a]), y = gruppeVon(r_.startnummern[b]); weiterBekannt_ && x != y)
            return x < y;
        if (kreuze_ && summeVon(a) != summeVon(b))
            return summeVon(a) > summeVon(b);
        return r_.startnummern[a] < r_.startnummern[b];
    });
    return o;
}

// Summe und Ausgang vor den Tänzen: auf dem Handy ohne Wischen sichtbar.
QString Kreuzrundenseite::tabellenkopf() const
{
    QString kopf = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 zahl")) + th(paarKopf(), QStringLiteral("paar"));
    if (kreuze_)
        kopf += th(punkte_ ? T("Punkte", "Points") : kreuzwort(), QStringLiteral("zahl"));
    if (platzspalte_)
        kopf += th(T("Platz", "Rank"), QStringLiteral("ausgang"));
    if (jeTanz_)
        kopf += tanzspalten(effektiveTaenze(t_, r_), QStringLiteral("zahl"));
    return kopf + QStringLiteral("</tr>\n");
}

QString Kreuzrundenseite::gruppentext(int gruppe) const
{
    if (gruppe == 0)
        return T("weiter in %1", "advanced to the %1").arg(zielname());
    if (gruppe == gruppeAus())
        return T("ausgeschieden", "eliminated");
    return hoffnung_ ? T("in der Hoffnungsrunde", "in the redance")
                     : T("weiter in %1", "advanced to the %1").arg(rundeImSatz(zweite_[static_cast<std::size_t>(gruppe) - 1]));
}

QString Kreuzrundenseite::kreuzzelle(std::size_t i) const
{
    if (!ajs_)
        return td(q(wertungskreuzeText(t_, r_, r_.startnummern[i])), QStringLiteral("zahl"));
    return td(hinten_[i] ? QStringLiteral("–") : punkte_ ? h(ajsPunkteText(summeVon(i))) : QString::number(summeVon(i)), QStringLiteral("zahl"));
}

QString Kreuzrundenseite::ausgangzelle(int nr, int gruppe) const
{
    const auto p = plaetze_.find(nr);
    return td(gruppe == 0             ? T("weiter", "advanced")
              : gruppe < gruppeAus()  ? h(rundenName(t_, zweite_[static_cast<std::size_t>(gruppe) - 1]))
              : p == plaetze_.end()   ? QStringLiteral("–")
                                      : h(platzOderStrich(p->second)),
              QStringLiteral("ausgang"));
}

QString Kreuzrundenseite::paarzeile(std::size_t i, const std::map<int, QStringList> &vm) const
{
    const int nr = r_.startnummern[i];
    const int gruppe = gruppeVon(nr);
    const bool weiter = weiterBekannt_ && gruppe == 0;
    QString klasse;
    if (weiterBekannt_ && (gruppe == 0 || gruppe == gruppeAus()))
        klasse = weiter ? QStringLiteral(" class=\"weiter\"") : QStringLiteral(" class=\"aus\"");
    QString z = QStringLiteral("<tr id=\"t%1-r%2-%3\"%4><th scope=\"row\" class=\"f1 zahl\">%3</th>").arg(t_.id).arg(ri_ + 1).arg(nr).arg(klasse);
    z += paarZelle(t_, nr, weiter ? QString() : vermerkVon(vm, nr));
    if (kreuze_)
        z += kreuzzelle(i);
    if (platzspalte_)
        z += ausgangzelle(nr, gruppe);
    for (std::size_t d = 0; jeTanz_ && d < effektiveTaenze(t_, r_).size(); ++d) {
        const std::vector<int> kreuze = d < einzeln_.size() && i < einzeln_[d].size() ? einzeln_[d][i] : std::vector<int>{};
        z += td(QString::number(std::count_if(kreuze.begin(), kreuze.end(), [](int x) { return x != 0; })), QStringLiteral("zahl"));
    }
    return z + QStringLiteral("</tr>\n");
}

QString Kreuzrundenseite::paartabelle() const
{
    const int spalten = 2 + (kreuze_ ? 1 : 0) + (platzspalte_ ? 1 : 0) + (jeTanz_ ? static_cast<int>(effektiveTaenze(t_, r_).size()) : 0);
    const auto vm = vermerke(t_, l_);
    QString rumpf;
    int letzteGruppe = -1;
    for (std::size_t i : ordnung()) {
        if (const int gruppe = gruppeVon(r_.startnummern[i]); weiterBekannt_ && letzteGruppe != gruppe) {
            letzteGruppe = gruppe;
            rumpf += gruppenzeile(gruppentext(gruppe), spalten);
        }
        rumpf += paarzeile(i, vm);
    }
    QString s = tabelle(tabellentitel(), tabellenkopf(), rumpf, QStringLiteral("eng"));
    if (weiterBekannt_ && !liegenVor_ && letzteGruppe == gruppeAus()) // die Ausgeschiedenen stehen zuletzt
        s += hinweis(T("Die ausgeschiedenen Paare teilen sich den Platzbereich der Runde.",
                       "The eliminated couples share the range of places of the round."));
    return s;
}

QString Kreuzrundenseite::tabellentitel() const
{
    return !kreuze_  ? T("Paare der Runde", "Couples of the round")
           : punkte_ ? T("Punkte je Paar", "Points per couple")
           : battle_ ? T("Stimmen je Paar", "Votes per couple")
                     : T("Kreuze je Paar", "Marks per couple");
}

QString Kreuzrundenseite::kreuzabschnitt() const
{
    QString s = QStringLiteral("<section aria-labelledby=\"kreuze\">\n<h2 id=\"kreuze\">%1</h2>\n")
                    .arg(!kreuze_ ? T("Teilnehmer", "Couples") : punkte_ ? T("Punkte", "Points") : kreuzwort());
    if (offen_)
        s += hinweis(T("Die Wertungen stehen hier, sobald die nächste Runde feststeht.",
                       "The marks will be shown here once the next round has been decided."));
    else if (!kreuze_)
        s += hinweis(T("Die Wertungen dieser Runde liegen nicht vor.", "The marks of this round are not available."));
    if (kreuze_ && !ajs_ && !r_.kreuzeAusRunden.empty())
        s += hinweis(T("Für Weiterkommen und Platz zählen die Kreuze aus %1 Runden zusammen. In Klammern stehen die der einzelnen Runden.",
                       "The marks of %1 rounds count together for qualifying and ranking. The marks of each round are given in brackets.")
                         .arg(r_.kreuzeAusRunden.size() + 1));
    return s + paartabelle() + kreuzhinweise() + QStringLiteral("</section>\n");
}

QString Kreuzrundenseite::kreuzhinweise() const
{
    QString s;
    if (jeTanz_)
        s += tanzLegende(effektiveTaenze(t_, r_));
    if (kreuze_ && !ajs_)
        s += erklaerung({battle_ ? erklaerungBattle() : erklaerungKreuze()});
    if (kreuze_ && !ajs_ && r_.eingabeart == Eingabeart::Kreuzsumme)
        s += hinweis(T("Erfasst wurde nur die Kreuzsumme je Paar; Einzelkreuze liegen nicht vor.",
                       "Only the total per couple was recorded; individual marks are not available."));
    if (!r_.ausfaelle.empty())
        s += hinweis(battle_ ? T("Ausgefallene Paare erhalten keine Stimme.", "Couples who dropped out receive no votes.")
                             : T("Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz.",
                                 "Couples who dropped out receive no marks from the affected dance on."));
    return s;
}

// --- Einzelkreuze je Wertungsrichter ----------------------------------------------

QString Kreuzrundenseite::einzelkreuze() const
{
    if (!jeTanz_ || !einzelwertungen(t_) || einzeln_.empty())
        return {};
    const auto &taenze = effektiveTaenze(t_, r_);
    QStringList namen;
    const QStringList kennung = wrKennungen(t_, r_, einzeln_[0].empty() ? 0 : static_cast<int>(einzeln_[0][0].size()), &namen);
    std::vector<std::size_t> nachNr(r_.startnummern.size());
    std::iota(nachNr.begin(), nachNr.end(), std::size_t{0});
    std::sort(nachNr.begin(), nachNr.end(), [&](std::size_t a, std::size_t b) { return r_.startnummern[a] < r_.startnummern[b]; });
    QString s = QStringLiteral("<section aria-labelledby=\"einzel\">\n<h2 id=\"einzel\">%1</h2>\n")
                    .arg(battle_ ? T("Stimmen je Wertungsrichter", "Votes per adjudicator") : T("Kreuze je Wertungsrichter", "Marks per adjudicator"));
    for (std::size_t d = 0; d < einzeln_.size() && d < taenze.size(); ++d)
        s += tabelle(begriff(taenze[d]), QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 nr")) + wertungsrichterspalten(kennung, namen)
                                             + th(T("Summe", "Total"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n"),
                     einzeltabelle(einzeln_[d], nachNr, kennung), QStringLiteral("eng"));
    return s + wertungsrichterzeile(kennung, namen, QStringLiteral(": ")) + QStringLiteral("</section>\n");
}

// Rumpf für einen Tanz, mit den Summen je Wertungsrichter am Ende.
QString Kreuzrundenseite::einzeltabelle(const std::vector<std::vector<int>> &kreuze, const std::vector<std::size_t> &nachNr, const QStringList &kennung) const
{
    QString b;
    std::vector<int> jeWr(static_cast<std::size_t>(kennung.size()), 0);
    for (std::size_t i : nachNr) {
        QString z = QStringLiteral("<tr>") + nummerMitName(t_, r_.startnummern[i]);
        int summe = 0;
        for (std::size_t w = 0; w < jeWr.size(); ++w) {
            const bool x = i < kreuze.size() && w < kreuze[i].size() && kreuze[i][w];
            z += x ? QStringLiteral("<td class=\"mitte\">×</td>") : QStringLiteral("<td class=\"mitte\"></td>");
            summe += x;
            jeWr[w] += x;
        }
        b += z + td(QString::number(summe), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
    }
    b += QStringLiteral("<tr class=\"summe\"><th scope=\"row\" class=\"f1 nr\">") + T("Summe", "Total") + QStringLiteral("</th>");
    for (int anzahl : jeWr)
        b += td(QString::number(anzahl), QStringLiteral("mitte"));
    return b + td(QString::number(std::accumulate(jeWr.begin(), jeWr.end(), 0)), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
}

class Exporter : private Seitenbau
{
public:
    Exporter(const Veranstaltung &v, const HtmlExportOptionen &o, const QDir &ziel, const std::set<QString> &alteDateien,
             const std::map<int, QString> &alteHashes)
        : Seitenbau(v, o, stand_), text_(o.text), ziel_(ziel), alteDateien_(alteDateien), alteHashes_(alteHashes)
    {
    }

    std::map<QString, QByteArray> erzeuge(HtmlExportErgebnis &erg);
    const std::set<QString> &behalten() const { return stand_.behalten; }
    const std::map<int, QString> &hashes() const { return neueHashes_; }

private:
    Exportstand stand_;
    bool text_; // auch als Text
    std::map<QString, QByteArray> dateien_;
    QDir ziel_;
    std::set<QString> alteDateien_;
    std::map<int, QString> alteHashes_;
    std::map<int, QString> neueHashes_;

    // --- Seiten ---------------------------------------------------------------
    QString startseite(const std::map<int, Lage> &lagen) const;
    QString zeitplanseite() const;
    // Errechnete Kombination (TSO F I 6.8.3.2): erst wenn beide Turniere abgeschlossen
    // sind und ihr Ergebnis gezeigt wird. Wird eines wieder geöffnet, entfällt die Seite.
    bool kombinationZeigen(const ErrechneteKombination &k, const std::map<int, Lage> &lagen) const;
    QString kombinationsseite(const ErrechneteKombination &k) const;
    QString wertungenseite(const Turnier &t, const Lage &l) const;
    QString endrundenseite(const Turnier &t, const Lage &l, int ri) const;
    QString paareseite(const std::map<int, Lage> &lagen, bool nachVereinen) const;
    QString startlistenseite(const Turnier &t, const Lage &l) const;
    QString stil() const;

    // --- Vorlage und Formate ----------------------------------------------------
    void bereiteVorlageVor(HtmlExportErgebnis &erg);
    QString textSeite(const QString &html) const;
    // Legt eine erzeugte Seite in den gewählten Formaten ab (name: *.html).
    void legeAb(std::map<QString, QByteArray> &ziel, const QString &name, const QString &html) const;
};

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
    stand_.vorlageKopf = !vl.kopfHtml.trimmed().isEmpty() ? vl.kopfHtml
                   : mitOrdner                     ? lies(ordner.filePath(QStringLiteral("kopf.html")), false)
                                                   : QString();
    stand_.vorlageFuss = !vl.fussHtml.trimmed().isEmpty() ? vl.fussHtml
                   : mitOrdner                     ? lies(ordner.filePath(QStringLiteral("fuss.html")), false)
                                                   : QString();
    const QString css = !vl.cssDatei.isEmpty() ? lies(vl.cssDatei, true)
                        : mitOrdner            ? lies(ordner.filePath(QStringLiteral("stil.css")), false)
                                               : QString();
    if (!css.trimmed().isEmpty()) {
        dateien_[kEigenerStil] = css.toUtf8();
        stand_.eigenesCss = true;
    }
    if (vl.stilErsetzen) {
        if (stand_.eigenesCss)
            stand_.standardStil = false;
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
    for (const QString &roh : {stand_.vorlageKopf, stand_.vorlageFuss}) {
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
    s += u'\n' + T("Stand:", "As of:") + u' ' + stand_.stand + u'\n';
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
            s += stand_.mitSeite.count(t.id) ? QStringLiteral("<li><a href=\"") + htmlTurnierDatei(t) + QStringLiteral("\">") + innen + QStringLiteral("</a></li>\n")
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
        if (!stand_.mitSeite.count(t.id) || !l.sichtbar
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
                verweis = htmlTurnierDatei(stand_.mitSeite.count(eigenes.id) ? eigenes : t) + QStringLiteral("#t%1-teil-%2").arg(eigenes.id).arg(m.startnummer);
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
        const Programm p = berechneProgramm(v_, tag, stand_.jetzt, en_);
        s += QStringLiteral("<section>\n<h2>%1</h2>\n").arg(h(datum(tag)));
        if (p.prognose)
            s += QStringLiteral("<p><strong>%1</strong> %2</p>\n")
                     .arg(h(T("Stand %1 Uhr.", "As of %1.").arg(uhr(stand_.jetzt))),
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
                if (t != v_.turniere.end() && stand_.mitSeite.count(t->id))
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
                 .arg(h(art), stand_.mitSeite.count(t->id) ? QStringLiteral("<a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), h(turnierName(*t)))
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
    stand_.stand = en_ ? QLocale(QLocale::English).toString(zeit, QStringLiteral("d MMM yyyy, HH:mm"))
                 : zeit.toString(QStringLiteral("dd.MM.yyyy, HH:mm 'Uhr'"));

    stand_.jetzt = zeit.toString(Qt::ISODate).left(19).toStdString();

    if (html_ && !o_.logoPfad.isEmpty()) {
        const QFileInfo fi(o_.logoPfad);
        const QString endung = fi.suffix().toLower();
        QFile f(o_.logoPfad);
        if (!kBildEndungen.contains(endung))
            erg.hinweise << QStringLiteral("Logo nicht übernommen: Dateityp „%1“ wird nicht unterstützt.").arg(endung);
        else if (!f.open(QIODevice::ReadOnly))
            erg.hinweise << QStringLiteral("Logo nicht übernommen: Datei nicht lesbar.");
        else {
            stand_.logo = QStringLiteral("logo.") + endung;
            dateien_[stand_.logo] = f.readAll();
        }
    }

    std::map<int, Lage> lagen;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i)
        lagen[static_cast<int>(i)] = lage(v_.turniere[i]);

    bereiteVorlageVor(erg);
    if (html_ && stand_.standardStil)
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
                    stand_.behalten.insert(a);
            if (stand_.behalten.count(htmlTurnierDatei(t)))
                stand_.mitSeite.insert(t.id);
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
            legeAb(seiten, htmlTurnierDatei(t), Turnierseite(*this, t, l).html());
            if (l.zustand != Turnierzustand::Ausgefallen) {
                if (!t.meldungen.empty() && zeigt(l, o_.phasen.startliste))
                    legeAb(seiten, startlisteDatei(t), startlistenseite(t, l));
                if (wertungenZeigen(t, l))
                    legeAb(seiten, wertungenDatei(t), wertungenseite(t, l));
                for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
                    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
                    if (istAuswahlrunde(r)) {
                        if (zeigt(l, o_.phasen.runden))
                            legeAb(seiten, rundeDatei(t, ri), Kreuzrundenseite(*this, t, l, ri).html());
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
            hash.addData(QString::fromUtf8(inhalt).remove(stand_.stand).toUtf8());
        }
        const QString hex = QString::fromLatin1(hash.result().toHex());
        neueHashes_[t.id] = hex;
        stand_.mitSeite.insert(t.id);
        bool unveraendert = o_.nurGeaenderte && alteHashes_.count(t.id) && alteHashes_.at(t.id) == hex;
        for (const auto &[name, inhalt] : seiten)
            unveraendert = unveraendert && QFile::exists(ziel_.filePath(name));
        if (unveraendert) {
            for (const auto &[name, inhalt] : seiten)
                stand_.behalten.insert(name);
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
