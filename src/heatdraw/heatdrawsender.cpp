#include "heatdrawsender.h"

#include "heatdrawtoken.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>

#include <algorithm>

namespace tz {

namespace {

constexpr qsizetype kHoechstens = 2'097'152; // Grenze der Schnittstelle je Dokument
constexpr qint64 kMaxAntwort = 4 * kHoechstens;
using Art = HeatdrawDokument::Art;

// „/competitions/t7/rounds/r1“ -> „/competitions/t7“ -> "" (Veranstaltung)
QString eltern(const QString &pfad)
{
    const bool tief = pfad.startsWith(QLatin1String("/competitions/")) && pfad.count(u'/') > 2;
    return tief ? pfad.section(u'/', 0, 2) : QString();
}

bool sichereAdresse(const QUrl &u)
{
    return u.scheme() == QLatin1String("https") || (u.scheme() == QLatin1String("http") && QHostAddress(u.host()).isLoopback());
}

QString name(const HeatdrawDokument &d)
{
    switch (d.art) {
    case Art::Veranstaltung: return HeatdrawSender::tr("Veranstaltung");
    case Art::Zeitplan: return HeatdrawSender::tr("Zeitplan");
    case Art::Ergebnis: return HeatdrawSender::tr("%1, Endergebnis").arg(d.titel);
    case Art::Turnier:
    case Art::Runde: break;
    }
    return d.titel;
}

QString netzfehler(int fehler)
{
    if (fehler == QNetworkReply::OperationCanceledError || fehler == QNetworkReply::TimeoutError)
        return HeatdrawSender::tr("HeatDraw antwortet nicht.");
    if (fehler == QNetworkReply::SslHandshakeFailedError)
        return HeatdrawSender::tr("Das Zertifikat von HeatDraw ist nicht gültig. Es wurde nichts gesendet.");
    return HeatdrawSender::tr("HeatDraw ist nicht erreichbar.");
}

QString zugangsfehler(const QString &code)
{
    return code == QLatin1String("client_suspended") ? HeatdrawSender::tr("HeatDraw hat den Zugang dieses Programms gesperrt.")
                                                      : HeatdrawSender::tr("HeatDraw nimmt den Zugang dieses Programms nicht an. Vielleicht hilft eine neuere Programmversion.");
}

bool vorlaeufig(int s) { return s == 0 || s == 408 || s >= 500; }

} // namespace

HeatdrawZugang heatdrawZugang()
{
    // Tests und Selbsttest eines Baus mit Token dürfen den echten Dienst nie erreichen.
    const bool erlaubt = qEnvironmentVariableIntValue("TANZTURNIER_KEIN_NETZ") == 0;
    return {QUrl(QStringLiteral("https://heatdraw.app")), erlaubt ? eingebautesHeatdrawToken() : QString()};
}

HeatdrawSender::HeatdrawSender(const HeatdrawZugang &zugang, QObject *eltern) : QObject(eltern), m_zugang(zugang)
{
    m_netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy); // trüge das Token an einen fremden Server
    m_warten.setSingleShot(true);
    m_zeitplan.setSingleShot(true);
    connect(&m_warten, &QTimer::timeout, this, &HeatdrawSender::weiter);
    connect(&m_zeitplan, &QTimer::timeout, this, &HeatdrawSender::weiter);
}

HeatdrawSender::~HeatdrawSender()
{
    for (QPointer<QNetworkReply> *p : {&m_laufend, &m_pruefung, &m_ruecknahme})
        if (QNetworkReply *r = *p) {
            r->disconnect(this);
            r->abort();
        }
}

void HeatdrawSender::setzeZugang(const HeatdrawZugang &z)
{
    halteAn();
    m_zugang = z;
}

void HeatdrawSender::melde(Stand s, const QString &text)
{
    if (s == m_stand && text == m_text)
        return;
    m_stand = s;
    m_text = text;
    emit standGeaendert();
}

