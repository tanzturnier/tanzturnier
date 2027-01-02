#include "assistent/tomleintrag.h"

#include "assistent/bruecke.h"

#include <QList>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QStringList>

#include <algorithm>

namespace tz::assistent {

namespace {

const QString kServer = QStringLiteral("mcp_servers");
const QStringList kEigen{kServer, QStringLiteral("tanzturnier")};
constexpr int kTiefe = 64; // Listen in Listen; mehr schreibt niemand

struct Wert {
    enum Art { Text, Liste, Tafel, Sonst } art = Sonst;
    qsizetype von = 0, bis = 0;
    QString text;               // bei Text der Inhalt, sonst wie geschrieben
    QList<Wert> liste;
    QList<QStringList> schluessel; // einer Tafel `{ … }`, oberste Ebene
};

struct Angabe {
    QStringList schluessel;
    Wert wert;
};

struct Tabelle {
    QStringList pfad;
    bool feld = false;                    // [[…]]
    qsizetype von = 0, kopf = 0, bis = 0; // Zeilenanfang, Ende der Kopfzeile, Ende der letzten Angabe
    QList<Angabe> angaben;
};

bool beginntMit(const QStringList &pfad, const QStringList &anfang)
{
    return pfad.size() >= anfang.size() && std::equal(anfang.begin(), anfang.end(), pfad.begin());
}

qsizetype anfang(const QByteArray &b) { return b.startsWith("\xEF\xBB\xBF") ? 3 : 0; }

// Länge des Zeilenendes, mit dem b[0, bis) aufhört.
qsizetype zeilenende(const QByteArray &b, qsizetype bis)
{
    if (bis <= anfang(b) || b[bis - 1] != '\n')
        return 0;
    return bis >= 2 && b[bis - 2] == '\r' ? 2 : 1;
}

// Liest so viel TOML, dass Tabellen, Schlüssel und Werte mit ihrer Lage feststehen. Im Zweifel
// gilt die Datei als unlesbar.
class Leser {
public:
    explicit Leser(const QByteArray &b) : m_b(b), m_p(anfang(b)) {}

