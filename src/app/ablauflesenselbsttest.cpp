// Werkzeug für ganze Turnierabläufe: jede Ausgabe in dieselbe Form bringen und vergleichen (ablaufwerkzeugselbsttest.h).
#include "ablaufwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "hauptfenster.h"
#include "liveexport.h"
#include "runden.h"
#include "seiten.h"
#include "turnierfenster.h"

#include "feed/feed.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/begriffe.h"
#include "kern/solofinale.h"
#include "kern/rundenablauf.h"
#include "kern/verfahren.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTextDocumentFragment>

#include <algorithm>

namespace tz::ablauf {
namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

const QMap<Feld, QString> kFelder{{Feld::Starter, "Starter"}, {Feld::Anzahl, "Anzahl"}, {Feld::Heats, "Heats"}, {Feld::Richter, "Richter"}, {Feld::Summen, "Summen"},
                                  {Feld::Weiter, "Weiter"}, {Feld::AnzahlWeiter, "AnzahlWeiter"}, {Feld::Raus, "Raus"}, {Feld::Ausgefallen, "Ausgefallen"},
                                  {Feld::Disqualifiziert, "Disqualifiziert"}, {Feld::Plaetze, "Plaetze"}};
const QMap<Quelle, QString> kQuellen{{Quelle::Ablauf, "Ablauf"}, {Quelle::Runden, "Reiter Runden"}, {Quelle::Ergebnis, "Reiter Ergebnis"}, {Quelle::Druck, "Druck"},
                                     {Quelle::Tablet, "Tablet"}, {Quelle::Digi, "Digi"}, {Quelle::Monitor, "Saalmonitor"}, {Quelle::Webseite, "Webseite"},
                                     {Quelle::Feed, "Feed"}, {Quelle::Bericht, "Turnierbericht"}, {Quelle::Meldung, "Meldung"}};

// Sammelt, was eine Ausgabe über die Runde sagt, und schreibt es in die gemeinsame Form.
struct Sammler {
    QList<int> starter, weiter, raus, ausgefallen, disq;
    QMap<int, QString> summen, plaetze;
    QStringList heats, richter;
    int anzahl = -1, anzahlWeiter = -1;
    QList<Feld> auchLeer; // die Ausgabe sagt ausdrücklich „niemand“