void HeatdrawSender::merkeFehler(const QString &text)
{
    m_fehler = text;
    m_fehlerUm = QDateTime::currentDateTime();
}

void HeatdrawSender::halteAn()
{
    m_an = m_gesperrt = m_sollDa = false;
    if (QNetworkReply *r = m_laufend) {
        m_laufend = nullptr; // die Antwort gehört zu etwas anderem
        r->abort();
    }
    m_warten.stop();
    m_zeitplan.stop();
    m_zeitplanZuletzt.invalidate();
    m_soll = {};
    m_bestaetigt.clear();
    m_abgelehnt.clear();
    m_gruende.clear();
    m_uebergang.clear();
    m_gehoben.clear();
    m_nachgemeldet.clear();
    m_versuche = 0;
    m_versionen = HeatdrawStand();
    m_fehler.clear();
    m_fehlerUm = {};
    melde(Stand::Aus, {});
}

void HeatdrawSender::starte(const HeatdrawStand &stand)
{
    halteAn();
    m_versionen = stand;
    m_an = true;
    if (!moeglich())
        sperre(tr("Diese Programmversion hat keinen Zugang zu HeatDraw. Es wird nichts gesendet."));
    else if (!sichereAdresse(m_zugang.adresse))
        sperre(tr("HeatDraw ist nicht erreichbar."));
    else
        melde(Stand::Wartet, tr("Noch nichts gesendet."));
}

void HeatdrawSender::setzeSoll(const HeatdrawSatz &soll)
{
    if (!m_an)
        return;
    m_soll = soll;
    m_sollDa = soll.hindernis == HeatdrawHindernis::Keins;
    if (m_gesperrt)
        return;
    if (soll.hindernis != HeatdrawHindernis::Keins) {
        const QString grund = soll.hindernis == HeatdrawHindernis::OhneDatum
                                  ? tr("Für HeatDraw fehlt das Datum der Veranstaltung.")
                                  : tr("Für HeatDraw fehlt die Zeitzone. Bitte in den Einstellungen des Rechners eine Stadt als Zeitzone wählen.");
        merkeFehler(grund);
        melde(Stand::Fehler, grund);
        return;
    }
    weiter();
}

QString HeatdrawSender::dokumentPfad(const QString &pfad) const { return QStringLiteral("/events/") + m_versionen.eventId() + pfad; }

QNetworkRequest HeatdrawSender::anfrage(const QString &pfad) const
{
    QUrl u = m_zugang.adresse;
    u.setPath(QStringLiteral("/v1") + pfad);
    QNetworkRequest r(u);
    const QString version = QCoreApplication::applicationVersion();
    r.setRawHeader("Authorization", "Bearer " + m_zugang.token.toUtf8());
    r.setRawHeader("Accept", "application/json");
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Tanzturnier/") + (version.isEmpty() ? QStringLiteral("0") : version));
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    r.setTransferTimeout(m_abstaende.frist);
    return r;
}

HeatdrawSender::Antwort HeatdrawSender::lies(QNetworkReply *r)
{
    Antwort a;
    a.status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    a.netzfehler = r->error();
    a.inhalt = QJsonDocument::fromJson(r->read(kMaxAntwort)).object();
    a.code = a.inhalt["code"].toString().left(60);
    a.stelle = a.inhalt["details"][0]["path"].toString().left(80);
    a.aktuelle = a.inhalt["currentVersion"].toInteger();
    a.retryAfter = r->rawHeader("Retry-After").toInt();
    return a;
}

