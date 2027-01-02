#include "wdsfbestand.h"

#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

namespace tz {

namespace {

// Für Vergleich und Suche: klein, ohne Akzente, einfache Leerzeichen.
// Für den Vergleich, nie zum Anzeigen. Die WDSF schreibt Umlaute mal aus („Muehlig“), mal ohne Punkte („Muhlig“):
// Beides wird wie „Mühlig“ zu „muhlig“. Dass so auch „Baer“ und „Bar“ gleich sind, ist hingenommen.
QString glatt(const QString &s)
{
    QString aus;
    for (const QChar c : s.normalized(QString::NormalizationForm_KD))
        if (c.category() != QChar::Mark_NonSpacing)
            aus += c.toLower();
    aus.replace(QChar(0x00DF), QLatin1String("ss")); // ß
    aus.replace(QChar(0x00F8), QLatin1Char('o'));    // ø
    aus.replace(QChar(0x00E6), QLatin1Char('a'));    // æ
    for (const QLatin1Char c : {QLatin1Char('a'), QLatin1Char('o'), QLatin1Char('u')})
        aus.replace(QString(c) + QLatin1Char('e'), QString(c));
    return aus.replace(QLatin1Char(','), QLatin1Char(' ')).replace(QLatin1Char('-'), QLatin1Char(' ')).simplified();
}
QString namensschluessel(const QString &vorname, const QString &nachname)
{
    QStringList w = glatt(vorname + QLatin1Char(' ') + nachname).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    w.sort();
    return w.join(QLatin1Char(' '));
}
quint64 minSchluessel(int a, int b)
{
    return (static_cast<quint64>(std::min(a, b)) << 32) | static_cast<quint32>(std::max(a, b));
}
QString q(const std::string &s)
{
    return QString::fromStdString(s);
}
bool enthaeltAlle(const QString &heu, const QStringList &woerter)
{
    for (const QString &w : woerter)
        if (!heu.contains(w))
            return false;
    return true;
}

} // namespace

void WdsfBestand::indiziere()
{
    m_personNachMin.clear();
    m_paarNachId.clear();
    m_paarNachMin.clear();
    for (int i = 0; i < personen.size(); ++i)
        m_personNachMin.insert(personen[i].min, i);
    for (int i = 0; i < paare.size(); ++i) {
        m_paarNachId.insert(paare[i].id.toLower(), i);
        if (paare[i].minHerr > 0 && paare[i].minDame > 0)
            m_paarNachMin.insert(minSchluessel(paare[i].minHerr, paare[i].minDame), i);
    }
}
const WdsfPerson *WdsfBestand::person(int min) const
{
    const auto it = m_personNachMin.constFind(min);
    return it == m_personNachMin.constEnd() ? nullptr : &personen[*it];
}
const WdsfPaar *WdsfBestand::paar(const QString &id) const
{
    const auto it = m_paarNachId.constFind(id.trimmed().toLower());
    return it == m_paarNachId.constEnd() || id.trimmed().isEmpty() ? nullptr : &paare[*it];
}
const WdsfPaar *WdsfBestand::paar(int a, int b) const
{
    const auto it = m_paarNachMin.constFind(minSchluessel(a, b));
    return it == m_paarNachMin.constEnd() || a <= 0 || b <= 0 ? nullptr : &paare[*it];
}
QList<const WdsfPaar *> WdsfBestand::paareMitNamen(const QString &va, const QString &na, const QString &vb, const QString &nb) const
{
    QList<const WdsfPaar *> aus;
    const QString a = namensschluessel(va, na), b = namensschluessel(vb, nb);
    if (a.isEmpty() || b.isEmpty())
        return aus;
    for (const WdsfPaar &p : paare) {
        const QString h = namensschluessel(p.vornameHerr, p.nachnameHerr), d = namensschluessel(p.vornameDame, p.nachnameDame);
        if ((h == a && d == b) || (h == b && d == a))
            aus << &p;
    }
    return aus;
}
QList<const WdsfPerson *> WdsfBestand::suchePersonen(const QString &text, int hoechstens) const
{
    QList<const WdsfPerson *> aus;
    const QStringList w = glatt(text).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (w.isEmpty())
        return aus;
    for (const WdsfPerson &p : personen) {
        if (enthaeltAlle(glatt(p.vorname + QLatin1Char(' ') + p.nachname + QLatin1Char(' ') + p.rufname) + QLatin1Char(' ') + QString::number(p.min), w))
            aus << &p;
        if (aus.size() >= hoechstens)
            break;
    }
    return aus;
}
QList<const WdsfPaar *> WdsfBestand::suchePaare(const QString &text, int hoechstens) const
{
    QList<const WdsfPaar *> aus;
    const QStringList w = glatt(text).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (w.isEmpty())
        return aus;
    for (const WdsfPaar &p : paare) {
        if (enthaeltAlle(glatt(p.vornameHerr + QLatin1Char(' ') + p.nachnameHerr + QLatin1Char(' ') + p.vornameDame + QLatin1Char(' ') + p.nachnameDame
                               + QLatin1Char(' ') + p.name + QLatin1Char(' ') + p.id)
                             + QStringLiteral(" %1 %2").arg(p.minHerr).arg(p.minDame),
                         w))
            aus << &p;
        if (aus.size() >= hoechstens)
            break;
    }
    return aus;
}

// --- Ablage --------------------------------------------------------------------

QString wdsfBestandDatei()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/wdsf/bestand.tzb");
}

