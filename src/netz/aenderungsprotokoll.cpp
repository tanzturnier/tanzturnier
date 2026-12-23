#include "netz/aenderungsprotokoll.h"

#include <QJsonArray>
#include <QSet>

#include <algorithm>

namespace tz::netz {

namespace {
QString zahl(quint64 v) { return QString::number(v); }
quint64 zahlAus(const QJsonValue &v, bool *ok) { return v.toString().toULongLong(ok); }
} // namespace

QString anordnungText(Anordnung a)
{
    switch (a) {
    case Anordnung::Angenommen: return QStringLiteral("angenommen");
    case Anordnung::Doppelt: return QStringLiteral("bereits angenommen");
    case Anordnung::VersionVeraltet: return QStringLiteral("inzwischen von anderer Stelle geändert");
    case Anordnung::Gesperrt: return QStringLiteral("Turnier ist an einem anderen Rechner geöffnet");
    case Anordnung::NimmtNichtAn: return QStringLiteral("Hauptrechner nimmt keine Änderungen an");
    case Anordnung::Ungueltig: return QStringLiteral("ungültiger Auftrag");
    }
    return {};
}

QJsonObject Auftrag::alsJson() const
{
    QJsonObject o;
    o[QStringLiteral("urheber")] = urheber;
    o[QStringLiteral("urheberName")] = urheberName;
    o[QStringLiteral("auftragNr")] = zahl(auftragNr);
    o[QStringLiteral("bereich")] = bereich;
    o[QStringLiteral("erwartet")] = QString::number(erwarteterBereichsstand);
    o[QStringLiteral("nutzlast")] = QString::fromLatin1(nutzlast.toBase64());
    return o;
}

std::optional<Auftrag> Auftrag::ausJson(const QJsonObject &o)
{
    Auftrag a;
    bool ok1 = false, ok2 = false;
    a.urheber = o.value(QStringLiteral("urheber")).toString();
    a.urheberName = o.value(QStringLiteral("urheberName")).toString();
    a.auftragNr = zahlAus(o.value(QStringLiteral("auftragNr")), &ok1);
    a.bereich = o.value(QStringLiteral("bereich")).toString();
    a.erwarteterBereichsstand = o.value(QStringLiteral("erwartet")).toString().toLongLong(&ok2);
    a.nutzlast = QByteArray::fromBase64(o.value(QStringLiteral("nutzlast")).toString().toLatin1());
    if (!ok1 || !ok2 || a.urheber.isEmpty() || a.auftragNr == 0 || a.bereich.isEmpty())
        return std::nullopt;
    return a;
}

QJsonObject Aenderung::alsJson() const
{
    QJsonObject o;
    o[QStringLiteral("nummer")] = zahl(nummer);
    o[QStringLiteral("amtszeit")] = zahl(amtszeit);
    o[QStringLiteral("ordner")] = ordner;
    o[QStringLiteral("urheber")] = urheber;
    o[QStringLiteral("urheberName")] = urheberName;
    o[QStringLiteral("auftragNr")] = zahl(auftragNr);
    o[QStringLiteral("bereich")] = bereich;
    o[QStringLiteral("zeit")] = QString::number(zeitMs);
    o[QStringLiteral("nutzlast")] = QString::fromLatin1(nutzlast.toBase64());
    return o;
}

std::optional<Aenderung> Aenderung::ausJson(const QJsonObject &o)
{
    Aenderung a;
    bool ok1 = false, ok2 = false, ok3 = false;
    a.nummer = zahlAus(o.value(QStringLiteral("nummer")), &ok1);
    a.amtszeit = zahlAus(o.value(QStringLiteral("amtszeit")), &ok2);
    a.auftragNr = zahlAus(o.value(QStringLiteral("auftragNr")), &ok3);
    a.ordner = o.value(QStringLiteral("ordner")).toString();
    a.urheber = o.value(QStringLiteral("urheber")).toString();
    a.urheberName = o.value(QStringLiteral("urheberName")).toString();
    a.bereich = o.value(QStringLiteral("bereich")).toString();
    a.zeitMs = o.value(QStringLiteral("zeit")).toString().toLongLong();
    a.nutzlast = QByteArray::fromBase64(o.value(QStringLiteral("nutzlast")).toString().toLatin1());
    if (!ok1 || !ok2 || !ok3 || a.nummer == 0 || a.amtszeit == 0)
        return std::nullopt;
    return a;
}

QJsonObject Abzug::alsJson() const
{
    QJsonObject o;
    o[QStringLiteral("veranstaltung")] = veranstaltung;
    o[QStringLiteral("basisNummer")] = zahl(basis.nummer);
    o[QStringLiteral("basisAmtszeit")] = zahl(basis.amtszeit);
    o[QStringLiteral("basisOrdner")] = basis.ordner;
    o[QStringLiteral("basis")] = QString::fromLatin1(basisNutzlast.toBase64());
    QJsonObject bb, ba;
    for (auto it = basisBereiche.constBegin(); it != basisBereiche.constEnd(); ++it)
        bb.insert(it.key(), zahl(it.value()));
    for (auto it = basisAuftraege.constBegin(); it != basisAuftraege.constEnd(); ++it)
        ba.insert(it.key(), zahl(it.value()));
    o[QStringLiteral("basisBereiche")] = bb;
    o[QStringLiteral("basisAuftraege")] = ba;
    QJsonArray l;
    for (const Aenderung &a : aenderungen)
        l.append(a.alsJson());
    o[QStringLiteral("aenderungen")] = l;
    return o;
}

std::optional<Abzug> Abzug::ausJson(const QJsonObject &o)
{
    Abzug z;
    bool ok1 = false, ok2 = false;
    z.veranstaltung = o.value(QStringLiteral("veranstaltung")).toString();
    z.basis.nummer = zahlAus(o.value(QStringLiteral("basisNummer")), &ok1);
    z.basis.amtszeit = zahlAus(o.value(QStringLiteral("basisAmtszeit")), &ok2);
    z.basis.ordner = o.value(QStringLiteral("basisOrdner")).toString();
    z.basisNutzlast = QByteArray::fromBase64(o.value(QStringLiteral("basis")).toString().toLatin1());
    if (!ok1 || !ok2 || z.veranstaltung.isEmpty())
        return std::nullopt;
    // Additiv (Stufe 2b): fehlt bei älteren Gegenstellen.
    const QJsonObject bb = o.value(QStringLiteral("basisBereiche")).toObject();
    for (auto it = bb.constBegin(); it != bb.constEnd(); ++it)
        z.basisBereiche.insert(it.key(), it.value().toString().toULongLong());
    const QJsonObject ba = o.value(QStringLiteral("basisAuftraege")).toObject();
    for (auto it = ba.constBegin(); it != ba.constEnd(); ++it)
        z.basisAuftraege.insert(it.key(), it.value().toString().toULongLong());
    quint64 erwartet = z.basis.nummer + 1;
    for (const QJsonValue &v : o.value(QStringLiteral("aenderungen")).toArray()) {
        auto a = Aenderung::ausJson(v.toObject());
        if (!a || a->nummer != erwartet++)
            return std::nullopt; // Abzug muss lückenlos sein
        z.aenderungen.append(*a);
    }
    return z;
}

Aenderungsprotokoll::Aenderungsprotokoll(QString veranstaltung)
    : m_veranstaltung(std::move(veranstaltung))
{
}

QString Aenderungsprotokoll::identitaet(const QString &urheber, quint64 nr)
{
    return urheber + QLatin1Char('|') + QString::number(nr);
}

Position Aenderungsprotokoll::position() const
{
    if (m_aenderungen.isEmpty())
        return m_basis;
    const Aenderung &l = m_aenderungen.last();
    return {l.nummer, l.amtszeit, l.ordner};
}

quint64 Aenderungsprotokoll::hoechsterAuftrag(const QString &urheber) const
{
    return m_hoechsterAuftrag.value(urheber);
}

std::optional<quint64> Aenderungsprotokoll::nummerVon(const QString &urheber, quint64 auftragNr) const
{
    const auto it = m_nachIdentitaet.constFind(identitaet(urheber, auftragNr));
    if (it == m_nachIdentitaet.constEnd())
        return std::nullopt;
    return it.value();
}

void Aenderungsprotokoll::indizieren(const Aenderung &a)
{
    m_bereichsstand[a.bereich] = a.nummer;
    m_nachIdentitaet.insert(identitaet(a.urheber, a.auftragNr), a.nummer);
    quint64 &h = m_hoechsterAuftrag[a.urheber];
    h = std::max(h, a.auftragNr);
}

void Aenderungsprotokoll::neuIndizieren()
{
    m_bereichsstand = m_basisBereiche;
    m_nachIdentitaet.clear();
    m_hoechsterAuftrag = m_basisAuftraege;
    for (const Aenderung &a : std::as_const(m_aenderungen))
        indizieren(a);
}

AnordnungsErgebnis Aenderungsprotokoll::anordnen(const Auftrag &a, quint64 amtszeit, qint64 zeitMs,
                                                 const QString &ordner)
{
    if (a.urheber.isEmpty() || a.auftragNr == 0 || a.bereich.isEmpty() || amtszeit == 0)
        return {Anordnung::Ungueltig, 0, anordnungText(Anordnung::Ungueltig)};
    const auto alt = m_nachIdentitaet.constFind(identitaet(a.urheber, a.auftragNr));
    if (alt != m_nachIdentitaet.constEnd())
        return {Anordnung::Doppelt, alt.value(), anordnungText(Anordnung::Doppelt)};
    // Verdichtet: Einzelzuordnung weg, aber die höchste Nummer des Urhebers
    // in der Basis ist bekannt. Aufträge eines Urhebers kommen der Reihe nach.
    if (a.auftragNr <= m_basisAuftraege.value(a.urheber))
        return {Anordnung::Doppelt, m_basis.nummer, anordnungText(Anordnung::Doppelt)};
    if (a.erwarteterBereichsstand >= 0
        && static_cast<quint64>(a.erwarteterBereichsstand) != bereichsstand(a.bereich))
        return {Anordnung::VersionVeraltet, 0, anordnungText(Anordnung::VersionVeraltet)};
    Aenderung n;
    n.nummer = position().nummer + 1;
    n.amtszeit = amtszeit;
    n.ordner = ordner;
    n.urheber = a.urheber;
    n.urheberName = a.urheberName;
    n.auftragNr = a.auftragNr;
    n.bereich = a.bereich;
    n.zeitMs = zeitMs;
    n.nutzlast = a.nutzlast;
    m_aenderungen.append(n);
    indizieren(n);
    return {Anordnung::Angenommen, n.nummer, {}};
}

Aenderungsprotokoll::Uebernahme Aenderungsprotokoll::uebernehmen(const Aenderung &a)
{
    const Position p = position();
    if (a.nummer == p.nummer + 1) {
        m_aenderungen.append(a);
        indizieren(a);
        return Uebernahme::Uebernommen;
    }
    if (a.nummer > p.nummer + 1)
        return Uebernahme::Luecke;
    // Nummer schon vorhanden: gleicher Verlauf?
    return passt({a.nummer, a.amtszeit, a.ordner}) ? Uebernahme::SchonVorhanden : Uebernahme::Abweichung;
}

bool Aenderungsprotokoll::passt(const Position &p) const
{
    if (p.nummer == m_basis.nummer)
        return p.amtszeit == m_basis.amtszeit && p.ordner == m_basis.ordner;
    if (p.nummer < m_basis.nummer)
        return false; // verdichtet: nicht mehr prüfbar -> Abzug
    const qsizetype i = static_cast<qsizetype>(p.nummer - m_basis.nummer) - 1;
    if (i >= m_aenderungen.size())
        return false; // Gegenüber ist weiter als wir
    const Aenderung &a = m_aenderungen.at(i);
    return a.amtszeit == p.amtszeit && a.ordner == p.ordner;
}

QList<Aenderung> Aenderungsprotokoll::ab(quint64 ab) const
{
    QList<Aenderung> l;
    for (const Aenderung &a : m_aenderungen)
        if (a.nummer > ab)
            l.append(a);
    return l;
}

Abzug Aenderungsprotokoll::abzug() const
{
    return {m_veranstaltung, m_basis, m_basisNutzlast, m_basisBereiche, m_basisAuftraege, m_aenderungen};
}

QList<Aenderung> Aenderungsprotokoll::uebernehmeAbzug(const Abzug &abzug)
{
    if (abzug.veranstaltung != m_veranstaltung)
        return {};
    QSet<QString> imAbzug;
    for (const Aenderung &a : abzug.aenderungen)
        imAbzug.insert(identitaet(a.urheber, a.auftragNr));
    QList<Aenderung> verwaist;
    for (const Aenderung &a : std::as_const(m_aenderungen))
        if (!imAbzug.contains(identitaet(a.urheber, a.auftragNr)) && a.nummer > abzug.basis.nummer)
            verwaist.append(a);
    m_basis = abzug.basis;
    m_basisNutzlast = abzug.basisNutzlast;
    m_basisBereiche = abzug.basisBereiche;
    m_basisAuftraege = abzug.basisAuftraege;
    m_aenderungen = abzug.aenderungen;
    neuIndizieren();
    return verwaist;
}

void Aenderungsprotokoll::setzeBasis(const Position &basis, const QByteArray &nutzlast)
{
    QList<Aenderung> rest;
    for (const Aenderung &a : std::as_const(m_aenderungen)) {
        if (a.nummer > basis.nummer) {
            rest.append(a);
            continue;
        }
        // Stufe 2b: Indizes der verdichteten Änderung in die Basis übernehmen.
        m_basisBereiche[a.bereich] = a.nummer;
        quint64 &h = m_basisAuftraege[a.urheber];
        h = std::max(h, a.auftragNr);
    }
    m_basis = basis;
    m_basisNutzlast = nutzlast;
    m_aenderungen = rest;
    neuIndizieren();
}

std::optional<int> turnierAusBereich(const QString &bereich)
{
    if (!bereich.startsWith(QLatin1String("turnier:")))
        return std::nullopt;
    bool ok = false;
    const int id = bereich.mid(8).section(QLatin1Char('/'), 0, 0).toInt(&ok);
    if (!ok)
        return std::nullopt;
    return id;
}

} // namespace tz::netz