// Weggefallenes zuerst: Was noch darauf zeigt, hält sonst Starter und Flächen fest. Turniere nach ihren Runden.
std::optional<HeatdrawSender::Auftrag> HeatdrawSender::rueckzug() const
{
    QSet<QString> soll;
    for (const HeatdrawDokument &d : m_soll.dokumente)
        soll.insert(d.pfad);
    QString weg;
    for (const QString &p : m_versionen.veroeffentlicht())
        if (!soll.contains(p) && !m_abgelehnt.contains(p) && p.count(u'/') > weg.count(u'/'))
            weg = p;
    if (weg.isEmpty())
        return std::nullopt;
    Auftrag a;
    a.art = Auftrag::Art::Zurueckziehen;
    a.dokument.pfad = weg;
    a.dokument.art = weg == QLatin1String("/schedule") ? Art::Zeitplan : Art::Turnier;
    a.dokument.titel = tr("Zurückgezogenes Turnier oder Ergebnis");
    return a;
}

std::optional<HeatdrawSender::Auftrag> HeatdrawSender::naechster()
{
    for (const HeatdrawDokument &d : m_soll.dokumente) {
        if (d.art != Art::Veranstaltung) {
            if (!m_bestaetigt.contains({})) // ohne Veranstaltung nimmt der Server nichts an
                return std::nullopt;
            if (auto a = rueckzug())
                return a;
            if (!m_bestaetigt.contains(eltern(d.pfad)))
                continue;
        }
        const auto u = m_uebergang.constFind(d.pfad);
        const bool zwischen = u != m_uebergang.constEnd() && u->soll == d.pruefsumme;
        const HeatdrawDokument &fassung = zwischen ? u->zwischen : d;
        if (m_bestaetigt.value(d.pfad) == fassung.pruefsumme || m_abgelehnt.value(d.pfad) == fassung.pruefsumme)
            continue;
        if (d.art == Art::Zeitplan && m_zeitplanZuletzt.isValid() && m_zeitplanZuletzt.elapsed() < m_abstaende.zeitplan) {
            m_zeitplan.start(static_cast<int>(m_abstaende.zeitplan - m_zeitplanZuletzt.elapsed()) + 1);
            continue;
        }
        return Auftrag{Auftrag::Art::Senden, fassung, zwischen};
    }
    if (auto a = rueckzug())
        return a;
    return nachUebergang();
}

// Alles andere steht: Jetzt dürfen die Starter und Flächen verschwinden, die vorhin noch gebraucht wurden.
std::optional<HeatdrawSender::Auftrag> HeatdrawSender::nachUebergang()
{
    for (const HeatdrawDokument &d : m_soll.dokumente)
        if (const auto u = m_uebergang.find(d.pfad); u != m_uebergang.end() && u->soll == d.pruefsumme && !u->versucht) {
            u->versucht = true;
            return Auftrag{Auftrag::Art::Senden, d, false};
        }
    return std::nullopt;
}

void HeatdrawSender::weiter()
{
    if (!m_an || m_gesperrt || !m_sollDa || m_laufend || m_warten.isActive())
        return;
    while (const auto a = naechster()) {
        if (a->art == Auftrag::Art::Senden && QJsonDocument(a->dokument.inhalt).toJson(QJsonDocument::Compact).size() > kHoechstens - 64) {
            lehneAb(*a, tr("Das Dokument ist zu groß."));
            continue;
        }
        sende(*a);
        return;
    }
    allesDa();
}

void HeatdrawSender::sende(const Auftrag &a)
{
    QNetworkRequest r = anfrage(dokumentPfad(a.dokument.pfad));
    QNetworkReply *antwort = nullptr;
    if (a.art == Auftrag::Art::Senden) {
        QJsonObject o = a.dokument.inhalt;
        o["version"] = m_versionen.fuehreFort(a.dokument.pfad, a.dokument.pruefsumme);
        if (m_sichere)
            m_sichere(m_versionen);
        if (a.dokument.art == Art::Zeitplan)
            m_zeitplanZuletzt.start();
        r.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        antwort = m_netz.put(r, QJsonDocument(o).toJson(QJsonDocument::Compact));
    } else {
        antwort = a.art == Auftrag::Art::Nachsehen ? m_netz.get(r) : m_netz.deleteResource(r);
    }
    m_laufend = antwort;
    if (m_stand != Stand::Fehler) // ein Fehler bleibt sichtbar, bis wieder alles da ist
        melde(Stand::Uebertraegt, tr("Der Stand wird gesendet."));
    connect(antwort, &QNetworkReply::finished, this, [this, antwort, a] {
        antwort->deleteLater();
        if (antwort != m_laufend)
            return;
        m_laufend = nullptr;
        fertig(a, lies(antwort));
    });
}