bool speichereWdsfBestand(const WdsfBestand &b, const QString &datei, QString *fehler)
{
    QJsonArray personen, paare;
    for (const WdsfPerson &p : b.personen) {
        QJsonArray l;
        for (const WdsfLizenz &x : p.lizenzen)
            l.append(QJsonArray{x.art, x.division});
        personen.append(QJsonArray{p.min, p.vorname, p.nachname, p.rufname, p.land, p.geschlecht, p.altersgruppe, l});
    }
    for (const WdsfPaar &p : b.paare)
        paare.append(QJsonArray{p.id, p.minHerr, p.minDame, p.vornameHerr, p.nachnameHerr, p.vornameDame, p.nachnameDame, p.land, p.division,
                                p.altersgruppe, p.name});
    const QJsonObject o{{"format", 1}, {"stand", b.stand.toUTC().toString(Qt::ISODate)}, {"personen", personen}, {"paare", paare}};
    QDir().mkpath(QFileInfo(datei).absolutePath());
    QSaveFile f(datei);
    if (!f.open(QIODevice::WriteOnly) || f.write(qCompress(QJsonDocument(o).toJson(QJsonDocument::Compact), 6)) < 0 || !f.commit()) {
        if (fehler)
            *fehler = WdsfBestandLader::tr("Der Bestand lässt sich nicht speichern (%1): %2").arg(datei, f.errorString());
        return false;
    }
    return true;
}

bool ladeWdsfBestand(WdsfBestand &b, const QString &datei, QString *fehler)
{
    b = {};
    QFile f(datei);
    if (!f.exists())
        return false; // noch nie heruntergeladen: kein Fehler
    const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(qUncompress(f.readAll())).object() : QJsonObject();
    if (o["format"].toInt() != 1) {
        if (fehler)
            *fehler = WdsfBestandLader::tr("Der gespeicherte Bestand ist nicht lesbar. Bitte neu herunterladen.");
        return false;
    }
    b.stand = QDateTime::fromString(o["stand"].toString(), Qt::ISODate).toLocalTime();
    for (const auto &e : o["personen"].toArray()) {
        const QJsonArray a = e.toArray();
        WdsfPerson p;
        p.min = a[0].toInt();
        p.vorname = a[1].toString();
        p.nachname = a[2].toString();
        p.rufname = a[3].toString();
        p.land = a[4].toString();
        p.geschlecht = a[5].toString();
        p.altersgruppe = a[6].toString();
        p.name = (p.vorname + QLatin1Char(' ') + p.nachname).simplified();
        for (const auto &l : a[7].toArray()) {
            WdsfLizenz x;
            x.art = l.toArray()[0].toString();
            x.division = l.toArray()[1].toString();
            p.lizenzen << x;
        }
        b.personen << p;
    }
    for (const auto &e : o["paare"].toArray()) {
        const QJsonArray a = e.toArray();
        WdsfPaar p;
        p.id = a[0].toString();
        p.minHerr = a[1].toInt();
        p.minDame = a[2].toInt();
        p.vornameHerr = a[3].toString();
        p.nachnameHerr = a[4].toString();
        p.vornameDame = a[5].toString();
        p.nachnameDame = a[6].toString();
        p.land = a[7].toString();
        p.division = a[8].toString();
        p.altersgruppe = a[9].toString();
        p.name = a[10].toString();
        b.paare << p;
    }
    b.indiziere();
    return true;
}