    static QString liste(QList<int> l)
    {
        std::sort(l.begin(), l.end());
        l.erase(std::unique(l.begin(), l.end()), l.end());
        QStringList t;
        for (int nr : l)
            t << QString::number(nr);
        return t.join(u' ');
    }
    static QString werte(const QMap<int, QString> &m)
    {
        QStringList t;
        for (auto i = m.cbegin(); i != m.cend(); ++i)
            t << QStringLiteral("%1=%2").arg(i.key()).arg(i.value());
        return t.join(u' ');
    }
    // „10.–11.“, „14.“; „12. D“: disqualifiziert mit Platz (WDSF). „–“, „D“, „disq.“ und „weiter“ sind kein Platz.
    void platz(int nr, QString text)
    {
        static const QRegularExpression form(QStringLiteral("^(\\d+)\\.(?:–(\\d+)\\.)?( D| \\(D\\))?(?: \\(Rückzug\\))?$"));
        if (const auto m = form.match(text.simplified()); m.hasMatch()) {
            platz(nr, m.captured(1).toInt(), m.captured(2).toInt());
            if (!m.captured(3).isEmpty())
                disq << nr;
        }
    }
    void platz(int nr, int von, int bis) { plaetze[nr] = bis > von ? QStringLiteral("%1-%2").arg(von).arg(bis) : QString::number(von); }
    void heat(const QString &tanz, const QList<QList<int>> &gruppen)
    {
        QStringList g;
        for (const QList<int> &x : gruppen)
            g << liste(x);
        heats << QStringLiteral("%1: %2").arg(tanz, g.join(QStringLiteral(" | ")));
    }
    // Tabellen mit Großem und Kleinem Finale: für die Runde zählen nur die Zeilen ohne die Starter des anderen.
    void ohne(const std::set<int> &andere)
    {
        for (QList<int> *l : {&starter, &disq})
            l->removeIf([&](int nr) { return andere.contains(nr); });
        for (QMap<int, QString> *m : {&summen, &plaetze})
            m->removeIf([&](const auto &x) { return andere.contains(x.key()); });
    }
    Bild bild() const
    {
        Bild b;
        const auto nimm = [&](Feld f, const QString &text) {
            if (!text.isEmpty() || auchLeer.contains(f))
                b[f] = text;
        };
        nimm(Feld::Starter, liste(starter));
        nimm(Feld::Weiter, liste(weiter));
        nimm(Feld::Raus, liste(raus));
        nimm(Feld::Ausgefallen, liste(ausgefallen));
        nimm(Feld::Disqualifiziert, liste(disq));
        nimm(Feld::Summen, werte(summen));
        nimm(Feld::Plaetze, werte(plaetze));
        nimm(Feld::Heats, heats.join(QStringLiteral("; ")));
        QStringList wr = richter;
        wr.sort();
        nimm(Feld::Richter, wr.join(u' '));
        nimm(Feld::Anzahl, anzahl >= 0 ? QString::number(anzahl) : QString());
        nimm(Feld::AnzahlWeiter, anzahlWeiter >= 0 ? QString::number(anzahlWeiter) : QString());
        return b;
    }
};

QList<int> zahlen(const QString &text) // „102, 104“, „102  104“
{
    static const QRegularExpression zahl(QStringLiteral("\\d+"));
    QList<int> l;
    for (auto i = zahl.globalMatch(text); i.hasNext();)
        l << i.next().captured().toInt();
    return l;
}
QList<int> nummernAus(const QJsonArray &a)
{
    QList<int> l;
    for (const QJsonValue &x : a)
        l << (x.isObject() ? x["startnummer"].toInt() : x.toInt());
    return l;
}
QList<QList<int>> gruppenAus(const QJsonArray &a)
{
    QList<QList<int>> l;
    for (const QJsonValue &x : a)
        l << nummernAus(x.toArray());
    return l;
}
QString zahlText(double x) { return QString::number(x).replace(u'.', u','); }
int ersteZahl(const QString &text) { const auto l = zahlen(text); return l.isEmpty() ? -1 : l.first(); }

// Eine Tabelle mit Spaltentiteln: aus dem Fenster und aus dem Ausdruck.
struct Tafel {
    QString ueberschrift;
    QStringList kopf;
    QList<QStringList> zeilen;
    int spalte(const QString &titel) const { return static_cast<int>(kopf.indexOf(titel)); }
    QString feld(const QStringList &z, const QString &titel) const { return z.value(spalte(titel)); }
};
Tafel tafel(const QTableWidget *t, const QWidget *seite) // nur, was zu sehen ist
{
    Tafel x;
    if (!t->isVisibleTo(seite))
        return x;
    for (int s = 0; s < t->columnCount(); ++s)
        x.kopf << (t->horizontalHeaderItem(s) ? t->horizontalHeaderItem(s)->text() : QString());
    for (int z = 0; z < t->rowCount(); ++z) {
        QStringList l;
        for (int s = 0; s < t->columnCount(); ++s) {
            const auto *wahl = qobject_cast<const QComboBox *>(t->cellWidget(z, s));
            l << (wahl ? wahl->currentText() : t->item(z, s) ? t->item(z, s)->text() : QString());
        }
        x.zeilen << l;
    }
    return x;
}
QList<Tafel> tafeln(const Dokument &d)
{
    QList<Tafel> l;
    for (const Abschnitt &a : d.abschnitte) {
        Tafel x;
        x.ueberschrift = a.ueberschrift;
        for (const Spalte &s : a.spalten)
            x.kopf << s.titel;
        for (const Zeile &z : a.zeilen)
            if (!z.trenner)
                x.zeilen << QStringList(z.zellen.begin(), z.zellen.end());
        l << x;
    }
    return l;
}

// Ergebniszeilen mit Platz, Nr., Summe/Kreuze (Fenster, Ergebnisliste, Ausgeschiedene)
void ergebniszeilen(Sammler &s, const Tafel &t)
{
    for (const QStringList &z : t.zeilen) {
        const int nr = t.feld(z, QStringLiteral("Nr.")).toInt();
        const QString platz = t.feld(z, QStringLiteral("Platz")), lage = t.feld(z, QStringLiteral("Ergebnis"));
        s.platz(nr, platz);
        for (const QString &x : {QStringLiteral("Summe"), QStringLiteral("Summe der Plätze"), QStringLiteral("Kreuze")})
            if (t.spalte(x) >= 0)
                s.summen[nr] = t.feld(z, x).section(QStringLiteral(" ("), 0, 0); // „7,5 (Regel 11)“
        if (platz == QStringLiteral("disq.") || platz == QStringLiteral("D") || lage == QStringLiteral("disqualifiziert"))
            s.disq << nr;
    }
}

// Kreuzrunde mit allen Paaren: wer weiterkommt, behält hier noch keinen Platz.
void kreuzzeilen(Sammler &s, const Tafel &t, const std::function<bool(const QStringList &)> &weiter)
{
    s.auchLeer = {Feld::Disqualifiziert};
    ergebniszeilen(s, t);
    for (const QStringList &z : t.zeilen) {
        const int nr = t.feld(z, QStringLiteral("Nr.")).toInt();
        s.starter << nr;
        (weiter(z) ? s.weiter : s.raus) << nr;
        if (weiter(z))
            s.plaetze.remove(nr);
    }
}

QString dateitext(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

struct Webzeile {
    int nr = 0;
    QString klasse, vermerk;
    QStringList zellen;
};
// Zeilen <tr id="t1-r2-101" …>; `teil` ist hier „r2“.
QList<Webzeile> webzeilen(const QString &html, int turnier, const QString &teil)
{
    const auto text = [](const QString &h) { return QTextDocumentFragment::fromHtml(h).toPlainText().simplified(); };
    const QRegularExpression zeile(QStringLiteral("<tr id=\"t%1-%2-(\\d+)\"([^>]*)>(.*?)</tr>").arg(turnier).arg(teil), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression zelle(QStringLiteral("<t[dh][^>]*>(.*?)</t[dh]>"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression vermerk(QStringLiteral("<span class=\"vermerk\">(.*?)</span>"));
    static const QRegularExpression klasse(QStringLiteral("class=\"([^\"]*)\""));
    QList<Webzeile> l;
    for (auto i = zeile.globalMatch(html); i.hasNext();) {
        const auto m = i.next();
        Webzeile z{m.captured(1).toInt(), klasse.match(m.captured(2)).captured(1), text(vermerk.match(m.captured(3)).captured(1)), {}};
        for (auto k = zelle.globalMatch(m.captured(3)); k.hasNext();)
            z.zellen << text(k.next().captured(1));
        l << z;
    }
    return l;
}
int webangabe(const QString &html, const QString &name) // <dt>Paare</dt><dd>15</dd>
{
    const QRegularExpression angabe(QStringLiteral("<dt>%1</dt><dd>(\\d+)").arg(name));
    const auto m = angabe.match(html);
    return m.hasMatch() ? m.captured(1).toInt() : -1;
}

} // namespace

// --- Fenster --------------------------------------------------------------------

QList<Ausgabe> Buehne::liesFenster(int runde)
{
    QList<Ausgabe> aus;
    const auto fertig = [&](Quelle quelle, const QString &name, const Sammler &s) { aus << Ausgabe{quelle, name, s.bild()}; };
    AblaufSeite *seite = a();
    if (runde == kGesamt) {
        if (const Tafel t = tafel(seite->checkinTabelle(), seite); !t.zeilen.isEmpty()) {
            Sammler s;
            for (const QStringList &z : t.zeilen) {
                const int nr = t.feld(z, QStringLiteral("Nr.")).toInt();
                s.starter << nr;
                if (z.last().startsWith(QStringLiteral("fehlt")) || z.contains(QStringLiteral("fehlt unentschuldigt")))
                    s.ausgefallen << nr;
            }
            fertig(Quelle::Ablauf, QStringLiteral("Check-in"), s);
        }
        return aus;
    }
    if (runde == t().ablauf.runde) { // der geführte Ablauf zeigt nur seine Runde
        Sammler kopf;
        static const QRegularExpression paare(QStringLiteral("\\((\\d+) "));
        if (const auto m = paare.match(seite->kopf()->text()); m.hasMatch())
            kopf.anzahl = m.captured(1).toInt();
        fertig(Quelle::Ablauf, QStringLiteral("Kopf"), kopf);
        if (seite->losText()->isVisibleTo(seite)) {
            // Tabelle: je Tanz sein Name, danach je Gruppe eine Zelle mit den Nummern
            Sammler s;
            QString tanz;
            QList<QList<int>> gruppen;
            const auto ablegen = [&] {
                if (!gruppen.isEmpty())
                    s.heat(tanz, gruppen);
                gruppen.clear();
            };
            static const QRegularExpression nurNummern(QStringLiteral("^[\\d\\s]+$"));
            for (const QString &roh : QTextDocumentFragment::fromHtml(seite->losText()->text()).toPlainText().split(u'\n')) {
                const QString x = roh.simplified();
                if (nurNummern.match(x).hasMatch()) {
                    gruppen << zahlen(x);
                } else if (const QString k = tanzkurz(x, runde); !k.isEmpty()) {
                    ablegen();
                    tanz = k;
                }
            }
            ablegen();
            fertig(Quelle::Ablauf, QStringLiteral("Auslosung"), s);
        }
        if (seite->zettel()->isVisibleTo(seite)) {
            Sammler s;
            for (int z = 0; z < seite->zettel()->rowCount(); ++z)
                s.starter << ersteZahl(seite->zettel()->verticalHeaderItem(z)->text());
            fertig(Quelle::Ablauf, QStringLiteral("Zettel"), s);
        }
        if (const Tafel t = tafel(seite->qualifikation(), seite); !t.zeilen.isEmpty()) {
            Sammler s;
            kreuzzeilen(s, t, [&](const QStringList &z) { return t.feld(z, QStringLiteral("Ergebnis")).startsWith(QStringLiteral("weiter")); });
            fertig(Quelle::Ablauf, QStringLiteral("Qualifikation"), s);
        }
        if (const Tafel t = tafel(seite->ergebnis(), seite); !t.zeilen.isEmpty()) {
            Sammler s;
            ergebniszeilen(s, t);
            s.ohne(anderesFinale(runde));
            fertig(Quelle::Ablauf, QStringLiteral("Endrundenergebnis"), s);
        }
    }
    RundenSeite *runden = m_tf->runden();
    runden->zeigeRunde(m_turnier, runde);
    if (const QTableWidget *t = runden->auslosung(); t->isVisibleTo(runden) && t->rowCount() > 0) {
        Sammler s;
        for (int z = 0; z < t->rowCount(); ++z) {
            QList<QList<int>> gruppen;
            for (int g = 0; g < t->columnCount(); ++g)
                if (t->item(z, g) && !t->item(z, g)->text().isEmpty())
                    gruppen << zahlen(t->item(z, g)->text());
            s.heat(tanzkurz(t->verticalHeaderItem(z)->text(), runde), gruppen);
        }
        fertig(Quelle::Runden, QStringLiteral("Auslosung"), s);
    }
    if (const Tafel t = tafel(runden->auswertung(), runden); !t.zeilen.isEmpty()) {
        Sammler s;
        kreuzzeilen(s, t, [&](const QStringList &z) { return !t.feld(z, QStringLiteral("Weiter")).isEmpty(); });
        fertig(Quelle::Runden, QStringLiteral("Auswertung"), s);
    }
    if (const Tafel t = tafel(runden->ajsErgebnis(), runden); !t.zeilen.isEmpty()) { // absolute Wertung
        Sammler s;
        if (istEndrunde(runde))
            ergebniszeilen(s, t);
        else
            kreuzzeilen(s, t, [&](const QStringList &z) { return t.feld(z, QStringLiteral("Weiter")) == QStringLiteral("✓"); });
        fertig(Quelle::Runden, QStringLiteral("Absolute Wertung"), s);
    }
    if (const Tafel t = tafel(runden->endrundeSeite()->ergebnis(), runden); !t.zeilen.isEmpty()) {
        Sammler s;
        ergebniszeilen(s, t);
        fertig(Quelle::Runden, QStringLiteral("Endrunde"), s);
    }
    if (istEndrunde(runde)) {
        m_tf->ergebnis()->zeige(m_turnier);
        Sammler s;
        ergebniszeilen(s, tafel(m_tf->ergebnis()->ergebnis(), m_tf->ergebnis()));
        s.ohne(anderesFinale(runde));
        fertig(Quelle::Ergebnis, QStringLiteral("Endrunde"), s);
    }
    return aus;
}

// --- Druck und Turnierbericht -------------------------------------------------------

Dokument Buehne::druck(Liste liste, int runde) const { return erzeuge(m_f.veranstaltung(), {liste, m_turnier, runde}); }

QList<Ausgabe> Buehne::liesDruck(int runde) const
{
    QList<Ausgabe> aus;
    const auto fertig = [&](const char *name, const Sammler &s) { aus << Ausgabe{Quelle::Druck, QString::fromLatin1(name), s.bild()}; };
    const int ri = std::max(0, runde);
    if (runde == kGesamt) {
        Sammler start, erg, wrt;
        for (const Tafel &t : tafeln(druck(Liste::Startliste, ri)))
            for (const QStringList &z : t.zeilen)
                start.starter << t.feld(z, QStringLiteral("Nr.")).toInt();
        fertig("Startliste", start);
        for (const Tafel &t : tafeln(druck(Liste::Ergebnisliste, ri)))
            ergebniszeilen(erg, t);
        erg.summen.clear(); // steht nur bei der Endrunde
        fertig("Ergebnisliste", erg);
        for (const Tafel &t : tafeln(druck(Liste::WertungstabelleGesamt, ri))) { // je Paar eine Spalte
            const auto zeile = [&](const QString &anfang) {
                for (const QStringList &z : t.zeilen)
                    if (z.first().startsWith(anfang))
                        return z;
                return QStringList();
            };
            const QStringList von = zeile(QStringLiteral("Platz von")), bis = zeile(QStringLiteral("Platz bis"));
            if (!zeile(QStringLiteral("Ergebnis der Endrunde")).isEmpty()) // davor vorläufige Plätze auch der noch Tanzenden
                for (int s = 1; s < t.kopf.size(); ++s) {
                    const int platz = von.value(s).section(u' ', 0, 0).toInt(); // „12 D“: disqualifiziert mit Platz (WDSF)
                    if (platz > 0)
                        wrt.platz(t.kopf[s].toInt(), platz, bis.value(s).section(u' ', 0, 0).toInt());
                    if (von.value(s).endsWith(u'D'))
                        wrt.disq << t.kopf[s].toInt();
                }
        }
        fertig("Wertungstabelle gesamt", wrt);
        return aus;
    }
    Sammler gericht;
    for (const WrZettel &z : druck(Liste::Wertungsrichterzettel, runde).zettel) {
        if (!gericht.richter.contains(z.kuerzel)) // je Tanz ein Zettel in der Endrunde
            gericht.richter << z.kuerzel;
        Sammler s;
        for (const auto &nr : z.nummern)
            s.starter << zahlen(nr);
        aus << Ausgabe{Quelle::Druck, QStringLiteral("Zettel ") + z.kuerzel, s.bild()};
    }
    fertig("Zettel", gericht);
    if (istAjsRunde(t().runden[static_cast<std::size_t>(runde)])) { // absolute Wertung: eigener Zettel, eigene Ergebnisliste
        Sammler zettel, erg;
        static const QRegularExpression wr(QStringLiteral("^Wertungsrichter (\\S+)"));
        for (const Tafel &t : tafeln(druck(Liste::AjsZettel, runde))) {
            if (const QString k = wr.match(t.ueberschrift).captured(1); !k.isEmpty() && !zettel.richter.contains(k))
                zettel.richter << k;
            for (const QStringList &z : t.zeilen)
                if (const int nr = t.feld(z, QStringLiteral("Nr.")).toInt(); nr > 0)
                    zettel.starter << nr;
        }
        fertig("Zettel (absolute Wertung)", zettel);
        if (const QList<Tafel> l = tafeln(druck(Liste::AjsErgebnis, runde)); !l.isEmpty()) {
            ergebniszeilen(erg, l.first());
            if (!istEndrunde(runde))
                erg.plaetze.clear(); // dort auch die der Weitergekommenen
        }
        fertig("Ergebnis (absolute Wertung)", erg);
    }
    {
        Sammler s;
        for (const Tafel &t : tafeln(druck(Liste::AuslosungGruppen, runde))) {
            QList<QList<int>> gruppen;
            for (const QStringList &z : t.zeilen) // Solotanz: je Paar eine Zeile
                gruppen << zahlen(t.feld(z, t.spalte(QStringLiteral("Startnummern")) >= 0 ? QStringLiteral("Startnummern") : QStringLiteral("Nr.")));
            s.heat(tanzkurz(t.ueberschrift, runde), gruppen);
        }
        fertig("Auslosung nach Gruppen", s);
    }
    for (const Tafel &t : tafeln(druck(Liste::AuslosungPaare, runde))) {
        Sammler s;
        for (int sp = 3; sp < t.kopf.size(); ++sp) {
            QList<QList<int>> gruppen;
            for (const QStringList &z : t.zeilen) {
                const int g = z.value(sp).section(u' ', 0, 0).toInt(); // auch „2 (ausgefallen)“
                while (gruppen.size() < g)
                    gruppen.emplaceBack();
                if (g > 0)
                    gruppen[g - 1] << z.first().toInt();
            }
            s.heat(tanzkurz(t.kopf[sp], runde), gruppen);
        }
        for (const QStringList &z : t.zeilen)
            s.starter << z.first().toInt();
        fertig("Auslosung nach Paaren", s);
    }
    {
        // Beide Aushänge zusammen nennen das ganze Feld.
        Sammler s;
        const QList<Tafel> weiter = tafeln(druck(Liste::QualifiziertePaare, runde)), raus = tafeln(druck(Liste::AusgeschiedenePaare, runde));
        if (!weiter.isEmpty() || !raus.isEmpty())
            s.auchLeer = {Feld::Weiter, Feld::Raus, Feld::Disqualifiziert};
        for (const Tafel &t : raus) {
            ergebniszeilen(s, t);
            for (const QStringList &z : t.zeilen)
                s.raus << t.feld(z, QStringLiteral("Nr.")).toInt();
        }
        for (const Tafel &t : weiter)
            for (const QStringList &z : t.zeilen) {
                s.weiter << t.feld(z, QStringLiteral("Nr.")).toInt();
                s.summen[s.weiter.last()] = t.feld(z, t.spalte(QStringLiteral("Punkte")) >= 0 ? QStringLiteral("Punkte") : QStringLiteral("Kreuze"));
            }
        fertig("Qualifizierte und Ausgeschiedene", s);
    }
    for (const Tafel &t : tafeln(druck(Liste::Wertungen, runde))) {
        const bool kreuze = t.ueberschrift.isEmpty() || t.ueberschrift == QStringLiteral("Kreuze je Tanz");
        if (!kreuze && t.ueberschrift != QStringLiteral("Gesamtergebnis")) // Tabelle eines Tanzes
            continue;
        Sammler s; // Platz im Gesamtergebnis: nach Skating, vor einer Stichrunde; das steht darunter
        if (t.ueberschrift.isEmpty())
            s.richter = t.kopf.mid(2, t.kopf.size() - 3); // Nr., Paar, …, Summe
        for (const QStringList &z : t.zeilen) {
            const int nr = z.first().toInt();
            s.starter << nr;
            s.summen[nr] = t.feld(z, QStringLiteral("Summe"));
            if (!t.feld(z, QStringLiteral("weiter")).isEmpty())
                s.weiter << nr;
        }
        aus << Ausgabe{Quelle::Druck, QStringLiteral("Wertungen ") + t.ueberschrift, s.bild()};
    }
    if (istEndrunde(runde)) {
        Sammler vor, ehrung, erg;
        for (const Tafel &t : tafeln(druck(Liste::Vorstellungsliste, runde)))
            for (const QStringList &z : t.zeilen)
                vor.starter << z.first().toInt();
        fertig("Vorstellungsliste", vor);
        for (const Tafel &t : tafeln(druck(Liste::Siegerehrungsliste, runde)))
            ergebniszeilen(ehrung, t);
        ehrung.ohne(anderesFinale(runde));
        fertig("Siegerehrungsliste", ehrung);
        for (const Tafel &t : tafeln(druck(Liste::Ergebnisliste, runde)))
            if (t.spalte(QStringLiteral("Summe")) >= 0) // je Finale eine
                ergebniszeilen(erg, t);
        erg.ohne(anderesFinale(runde));
        fertig("Ergebnisliste", erg);
    }
    return aus;
}

Ausgabe Buehne::liesBericht(int runde) const
{
    Sammler s;
    const QString name = runde == kGesamt ? QString() : q(rundenName(t(), runde));
    for (const Tafel &x : tafeln(druck(Liste::Turnierbericht, std::max(0, runde)))) {
        if (runde == kGesamt && x.ueberschrift == QStringLiteral("Allgemeine Angaben"))
            for (const QStringList &z : x.zeilen)
                if (z.first().endsWith(QStringLiteral(" gemeldet"))) // Paare, Formationen …
                    s.anzahl = ersteZahl(z.value(1));
        if (x.ueberschrift == QStringLiteral("Runden")) {
            for (const QStringList &z : x.zeilen)
                if (z.first() == name) {
                    s.anzahl = ersteZahl(z.value(1));
                    s.anzahlWeiter = ersteZahl(z.value(3));
                    s.auchLeer = {Feld::Ausgefallen, Feld::Disqualifiziert};
                }
        } else if (x.ueberschrift == QStringLiteral("Ausfälle und Disqualifikationen")) {
            for (const QStringList &z : x.zeilen)
                if (z.first() == name)
                    (z.value(3) == QStringLiteral("Disqualifikation") ? s.disq : s.ausgefallen) << z.value(1).toInt();
        }
    }
    for (const Abschnitt &x : druck(Liste::Turnierbericht, std::max(0, runde)).abschnitte)
        if (x.ueberschrift.startsWith(QStringLiteral("Trickbegrenzung"))) // „Nr. 208 (Kleines Finale): Disqualifikation …“
            for (const QStringList &l : {x.kopfzeilen, x.hinweise})
                for (const QString &h : l)
                    if (runde != kGesamt && h.contains(QStringLiteral("(%1): Disqualifikation").arg(name)))
                        s.disq << ersteZahl(h);
    return {Quelle::Bericht, QString(), s.bild()};
}

// --- Geräte -------------------------------------------------------------------------

QList<Ausgabe> Buehne::liesTablet(int runde)
{
    QList<Ausgabe> aus;
    const auto fertig = [&](const char *name, const Sammler &s) { aus << Ausgabe{Quelle::Tablet, QString::fromLatin1(name), s.bild()}; };
    const auto teil = [&](const char *name) {
        return http("GET", QStringLiteral("/api/leitung/turnier/%1/%2?runde=%3").arg(t().id).arg(name).arg(std::max(0, runde)), {}, m_tablet);
    };
    if (runde == kGesamt) {
        Sammler start, erg;
        const QJsonObject o = teil("starter");
        start.anzahl = o["gemeldet"].toInt(-1);
        for (const QJsonValue &z : o["zeilen"].toArray()) {
            start.starter << z["startnummer"].toInt();
            if (z["anwesenheit"].toString().startsWith(QStringLiteral("fehlt")))
                start.ausgefallen << z["startnummer"].toInt();
        }
        fertig("Starter", start);
        for (const QJsonValue &z : teil("ergebnis")["zeilen"].toArray())
            erg.platz(z["startnummer"].toInt(), z["platz"].toString());
        fertig("Ergebnis", erg);
        return aus;
    }
    Sammler kopf, los, zwischen, wertung, vor;
    kopf.anzahl = http("GET", QStringLiteral("/api/leitung/turnier/%1").arg(t().id), {}, m_tablet)["runden"].toArray().at(runde)["paare"].toInt(-1);
    fertig("Kopf", kopf);
    for (const QJsonValue &x : teil("auslosung")["taenze"].toArray())
        los.heat(tanzkurz(x["tanz"].toString(), runde), gruppenAus(x["gruppen"].toArray()));
    fertig("Auslosung", los);
    if (const QJsonObject o = teil("zwischenstand"); o["runde"].toInt(-1) == runde) { // die letzte Kreuzrunde bis `runde`
        if (o["entschieden"].toBool())
            zwischen.auchLeer = {Feld::Disqualifiziert};
        for (const QJsonValue &z : o["qualifiziert"].toArray()) {
            zwischen.weiter << z["startnummer"].toInt();
            zwischen.summen[zwischen.weiter.last()] = zahlText(z["kreuze"].toDouble());
        }
        for (const QJsonValue &z : o["ausgeschieden"].toArray()) {
            zwischen.raus << z["startnummer"].toInt();
            zwischen.summen[zwischen.raus.last()] = zahlText(z["kreuze"].toDouble());
            zwischen.platz(zwischen.raus.last(), z["platz"].toString());
            if (z["platz"].toString() == QStringLiteral("disq."))
                zwischen.disq << zwischen.raus.last();
        }
        for (const QJsonValue &z : o["kreuzsummen"].toArray()) // noch nicht entschieden
            zwischen.summen[z["startnummer"].toInt()] = zahlText(z["kreuze"].toDouble());
        for (const QJsonValue &x : o["zweiteRunden"].toArray()) // Kleines Finale
            for (const QJsonValue &z : x["zeilen"].toArray()) {
                zwischen.raus << z["startnummer"].toInt();
                zwischen.summen[zwischen.raus.last()] = zahlText(z["kreuze"].toDouble());
            }
        fertig("Zwischenstand", zwischen);
    }
    const QJsonObject w = teil("wertung");
    for (const QJsonValue &x : w["wertungsrichter"].toArray())
        wertung.richter << x.toString();
    for (const QJsonValue &z : w["zeilen"].toArray()) {
        wertung.starter << z["startnummer"].toInt();
        if (!z["summe"].isUndefined()) // in der Endrunde Text, sonst Zahl
            wertung.summen[wertung.starter.last()] = z["summe"].isString() ? z["summe"].toString() : zahlText(z["summe"].toDouble());
    }
    fertig("Wertung", wertung);
    if (istEndrunde(runde))
        vor.starter = nummernAus(teil("vorstellung")["zeilen"].toArray());
    fertig("Vorstellung", vor);
    return aus;
}

QList<Ausgabe> Buehne::liesDigis(int runde)
{
    QList<Ausgabe> aus;
    for (auto i = m_digis.cbegin(); i != m_digis.cend(); ++i)
        for (const QJsonValue &r : http("GET", QStringLiteral("/api/digi/v1/auftrag"), {}, i.value())["runden"].toArray()) {
            if (r["runde"].toInt(-1) != runde)
                continue;
            Sammler s;
            s.starter = nummernAus(r["startnummern"].toArray());
            const QJsonArray taenze = r["taenze"].toArray();
            const bool alle = taenze.size() == static_cast<int>(effektiveTaenze(t(), t().runden[static_cast<std::size_t>(runde)]).size());
            if (alle || r["art"] != QJsonValue("ajs")) // absolute Wertung: je Tanz ein Auftrag, der sagt ohne Ausfall nichts über die ganze Runde
                s.auchLeer = {Feld::Ausgefallen};
            for (const QJsonValue &x : taenze) {
                auto g = einzeln(gruppenAus(x["gruppen"].toArray()), runde);
                g.removeIf([&](const QList<int> &e) { return e.size() == 1 && nummernAus(x["ausgefallen"].toArray()).contains(e.first()); }); // steht durchgestrichen da
                if (!g.isEmpty() && alle) // absolute Wertung: nur der offene Tanz (digiAjs)
                    s.heat(tanzkurz(x["name"].toString(), runde), g);
                s.ausgefallen << nummernAus(x["ausgefallen"].toArray());
            }
            aus << Ausgabe{Quelle::Digi, i.key(), s.bild()};
        }
    return aus;
}

Ausgabe Buehne::liesMonitor(int runde)
{
    Sammler s;
    const QString name = runde == kGesamt ? QString() : q(rundenName(t(), runde));
    const QJsonObject o = http("GET", QStringLiteral("/api/monitor?sprache=de&turniere=%1&zeilen=30&listen=titel,auslosung,qualifizierte,ausgeschiedene,ergebnis,startliste").arg(t().id));
    for (const QJsonValue &b : o["bildschirme"].toArray()) {
        const QString art = b["art"].toString(), kopf = b["ueberschrift"].toString(), unter = b["untertitel"].toString();
        if (runde == kGesamt && art == QStringLiteral("startliste")) {
            s.starter << nummernAus(b["zeilen"].toArray());
        } else if (runde == kGesamt && art == QStringLiteral("ergebnis")) {
            for (const QJsonValue &z : b["zeilen"].toArray())
                s.platz(z["startnummer"].toInt(), z["platz"].toString());
        } else if (runde != kGesamt && art == QStringLiteral("auslosung") && kopf.startsWith(name + u' ')) {
            QList<QList<int>> gruppen;
            for (const QJsonValue &g : b["gruppen"].toArray())
                gruppen << nummernAus(g["nummern"].toArray());
            if (unter.contains(QStringLiteral("(Solo)")) && gruppen.size() == 1) { // in der Folge, in der sie tanzen
                const QList<int> folge = gruppen.takeFirst();
                for (int nr : folge)
                    gruppen << QList<int>{nr};
            }
            s.heat(tanzkurz(unter, runde), einzeln(gruppen, runde));
        } else if (runde != kGesamt && art == QStringLiteral("qualifizierte") && (unter.startsWith(QStringLiteral("nach der %1 ").arg(name)) || unter.startsWith(QStringLiteral("nach dem %1 ").arg(name)))) {
            s.weiter << nummernAus(b["nummern"].toArray());
            s.anzahlWeiter = ersteZahl(unter.section(u'·', -1));
        } else if (runde != kGesamt && art == QStringLiteral("ausgeschiedene") && (kopf.endsWith(QStringLiteral(" der ") + name) || kopf.endsWith(QStringLiteral(" im ") + name))) {
            s.raus << nummernAus(b["zeilen"].toArray());
        }
    }
    return {Quelle::Monitor, QString(), s.bild()};
}

// --- Webseite und Ergebnisdaten ---------------------------------------------------------

QList<Ausgabe> Buehne::liesWebseite(int runde) const
{
    QList<Ausgabe> aus;
    const auto seite = [&](const QString &teil) { return dateitext(QStringLiteral("%1/turnier-%2%3.html").arg(m_web.path()).arg(t().id).arg(teil)); };
    const auto fertig = [&](const QString &name, const Sammler &s) { aus << Ausgabe{Quelle::Webseite, name, s.bild()}; };
    const auto vermerk = [](Sammler &s, const Webzeile &z) {
        if (z.vermerk.startsWith(QStringLiteral("disqualifiziert")))
            s.disq << z.nr;
    };
    if (runde == kGesamt) {
        Sammler start, erg;
        for (const Webzeile &z : webzeilen(seite(QStringLiteral("-startliste")), t().id, QStringLiteral("sl"))) {
            start.starter << z.nr;
            if (z.vermerk == QStringLiteral("nicht am Start"))
                start.ausgefallen << z.nr;
        }
        fertig(QStringLiteral("Startliste"), start);
        for (const Webzeile &z : webzeilen(seite({}), t().id, QStringLiteral("nr"))) {
            erg.platz(z.nr, z.zellen.value(0));
            vermerk(erg, z);
        }
        fertig(QStringLiteral("Rangliste"), erg);
        return aus;
    }
    const QString html = seite(QStringLiteral("-runde-%1").arg(runde + 1));
    const QString kennung = QStringLiteral("r%1").arg(runde + 1);
    if (!html.isEmpty()) {
        Sammler s;
        s.anzahl = webangabe(html, QStringLiteral("(?:Paare|Formationen)"));
        s.anzahlWeiter = webangabe(html, QStringLiteral("Weiter"));
        const QList<Webzeile> zeilen = webzeilen(html, t().id, kennung);
        const bool entschieden = std::any_of(zeilen.begin(), zeilen.end(), [](const Webzeile &z) { return !z.klasse.isEmpty(); });
        for (const Webzeile &z : zeilen) {
            s.starter << z.nr;
            if (!entschieden) // nur wer tanzt
                continue;
            if (z.klasse.isEmpty()) { // tanzt im Kleinen Finale weiter
                s.raus << z.nr;
                s.summen[z.nr] = z.zellen.value(2);
                continue;
            }
            s.auchLeer = {Feld::Ausgefallen, Feld::Disqualifiziert};
            (z.klasse == QStringLiteral("weiter") ? s.weiter : s.raus) << z.nr;
            s.summen[z.nr] = z.zellen.value(2);
            s.platz(z.nr, z.zellen.value(3));
            vermerk(s, z);
            if (z.vermerk.startsWith(QStringLiteral("Aufgabe")) || z.vermerk.startsWith(QStringLiteral("nicht angetreten")))
                s.ausgefallen << z.nr;
        }
        fertig(QStringLiteral("Runde"), s);
    }
    if (istEndrunde(runde)) {
        Sammler kurz, tabelle;
        for (const Webzeile &z : webzeilen(seite({}), t().id, QStringLiteral("er"))) {
            kurz.platz(z.nr, z.zellen.value(0));
            kurz.summen[z.nr] = z.zellen.value(3);
        }
        kurz.ohne(anderesFinale(runde));
        fertig(QStringLiteral("Endrunde"), kurz);
        for (const Webzeile &z : webzeilen(seite(QStringLiteral("-endrunde")), t().id, QStringLiteral("g"))) {
            tabelle.starter << z.nr;
            tabelle.platz(z.nr, z.zellen.value(1));
            tabelle.summen[z.nr] = z.zellen.value(2);
        }
        tabelle.ohne(anderesFinale(runde));
        fertig(QStringLiteral("Wertungstabelle"), tabelle);
    }
    return aus;
}

QList<Ausgabe> Buehne::liesFeed(int runde) const
{
    QList<Ausgabe> aus;
    const QString kopf = QStringLiteral("t%1.").arg(t().id), dieRunde = QStringLiteral("r%1").arg(runde + 1);
    for (const FeedDokument &d : feedDokumente(m_f.veranstaltung())) {
        if (!d.name().startsWith(kopf))
            continue;
        const QString name = d.name().mid(kopf.size());
        const bool rangliste = name.startsWith(QStringLiteral("ranking")), meldungen = name.startsWith(QStringLiteral("entries"));
        const bool diese = name.startsWith(dieRunde) && !name.mid(dieRunde.size(), 1).contains(QRegularExpression(QStringLiteral("\\d")));
        if (runde == kGesamt ? !rangliste && !meldungen : !diese)
            continue;
        Sammler s;
        const QJsonArray taenze = d.inhalt["dances"].toArray(), heats = d.inhalt["heats"].toArray();
        for (const QJsonValue &x : d.inhalt["judges"].toArray())
            s.richter << x.toString();
        // Mit Solotänzen nennen die übrigen Ausgaben nur deren Folge; in den Gruppentänzen tanzen alle zusammen.
        const bool solo = runde != kGesamt && hatSolotaenze(t(), t().runden[static_cast<std::size_t>(runde)]);
        for (qsizetype i = 0; i < heats.size(); ++i)
            if (!solo || heats[i].toArray().size() > 1)
                s.heat(tanzkurz(taenze.at(i)["code"].toString(), runde), gruppenAus(heats[i].toArray()));
        for (const QJsonValue &z : d.inhalt[meldungen ? QStringLiteral("entries") : QStringLiteral("results")].toArray()) {
            const int nr = z["number"].toInt();
            const QString irm = z["irm"].toString();
            if (!rangliste)
                s.starter << nr;
            if (irm == QStringLiteral("DSQ"))
                s.disq << nr;
            else if (irm == QStringLiteral("DNF") || irm == QStringLiteral("DNS"))
                s.ausgefallen << nr;
            if (!z["total"].isUndefined()) {
                s.summen[nr] = zahlText(z["total"].toDouble());
                s.auchLeer = {Feld::Ausgefallen, Feld::Disqualifiziert};
            }
            if (!z["qualified"].isUndefined())
                (z["qualified"].toBool() ? s.weiter : s.raus) << nr;
            if (z["rank"].toInt() > 0)
                s.platz(nr, z["rank"].toInt(), z["rankTo"].toInt());
        }
        if (rangliste)
            s.ausgefallen.clear(); // hier aus allen Runden
        aus << Ausgabe{Quelle::Feed, name, s.bild()};
    }
    return aus;
}

// --- Meldung an die ESV ---------------------------------------------------------------------

Ausgabe Buehne::liesEsv(int runde) const
{
    Sammler s;
    const QJsonObject o = QJsonDocument::fromJson(meldung).object();
    for (const QJsonValue &x : o["starter"].toArray()) {
        const int nr = x["startNr"].toInt();
        const QJsonArray wertung = x["wertung"].toArray();
        const QJsonObject e = x["ergebnis"].toObject();
        if (runde == kGesamt) {
            s.starter << nr;
            if (x["status"].toInt() != 1)
                s.ausgefallen << nr;
            if (e["vd"].toInt() == 3)
                s.disq << nr;
        } else if (runde < wertung.size()) {
            s.starter << nr;
            // Kreuzrunde: je Tanz eine Zeile, am Ende die Summe. Endrunde: je Tanz eine Zeile, deren letzter Wert mitzählt.
            const QJsonArray w = wertung[runde].toArray();
            s.summen[nr] = zahlText(w.last().isArray() ? w.last().toArray().last().toDouble() : w.last().toDouble());
        }
        if ((runde == kGesamt || (istEndrunde(runde) && runde < wertung.size())) && e["platzGesamtVon"].toInt() > 0)
            s.platz(nr, e["platzGesamtVon"].toInt(), e["platzGesamtBis"].toInt());
    }
    if (istEndrunde(runde))
        s.ohne(anderesFinale(runde));
    return {Quelle::Meldung, QStringLiteral("ESV"), s.bild()};
}

// --- Meldung an die WDSF ----------------------------------------------------------------------

// Was nach dem Hochladen bei der WDSF steht (WdsfGegenstelle::melde). Den Rang führt sie als eine Zahl: Wer ihn teilt, trägt
// den besten Platz; das „bis“ folgt aus der Zahl der Paare mit demselben Rang. Disqualifizierte stehen dort ohne Runden.
Ausgabe Buehne::liesWdsf(int runde) const
{
    Sammler s;
    const QJsonObject o = QJsonDocument::fromJson(meldung).object();
    const QJsonArray teilnehmer = o["wdsf"].toArray();
    const auto hat = [](const QJsonValue &p, const QString &name) {
        for (const QJsonValue &r : p["rounds"].toArray())
            if (r["name"].toString() == name)
                return r.toObject();
        return QJsonObject();
    };
    const auto runden = [&](int i) { return istEndrunde(i) ? QStringLiteral("F") : QString::number(i + 1); };
    const bool folgt = runde != kGesamt && std::any_of(teilnehmer.begin(), teilnehmer.end(), [&](const QJsonValue &p) {
        return runde + 1 < static_cast<int>(t().runden.size()) && !hat(p, runden(runde + 1)).isEmpty();
    });
    for (const QJsonValue &p : teilnehmer) {
        const int nr = p["number"].toInt(), rang = p["rank"].toString().toInt();
        const QString status = p["status"].toString();
        const auto platz = [&] {
            if (rang > 0)
                s.platz(nr, rang, rang - 1 + static_cast<int>(std::count_if(teilnehmer.begin(), teilnehmer.end(), [&](const QJsonValue &x) { return x["rank"] == p["rank"]; })));
        };
        if (runde == kGesamt) {
            s.auchLeer = {Feld::Ausgefallen, Feld::Disqualifiziert};
            s.starter << nr;
            if (status == QStringLiteral("Disqualified"))
                s.disq << nr;
            else if (status != QStringLiteral("Present"))
                s.ausgefallen << nr;
            platz();
            continue;
        }
        const QJsonObject r = hat(p, runden(runde));
        if (r.isEmpty())
            continue;
        s.starter << nr;
        const bool weiter = folgt && !hat(p, runden(runde + 1)).isEmpty();
        if (folgt)
            (weiter ? s.weiter : s.raus) << nr;
        if (!weiter)
            platz();
        int kreuze = 0;
        bool nurKreuze = !istEndrunde(runde); // Werte der absoluten Wertung rechnet die WDSF selbst um
        for (const QJsonValue &tanz : r["dances"].toArray())
            for (const QJsonValue &w : tanz["scores"].toArray()) {
                ++kreuze;
                nurKreuze &= w["kind"] == QStringLiteral("mark");
                if (const QString wer = o["offizielle"][QString::number(w["adjudicator"].toInt())].toString(); !s.richter.contains(wer))
                    s.richter << wer;
            }
        if (nurKreuze)
            s.summen[nr] = QString::number(kreuze);
    }
    return {Quelle::Meldung, QStringLiteral("WDSF"), s.bild()};
}

// --- Vergleichen ---------------------------------------------------------------------------

bool Buehne::istEndrunde(int runde) const { return runde >= 0 && istPlatzierungsrunde(t().runden[static_cast<std::size_t>(runde)]); }

// Starter des Kleinen Finales, wenn `runde` das Große ist, und umgekehrt; sonst leer
std::set<int> Buehne::anderesFinale(int runde) const
{
    std::set<int> l;
    for (int i = 0; i < static_cast<int>(t().runden.size()); ++i)
        if (i != runde && istEndrunde(i) && istEndrunde(runde))
            for (int nr : t().runden[static_cast<std::size_t>(i)].startnummern)
                l.insert(nr);
    return l;
}

// Tanzt jeder allein (Formation), nennen Digi und Saalmonitor eine Liste in Startfolge statt Gruppen zu je einem.
QList<QList<int>> Buehne::einzeln(const QList<QList<int>> &gruppen, int runde) const
{
    if (!t().runden[static_cast<std::size_t>(runde)].einzelvortrag)
        return gruppen;
    QList<QList<int>> l;
    for (const QList<int> &g : gruppen)
        for (int nr : g)
            l << QList<int>{nr};
    return l;
}

// Kürzel zu jeder Schreibweise des Tanzes („Tango“, „TG“, „T“); leer, wenn es kein Tanz der Runde ist
QString Buehne::tanzkurz(const QString &name, int runde) const
{
    const QString text = QString(name).remove(QStringLiteral(" (solo)"), Qt::CaseInsensitive);
    const auto taenze = effektiveTaenze(t(), t().runden[static_cast<std::size_t>(runde)]);
    for (const auto &x : taenze) // zuerst Name und Kürzel: „T“ ist Tango, aber auch der Anfang anderer Namen
        if (text == q(x) || text == q(tanzkuerzel(x)))
            return q(tanzkuerzel(x));
    for (const auto &x : taenze)
        if (text == q(englischesTanzkuerzel(x)))
            return q(tanzkuerzel(x));
    return {};
}

QMap<Quelle, QList<Feld>> zeigt(Stand s)
{
    using enum Feld;
    const QList<Feld> alles{Starter, Summen, Weiter, Raus, Disqualifiziert, Plaetze}, ergebnis{Summen, Plaetze};
    const QList<Feld> mitAusfall = alles + QList{Ausgefallen};
    QMap<Quelle, QList<Feld>> z;
    switch (s) {
    case Stand::Meldungen:
        return {{Quelle::Ablauf, {Starter, Ausgefallen}}, {Quelle::Druck, {Starter}}, {Quelle::Bericht, {Anzahl}},
                {Quelle::Tablet, {Starter, Anzahl, Ausgefallen}}, {Quelle::Feed, {Starter, Ausgefallen}}};
    case Stand::Gewertet:
    case Stand::Ausgelost:
        z = {{Quelle::Ablauf, {Anzahl}}, {Quelle::Runden, {Heats, Starter}}, {Quelle::Druck, {Starter, Heats, Richter}}, {Quelle::Bericht, {Anzahl, Ausgefallen}},
             {Quelle::Tablet, {Anzahl, Heats}}, {Quelle::Feed, {Starter, Heats}}};
        if (s == Stand::Ausgelost) {
            z[Quelle::Ablauf] << Heats;
        } else {
            z[Quelle::Digi] = {Starter, Heats, Ausgefallen};
            z[Quelle::Monitor] = {Heats};
        }
        return z;
    case Stand::Ausgewertet:
        return {{Quelle::Ablauf, alles + QList{Anzahl}}, {Quelle::Runden, alles}, {Quelle::Druck, {Starter, Summen, Richter}}, {Quelle::Bericht, {Anzahl, Ausgefallen}},
                {Quelle::Tablet, {Starter, Summen, Richter}}, {Quelle::Feed, {Starter}}};
    case Stand::Entschieden:
        return {{Quelle::Runden, alles}, {Quelle::Druck, alles + QList{Richter, Heats}}, {Quelle::Bericht, {Anzahl, AnzahlWeiter, Ausgefallen, Disqualifiziert}},
                {Quelle::Tablet, alles + QList{Anzahl, Richter, Heats}}, {Quelle::Monitor, {Weiter, AnzahlWeiter, Raus}},
                {Quelle::Webseite, mitAusfall + QList{Anzahl, AnzahlWeiter}}, {Quelle::Feed, mitAusfall + QList{Richter, Heats}}};
    case Stand::Endrunde:
    case Stand::EndrundeFertig:
        z = {{Quelle::Runden, ergebnis}, {Quelle::Ergebnis, ergebnis}, {Quelle::Druck, ergebnis + QList{Starter, Richter}},
             {Quelle::Bericht, {Anzahl, Ausgefallen, Disqualifiziert}}, {Quelle::Tablet, {Anzahl, Starter, Summen, Richter}}, {Quelle::Feed, {Starter}}};
        if (s == Stand::EndrundeFertig) {
            z[Quelle::Webseite] = ergebnis;
            z[Quelle::Feed] = ergebnis + QList{Starter, Richter, Ausgefallen, Disqualifiziert};
        }
        return z;
    case Stand::Endstand:
        return {{Quelle::Druck, {Starter, Plaetze, Disqualifiziert}}, {Quelle::Bericht, {Anzahl}}, {Quelle::Tablet, {Starter, Anzahl, Ausgefallen, Plaetze}},
                {Quelle::Monitor, {Plaetze}}, {Quelle::Webseite, {Starter, Ausgefallen, Plaetze}}, {Quelle::Feed, {Starter, Ausgefallen, Plaetze}}};
    }
    return z;
}

QMap<Quelle, QList<Feld>> ohneMonitor(QMap<Quelle, QList<Feld>> z)
{
    z.remove(Quelle::Monitor);
    return z;
}

QList<Ausgabe> Buehne::lies(int runde)
{
    QList<Ausgabe> l = liesFenster(runde);
    l << liesDruck(runde) << liesBericht(runde) << liesTablet(runde) << liesDigis(runde) << liesMonitor(runde) << liesWebseite(runde) << liesFeed(runde);
    if (!meldung.isEmpty())
        l << (meldung.startsWith("{\"offizielle\"") ? liesWdsf(runde) : liesEsv(runde));
    return l;
}

QStringList Buehne::liesAlles()
{
    if (a()->digiAnsichtKnopf()->isVisibleTo(a())) // nach dem Öffnen stehen die Digis vorn: beide Male dieselbe Ansicht lesen
        klick(a(), QStringLiteral("Erfassung"));
    warteAufAusgaben();
    QStringList l;
    for (int r = kGesamt; r < static_cast<int>(t().runden.size()); ++r)
        for (const Ausgabe &a : lies(r))
            for (auto i = a.bild.cbegin(); i != a.bild.cend(); ++i)
                l << QStringLiteral("Runde %1, %2 %3: %4 %5").arg(r + 1).arg(kQuellen[a.quelle], a.name, kFelder[i.key()], i.value());
    return l;
}

// Server und Fenster ziehen nach 300 ms nach, danach schreibt der Export: Vorher stünde dort zu Recht noch der alte Stand.
void Buehne::warteAufAusgaben() const
{
    warte(400);
    warteBis([this] { return m_f.liveExport()->untaetig(); }, 30000);
}

void Buehne::vergleiche(const Erwartung &e)
{
    warteAufAusgaben();
    const QList<Ausgabe> ausgaben = lies(e.runde);
    if (m_zeige) {
        printf("=== %s: %s\n", qPrintable(m_name), qPrintable(e.name));
        for (const Ausgabe &a : ausgaben)
            for (auto i = a.bild.cbegin(); i != a.bild.cend(); ++i)
                printf("    %s %s: %s %s\n", qPrintable(kQuellen[a.quelle]), qPrintable(a.name), qPrintable(kFelder[i.key()]), qPrintable(i.value()));
        fflush(stdout);
    }
    Bild soll = e.soll;
    for (const auto &[liste, zahl] : {std::pair{Feld::Starter, Feld::Anzahl}, {Feld::Weiter, Feld::AnzahlWeiter}})
        if (soll.contains(liste) && !soll.contains(zahl))
            soll[zahl] = QString::number(nummern(soll[liste]).size());
    QMap<Feld, QString> von; // woher der Maßstab stammt, wenn kein Sollwert da ist
    QStringList fehler;
    QList<int> benutzt;
    for (const Ausgabe &a : ausgaben)
        for (auto i = a.bild.cbegin(); i != a.bild.cend(); ++i) {
            const QString wer = QStringLiteral("%1: %2").arg(QStringLiteral("%1 %2").arg(kQuellen[a.quelle], a.name).trimmed(), kFelder[i.key()]);
            const bool oeffentlich = a.quelle == Quelle::Monitor || a.quelle == Quelle::Webseite || a.quelle == Quelle::Feed;
            if (oeffentlich && e.geheim.contains(i.key())) {
                fehler << QStringLiteral("%1 „%2“ ist noch nicht öffentlich").arg(wer, i.value());
                continue;
            }
            if (oeffentlich && e.oeffentlich.contains(i.key())) {
                if (i.value() != e.oeffentlich[i.key()])
                    fehler << QStringLiteral("%1 „%2“ statt „%3“ (öffentlich)").arg(wer, i.value(), e.oeffentlich[i.key()]);
                continue;
            }
            const auto aus = std::find_if(e.ausnahmen.begin(), e.ausnahmen.end(), [&](const Ausnahme &x) { return x.quelle == a.quelle && x.feld == i.key() && x.zeigt == i.value(); });
            if (aus != e.ausnahmen.end()) {
                benutzt << static_cast<int>(aus - e.ausnahmen.begin());
                continue;
            }
            if (!soll.contains(i.key())) {
                soll[i.key()] = i.value();
                von[i.key()] = wer;
            } else if (i.value() != soll[i.key()]) {
                fehler << QStringLiteral("%1 „%2“ statt „%3“%4").arg(wer, i.value(), soll[i.key()], von.contains(i.key()) ? QStringLiteral(" (%1)").arg(von[i.key()]) : QString());
            }
        }
    for (auto z = e.zeigt.cbegin(); z != e.zeigt.cend(); ++z)
        for (Feld f : z.value())
            if (std::none_of(ausgaben.begin(), ausgaben.end(), [&](const Ausgabe &a) { return a.quelle == z.key() && a.bild.contains(f); }))
                fehler << QStringLiteral("%1 nennt nicht: %2").arg(kQuellen[z.key()], kFelder[f]);
    for (qsizetype i = 0; i < e.ausnahmen.size(); ++i)
        if (!benutzt.contains(static_cast<int>(i)))
            fehler << QStringLiteral("Ausnahme gilt nicht mehr, bitte streichen: %1 %2").arg(kQuellen[e.ausnahmen[i].quelle], kFelder[e.ausnahmen[i].feld]);
    pruefe(fehler.isEmpty(), fehler.isEmpty() ? QStringLiteral("%1: alle Ausgaben stimmen (%2)").arg(e.name).arg(ausgaben.size())
                                              : QStringLiteral("%1:\n            %2").arg(e.name, fehler.join(QStringLiteral("\n            "))));
}

} // namespace tz::ablauf