// Antworten, nach denen es mit dieser Veranstaltung so nicht weitergeht.
bool HeatdrawSender::beendet(const Antwort &r)
{
    if (r.status == 401 || r.code == QLatin1String("client_suspended")) {
        sperre(zugangsfehler(r.code));
    } else if (r.code == QLatin1String("event_owned_by_other_client")) {
        sperre(tr("Die Kennung dieser Veranstaltung ist bei HeatDraw schon anderweitig vergeben."));
        emit fremdeKennung();
    } else if (r.code == QLatin1String("test_flag_immutable")) {
        sperre(tr("Die Veranstaltung steht bei HeatDraw noch mit dem anderen Testkennzeichen."));
        emit kennzeichenFest();
    } else if (r.code == QLatin1String("event_expired")) {
        sperre(tr("Die Veranstaltung ist bei HeatDraw abgelaufen. Es wird nichts mehr gesendet."));
    } else {
        return false;
    }
    return true;
}

// Der Server kennt einen Starter, eine Fläche oder einen Offiziellen nicht, obwohl sie übergeordnet gemeldet sind. So ist
// es, wenn er ein Feld beim Senden noch überging und es inzwischen auswertet: einmal das Übergeordnete noch einmal.
bool HeatdrawSender::meldeErneut(const Auftrag &a, const Antwort &r)
{
    const QString &pfad = a.dokument.pfad;
    if (r.code != QLatin1String("unknown_reference") || pfad.isEmpty() || m_nachgemeldet.value(pfad) == a.dokument.pruefsumme)
        return false;
    m_nachgemeldet[pfad] = a.dokument.pruefsumme;
    m_bestaetigt.remove(eltern(pfad));
    m_bestaetigt.remove({});
    weiter();
    return true;
}

void HeatdrawSender::fertig(const Auftrag &a, const Antwort &r)
{
    if (beendet(r))
        return;
    if (r.status == 429)
        return warte(std::clamp(r.retryAfter, 1, 3600) * m_abstaende.sekunde, tr("HeatDraw bittet um eine Pause."));
    if (vorlaeufig(r.status))
        return warte(-1, r.status == 0 ? netzfehler(r.netzfehler) : tr("HeatDraw hat gerade eine Störung (Fehler %1).").arg(r.status));
    if (r.status >= 200 && r.status < 300 && a.art != Auftrag::Art::Nachsehen)
        return bestaetigt(a);
    if (r.status == 200)
        return fuehreZusammen(a, r.inhalt);
    if (r.code == QLatin1String("document_not_found") && a.art == Auftrag::Art::Zurueckziehen)
        return bestaetigt(a); // dort war es nie
    if (r.status == 404 && (r.code == QLatin1String("event_not_found") || r.code == QLatin1String("competition_not_found"))) {
        if (a.art == Auftrag::Art::Zurueckziehen)
            return bestaetigt(a);
        m_bestaetigt.clear(); // der Server hat Übergeordnetes nicht mehr: von vorn
        return warte(-1, tr("HeatDraw kennt die Veranstaltung nicht mehr, sie wird neu gesendet."));
    }
    if (r.status == 409 && r.code == QLatin1String("reference_in_use"))
        return nochGebraucht(a);
    if (r.status == 409)
        return versionsstreit(a, r);
    if (meldeErneut(a, r))
        return;
    lehneAb(a, tr("Meldung: %1").arg((r.code.isEmpty() ? QString::number(r.status) : r.code) + (r.stelle.isEmpty() ? QString() : u' ' + r.stelle)));
    weiter();
}