WdsfBestandLader::WdsfBestandLader(WdsfClient *client, QObject *eltern) : QObject(eltern), m_client(client) {}

void WdsfBestandLader::lade()
{
    const int lauf = ++m_lauf;
    m_bestand = {};
    emit fortschritt(tr("Lade die Personen mit ihren Lizenzen …"));
    m_client->personenExport({}, [this, lauf](const WdsfErgebnis<QList<WdsfPerson>> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok()) {
            emit fertig(false, e.fehler.text);
            return;
        }
        m_bestand.personen = e.wert;
        emit fortschritt(tr("%1 Personen geladen. Lade die Paare …").arg(e.wert.size()));
        m_client->paareExport([this, lauf](const WdsfErgebnis<QList<WdsfPaar>> &e) {
            if (lauf != m_lauf)
                return;
            if (!e.ok()) {
                emit fertig(false, e.fehler.text);
                return;
            }
            m_bestand.paare = e.wert;
            m_bestand.stand = QDateTime::currentDateTime();
            m_bestand.indiziere();
            if (m_bestand.personen.isEmpty() || m_bestand.paare.isEmpty())
                emit fertig(false, tr("Die WDSF hat einen leeren Bestand geliefert."));
            else
                emit fertig(true, QString());
        });
    });
}

// --- Lizenzprüfung -------------------------------------------------------------

