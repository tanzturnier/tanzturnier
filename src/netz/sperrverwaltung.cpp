#include "netz/sperrverwaltung.h"

#include "netz/aenderungsprotokoll.h"

#include <QJsonObject>

namespace tz::netz {

QString turnierSperrbereich(int turnier)
{
    return QStringLiteral("turnier:%1").arg(turnier);
}

QString sperrbereichFuerAuftrag(const QString &auftragsbereich)
{
    if (turnierAusBereich(auftragsbereich))
        return auftragsbereich;
    if (sperreVerlangt(auftragsbereich))
        return auftragsbereich.mid(5);
    return {};
}

bool sperreVerlangt(const QString &auftragsbereich)
{
    return auftragsbereich.startsWith(QLatin1String("kopf:")) && auftragsbereich.size() > 5;
}

namespace {
int turnierVon(const QString &bereich)
{
    return turnierAusBereich(bereich).value_or(0);
}
} // namespace

Sperrverwaltung::Ergebnis Sperrverwaltung::anfordern(const QString &bereich, const QString &rechner,
                                                     const QString &name)
{
    auto it = m_sperren.find(bereich);
    const qint64 jetzt = m_uhr.jetztMs();
    if (it == m_sperren.end()) {
        m_sperren.insert(bereich, Sperre{bereich, turnierVon(bereich), rechner, name, jetzt, jetzt, false});
        return {true, rechner, name};
    }
    if (it->inhaber == rechner) {
        it->letzterHerzschlagMs = jetzt;
        return {true, rechner, it->inhaberName};
    }
    return {false, it->inhaber, it->inhaberName};
}

bool Sperrverwaltung::freigeben(const QString &bereich, const QString &rechner)
{
    auto it = m_sperren.find(bereich);
    if (it == m_sperren.end() || it->inhaber != rechner)
        return false;
    m_sperren.erase(it);
    return true;
}

void Sperrverwaltung::herzschlag(const QString &rechner)
{
    const qint64 jetzt = m_uhr.jetztMs();
    for (Sperre &s : m_sperren)
        if (s.inhaber == rechner)
            s.letzterHerzschlagMs = jetzt;
}

bool Sperrverwaltung::haengend(const QString &bereich) const
{
    const auto it = m_sperren.constFind(bereich);
    return it != m_sperren.constEnd()
        && m_uhr.jetztMs() - it->letzterHerzschlagMs >= m_zeiten.sperreHaengendAbMs;
}

Sperrverwaltung::Loesung Sperrverwaltung::vonHandLoesen(const QString &bereich, bool auchAktiv)
{
    if (!m_sperren.contains(bereich))
        return Loesung::NichtGesperrt;
    if (!auchAktiv && !haengend(bereich))
        return Loesung::NichtHaengend;
    m_sperren.remove(bereich);
    return Loesung::Geloest;
}

QList<Sperre> Sperrverwaltung::verfallenLassen(qint64 fristMs, const QString &ausser)
{
    QList<Sperre> weg;
    if (fristMs <= 0)
        return weg;
    const qint64 jetzt = m_uhr.jetztMs();
    for (auto it = m_sperren.begin(); it != m_sperren.end();) {
        if (it->turnier == 0 && it->inhaber != ausser && jetzt - it->letzterHerzschlagMs >= fristMs) {
            weg.append(*it);
            it = m_sperren.erase(it);
        } else {
            ++it;
        }
    }
    return weg;
}

QList<Sperre> Sperrverwaltung::liste() const
{
    QList<Sperre> l;
    for (Sperre s : m_sperren) {
        s.haengend = haengend(s.bereich);
        l.append(s);
    }
    return l;
}

QJsonArray Sperrverwaltung::alsJson() const
{
    QJsonArray a;
    for (const Sperre &s : liste()) {
        QJsonObject o;
        o[QStringLiteral("bereich")] = s.bereich;
        if (s.turnier > 0) // ältere Programmstände lesen nur „turnier“
            o[QStringLiteral("turnier")] = s.turnier;
        o[QStringLiteral("inhaber")] = s.inhaber;
        o[QStringLiteral("inhaberName")] = s.inhaberName;
        o[QStringLiteral("haengend")] = s.haengend;
        a.append(o);
    }
    return a;
}

QList<Sperre> Sperrverwaltung::ausJson(const QJsonArray &a)
{
    QList<Sperre> l;
    for (const QJsonValue &v : a) {
        const QJsonObject o = v.toObject();
        Sperre s;
        s.bereich = o.value(QStringLiteral("bereich")).toString();
        if (s.bereich.isEmpty()) { // Altformat: nur Turnier-ID
            const int t = o.value(QStringLiteral("turnier")).toInt();
            if (t > 0)
                s.bereich = turnierSperrbereich(t);
        }
        s.turnier = turnierVon(s.bereich);
        s.inhaber = o.value(QStringLiteral("inhaber")).toString();
        s.inhaberName = o.value(QStringLiteral("inhaberName")).toString();
        s.haengend = o.value(QStringLiteral("haengend")).toBool();
        if (!s.bereich.isEmpty() && !s.inhaber.isEmpty())
            l.append(s);
    }
    return l;
}

void Sperrverwaltung::uebernehmen(const QJsonArray &a)
{
    m_sperren.clear();
    const qint64 jetzt = m_uhr.jetztMs();
    for (Sperre s : ausJson(a)) {
        s.seitMs = jetzt;
        s.letzterHerzschlagMs = jetzt;
        s.haengend = false;
        m_sperren.insert(s.bereich, s);
    }
}

} // namespace tz::netz
