#include "assistentschutz.h"

#include "videoformat.h"

#include <QRegularExpression>
#include <QSet>

#include <functional>

namespace tz {

namespace {

// Alle Schriften und alle übrigen freien Texte einer Vorlage; `f` gibt den neuen zurück.
using Ersetze = std::function<QString(const QString &)>;

void setze(QString &t, const Ersetze &f)
{
    if (!t.isEmpty())
        t = f(t);
}

void jedeSchrift(Videovorlage &v, const Ersetze &f)
{
    setze(v.stil.schrift, f);
    for (Vorlagenlayout &l : v.layouts)
        for (Vorlagenelement &e : l.elemente)
            setze(e.schrift, f);
}

void jederText(Videovorlage &v, const Ersetze &f)
{
    setze(v.name, f);
    for (Vorlagenschrift &s : v.schriften)
        setze(s.name, f);
    for (Vorlagenlayout &l : v.layouts)
        for (Vorlagenelement &e : l.elemente)
            for (QString *t : {&e.name, &e.text, &e.gruppe, &e.fassung, &e.folgt, &e.bedingungFeld})
                setze(*t, f);
}

// Elementnamen und Texte der mitgelieferten Layouts: Sie stammen nie aus der Veranstaltung.
QSet<QString> eigeneTexte()
{
    QSet<QString> s;
    for (const Videobild b : vorlagenEinblendungen())
        for (const Vorlagenelement &e : elementlayout(b).elemente)
            for (const QString &t : {e.name, e.text, e.gruppe, e.fassung, e.folgt, e.bedingungFeld})
                if (!t.isEmpty())
                    s << t;
    return s;
}

} // namespace

QString saubererText(const QString &t, int laenge, bool umbruch)
{
    QString aus;
    for (const QChar c : t.left(4 * laenge)) {
        if (umbruch && c == QLatin1Char('\n'))
            aus += c;
        else if (c.isSpace())
            aus += QLatin1Char(' ');
        else if (c.isPrint() || c.isSurrogate())
            aus += c;
    }
    return aus.trimmed().left(laenge);
}

QString saubererName(const QString &t, int laenge)
{
    QString s = saubererText(t, 4 * laenge);
    s.removeIf([](QChar c) { return QStringLiteral("<>()[]{}&\"„“”‚‘«»").contains(c); });
    return s.simplified().left(laenge);
}

void verdecke(Videovorlage &v, QStringList &originale)
{
    static const QSet<QString> eigene = eigeneTexte();
    static const QRegularExpression klammer(QStringLiteral("\\{([^{}]*)\\}")), zeichen(QStringLiteral("[\\p{L}\\p{M}\\p{N}]"));
    const Ersetze marke = [&originale](const QString &t) {
        qsizetype i = originale.indexOf(t);
        if (i < 0) {
            i = originale.size();
            originale << t;
        }
        return QStringLiteral("[Text %1]").arg(i + 1);
    };
    jedeSchrift(v, [&](const QString &t) { return t == QLatin1String("Inter") ? t : marke(t); });
    jederText(v, [&](const QString &t) {
        if (eigene.contains(t) || bedingungBekannt(t))
            return t;
        QString aus, fest;
        const auto festes = [&] {
            aus += fest.contains(zeichen) ? marke(fest) : fest;
            fest.clear();
        };
        qsizetype ende = 0;
        for (auto it = klammer.globalMatch(t); it.hasNext();) {
            const auto m = it.next();
            fest += QStringView(t).mid(ende, m.capturedStart() - ende);
            if (platzhalterBekannt(m.captured(1))) {
                festes();
                aus += m.captured();
            } else {
                fest += m.captured();
            }
            ende = m.capturedEnd();
        }
        fest += QStringView(t).mid(ende);
        festes();
        return aus;
    });
}

namespace {

Ersetze aufdecker(const QStringList &originale)
{
    return [&originale](const QString &t) {
        static const QRegularExpression marke(QStringLiteral("\\[Text ([0-9]{1,4})\\]"));
        QString aus;
        qsizetype ende = 0;
        for (auto it = marke.globalMatch(t); it.hasNext();) {
            const auto m = it.next();
            const qsizetype i = m.captured(1).toInt() - 1;
            aus += QStringView(t).mid(ende, m.capturedStart() - ende);
            aus += i >= 0 && i < originale.size() ? originale.at(i) : m.captured();
            ende = m.capturedEnd();
        }
        return aus + t.mid(ende);
    };
}

} // namespace

void deckeAuf(Videovorlage &v, const QStringList &originale)
{
    jederText(v, aufdecker(originale));
    deckeSchriftenAuf(v, originale);
}

void deckeSchriftenAuf(Videovorlage &v, const QStringList &originale) { jedeSchrift(v, aufdecker(originale)); }

QString verdeckt(QString meldung, const QStringList &originale)
{
    for (qsizetype i = 0; i < originale.size(); ++i)
        meldung.replace(QStringLiteral("„%1“").arg(originale.at(i)), QStringLiteral("„[Text %1]“").arg(i + 1));
    return meldung;
}

} // namespace tz