namespace {

QString bis(const QDate &d)
{
    return d.toString(QStringLiteral("dd.MM.yyyy"));
}
bool aktiv(const WdsfLizenz &l, const QDate &tag)
{
    return (l.status.isEmpty() || l.status.compare(QLatin1String("Active"), Qt::CaseInsensitive) == 0)
           && (!l.gueltigBis.isValid() || !tag.isValid() || l.gueltigBis >= tag);
}
bool gesperrt(const QDate &bisTag, const QDate &tag)
{
    return bisTag.isValid() && tag.isValid() && bisTag >= tag;
}
void hebe(WdsfLizenzbefund &f, WdsfBefundstufe s, const QString &text)
{
    f.stufe = std::max(f.stufe, s);
    f.texte << text;
}

// Lizenz der Person in einer der Arten `arten` am Turniertag.
void pruefeLizenz(WdsfLizenzbefund &f, const WdsfPerson &p, const QStringList &arten, const QString &lizenzname, const QDate &tag, bool paartanz)
{
    QList<WdsfLizenz> passend, gut;
    for (const WdsfLizenz &l : p.lizenzen)
        if (arten.contains(l.art, Qt::CaseInsensitive))
            passend << l;
    for (const WdsfLizenz &l : passend)
        if (aktiv(l, tag))
            gut << l;
    if (passend.isEmpty()) {
        hebe(f, WdsfBefundstufe::Fehler, WdsfBestandLader::tr("%1 (MIN %2): keine Lizenz als %3.").arg(p.name).arg(p.min).arg(lizenzname));
        return;
    }
    if (gut.isEmpty()) {
        const WdsfLizenz &l = passend.first();
        hebe(f, WdsfBefundstufe::Fehler,
             l.gueltigBis.isValid() ? WdsfBestandLader::tr("%1 (MIN %2): Lizenz als %3 nicht gültig (Status %4, gültig bis %5).")
                                          .arg(p.name).arg(p.min).arg(lizenzname, l.status.isEmpty() ? QStringLiteral("–") : l.status, bis(l.gueltigBis))
                                    : WdsfBestandLader::tr("%1 (MIN %2): Lizenz als %3 nicht gültig (Status %4).").arg(p.name).arg(p.min).arg(lizenzname, l.status));
        return;
    }
    if (paartanz) {
        QStringList divisionen;
        bool passt = false;
        for (const WdsfLizenz &l : gut) {
            passt = passt || l.division.isEmpty() || l.division == QLatin1String("General") || l.division == QLatin1String("Professional");
            divisionen << l.division;
        }
        if (!passt)
            hebe(f, WdsfBefundstufe::Hinweis,
                 WdsfBestandLader::tr("%1 (MIN %2): Lizenz nur in der Division %3.").arg(p.name).arg(p.min).arg(divisionen.join(QStringLiteral(", "))));
    }
    for (const WdsfLizenz &l : gut) {
        if (gesperrt(l.ranglisteGesperrtBis, tag))
            hebe(f, WdsfBefundstufe::Hinweis, WdsfBestandLader::tr("%1 (MIN %2): für Ranglistenturniere gesperrt bis %3.").arg(p.name).arg(p.min).arg(bis(l.ranglisteGesperrtBis)));
        if (gesperrt(l.meisterschaftGesperrtBis, tag))
            hebe(f, WdsfBefundstufe::Hinweis,
                 WdsfBestandLader::tr("%1 (MIN %2): für Meisterschaften und Cups gesperrt bis %3.").arg(p.name).arg(p.min).arg(bis(l.meisterschaftGesperrtBis)));
    }
}

void nameVergleichen(WdsfLizenzbefund &f, const WdsfPerson &p, const Person &unser)
{
    const QString n = glatt(q(unser.nachname));
    if (!n.isEmpty() && !glatt(p.name + QLatin1Char(' ') + p.nachname).contains(n) && !n.contains(glatt(p.nachname)))
        hebe(f, WdsfBefundstufe::Hinweis,
             WdsfBestandLader::tr("MIN %1 gehört bei der WDSF zu %2, gemeldet ist %3.").arg(p.min).arg(p.name, (q(unser.vorname) + QLatin1Char(' ') + q(unser.nachname)).simplified()));
}

// Person zu einer MIN; fehlt sie, steht der Grund im Befund.
const WdsfPerson *personOderBefund(WdsfLizenzbefund &f, const WdsfBestand &b, int min, const QString &name)
{
    if (min <= 0) {
        hebe(f, WdsfBefundstufe::Fehler, WdsfBestandLader::tr("%1: MIN fehlt.").arg(name));
        return nullptr;
    }
    const WdsfPerson *p = b.person(min);
    if (!p)
        hebe(f, WdsfBefundstufe::Fehler,
             b.vollstaendig ? WdsfBestandLader::tr("%1 (MIN %2) steht nicht im Bestand: keine aktive Lizenz bei der WDSF.").arg(name).arg(min)
                            : WdsfBestandLader::tr("%1 (MIN %2): bei der WDSF nicht gefunden.").arg(name).arg(min));
    return p;
}

// MIN eines Offiziellen: WDSF-ID, in älteren Dateien die Verbands-ID.
template <typename Offizieller> int minVon(const Offizieller &o, const Turnier &t)
{
    return q(verbandsnummer(o, t)).trimmed().toInt();
}

QString personenname(const Person &p)
{
    return (q(p.vorname) + QLatin1Char(' ') + q(p.nachname)).simplified();
}
int minVon(const Person &p)
{
    return q(p.wdsfId).trimmed().toInt();
}

// Ein Lauf von pruefeWdsfLizenzen().
class Lizenzpruefer {
public:
    Lizenzpruefer(const Veranstaltung &v, const WdsfBestand &b) : m_v(v), m_b(b) {}
    void pruefe(const Turnier &t);
    WdsfLizenzpruefung ergebnis();

private:
    void pruefeStarter(const Turnier &t, const Meldung &m);
    void pruefeAthlet(WdsfLizenzbefund &f, const WdsfPerson *p, const Person &unser, bool paartanz) const;
    void pruefePaar(WdsfLizenzbefund &f, const Starter &s) const;
    const WdsfPaar *paarNachNamen(WdsfLizenzbefund &f, const Starter &s, int &minA, int &minB) const;
    void pruefePaarung(WdsfLizenzbefund &f, const Starter &s, const WdsfPaar &paar, int minA, int minB) const;
    void pruefeRichter(const Turnier &t, int id);
    void pruefeOffiziellen(const Turnier &t, int id, const QString &rolle, const QStringList &arten);

