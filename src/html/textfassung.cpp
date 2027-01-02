#include "html/textfassung.h"

#include <QList>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <cstddef>
#include <map>
#include <vector>

namespace tz::htmlseiten {

namespace {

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

} // namespace

QString htmlZuText(const QString &html)
{
    return HtmlLeser().lies(html);
}

} // namespace tz::htmlseiten
