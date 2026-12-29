#include "leitungszugang.h"

#include "server/digidienst.h"

#include <QDateTime>
#include <QTime>

#include <algorithm>

namespace tz {

namespace {
constexpr int kFehlversucheBisSperre = 5;
constexpr qint64 kSperreMs = 30000;
constexpr int kCodeLaenge = 8;
constexpr int kKennungLaenge = 32;
} // namespace

Leitungszugang::Leitungszugang(QObject *eltern)
    : QObject(eltern)
    , m_code(zufallsKennung(kCodeLaenge))
{
}

qint64 Leitungszugang::jetzt() const
{
    return m_uhr ? m_uhr() : QDateTime::currentMSecsSinceEpoch();
}

qint64 Leitungszugang::ablaufFuer(qint64 gekoppelt) const
{
    // Ende des Turniertags: 05:00 Uhr Ortszeit am Morgen nach dem Koppeln
    // (nach Mitternacht gekoppelt: am selben Morgen, wenn noch vor 05:00).
    const QDateTime dann = QDateTime::fromMSecsSinceEpoch(gekoppelt);
    QDateTime ende(dann.date(), QTime(5, 0));
    if (ende <= dann)
        ende = QDateTime(dann.date().addDays(1), QTime(5, 0));
    if (const QDate letzter = QDate::fromString(QString::fromStdString(m_letzterTag).left(10), Qt::ISODate); m_bisEnde && letzter.isValid())
        ende = std::max(ende, QDateTime(letzter.addDays(1), QTime(5, 0)));
    return ende.toMSecsSinceEpoch();
}

void Leitungszugang::raeumeAuf()
{
    const qint64 nun = jetzt();
    bool weg = false;
    for (auto it = m_sitzungen.begin(); it != m_sitzungen.end();) {
        if (it->ablauf <= nun) {
            it = m_sitzungen.erase(it);
            weg = true;
        } else {
            ++it;
        }
    }
    if (weg)
        emit geaendert();
}

void Leitungszugang::setzeVeranstaltung(const Veranstaltung &v)
{
    m_letzterTag = v.datumBis;
    const QString kennung = QString::fromStdString(v.kennung.empty() ? "titel:" + v.titel : v.kennung);
    if (m_hatVeranstaltung && kennung == m_veranstaltung)
        return;
    const bool wechsel = m_hatVeranstaltung;
    m_veranstaltung = kennung;
    m_hatVeranstaltung = true;
    if (wechsel) {
        m_sitzungen.clear();
        m_fehlversuche.clear();
        erneuereCode();
    }
}

void Leitungszugang::erneuereCode()
{
    m_code = zufallsKennung(kCodeLaenge);
    emit geaendert();
}

Leitungszugang::Kopplung Leitungszugang::koppeln(const QString &code, const QString &geraet, const QHostAddress &von)
{
    Kopplung k;
    const qint64 nun = jetzt();
    const QString adresse = von.toString();
    auto &versuche = m_fehlversuche[adresse];
    if (versuche.second > nun) {
        k.ergebnis = Ergebnis::Gesperrt;
        k.sekunden = static_cast<int>((versuche.second - nun + 999) / 1000);
        return k;
    }
    const QString eingabe = code.trimmed().toUpper().remove(QLatin1Char(' ')).remove(QLatin1Char('-'));
    if (eingabe.isEmpty() || eingabe.size() > 64) {
        k.ergebnis = Ergebnis::Ungueltig;
        return k;
    }
    if (m_code.isEmpty() || eingabe != m_code) {
        if (++versuche.first >= kFehlversucheBisSperre)
            versuche = {0, nun + kSperreMs};
        k.ergebnis = Ergebnis::CodeFalsch;
        return k;
    }
    versuche = {0, 0};
    raeumeAuf();
    Sitzung s;
    s.nummer = QString::number(m_naechsteNummer++);
    s.geraet = geraet.trimmed().left(48);
    s.adresse = adresse;
    s.gekoppelt = s.letzterKontakt = nun;
    s.ablauf = ablaufFuer(nun);
    k.sitzung = zufallsKennung(kKennungLaenge);
    m_sitzungen.insert(k.sitzung, s);
    k.ergebnis = Ergebnis::Ok;
    emit geaendert();
    return k;
}

QString Leitungszugang::bezeichnung(const QString &sitzung) const
{
    const auto it = m_sitzungen.constFind(sitzung);
    return it == m_sitzungen.cend() ? QString() : QStringLiteral("Nr. %1, %2").arg(it->nummer, it->geraet.simplified());
}

bool Leitungszugang::pruefe(const QString &sitzung)
{
    if (sitzung.isEmpty())
        return false;
    const auto it = m_sitzungen.find(sitzung);
    if (it == m_sitzungen.end())
        return false;
    const qint64 nun = jetzt();
    if (it->ablauf <= nun) {
        m_sitzungen.erase(it);
        emit geaendert();
        return false;
    }
    it->letzterKontakt = nun;
    return true;
}

void Leitungszugang::abmelden(const QString &sitzung)
{
    if (m_sitzungen.remove(sitzung))
        emit geaendert();
}

QList<Leitungszugang::Sitzung> Leitungszugang::sitzungen() const
{
    QList<Sitzung> liste;
    const qint64 nun = jetzt();
    for (const Sitzung &s : m_sitzungen)
        if (s.ablauf > nun)
            liste.append(s);
    // Nach Kopplungszeit, bei gleicher Zeit nach laufender Nummer (QHash hat keine feste Reihenfolge).
    std::sort(liste.begin(), liste.end(), [](const Sitzung &a, const Sitzung &b) {
        return a.gekoppelt != b.gekoppelt ? a.gekoppelt < b.gekoppelt : a.nummer.toInt() < b.nummer.toInt();
    });
    return liste;
}

bool Leitungszugang::widerrufe(const QString &nummer)
{
    for (auto it = m_sitzungen.begin(); it != m_sitzungen.end(); ++it)
        if (it->nummer == nummer) {
            m_sitzungen.erase(it);
            emit geaendert();
            return true;
        }
    return false;
}

void Leitungszugang::widerrufeAlle()
{
    m_sitzungen.clear();
    emit geaendert();
}

} // namespace tz