    const Veranstaltung &m_v;
    const WdsfBestand &m_b;
    QDate m_tag; // des Turniers
    WdsfLizenzpruefung m_e;
    QSet<int> m_teams;
};

void Lizenzpruefer::pruefe(const Turnier &t)
{
    m_tag = QDate::fromString(q(t.datum).left(10), Qt::ISODate);
    for (const Meldung &m : t.meldungen)
        pruefeStarter(t, m);
    for (int id : t.wertungsrichterIds)
        pruefeRichter(t, id);
    pruefeOffiziellen(t, t.rollen.chairmanId, WdsfBestandLader::tr("Chairperson"), {QStringLiteral("Chairperson"), QStringLiteral("Chairman")});
    // Die Lizenzart heißt hier wie die Aufgabe „DJ“ des Offiziellen; an echten Daten noch nicht geprüft.
    for (int id : t.rollen.musikIds)
        pruefeOffiziellen(t, id, WdsfBestandLader::tr("DJ"), {QStringLiteral("DJ")});
}

WdsfLizenzpruefung Lizenzpruefer::ergebnis()
{
    m_e.teams = static_cast<int>(m_teams.size());
    for (const WdsfLizenzbefund &f : m_e.befunde) {
        ++m_e.geprueft;
        m_e.fehler += f.stufe == WdsfBefundstufe::Fehler;
        m_e.hinweise += f.stufe == WdsfBefundstufe::Hinweis;
        m_e.vorschlaege += f.hatVorschlag();
    }
    return m_e;
}

void Lizenzpruefer::pruefeStarter(const Turnier &t, const Meldung &m)
{
    const Starter *s = findeStarter(m_v, m.starterId);
    if (!s || m.status == Meldestatus::Abgemeldet)
        return;
    if (s->art == StarterArt::Team) {
        m_teams.insert(s->id);
        return;
    }
    WdsfLizenzbefund f;
    f.turnierId = t.id;
    f.starterId = s->id;
    f.startnummer = m.startnummer;
    const QString nameA = personenname(s->partner);
    if (s->art == StarterArt::Einzel) {
        f.wer = nameA;
        f.rolle = WdsfBestandLader::tr("Solo");
        pruefeAthlet(f, personOderBefund(f, m_b, minVon(s->partner), nameA), s->partner, false);
    } else {
        f.wer = nameA + QStringLiteral(" – ") + personenname(s->partnerin);
        f.rolle = WdsfBestandLader::tr("Paar");
        pruefePaar(f, *s);
    }
    m_e.befunde << f;
}

void Lizenzpruefer::pruefeAthlet(WdsfLizenzbefund &f, const WdsfPerson *p, const Person &unser, bool paartanz) const
{
    if (!p)
        return;
    nameVergleichen(f, *p, unser);
    pruefeLizenz(f, *p, {QStringLiteral("Athlete")}, WdsfBestandLader::tr("Athlet"), m_tag, paartanz);
}

void Lizenzpruefer::pruefePaar(WdsfLizenzbefund &f, const Starter &s) const
{
    int minA = minVon(s.partner), minB = minVon(s.partnerin);
    const WdsfPaar *paar = m_b.paar(q(s.wdsfKennung));
    if (!paar)
        paar = m_b.paar(minA, minB);
    if (!paar && m_b.vollstaendig && (minA <= 0 || minB <= 0))
        paar = paarNachNamen(f, s, minA, minB);
    const WdsfPerson *a = personOderBefund(f, m_b, minA, personenname(s.partner));
    const WdsfPerson *d = personOderBefund(f, m_b, minB, personenname(s.partnerin));
    pruefeAthlet(f, a, s.partner, true);
    pruefeAthlet(f, d, s.partnerin, true);
    if (paar)
        pruefePaarung(f, s, *paar, minA, minB);
    else if (minA > 0 && minB > 0)
        hebe(f, WdsfBefundstufe::Fehler,
             m_b.vollstaendig ? WdsfBestandLader::tr("Die beiden sind bei der WDSF nicht als aktives Paar geführt.")
                              : WdsfBestandLader::tr("Das Paar ist bei der WDSF nicht zu finden."));
}

// Ohne MIN: über die Namen suchen. Genau ein Treffer ergänzt die fehlende MIN.
const WdsfPaar *Lizenzpruefer::paarNachNamen(WdsfLizenzbefund &f, const Starter &s, int &minA, int &minB) const
{
    const auto treffer = m_b.paareMitNamen(q(s.partner.vorname), q(s.partner.nachname), q(s.partnerin.vorname), q(s.partnerin.nachname));
    if (treffer.size() > 1)
        hebe(f, WdsfBefundstufe::Hinweis, WdsfBestandLader::tr("MIN fehlt; im Bestand stehen %1 Paare mit diesen Namen.").arg(treffer.size()));
    if (treffer.size() != 1)
        return nullptr;
    const WdsfPaar *paar = treffer.first();
    const bool gedreht = namensschluessel(paar->vornameHerr, paar->nachnameHerr) != namensschluessel(q(s.partner.vorname), q(s.partner.nachname));
    if (minA <= 0)
        f.minHerr = minA = gedreht ? paar->minDame : paar->minHerr;
    if (minB <= 0)
        f.minDame = minB = gedreht ? paar->minHerr : paar->minDame;
    hebe(f, WdsfBefundstufe::Hinweis,
         WdsfBestandLader::tr("MIN fehlt; im Bestand über die Namen gefunden: %1 (MIN %2 und %3).").arg(paar->id).arg(paar->minHerr).arg(paar->minDame));
    return paar;
}

void Lizenzpruefer::pruefePaarung(WdsfLizenzbefund &f, const Starter &s, const WdsfPaar &paar, int minA, int minB) const
{
    if (minA > 0 && minB > 0 && paar.minHerr > 0 && minSchluessel(minA, minB) != minSchluessel(paar.minHerr, paar.minDame))
        hebe(f, WdsfBefundstufe::Fehler,
             WdsfBestandLader::tr("Paar %1 besteht bei der WDSF aus MIN %2 und %3, gemeldet sind %4 und %5.")
                 .arg(paar.id).arg(paar.minHerr).arg(paar.minDame).arg(minA).arg(minB));
    if (s.wdsfKennung.empty() && !paar.id.isEmpty())
        f.paarId = paar.id;
    if (!paar.status.isEmpty() && paar.status.compare(QLatin1String("Active"), Qt::CaseInsensitive) != 0)
        hebe(f, WdsfBefundstufe::Fehler, WdsfBestandLader::tr("Paar %1 ist bei der WDSF nicht aktiv (Status %2).").arg(paar.id, paar.status));
    if (paar.endetAm.isValid() && m_tag.isValid() && paar.endetAm < m_tag)
        hebe(f, WdsfBefundstufe::Fehler, WdsfBestandLader::tr("Paar %1 endet bei der WDSF am %2.").arg(paar.id, bis(paar.endetAm)));
    if (gesperrt(paar.ranglisteGesperrtBis, m_tag))
        hebe(f, WdsfBefundstufe::Hinweis, WdsfBestandLader::tr("Paar für Ranglistenturniere gesperrt bis %1.").arg(bis(paar.ranglisteGesperrtBis)));
    if (gesperrt(paar.meisterschaftGesperrtBis, m_tag))
        hebe(f, WdsfBefundstufe::Hinweis, WdsfBestandLader::tr("Paar für Meisterschaften und Cups gesperrt bis %1.").arg(bis(paar.meisterschaftGesperrtBis)));
}

void Lizenzpruefer::pruefeRichter(const Turnier &t, int id)
{
    const Wertungsrichter *w = findeWertungsrichter(m_v, id);
    if (!w)
        return;
    WdsfLizenzbefund f;
    f.turnierId = t.id;
    f.wertungsrichterId = id;
    f.wer = q(w->name);
    f.rolle = WdsfBestandLader::tr("Wertungsrichter %1").arg(q(w->kennung));
    if (const WdsfPerson *p = personOderBefund(f, m_b, minVon(*w, t), f.wer))
        pruefeLizenz(f, *p, {QStringLiteral("Adjudicator")}, WdsfBestandLader::tr("Wertungsrichter"), m_tag, false);
    m_e.befunde << f;
}

void Lizenzpruefer::pruefeOffiziellen(const Turnier &t, int id, const QString &rolle, const QStringList &arten)
{
    const Funktionaer *o = findeFunktionaer(m_v, id);
    if (!o)
        return;
    WdsfLizenzbefund f;
    f.turnierId = t.id;
    f.funktionaerId = o->id;
    f.wer = q(o->name);
    f.rolle = rolle;
    if (const WdsfPerson *p = personOderBefund(f, m_b, minVon(*o, t), f.wer))
        pruefeLizenz(f, *p, arten, rolle, m_tag, false);
    m_e.befunde << f;
}

} // namespace