void HeatdrawSender::bestaetigt(const Auftrag &a)
{
    const QString &pfad = a.dokument.pfad;
    m_versionen.setzeZuletzt(QDateTime::currentDateTime());
    if (a.art == Auftrag::Art::Zurueckziehen) {
        m_versionen.zurueckgezogen(pfad);
        m_bestaetigt.remove(pfad);
    } else {
        m_bestaetigt[pfad] = a.dokument.pruefsumme;
        m_abgelehnt.remove(pfad);
        m_gruende.remove(pfad);
        if (!a.uebergang)
            m_uebergang.remove(pfad);
        // Mit neuen Startern oder Flächen kann gelten, was eben noch abgelehnt wurde.
        if (a.dokument.art == Art::Veranstaltung || a.dokument.art == Art::Turnier)
            m_abgelehnt.removeIf([&](auto it) { return it.key().startsWith(pfad + u'/'); });
    }
    if (m_sichere)
        m_sichere(m_versionen);
    emit standGeaendert();
    weiter();
}

void HeatdrawSender::versionsstreit(const Auftrag &a, const Antwort &r)
{
    const QString &pfad = a.dokument.pfad;
    m_versionen.hebeUeber(pfad, r.aktuelle);
    if (m_gehoben.contains(pfad)) // sendet noch jemand für diese Veranstaltung?
        return warte(-1, tr("HeatDraw hat schon einen neueren Stand, das Programm versucht es weiter."));
    m_gehoben.insert(pfad);
    weiter();
}

// Ein Starter, eine Fläche oder ein Offizieller fällt weg, steht dort aber noch in einer Runde. Erst nachsehen, was dort steht, dann
// eine Fassung mit beidem senden, danach die Runden und zum Schluss die eigentliche.
void HeatdrawSender::nochGebraucht(const Auftrag &a)
{
    if (const auto u = m_uebergang.constFind(a.dokument.pfad); u != m_uebergang.constEnd() && u->versucht && u->soll == a.dokument.pruefsumme)
        return weiter(); // dort bleibt die Zwischenfassung bis zur nächsten Änderung
    Auftrag n = a;
    n.art = Auftrag::Art::Nachsehen;
    sende(n);
}

void HeatdrawSender::fuehreZusammen(const Auftrag &a, const QJsonObject &gespeichert)
{
    const bool v = a.dokument.art == Art::Veranstaltung;
    Uebergang u{a.dokument.pruefsumme, a.dokument, false};
    const auto ergaenze = [&](const QString &liste, const QString &id) {
        QJsonArray alle = a.dokument.inhalt[liste].toArray();
        QSet<QString> da;
        for (const auto &x : std::as_const(alle))
            da.insert(x[id].toString());
        for (const auto &x : gespeichert[liste].toArray())
            if (!da.contains(x[id].toString()))
                alle.append(x);
        if (!alle.isEmpty())
            u.zwischen.inhalt[liste] = alle;
    };
    if (v) {
        ergaenze(QStringLiteral("floors"), QStringLiteral("floorId"));
        ergaenze(QStringLiteral("officials"), QStringLiteral("officialId"));
    } else {
        ergaenze(QStringLiteral("entries"), QStringLiteral("entryId"));
    }
    u.zwischen.pruefsumme = heatdrawPruefsumme(u.zwischen.inhalt);
    if (u.zwischen.pruefsumme == u.soll) { // es fehlt gar nichts: kein Ausweg
        lehneAb(a, tr("Meldung: %1").arg(QStringLiteral("reference_in_use")));
        return weiter();
    }
    m_uebergang[a.dokument.pfad] = u;
    weiter();
}