    bool lies()
    {
        QStringDecoder d(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
        const QString s = d.decode(m_b);
        if (d.hasError())
            return false;
        Tabelle wurzel;
        wurzel.von = wurzel.kopf = wurzel.bis = m_p;
        tabellen << wurzel;
        while (m_p < m_b.size()) {
            const qsizetype zeile = m_p;
            leer();
            if (zeichen() == '[') {
                Tabelle t;
                t.von = zeile;
                ++m_p;
                t.feld = nimm('[');
                if (!pfad(t.pfad) || !nimm(']') || (t.feld && !nimm(']')) || !zeilenschluss())
                    return false;
                t.kopf = t.bis = m_p;
                tabellen << t;
            } else if (zeichen() == '#' || zeichen() == '\r' || zeichen() == '\n' || m_p >= m_b.size()) {
                if (!zeilenschluss())
                    return false;
            } else {
                Angabe a;
                if (!pfad(a.schluessel) || !nimm('=') || (leer(), !wert(a.wert, 0)) || !zeilenschluss())
                    return false;
                tabellen.last().angaben << a;
                tabellen.last().bis = m_p;
            }
        }
        return true;
    }

    QList<Tabelle> tabellen; // die erste ist der Teil vor jeder Kopfzeile

private:
    char zeichen(qsizetype weiter = 0) const { return m_p + weiter < m_b.size() ? m_b[m_p + weiter] : '\0'; }
    bool nimm(char c)
    {
        if (m_p >= m_b.size() || m_b[m_p] != c)
            return false;
        ++m_p;
        return true;
    }
    void leer()
    {
        while (zeichen() == ' ' || zeichen() == '\t')
            ++m_p;
    }
    static bool steuerzeichen(char c) { return (uchar(c) < 0x20 && c != '\t') || c == 0x7f; }
    bool umbruch()
    {
        if (zeichen() == '\r' && zeichen(1) == '\n')
            ++m_p;
        return nimm('\n');
    }
    bool kommentar()
    {
        if (zeichen() == '#')
            while (m_p < m_b.size() && m_b[m_p] != '\n' && !(m_b[m_p] == '\r' && zeichen(1) == '\n'))
                if (steuerzeichen(m_b[m_p++]))
                    return false;
        return true;
    }
    bool zeilenschluss()
    {
        leer();
        return kommentar() && (m_p >= m_b.size() || umbruch());
    }
    // Zwischenraum in Listen und Tafeln: auch Umbrüche und Kommentare.
    bool zwischenraum()
    {
        for (;;) {
            leer();
            if (zeichen() == '#') {
                if (!kommentar())
                    return false;
            } else if (!umbruch())
                return true;
        }
    }

    bool pfad(QStringList &p)
    {
        do {
            leer();
            QString s;
            if (zeichen() == '"' || zeichen() == '\'') {
                if (!kette(s))
                    return false;
            } else {
                const qsizetype von = m_p;
                while (m_p < m_b.size() && (QByteArrayView("_-").contains(m_b[m_p]) || (uchar(m_b[m_p]) < 0x80 && isalnum(uchar(m_b[m_p])))))
                    ++m_p;
                if (m_p == von)
                    return false;
                s = QString::fromLatin1(m_b.mid(von, m_p - von));
            }
            p << s;
            leer();
        } while (nimm('.'));
        return true;
    }

    bool maske(QByteArray &aus) // nach dem Rückschrägstrich
    {
        const char c = zeichen();
        ++m_p;
        int stellen = 0;
        switch (c) {
        case 'b': aus += '\b'; return true;
        case 't': aus += '\t'; return true;
        case 'n': aus += '\n'; return true;
        case 'f': aus += '\f'; return true;
        case 'r': aus += '\r'; return true;
        case 'e': aus += '\x1b'; return true;
        case '"':
        case '\\': aus += c; return true;
        case 'x': stellen = 2; break;
        case 'u': stellen = 4; break;
        case 'U': stellen = 8; break;
        default: return false;
        }
        char32_t wert = 0;
        for (int i = 0; i < stellen; ++i, ++m_p) {
            const char h = zeichen();
            if (uchar(h) >= 0x80 || !isxdigit(uchar(h)))
                return false;
            wert = wert * 16 + char32_t(h <= '9' ? h - '0' : (h | 0x20) - 'a' + 10);
        }
        if (wert > 0x10ffff || (wert >= 0xd800 && wert < 0xe000))
            return false;
        aus += QString::fromUcs4(&wert, 1).toUtf8();
        return true;
    }

    bool kette(QString &text)
    {
        const char q = m_b[m_p++];
        QByteArray aus;
        while (m_p < m_b.size()) {
            const char c = m_b[m_p++];
            if (c == q) {
                text = QString::fromUtf8(aus);
                return true;
            }
            if (steuerzeichen(c))
                return false;
            if (c == '\\' && q == '"') {
                if (!maske(aus))
                    return false;
            } else
                aus += c;
        }
        return false;
    }

    bool mehrzeilig(QString &text)
    {
        const char q = m_b[m_p];
        m_p += 3;
        umbruch(); // direkt nach der Öffnung zählt nicht
        QByteArray aus;
        while (m_p < m_b.size()) {
            if (zeichen() == q && zeichen(1) == q && zeichen(2) == q) {
                m_p += 3;
                for (int i = 0; i < 2 && nimm(q); ++i) // bis zu zwei gehören noch zum Text
                    aus += q;
                text = QString::fromUtf8(aus);
                return true;
            }
            if (umbruch()) {
                aus += '\n';
                continue;
            }
            const char c = m_b[m_p++];
            if (steuerzeichen(c))
                return false;
            if (c != '\\' || q != '"') {
                aus += c;
                continue;
            }
            const qsizetype hier = m_p;
            leer();
            if (umbruch()) { // Zeile geht ohne Umbruch weiter
                do
                    leer();
                while (umbruch());
                continue;
            }
            m_p = hier;
            if (!maske(aus))
                return false;
        }
        return false;
    }

    bool liste(Wert &w, int tiefe)
    {
        bool gut = true;
        ++m_p;
        for (bool weiter = true; gut;) {
            gut = zwischenraum();
            if (gut && nimm(']'))
                break;
            Wert x;
            gut = gut && weiter && wert(x, tiefe + 1) && zwischenraum();
            w.liste << x;
            weiter = nimm(',');
        }
        return gut;
    }
    bool tafel(Wert &w, int tiefe)
    {
        bool gut = true;
        ++m_p;
        for (bool weiter = true; gut;) {
            gut = zwischenraum();
            if (gut && nimm('}'))
                break;
            Wert x;
            QStringList s;
            gut = gut && weiter && pfad(s) && nimm('=') && (leer(), wert(x, tiefe + 1)) && zwischenraum();
            w.schluessel << s;
            weiter = nimm(',');
        }
        return gut;
    }
    // Zahl, Wahrheitswert, Datum: was bleibt, muss ganz passen.
    bool einfach(Wert &w)
    {
        static const QRegularExpression muster(QStringLiteral(
            "\\A(true|false|[+-]?(inf|nan)|[+-]?[0-9][0-9_]*(\\.[0-9][0-9_]*)?([eE][+-]?[0-9][0-9_]*)?|0x[0-9A-Fa-f][0-9A-Fa-f_]*|0o[0-7][0-7_]*|0b[01][01_]*"
            "|[0-9]{4}-[0-9]{2}-[0-9]{2}([Tt ][0-9]{2}:[0-9]{2}(:[0-9]{2}(\\.[0-9]+)?)?([Zz]|[+-][0-9]{2}:[0-9]{2})?)?|[0-9]{2}:[0-9]{2}(:[0-9]{2}(\\.[0-9]+)?)?)\\z"));
        while (m_p < m_b.size() && !QByteArrayView(",]}#\r\n").contains(m_b[m_p]))
            ++m_p;
        while (m_p > w.von && (m_b[m_p - 1] == ' ' || m_b[m_p - 1] == '\t'))
            --m_p;
        w.text = QString::fromUtf8(m_b.mid(w.von, m_p - w.von));
        return muster.match(w.text).hasMatch();
    }
    bool wert(Wert &w, int tiefe)
    {
        if (tiefe > kTiefe)
            return false;
        w.von = m_p;
        const char c = zeichen();
        bool gut = true;
        if (c == '"' || c == '\'') {
            w.art = Wert::Text;
            gut = zeichen(1) == c && zeichen(2) == c ? mehrzeilig(w.text) : kette(w.text);
        } else if (c == '[') {
            w.art = Wert::Liste;
            gut = liste(w, tiefe);
        } else if (c == '{') {
            w.art = Wert::Tafel;
            gut = tafel(w, tiefe);
        } else {
            gut = einfach(w);
        }
        w.bis = m_p;
        return gut;
    }

    const QByteArray m_b;
    qsizetype m_p;
};

struct Befund {
    bool lesbar = false;
    bool andersGeschrieben = false; // der eigene Eintrag, aber nicht als Tabelle
    bool geschlossen = false;       // `mcp_servers` lässt sich nicht um eine Tabelle ergänzen
    QList<Tabelle> tabellen;
    int eigene = -1;
    std::optional<Wert> command, args, enabled;
};

// Angabe in unserer eigenen Tabelle; falsch, wenn sie doppelt ist.
bool merkeEigene(Befund &b, const Angabe &a)
{
    const QString &s = a.schluessel.first();
    std::optional<Wert> *ziel = s == QLatin1String("command") ? &b.command : s == QLatin1String("args") ? &b.args : s == QLatin1String("enabled") ? &b.enabled : nullptr;
    if (ziel && ziel->has_value())
        return false;
    if (ziel)
        *ziel = a.wert;
    // Ein Server im Netz unter unserem Namen: nicht von uns.
    b.andersGeschrieben |= (ziel && a.schluessel.size() > 1) || s == QLatin1String("url");
    return true;
}

// Angabe woanders; `voll`: ihr Schlüssel samt Tabelle.
void merkeFremde(Befund &b, const QStringList &voll, const Wert &wert)
{
    b.andersGeschrieben |= beginntMit(voll, kEigen);
    if (voll == QStringList{kServer}) {
        b.geschlossen = true;
        for (const QStringList &s : wert.schluessel)
            b.andersGeschrieben |= s.first() == kEigen.last();
    }
}

Befund pruefe(const QByteArray &inhalt)
{
    Befund b;
    Leser l(inhalt);
    if (!l.lies())
        return b;
    b.tabellen = l.tabellen;
    for (int i = 1; i < b.tabellen.size(); ++i) {
        const Tabelle &t = b.tabellen[i];
        if (t.pfad == QStringList{kServer} && t.feld)
            b.geschlossen = true;
        if (t.pfad != kEigen)
            continue;
        if (b.eigene >= 0)
            return b; // doppelt ist ungültig
        b.eigene = i;
        b.andersGeschrieben |= t.feld;
    }
    for (int i = 0; i < b.tabellen.size(); ++i)
        for (const Angabe &a : b.tabellen[i].angaben) {
            if (i == b.eigene) {
                if (!merkeEigene(b, a))
                    return b;
            } else if (!beginntMit(b.tabellen[i].pfad, kEigen)) {
                merkeFremde(b, b.tabellen[i].pfad + a.schluessel, a.wert);
            }
        }
    b.lesbar = true;
    return b;
}

QByteArray kettenform(const QString &s)
{
    const bool woertlich = std::none_of(s.begin(), s.end(), [](QChar c) { return c == QLatin1Char('\'') || c.unicode() < 0x20 || c.unicode() == 0x7f; });
    if (woertlich)
        return '\'' + s.toUtf8() + '\'';
    QByteArray b = "\"";
    for (const char c : s.toUtf8()) {
        if (c == '"' || c == '\\')
            b += '\\';
        if (uchar(c) < 0x20 || c == 0x7f)
            b += "\\u00" + QByteArray(1, c).toHex();
        else
            b += c;
    }
    return b + '"';
}

const QByteArray kArgumente = QByteArray("[\"") + kSchalter + "\"]";

bool passtCommand(const Befund &b, const QString &programm) { return b.command && b.command->art == Wert::Text && b.command->text == programm; }
bool passtArgs(const Befund &b)
{
    return b.args && b.args->art == Wert::Liste && b.args->liste.size() == 1 && b.args->liste.first().art == Wert::Text && b.args->liste.first().text == QLatin1String(kSchalter);
}
bool passtEnabled(const Befund &b) { return !b.enabled || (b.enabled->art == Wert::Sonst && b.enabled->text == QLatin1String("true")); }

Tomlstand stand(const Befund &b, const QString &programm)
{
    if (!b.lesbar)
        return Tomlstand::Unlesbar;
    if (b.andersGeschrieben || b.geschlossen)
        return Tomlstand::Fremdform;
    if (b.eigene < 0)
        return Tomlstand::Fehlt;
    return passtCommand(b, programm) && passtArgs(b) && passtEnabled(b) ? Tomlstand::Vorhanden : Tomlstand::Anders;
}

} // namespace

Tomlstand tomlStand(const QByteArray &inhalt, const QString &programm) { return stand(pruefe(inhalt), programm); }

namespace {

QByteArray haengeAn(const QByteArray &inhalt, const QString &programm, const QByteArray &ende)
{
    QByteArray neu = inhalt;
    const QByteArray block = "[mcp_servers.tanzturnier]" + ende + "command = " + kettenform(programm) + ende + "args = " + kArgumente;
    // Fehlt das Zeilenende am Schluss, fehlt es auch danach: So findet tomlAustragen zurück.
    if (inhalt.size() == anfang(inhalt))
        neu += block + ende;
    else if (zeilenende(inhalt, inhalt.size()))
        neu += ende + block + ende;
    else
        neu += ende + ende + block;
    return neu;
}

// Unsere Tabelle steht schon da, ist aber unvollständig oder zeigt auf ein anderes Programm.
QByteArray berichtige(const QByteArray &inhalt, const Befund &b, const QString &programm, const QByteArray &ende)
{
    struct Stelle {
        qsizetype von, bis;
        QByteArray text;
    };
    QList<Stelle> stellen;
    QByteArray dazu;
    const Tabelle &t = b.tabellen[b.eigene];
    const bool kopfOffen = !zeilenende(inhalt, t.kopf);
    const auto ergaenze = [&](const QByteArray &z) { dazu += kopfOffen ? ende + z : z + ende; };
    if (!b.command)
        ergaenze("command = " + kettenform(programm));
    else if (!passtCommand(b, programm))
        stellen << Stelle{b.command->von, b.command->bis, kettenform(programm)};
    if (!b.args)
        ergaenze("args = " + kArgumente);
    else if (!passtArgs(b))
        stellen << Stelle{b.args->von, b.args->bis, kArgumente};
    if (!passtEnabled(b))
        stellen << Stelle{b.enabled->von, b.enabled->bis, "true"};
    if (!dazu.isEmpty())
        stellen << Stelle{t.kopf, t.kopf, dazu};
    std::sort(stellen.begin(), stellen.end(), [](const Stelle &x, const Stelle &y) { return x.von > y.von; });
    QByteArray neu = inhalt;
    for (const Stelle &x : std::as_const(stellen))
        neu.replace(x.von, x.bis - x.von, x.text);
    return neu;
}

} // namespace

std::optional<QByteArray> tomlEintragen(const QByteArray &inhalt, const QString &programm)
{
    const Befund b = pruefe(inhalt);
    const Tomlstand s = stand(b, programm);
    if (s == Tomlstand::Unlesbar || s == Tomlstand::Fremdform)
        return {};
    if (s == Tomlstand::Vorhanden)
        return inhalt;
    const qsizetype erste = inhalt.indexOf('\n');
    const QByteArray ende = erste > 0 && inhalt[erste - 1] == '\r' ? "\r\n" : "\n";
    const QByteArray neu = b.eigene < 0 ? haengeAn(inhalt, programm, ende) : berichtige(inhalt, b, programm, ende);
    if (tomlStand(neu, programm) != Tomlstand::Vorhanden)
        return {};
    return neu;
}

std::optional<QByteArray> tomlAustragen(const QByteArray &inhalt)
{
    const Befund b = pruefe(inhalt);
    if (!b.lesbar || b.andersGeschrieben)
        return {};
    QByteArray neu = inhalt;
    for (qsizetype i = b.tabellen.size() - 1; i > 0; --i) {
        const Tabelle &t = b.tabellen[i];
        if (!beginntMit(t.pfad, kEigen))
            continue;
        // Eine Untertabelle dahinter kann das Zeilenende schon mitgenommen haben.
        const qsizetype bis = std::min(t.bis, neu.size());
        qsizetype von = t.von;
        const bool offen = bis == neu.size() && !zeilenende(neu, neu.size());
        const qsizetype davor = zeilenende(neu, von);
        if (davor && (von - davor == anfang(neu) || zeilenende(neu, von - davor))) // die Leerzeile davor
            von -= davor;
        if (offen)
            von -= zeilenende(neu, von);
        neu.remove(von, bis - von);
    }
    return neu;
}

} // namespace tz::assistent