bool wdsfNamePasst(const WdsfPerson &p, const QString &name)
{
    const QString unser = QLatin1Char(' ') + glatt(name) + QLatin1Char(' ');
    const QString nachname = glatt(p.nachname);
    return unser.size() <= 2 || nachname.isEmpty() || unser.contains(QLatin1Char(' ') + nachname + QLatin1Char(' '));
}

QList<int> wdsfTurniereZurPruefung(const Veranstaltung &v, const QList<int> &turnierIds)
{
    QList<int> aus;
    for (const Turnier &t : v.turniere)
        if (verbandDesTurniers(t) == Verband::WDSF && (turnierIds.isEmpty() || turnierIds.contains(t.id)))
            aus << t.id;
    return aus;
}

WdsfLizenzpruefung pruefeWdsfLizenzen(const Veranstaltung &v, const QList<int> &turnierIds, const WdsfBestand &b)
{
    Lizenzpruefer p(v, b);
    const QList<int> ids = wdsfTurniereZurPruefung(v, turnierIds);
    for (const Turnier &t : v.turniere)
        if (ids.contains(t.id))
            p.pruefe(t);
    return p.ergebnis();
}

int ergaenzeWdsfKennungen(Veranstaltung &v, const WdsfLizenzpruefung &p)
{
    QSet<int> geaendert;
    for (const WdsfLizenzbefund &f : p.befunde) {
        Starter *s = f.hatVorschlag() ? findeStarter(v, f.starterId) : nullptr;
        if (!s)
            continue;
        const auto setze = [&](std::string &feld, const QString &wert) {
            if (feld.empty() && !wert.isEmpty()) {
                feld = wert.toStdString();
                geaendert.insert(s->id);
            }
        };
        setze(s->wdsfKennung, f.paarId);
        setze(s->partner.wdsfId, f.minHerr > 0 ? QString::number(f.minHerr) : QString());
        setze(s->partnerin.wdsfId, f.minDame > 0 ? QString::number(f.minDame) : QString());
    }
    return static_cast<int>(geaendert.size());
}