void HeatdrawSender::lehneAb(const Auftrag &a, const QString &grund)
{
    const QString text = tr("HeatDraw hat „%1“ nicht angenommen. %2").arg(name(a.dokument), grund);
    m_abgelehnt[a.dokument.pfad] = a.dokument.pruefsumme;
    m_gruende[a.dokument.pfad] = text;
    merkeFehler(text);
    melde(Stand::Fehler, text);
}

void HeatdrawSender::warte(int ms, const QString &text)
{
    if (ms < 0) { // wachsender Abstand mit Zufall, damit nach einer Störung nicht alle zugleich kommen
        const int grund = static_cast<int>(std::min<qint64>(m_abstaende.hoechstens, qint64(m_abstaende.wiederholen) << std::min(m_versuche, 20)));
        ms = grund + QRandomGenerator::global()->bounded(grund / 4 + 1);
        ++m_versuche;
    }
    m_warten.start(ms);
    const QString satz = text + u' ' + tr("Es wird weiter versucht.");
    merkeFehler(satz);
    melde(Stand::Fehler, satz);
}

void HeatdrawSender::sperre(const QString &text)
{
    m_gesperrt = true;
    m_warten.stop();
    m_zeitplan.stop();
    merkeFehler(text);
    melde(Stand::Fehler, text);
}

void HeatdrawSender::allesDa()
{
    m_versuche = 0;
    m_gehoben.clear();
    m_nachgemeldet.clear();
    for (const HeatdrawDokument &d : m_soll.dokumente)
        if (m_abgelehnt.value(d.pfad) == d.pruefsumme)
            return melde(Stand::Fehler, m_gruende.value(d.pfad));
    melde(Stand::Aktuell, tr("HeatDraw ist auf dem aktuellen Stand."));
}

void HeatdrawSender::zieheVeranstaltungZurueck(const QString &eventId)
{
    if (!moeglich() || !sichereAdresse(m_zugang.adresse) || m_ruecknahme)
        return;
    QNetworkReply *r = m_netz.deleteResource(anfrage(QStringLiteral("/events/") + eventId));
    m_ruecknahme = r;
    connect(r, &QNetworkReply::finished, this, [this, r, eventId] {
        r->deleteLater();
        if (r != m_ruecknahme)
            return;
        m_ruecknahme = nullptr;
        const Antwort a = lies(r);
        const bool weg = (a.status >= 200 && a.status < 300) || a.status == 404 || a.code == QLatin1String("event_expired")
                         || a.code == QLatin1String("event_owned_by_other_client");
        emit veranstaltungZurueckgezogen(eventId, weg, std::clamp(a.retryAfter, 0, 3600));
    });
}

void HeatdrawSender::pruefeVerbindung()
{
    if (QNetworkReply *r = m_pruefung) {
        m_pruefung = nullptr;
        r->abort();
    }
    if (!moeglich() || !sichereAdresse(m_zugang.adresse)) {
        emit geprueft(false, tr("Diese Programmversion hat keinen Zugang zu HeatDraw."));
        return;
    }
    QNetworkReply *r = m_netz.get(anfrage(QStringLiteral("/client")));
    m_pruefung = r;
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (r != m_pruefung)
            return;
        m_pruefung = nullptr;
        const Antwort a = lies(r);
        if (a.status == 200 && a.inhalt["status"] == QLatin1String("active")) {
            m_gesperrt = false; // ein abgelehnter Zugang gilt wieder; anderes sperrt sich beim nächsten Versuch neu
            weiter();
            emit geprueft(true, tr("Die Verbindung zu HeatDraw steht."));
        } else if (a.status == 401 || a.status == 403 || a.inhalt["status"] == QLatin1String("suspended"))
            emit geprueft(false, zugangsfehler(a.status == 401 ? QString() : QStringLiteral("client_suspended")));
        else
            emit geprueft(false, a.status == 0 ? netzfehler(a.netzfehler) : tr("HeatDraw hat gerade eine Störung (Fehler %1).").arg(a.status));
    });
}

} // namespace tz
