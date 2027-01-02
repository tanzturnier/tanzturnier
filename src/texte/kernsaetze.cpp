#include "kernsaetze.h"

#include "kern/begriffe.h"
#include "kern/programm.h"

#include <QHash>
#include <QList>
#include <QMutex>
#include <QRegularExpression>
#include <QTranslator>

#include <algorithm>

namespace tz {

namespace {

constexpr const char *kVorlagen[] = {
#include "kernvorlagen.inc"
};

QString q(const std::string &s) { return QString::fromStdString(s); }

// Übersetzung aus dem Kontext „Kern“, sonst der deutsche Text.
QString nachgeschlagen(const char *deutsch)
{
    static const QTranslator *t = [] {
        auto *neu = new QTranslator;
        if (!neu->load(QStringLiteral(":/i18n/tanzturnier_en.qm")))
            qWarning("Englische Übersetzung (tanzturnier_en.qm) ist nicht eingebaut; Meldungen bleiben deutsch.");
        return neu;
    }();
    const QString s = t->translate("Kern", deutsch);
    return s.isEmpty() ? QString::fromUtf8(deutsch) : s;
}

QString rundenname(const QString &t) { return q(englischerRundenname(t.toStdString())); }

struct Vorlage {
    QStringList fest;   // feste Stücke, dazwischen steht je ein Wert
    QList<int> nummern; // Nummer des Werts hinter jedem Stück
    QString deutsch;
    QString englisch;
    int laenge = 0; // Buchstaben in den festen Stücken
};

// Werte vor bzw. hinter einem Bruchstück („ (zuständig: %1)“, „Nr. %1: “).
constexpr int kDavor = 90;
constexpr int kDanach = 91;
// So wenig fester Text, dass die Vorlage auch Namen treffen kann („%1 und %2“).
constexpr int kSchwach = 4;

Vorlage zerlege(const QString &deutsch, const QString &englisch)
{
    Vorlage v;
    v.deutsch = deutsch;
    v.englisch = englisch;
    QString stueck;
    if (QStringLiteral(" .;,:").contains(deutsch.front())) {
        v.fest << QString();
        v.nummern << kDavor;
        v.englisch.prepend(QStringLiteral("%90"));
    }
    for (qsizetype i = 0; i < deutsch.size(); ++i) {
        int nr = 0;
        qsizetype j = i + 1;
        if (deutsch[i] == u'%')
            for (; j < deutsch.size() && j <= i + 2 && deutsch[j].isDigit(); ++j)
                nr = nr * 10 + deutsch[j].digitValue();
        if (nr == 0) {
            stueck += deutsch[i];
            continue;
        }
        v.fest << stueck;
        v.nummern << nr;
        stueck.clear();
        i = j - 1;
    }
    v.fest << stueck;
    if (deutsch.back() == u' ') {
        v.nummern << kDanach;
        v.fest << QString();
        v.englisch += QStringLiteral("%91");
    }
    for (const QString &f : v.fest)
        v.laenge += static_cast<int>(std::count_if(f.begin(), f.end(), [](QChar c) { return c.isLetter(); }));
    return v;
}

// Die Vorlage mit dem meisten festen Text zuerst: sie passt am genauesten.
const QList<Vorlage> &vorlagen()
{
    static const QList<Vorlage> liste = [] {
        QList<Vorlage> l;
        for (const char *deutsch : kVorlagen)
            l << zerlege(QString::fromUtf8(deutsch), nachgeschlagen(deutsch));
        // Bei gleich vielen Buchstaben zuerst die mit mehr Werten: „Gruppe %1: %2“ vor „Gruppe %1“.
        std::stable_sort(l.begin(), l.end(), [](const Vorlage &a, const Vorlage &b) {
            return a.laenge != b.laenge ? a.laenge > b.laenge : a.nummern.size() > b.nummern.size();
        });
        return l;
    }();
    return liste;
}

bool passt(const Vorlage &v, const QString &text, QHash<int, QString> &werte)
{
    if (!text.startsWith(v.fest.front()) || !text.endsWith(v.fest.back()))
        return false;
    if (v.nummern.isEmpty())
        return text == v.fest.front();
    qsizetype pos = v.fest.front().size();
    const qsizetype ende = text.size() - v.fest.back().size();
    for (qsizetype i = 0; i < v.nummern.size(); ++i) {
        qsizetype bis = ende;
        if (i + 1 < v.nummern.size() && (bis = text.indexOf(v.fest[i + 1], pos)) < 0)
            return false;
        if (bis < pos || bis > ende)
            return false;
        werte.insert(v.nummern[i], text.mid(pos, bis - pos));
        pos = bis + v.fest[i + 1].size();
    }
    return !(werte.contains(kDavor) && werte[kDavor].isEmpty() && werte.size() == 1);
}

bool ohneBuchstaben(const QString &s)
{
    return std::none_of(s.begin(), s.end(), [](QChar c) { return c.isLetter(); });
}

QString uebersetze(const QString &text, int tiefe);

// Hat der Text mehrere Teilsätze? Dann ist ein Wert am Satzanfang zu weit gefasst.
bool mehrteilig(const QString &s)
{
    return s.contains(QLatin1String(": ")) || s.contains(QLatin1String("; ")) || s.contains(u'\n');
}

// Runden, Tänze, Startgruppen und Beträge; sonst leer.
QString begriff(const QString &t)
{
    if (const QString s = nachgeschlagen(t.toUtf8().constData()); s != t)
        return s;
    if (const QString s = rundenname(t); s != t)
        return s;
    if (const QString s = q(blockTitel(t.toStdString(), true)); s != t)
        return s;
    // Startgruppe ohne Punkt („Jug“, „Jun II“), wie in der Doppelstarttabelle.
    static const QRegularExpression gruppe(QStringLiteral("^(Kin|Jun|Jug|Hgr|Sen|Mas)( [IVX]+)?$"));
    if (const auto m = gruppe.match(t); m.hasMatch())
        return q(englischeBezeichnung((m.captured(1) + u'.' + m.captured(2)).toStdString()));
    // Runde im Satz (rundeMitArtikel): „die Endrunde“, „das Große Finale“.
    if (t.startsWith(QLatin1String("die ")) || t.startsWith(QLatin1String("das ")))
        for (QString runde : {t.mid(4), t.mid(4).replace(QLatin1String("e Finale"), QLatin1String("es Finale"))})
            if (const QString s = rundenname(runde); s != runde)
                return s.back().isDigit() ? s : QStringLiteral("the ") + s; // „Round 2“ ohne Artikel
    // Anzahl vor einem festen Text („1 Ausfall-Vermerk(e) unvollständig“).
    static const QRegularExpression anzahl(QStringLiteral("^(\\d+ )(.+)$"));
    if (const auto m = anzahl.match(t); m.hasMatch())
        if (const QString s = nachgeschlagen(m.captured(2).toUtf8().constData()); s != m.captured(2))
            return m.captured(1) + s;
    return {};
}

// Zwei Werte, die nur ein Leerzeichen trennt („Pause mindestens“ + „10“): die
// Grenze liegt dort, wo beide Seiten bekannt oder Zahlen sind.
void trenneNachbarn(const Vorlage &v, QHash<int, QString> &werte, int tiefe)
{
    auto bekannt = [&](const QString &s) { return ohneBuchstaben(s) || uebersetze(s, tiefe + 1) != s; };
    for (qsizetype i = 0; i + 1 < v.nummern.size(); ++i) {
        if (v.fest[i + 1] != QLatin1String(" "))
            continue;
        QString &a = werte[v.nummern[i]], &b = werte[v.nummern[i + 1]];
        const QString beide = a + u' ' + b;
        for (qsizetype p = beide.indexOf(u' '); p >= 0; p = beide.indexOf(u' ', p + 1))
            if (bekannt(beide.left(p)) && bekannt(beide.mid(p + 1))) {
                a = beide.left(p);
                b = beide.mid(p + 1);
                break;
            }
    }
}

// Angehängter Satz („. Ab dieser Runde …“, „ Ohne Ersatz …“): Die Grenze ist eindeutig, auch wenn davor
// eine freie Begründung und mehrere Teilsätze stehen.
bool angehaengterSatz(const Vorlage &v)
{
    return v.nummern.front() == kDavor && v.laenge > kSchwach
           && (v.fest[1].startsWith(QLatin1String(". ")) || (v.fest[1].size() > 1 && v.fest[1][0] == u' ' && v.fest[1][1].isUpper()));
}

// Ersetzt „%1“ … durch die Werte; Unbekanntes bleibt stehen.
QString setzeEin(const QString &vorlage, const QHash<int, QString> &werte)
{
    QString s;
    for (qsizetype i = 0; i < vorlage.size(); ++i) {
        int nr = 0;
        qsizetype j = i + 1;
        if (vorlage[i] == u'%')
            for (; j < vorlage.size() && j <= i + 2 && vorlage[j].isDigit(); ++j)
                nr = nr * 10 + vorlage[j].digitValue();
        if (nr > 0 && werte.contains(nr)) {
            s += werte[nr];
            i = j - 1;
        } else {
            s += vorlage[i];
        }
    }
    return s;
}

// `genau`: nur Vorlagen, die sicher passen. Der zweite Durchgang (nach dem
// Zerlegen in Teile) nimmt auch die weiten.
QString nachVorlage(const QString &text, int tiefe, bool genau)
{
    for (const Vorlage &v : vorlagen()) {
        QHash<int, QString> werte;
        if (!passt(v, text, werte))
            continue;
        const bool wertVorn = !v.nummern.isEmpty() && v.fest.front().isEmpty();
        if (genau && wertVorn && !angehaengterSatz(v) && (v.laenge <= kSchwach || mehrteilig(werte[v.nummern.front()])))
            continue;
        // „Nr. %1 tragen %2“ trifft auch „Nr. 1 tragen … · Nr. 2 tragen …“: erst die Aufzählung zerlegen.
        if (genau && !v.nummern.isEmpty() && ((v.fest.back().isEmpty() && werte[v.nummern.back()].contains(QLatin1String(" · ")))
                                              || (wertVorn && werte[v.nummern.front()].contains(QLatin1String(" · ")))))
            continue;
        trenneNachbarn(v, werte, tiefe);
        QHash<int, QString> neu;
        bool sicher = true;
        for (auto it = werte.cbegin(); it != werte.cend(); ++it) {
            neu.insert(it.key(), uebersetze(it.value(), tiefe + 1));
            sicher = sicher && (ohneBuchstaben(it.value()) || neu[it.key()] != it.value());
        }
        // „%1 und %2“ trifft auch „Anna und Bernd“: nur wenn alle Werte bekannt sind.
        if (v.laenge <= kSchwach && !sicher)
            continue;
        return setzeEin(v.englisch, neu);
    }
    return {};
}

// Aufzählungen und Zusammengesetztes: „a; b“, „a, b“, „Name (Hinweis)“.
QString nachTeilen(const QString &text, int tiefe)
{
    static const QString trenner[] = {QStringLiteral("\n"), QStringLiteral(" · "), QStringLiteral("; "), QStringLiteral(". "),
                                      QStringLiteral(": "), QStringLiteral(" – "), QStringLiteral(" ("), QStringLiteral(", ")};
    for (const QString &t : trenner) {
        const qsizetype i = text.indexOf(t);
        if (i < 0 || (t == QLatin1String(". ") && i < 4)) // „Nr. 12“, „1. Zwischenrunde“
            continue;
        // Punkt oder Klammer gehören zum Satz davor bzw. dahinter.
        QString links = text.left(i), rechts = text.mid(i + t.size()), ende;
        if (t == QLatin1String(". "))
            links += u'.';
        if (t == QLatin1String(" (") && rechts.count(u')') > rechts.count(u'(')) {
            const qsizetype zu = rechts.endsWith(u')') ? 1 : rechts.endsWith(QLatin1String(").")) ? 2 : 0;
            ende = rechts.right(zu);
            rechts.chop(zu);
        }
        const QString l = uebersetze(links, tiefe + 1), r = uebersetze(rechts, tiefe + 1);
        if (l != links || r != rechts)
            return l + (t == QLatin1String(". ") ? QStringLiteral(" ") : t) + r + ende;
    }
    return {};
}

QString uebersetze(const QString &text, int tiefe)
{
    const QString kern = text.trimmed();
    if (tiefe > 8)
        return text;
    if (ohneBuchstaben(kern)) { // „1,5“ → „1.5“; Aufzählungen haben ein Leerzeichen
        static const QRegularExpression dezimal(QStringLiteral("^([-−+]?\\d+),(\\d+)( ?%)?$"));
        return dezimal.match(kern).hasMatch() ? QString(text).replace(u',', u'.') : text;
    }
    static QHash<QString, QString> bekannt; // geschützt durch uebersetzeKernsatz
    if (const auto it = bekannt.constFind(text); it != bekannt.cend())
        return *it;

    QString s;
    if (kern.startsWith(u'„') && kern.endsWith(u'“') && kern.count(u'„') == 1)
        s = u'“' + uebersetze(kern.mid(1, kern.size() - 2), tiefe + 1) + u'”';
    if (s.isEmpty())
        s = begriff(kern);
    if (s.isEmpty())
        s = nachVorlage(kern, tiefe, true);
    if (s.isEmpty())
        s = nachTeilen(kern, tiefe);
    if (s.isEmpty())
        s = nachVorlage(kern, tiefe, false);
    if (s.isEmpty())
        s = q(englischeBezeichnung(kern.toStdString()));
    if (const qsizetype vorn = text.indexOf(kern); vorn > 0 || kern.size() < text.size())
        s = text.left(vorn) + s + text.mid(vorn + kern.size());
    if (bekannt.size() > 4000)
        bekannt.clear();
    bekannt.insert(text, s);
    return s;
}

} // namespace

QString uebersetzeKernsatz(const QString &deutsch)
{
    static QMutex sperre; // Druck und Server dürfen aus eigenen Fäden rufen
    const QMutexLocker halter(&sperre);
    // Geteilte Plätze (platzText) ohne deutsche Ordnungspunkte: „3.–4.“ → „3–4“.
    static const QRegularExpression platzbereich(QStringLiteral("\\b(\\d+)\\.–(\\d+)\\.(?!\\d)"));
    return uebersetze(deutsch, 0).replace(platzbereich, QStringLiteral("\\1–\\2"));
}

QList<Kernzerlegung> zerlegeKernsatz(const QString &deutsch)
{
    QList<Kernzerlegung> l;
    for (const Vorlage &v : vorlagen()) {
        QHash<int, QString> werte;
        if (!passt(v, deutsch, werte))
            continue;
        Kernzerlegung z{v.deutsch, v.fest, v.nummern, {}};
        for (const int n : v.nummern)
            z.werte << werte.value(n);
        l << z;
    }
    return l;
}

QStringList kernvorlagen()
{
    QStringList l;
    for (const char *v : kVorlagen)
        l << QString::fromUtf8(v);
    return l;
}

} // namespace tz