// --- Onlineprüfung -------------------------------------------------------------

WdsfLizenzabruf::WdsfLizenzabruf(WdsfClient *client, QObject *eltern) : QObject(eltern), m_client(client) {}

void WdsfLizenzabruf::einer(bool ok, const WdsfFehler &f, int lauf)
{
    if (lauf != m_lauf)
        return;
    // Nicht gefunden ist ein Befund, kein Abbruch.
    if (!ok && f.art != WdsfFehler::Art::NichtGefunden && f.art != WdsfFehler::Art::Abgewiesen && m_fehler.isEmpty())
        m_fehler = f.text;
    --m_offen;
    emit fortschritt(m_gesamt - m_offen, m_gesamt);
    if (m_offen == 0) {
        m_bestand.indiziere();
        emit fertig(m_fehler.isEmpty(), m_fehler);
    }
}

namespace {

// Was die Onlineprüfung einzeln abfragt.
struct Abfragen {
    QSet<int> min;
    QSet<QString> paarIds, paarMin; // Kennung, sonst „MIN+MIN“

    void nimm(int m)
    {
        if (m > 0)
            min.insert(m);
    }
    void nimm(const Starter &s)
    {
        const int a = minVon(s.partner), b = minVon(s.partnerin);
        nimm(a);
        if (s.art != StarterArt::Paar)
            return;
        nimm(b);
        if (!s.wdsfKennung.empty())
            paarIds.insert(q(s.wdsfKennung).trimmed());
        else if (a > 0 && b > 0)
            paarMin.insert(QStringLiteral("%1+%2").arg(a).arg(b));
    }
    void nimm(const Veranstaltung &v, const Turnier &t)
    {
        for (const Meldung &m : t.meldungen)
            if (const Starter *s = findeStarter(v, m.starterId); s && s->art != StarterArt::Team && m.status != Meldestatus::Abgemeldet)
                nimm(*s);
        for (int id : t.wertungsrichterIds)
            if (const Wertungsrichter *w = findeWertungsrichter(v, id))
                nimm(minVon(*w, t));
        std::vector<int> offizielle = t.rollen.musikIds;
        offizielle.push_back(t.rollen.chairmanId);
        for (int id : offizielle)
            if (const Funktionaer *o = findeFunktionaer(v, id))
                nimm(minVon(*o, t));
    }
};

} // namespace

void WdsfLizenzabruf::lade(const Veranstaltung &v, const QList<int> &turnierIds)
{
    const int lauf = ++m_lauf;
    m_bestand = {};
    m_bestand.vollstaendig = false;
    m_bestand.stand = QDateTime::currentDateTime();
    m_fehler.clear();
    Abfragen abfragen;
    const QList<int> ids = wdsfTurniereZurPruefung(v, turnierIds);
    for (const Turnier &t : v.turniere)
        if (ids.contains(t.id))
            abfragen.nimm(v, t);
    m_gesamt = m_offen = static_cast<int>(abfragen.min.size() + abfragen.paarIds.size() + abfragen.paarMin.size());
    if (m_gesamt == 0) {
        emit fertig(true, QString());
        return;
    }
    for (int m : std::as_const(abfragen.min))
        m_client->person(m, [this, lauf](const WdsfErgebnis<WdsfPerson> &e) {
            if (lauf == m_lauf && e.ok() && e.wert.min > 0)
                m_bestand.personen << e.wert;
            einer(e.ok(), e.fehler, lauf);
        });
    for (const QString &id : std::as_const(abfragen.paarIds))
        m_client->paar(id, [this, lauf](const WdsfErgebnis<WdsfPaar> &e) {
            if (lauf == m_lauf && e.ok() && !e.wert.id.isEmpty())
                m_bestand.paare << e.wert;
            einer(e.ok(), e.fehler, lauf);
        });
    for (const QString &ab : std::as_const(abfragen.paarMin)) {
        WdsfPaarFilter f;
        f.min = ab;
        const QStringList teile = ab.split(QLatin1Char('+'));
        m_client->paare(f, [this, lauf, teile](const WdsfErgebnis<QList<WdsfPaar>> &e) {
            if (lauf == m_lauf && e.ok())
                for (WdsfPaar p : e.wert) {
                    // Die Liste nennt keine MIN: Gefragt war genau nach diesem Paar.
                    if (p.minHerr <= 0) {
                        p.minHerr = teile.value(0).toInt();
                        p.minDame = teile.value(1).toInt();
                    }
                    m_bestand.paare << p;
                }
            einer(e.ok(), e.fehler, lauf);
        });
    }
}

} // namespace tz
