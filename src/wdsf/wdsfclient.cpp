#include "wdsfclient.h"

#include "abgleich/antwortaufzeichnung.h"
#include "wdsfaufzeichnung.h"

#include "http/einmalsenden.h"

#include <QHostAddress>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>

#include <algorithm>
#include <memory>

namespace tz {

namespace {

constexpr int kFrist = 30000;       // ms ohne ein Byte
constexpr int kFristExport = 120000; // die WDSF stellt den Export erst zusammen
constexpr qint64 kMaxAntwort = 256ll * 1024 * 1024;
constexpr int kSeitengroesse = 100;
constexpr int kMaxSeiten = 500;
constexpr int kVersuche = 3;         // bei 429
constexpr qint64 kMerken = 3600000;  // Länder, Altersgruppen: eine Stunde
constexpr int kSeiteUngueltig = 8;   // messageId „Pagination_Invalid“
constexpr char kZuGross[] = "tzZuGross";

int status(const QNetworkReply *a) { return a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(); }

QString zahlen(const QList<int> &l)
{
    QStringList t;
    for (int z : l)
        t << QString::number(z);
    return t.join(QLatin1Char(','));
}

} // namespace

QUrl wdsfBasis(const QString &eingabe, QString *grund)
{
    const auto ohne = [&](const QString &g) {
        if (grund)
            *grund = g;
        return QUrl();
    };
    QString s = eingabe.trimmed();
    if (s.isEmpty())
        return QUrl(QStringLiteral("https://api.wdsf.org/api/2"));
    if (!s.contains(QStringLiteral("://")))
        s.prepend(QStringLiteral("https://"));
    QUrl u(s, QUrl::StrictMode);
    if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment())
        return ohne(WdsfClient::tr("Das ist keine brauchbare Adresse. Beispiel: https://api.wdsf.org/api/2"));
    const bool hier = u.host() == QLatin1String("localhost") || QHostAddress(u.host()).isLoopback();
    if (u.scheme() != QLatin1String("https") && !(hier && u.scheme() == QLatin1String("http")))
        return ohne(WdsfClient::tr("Die Adresse muss mit https:// beginnen, sonst ginge das Token offen durchs Netz."));
    QString pfad = u.path();
    while (pfad.endsWith(QLatin1Char('/')))
        pfad.chop(1);
    u.setPath(pfad);
    return u;
}

WdsfClient::WdsfClient(QObject *eltern) : QObject(eltern), m_basis(wdsfBasis())
{
    m_netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
    m_wecker.setSingleShot(true);
    connect(&m_wecker, &QTimer::timeout, this, &WdsfClient::weiter);
    m_uhr.start();
}

WdsfClient::~WdsfClient()
{
    abbrechen();
}

void WdsfClient::setzeToken(const QString &token)
{
    abbrechen();
    m_schreibenErlaubt = false;
    m_token = token.trimmed();
    m_gemerkt.clear(); // Antworten gelten je Token
}

bool WdsfClient::setzeBasis(const QUrl &basis)
{
    if (!wdsfBasis(basis.toString()).isValid())
        return false;
    abbrechen();
    m_schreibenErlaubt = false;
    m_basis = wdsfBasis(basis.toString());
    m_gemerkt.clear();
    m_fruehestens.clear();
    return true;
}

void WdsfClient::abbrechen()
{
    const bool war = wartend() > 0;
    m_schlange.clear();
    m_wecker.stop();
    if (QNetworkReply *a = m_laufend) {
        m_laufend = nullptr;
        a->disconnect(this);
        a->abort();
        a->deleteLater();
    }
    if (war)
        emit wartendGeaendert();
}

void WdsfClient::setzeAbstaende(int exportMs, int listeMs, int gefiltertMs, int einzelMs, int warteHoechstensMs)
{
    m_abstand[0] = exportMs;
    m_abstand[1] = listeMs;
    m_abstand[2] = gefiltertMs;
    m_abstand[3] = m_abstand[4] = einzelMs;
    m_warteHoechstens = warteHoechstensMs;
}

// --- Anfragen -------------------------------------------------------------

// Wie jede Antwort erst nach der Rückkehr des Aufrufers.
void WdsfClient::antworteSpaeter(Fertig fertig, const WdsfFehler &fehler)
{
    QMetaObject::invokeMethod(this, [fertig = std::move(fertig), fehler] { fertig({fehler, {}, {}}); }, Qt::QueuedConnection);
}

void WdsfClient::hole(const QString &pfad, const Parameter &parameter, Klasse klasse, Fertig fertig)
{
    if (m_token.isEmpty())
        return antworteSpaeter(std::move(fertig), {WdsfFehler::Art::KeinToken, 0, 0, tr("Es ist kein Token für die WDSF eingetragen.")});
    QUrl url = m_basis;
    url.setPath(m_basis.path() + pfad);
    QStringList teile;
    for (const auto &[name, wert] : parameter)
        if (!wert.isEmpty())
            teile << name + QLatin1Char('=') + QString::fromLatin1(QUrl::toPercentEncoding(wert));
    url.setQuery(teile.join(QLatin1Char('&')), QUrl::StrictMode);
    static const char *const namen[] = {"export", "liste", "gefiltert", "einzel", "schreiben"};
    const QString bremse = klasse == Klasse::Export ? QStringLiteral("export:") + pfad : QString::fromLatin1(namen[int(klasse)]);
    m_schlange.push_back({url, klasse, bremse, std::move(fertig), 0, Methode::Get, {}, {}});
    emit wartendGeaendert();
    weiter();
}

void WdsfClient::weiter()
{
    if (m_laufend || m_schlange.empty())
        return;
    // Der erste Auftrag, dessen Bremse frei ist: Ein wartender Export hält Einzelabrufe nicht auf.
    const qint64 jetzt = m_uhr.elapsed();
    qint64 warten = -1;
    auto frei = m_schlange.end();
    for (auto it = m_schlange.begin(); it != m_schlange.end(); ++it) {
        const qint64 w = m_fruehestens.value(it->bremse, 0) - jetzt;
        if (w <= 0) {
            frei = it;
            break;
        }
        warten = warten < 0 ? w : std::min(warten, w);
    }
    if (frei == m_schlange.end()) {
        m_wecker.start(static_cast<int>(warten));
        return;
    }
    Auftrag auftrag = std::move(*frei);
    m_schlange.erase(frei);
    m_fruehestens[auftrag.bremse] = jetzt + m_abstand[int(auftrag.klasse)];

    QNetworkRequest r(auftrag.url);
    r.setRawHeader("X-WDSF-API-Key", m_token.toUtf8());
    r.setRawHeader("Accept", "application/json");
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Tanzturnier"));
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    r.setTransferTimeout(auftrag.klasse == Klasse::Export ? kFristExport : kFrist);
    // Die einzige Stelle, an der diese Klasse sendet. Schreibende Aufträge kommen nur
    // über `sende` in die Schlange, also nur mit Erlaubnis.
    QNetworkReply *a = nullptr;
    if (auftrag.methode == Methode::Get) {
        a = m_netz.get(r);
    } else {
        r.setHeader(QNetworkRequest::ContentTypeHeader, auftrag.typ);
        a = sendeEinmal(m_netz, r, auftrag.methode == Methode::Post ? QByteArrayLiteral("POST") : QByteArrayLiteral("PUT"), auftrag.inhalt);
    }
    m_laufend = a;
    connect(a, &QNetworkReply::downloadProgress, this, [a](qint64 da, qint64) {
        if (da > kMaxAntwort) {
            a->setProperty(kZuGross, true);
            a->abort();
        }
    });
    connect(a, &QNetworkReply::finished, this, [this, a, auftrag = std::move(auftrag)]() mutable {
        a->deleteLater();
        if (a == m_laufend)
            beantworte(a, std::move(auftrag));
    });
}

void WdsfClient::beantworte(QNetworkReply *a, Auftrag auftrag)
{
    m_laufend = nullptr;
    const int s = status(a);
    const bool schreibend = auftrag.methode != Methode::Get;
    const QByteArray inhalt = a->readAll();
    zeichneAuf(a, auftrag, inhalt); // auch ein 429, das gleich wiederholt wird
    Roh roh;
    if (a->error() == QNetworkReply::NoError && s >= 200 && s < 300) {
        roh.inhalt = inhalt;
        roh.medientyp = a->header(QNetworkRequest::ContentTypeHeader).toByteArray();
    } else if (s == 429 && auftrag.versuche + 1 < kVersuche && (!schreibend || m_schreibenErlaubt)) {
        bool ok = false;
        const qint64 sekunden = a->rawHeader("Retry-After").trimmed().toLongLong(&ok);
        const qint64 warten = ok && sekunden >= 0 ? sekunden * 1000 + 250 : 2000;
        if (warten <= m_warteHoechstens) {
            ++auftrag.versuche;
            m_fruehestens[auftrag.bremse] = m_uhr.elapsed() + warten;
            m_schlange.push_front(std::move(auftrag));
            weiter();
            return;
        }
        roh.fehler = fehlerAus(a, inhalt, schreibend);
    } else {
        roh.fehler = fehlerAus(a, inhalt, schreibend);
    }
    emit wartendGeaendert();
    const QPointer<WdsfClient> ich(this);
    auftrag.fertig(roh); // darf neue Anfragen stellen oder diesen Client löschen
    if (ich)
        weiter();
}

void WdsfClient::zeichneAuf(QNetworkReply *a, const Auftrag &auftrag, QByteArray inhalt) const
{
    if (m_aufzeichnung.isEmpty() || auftrag.methode != Methode::Get || a->property(kZuGross).toBool())
        return;
    const QString pfad = auftrag.url.path().mid(m_basis.path().size());
    const QUrlQuery filter(auftrag.url);
    if (!wdsfAntwortAufzeichenbar(pfad, filter, status(a)))
        return;
    // Die WDSF liefert das Token nirgends zurück; falls eine Meldung es doch einmal wiederholt, bleibt es draußen.
    verdeckeGeheimnis(inhalt, m_token);
    if (!schreibeAntwort(m_aufzeichnung, wdsfAntwortBezeichnung(pfad, filter), status(a), inhalt))
        qWarning("WDSF: Die Antwort ließ sich nicht aufzeichnen.");
}

// Warum gar keine Antwort der WDSF kam.
std::pair<WdsfFehler::Art, QString> WdsfClient::ohneAntwort(QNetworkReply::NetworkError grund, bool schreibend)
{
    using Art = WdsfFehler::Art;
    if (grund == QNetworkReply::SslHandshakeFailedError)
        return {Art::Zertifikat, schreibend ? tr("Das Zertifikat der WDSF ist nicht gültig. Es wurde nichts gesendet.")
                                            : tr("Das Zertifikat der WDSF ist nicht gültig. Es wurde nichts abgerufen.")};
    if (schreibend)
        return {Art::Netz, tr("Die WDSF antwortet nicht. Ob die Daten angekommen sind, ist nicht sicher.")};
    return {Art::Netz, grund == QNetworkReply::OperationCanceledError || grund == QNetworkReply::TimeoutError
                           ? tr("Die WDSF antwortet nicht.")
                           : tr("Die WDSF ist nicht erreichbar. Besteht eine Verbindung zum Internet?")};
}

WdsfFehler WdsfClient::fehlerAus(QNetworkReply *a, const QByteArray &inhalt, bool schreibend) const
{
    using Art = WdsfFehler::Art;
    const int s = status(a);
    WdsfStatus st = liesWdsfStatus(inhalt.left(64 * 1024));
    QByteArray wortlaut = st.text.toUtf8();
    verdeckeGeheimnis(wortlaut, m_token); // wie in zeichneAuf()
    st.text = QString::fromUtf8(wortlaut);
    const auto f = [&](Art art, const QString &text) { return WdsfFehler{art, s, st.nummer, text}; };
    if (a->property(kZuGross).toBool())
        return f(Art::Antwort, tr("Die Antwort der WDSF ist zu groß."));
    if (s == 0) {
        const auto [art, text] = ohneAntwort(a->error(), schreibend);
        return f(art, text);
    }
    if (s == 401)
        return f(Art::Token, tr("Die WDSF nimmt das Token nicht an."));
    if (s == 403)
        return f(Art::Verboten, schreibend ? tr("Mit diesem Token erlaubt die WDSF diese Änderung nicht.") : tr("Mit diesem Token erlaubt die WDSF diesen Abruf nicht."));
    if (s == 404)
        return f(Art::NichtGefunden, tr("Die WDSF kennt diesen Eintrag nicht."));
    if (s == 429)
        return f(Art::ZuVieleAnfragen, tr("Die WDSF nimmt gerade keine weiteren Anfragen an. Bitte in einer Minute noch einmal versuchen."));
    if (s >= 300 && s < 400)
        return f(Art::Antwort, schreibend ? tr("Die Adresse der WDSF leitet weiter. Die Daten wurden nicht übernommen.")
                                          : tr("Die Adresse der WDSF leitet weiter. Es wurde nichts abgerufen."));
    if (s >= 500)
        return f(Art::Server, tr("Bei der WDSF ist ein Fehler aufgetreten (%1). Bitte später noch einmal versuchen.").arg(s));
    if (!st.text.isEmpty())
        return f(Art::Abgewiesen, st.nummer ? tr("Die WDSF lehnt die Anfrage ab: %1 (Meldung %2)").arg(st.text).arg(st.nummer)
                                            : tr("Die WDSF lehnt die Anfrage ab: %1").arg(st.text));
    return f(Art::Abgewiesen, tr("Die WDSF lehnt die Anfrage ab (Fehler %1).").arg(s));
}

template <typename T, typename L>
WdsfClient::Fertig WdsfClient::lesend(WdsfRueckruf<T> antwort, L lies)
{
    return [antwort = std::move(antwort), lies](const Roh &r) {
        WdsfErgebnis<T> e;
        e.fehler = r.fehler;
        if (!r.fehler) {
            bool ok = false;
            e.wert = lies(r.inhalt, r.medientyp, &ok);
            if (!ok) {
                e.wert = {};
                e.fehler = {WdsfFehler::Art::Antwort, 200, 0, tr("Die Antwort der WDSF ist nicht lesbar.")};
            }
        }
        antwort(e);
    };
}

// --- Seiten ---------------------------------------------------------------
//
// Die Doku nennt „page“ und „pageSize“, aber weder die Zählung der ersten
// Seite noch die größte Seite. Fest steht nur: negative Seiten und Seiten
// hinter dem Ende beantwortet die API mit 400 und Meldung 8. Deshalb ohne
// Annahme: Mit Seite 0 beginnen (lehnt die API sie ab, mit 1). Eine Seite,
// die Byte für Byte der vorigen gleicht, zählt nicht (die API hat 0 wie 1
// behandelt); kommt sie ein zweites Mal, blättert die API nicht und es ist
// Schluss. Schluss ist sonst bei einer leeren Seite, bei Meldung 8 oder wenn
// eine Seite kürzer ist als die längste bisher.
template <typename T, typename L>
void WdsfClient::seiten(const QString &pfad, const Parameter &parameter, bool grossgeschrieben, WdsfRueckruf<QList<T>> antwort, L lies)
{
    auto lauf = std::make_shared<Seitenlauf<T>>();
    lauf->pfad = pfad;
    lauf->parameter = parameter;
    lauf->grossgeschrieben = grossgeschrieben;
    lauf->antwort = std::move(antwort);
    lauf->lies = lies;
    holeSeite<T>(std::move(lauf), 0);
}

template <typename T>
void WdsfClient::holeSeite(std::shared_ptr<Seitenlauf<T>> lauf, int seite)
{
    Parameter p = lauf->parameter;
    const bool gefiltert = std::any_of(p.begin(), p.end(), [](const auto &e) { return !e.second.isEmpty(); });
    const bool gross = lauf->grossgeschrieben;
    p.append({gross ? QStringLiteral("Page") : QStringLiteral("page"), QString::number(seite)});
    p.append({gross ? QStringLiteral("PageSize") : QStringLiteral("pageSize"), QString::number(kSeitengroesse)});
    hole(lauf->pfad, p, gefiltert ? Klasse::Gefiltert : Klasse::Liste, [this, lauf, seite](const Roh &r) { nimmSeite<T>(lauf, seite, r); });
}

// Antwort auf eine Seite: dazunehmen und die nächste holen, oder den Lauf beenden.
template <typename T>
void WdsfClient::nimmSeite(std::shared_ptr<Seitenlauf<T>> lauf, int seite, const Roh &r)
{
    const auto ende = [&lauf](const WdsfFehler &f) { lauf->antwort({f, f ? QList<T>() : lauf->alle}); };
    if (r.fehler) {
        const bool hinterDemEnde = r.fehler.http == 400 && r.fehler.nummer == kSeiteUngueltig;
        if (hinterDemEnde && seite == 0 && lauf->geholt == 0)
            return holeSeite<T>(lauf, 1);
        return ende(hinterDemEnde ? WdsfFehler() : r.fehler);
    }
    bool ok = false;
    const QList<T> l = lauf->lies(r.inhalt, r.medientyp, &ok);
    if (!ok)
        return ende({WdsfFehler::Art::Antwort, 200, 0, tr("Die Antwort der WDSF ist nicht lesbar.")});
    if (l.isEmpty())
        return ende({});
    if (r.inhalt == lauf->vorige) {
        // Einmal ist das die Zählung ab 1; zweimal blättert die API gar nicht.
        if (++lauf->doppelt > 1)
            return ende({});
        return holeSeite<T>(lauf, seite + 1);
    }
    ++lauf->geholt;
    lauf->alle += l;
    lauf->vorige = r.inhalt;
    if (l.size() < lauf->laengste)
        return ende({});
    lauf->laengste = l.size();
    if (lauf->geholt >= kMaxSeiten)
        return ende({WdsfFehler::Art::Antwort, 200, 0,
                     tr("Die WDSF liefert dazu mehr als %1 Einträge. Bitte die Suche eingrenzen.").arg(kMaxSeiten * kSeitengroesse)});
    holeSeite<T>(lauf, seite + 1);
}

void WdsfClient::gemerkt(const QString &pfad, Fertig fertig)
{
    const Merker m = m_gemerkt.value(pfad);
    if (m.um >= 0 && m_uhr.elapsed() - m.um < kMerken) {
        QMetaObject::invokeMethod(this, [fertig = std::move(fertig), m] { fertig({{}, m.inhalt, {}}); }, Qt::QueuedConnection);
        return;
    }
    hole(pfad, {}, Klasse::Liste, [this, pfad, fertig = std::move(fertig)](const Roh &r) {
        if (!r.fehler)
            m_gemerkt.insert(pfad, {m_uhr.elapsed(), r.inhalt});
        fertig(r);
    });
}

// --- Aufrufe --------------------------------------------------------------

namespace {
// Leser ohne Medientyp an die gemeinsame Form anpassen.
template <typename F>
auto ohneTyp(F lies)
{
    return [lies](const QByteArray &json, const QByteArray &, bool *ok) { return lies(json, ok); };
}
} // namespace

void WdsfClient::pruefeVerbindung(std::function<void(bool, const QString &)> antwort)
{
    // Die Länderliste darf jedes Token lesen, und sie ist klein.
    hole(QStringLiteral("/country"), {}, Klasse::Einzel, [antwort = std::move(antwort)](const Roh &r) {
        if (r.fehler)
            return antwort(false, r.fehler.text);
        bool ok = false;
        const bool laender = !liesWdsfLaender(r.inhalt, &ok).isEmpty();
        if (ok && laender)
            antwort(true, tr("Verbunden. Die WDSF nimmt das Token an."));
        else
            antwort(false, tr("Unter dieser Adresse antwortet etwas anderes als die WDSF."));
    });
}

void WdsfClient::laender(WdsfRueckruf<QList<WdsfLand>> antwort)
{
    gemerkt(QStringLiteral("/country"), lesend<QList<WdsfLand>>(std::move(antwort), ohneTyp(liesWdsfLaender)));
}

void WdsfClient::altersgruppen(WdsfRueckruf<QList<WdsfAltersgruppe>> antwort)
{
    gemerkt(QStringLiteral("/age"), lesend<QList<WdsfAltersgruppe>>(std::move(antwort), ohneTyp(liesWdsfAltersgruppen)));
}

void WdsfClient::startpruefung(const QList<int> &min, const QList<int> &wettbewerbe, WdsfRueckruf<QList<WdsfStartpruefung>> antwort)
{
    hole(QStringLiteral("/age/CheckForCompetition/%1/%2").arg(zahlen(min), zahlen(wettbewerbe)), {}, Klasse::Einzel,
         lesend<QList<WdsfStartpruefung>>(std::move(antwort), ohneTyp(liesWdsfStartpruefungen)));
}

void WdsfClient::gruppen(const QString &ort, const QDate &von, const QDate &bis, WdsfRueckruf<QList<WdsfGruppe>> antwort)
{
    hole(QStringLiteral("/group"),
         {{QStringLiteral("Location"), ort.trimmed()},
          {QStringLiteral("FromDate"), von.toString(Qt::ISODate)},
          {QStringLiteral("ToDate"), bis.toString(Qt::ISODate)}},
         Klasse::Gefiltert, lesend<QList<WdsfGruppe>>(std::move(antwort), ohneTyp(liesWdsfGruppen)));
}

void WdsfClient::gruppe(int id, WdsfRueckruf<WdsfGruppe> antwort)
{
    hole(QStringLiteral("/group/%1").arg(id), {}, Klasse::Einzel, lesend<WdsfGruppe>(std::move(antwort), ohneTyp(liesWdsfGruppe)));
}

void WdsfClient::wettbewerbe(const WdsfWettbewerbFilter &f, WdsfRueckruf<QList<WdsfWettbewerb>> antwort)
{
    Parameter p{{QStringLiteral("From"), f.von.toString(Qt::ISODate)},
                {QStringLiteral("To"), f.bis.toString(Qt::ISODate)},
                {QStringLiteral("ModifiedSince"), f.geaendertSeit.isValid() ? f.geaendertSeit.toUTC().toString(Qt::ISODate) : QString()},
                {QStringLiteral("Division"), f.division},
                {QStringLiteral("AgeGroup"), f.altersgruppe},
                {QStringLiteral("Location"), f.ort},
                {QStringLiteral("GroupId"), f.gruppe > 0 ? QString::number(f.gruppe) : QString()},
                {QStringLiteral("WorldRanking"),
                 f.weltrangliste ? (*f.weltrangliste ? QStringLiteral("true") : QStringLiteral("false")) : QString()}};
    for (const QString &s : f.status)
        p.append({QStringLiteral("Status"), s});
    seiten<WdsfWettbewerb>(QStringLiteral("/competition"), p, true, std::move(antwort), ohneTyp(liesWdsfWettbewerbe));
}

void WdsfClient::wettbewerb(int id, WdsfRueckruf<WdsfWettbewerb> antwort)
{
    hole(QStringLiteral("/competition/%1").arg(id), {}, Klasse::Einzel,
         lesend<WdsfWettbewerb>(std::move(antwort), ohneTyp(liesWdsfWettbewerb)));
}

void WdsfClient::teilnehmerliste(int wettbewerb, WdsfRueckruf<QList<WdsfTeilnehmer>> antwort)
{
    hole(QStringLiteral("/participant"), {{QStringLiteral("competitionId"), QString::number(wettbewerb)}}, Klasse::Gefiltert,
         lesend<QList<WdsfTeilnehmer>>(std::move(antwort), liesWdsfTeilnehmerliste));
}

void WdsfClient::teilnehmer(int id, WdsfRueckruf<WdsfTeilnehmer> antwort)
{
    hole(QStringLiteral("/participant/%1").arg(id), {}, Klasse::Einzel,
         lesend<WdsfTeilnehmer>(std::move(antwort), liesWdsfTeilnehmer));
}

void WdsfClient::offizielle(int wettbewerb, WdsfRueckruf<QList<WdsfOffizieller>> antwort)
{
    hole(QStringLiteral("/official"), {{QStringLiteral("competitionId"), QString::number(wettbewerb)}}, Klasse::Gefiltert,
         lesend<QList<WdsfOffizieller>>(std::move(antwort), ohneTyp(liesWdsfOffizielle)));
}

void WdsfClient::offizielleGanz(int wettbewerb, WdsfRueckruf<QList<WdsfOffizieller>> antwort)
{
    offizielle(wettbewerb, [this, antwort = std::move(antwort)](const WdsfErgebnis<QList<WdsfOffizieller>> &liste) {
        if (!liste.ok() || liste.wert.isEmpty())
            return antwort(liste);
        struct Lauf {
            WdsfErgebnis<QList<WdsfOffizieller>> alle;
            qsizetype offen = 0;
        };
        const auto lauf = std::make_shared<Lauf>();
        lauf->alle.wert = liste.wert;
        lauf->offen = liste.wert.size();
        for (qsizetype i = 0; i < liste.wert.size(); ++i)
            offizieller(liste.wert.at(i).id, [lauf, i, antwort](const WdsfErgebnis<WdsfOffizieller> &e) {
                if (e.ok())
                    lauf->alle.wert[i] = e.wert;
                else if (!lauf->alle.fehler)
                    lauf->alle.fehler = e.fehler;
                if (--lauf->offen == 0) {
                    if (lauf->alle.fehler)
                        lauf->alle.wert.clear(); // lieber nichts als eine halbe Liste
                    antwort(lauf->alle);
                }
            });
    });
}

void WdsfClient::offizieller(int id, WdsfRueckruf<WdsfOffizieller> antwort)
{
    hole(QStringLiteral("/official/%1").arg(id), {}, Klasse::Einzel,
         lesend<WdsfOffizieller>(std::move(antwort), ohneTyp(liesWdsfOffiziellen)));
}

namespace {
QList<std::pair<QString, QString>> parameter(const WdsfPersonenFilter &f, bool mitSuche)
{
    QList<std::pair<QString, QString>> p{{QStringLiteral("name"), f.name},       {QStringLiteral("min"), f.min},
                                         {QStringLiteral("nameOrMin"), f.nameOderMin}, {QStringLiteral("ageGroup"), f.altersgruppe},
                                         {QStringLiteral("division"), f.division},     {QStringLiteral("type"), f.art},
                                         {QStringLiteral("country"), f.land}};
    if (mitSuche) { // der Export kennt beides nicht
        p.append({QStringLiteral("status"), f.status});
        if (f.phonetisch && !f.name.isEmpty())
            p.append({QStringLiteral("phonetic"), QStringLiteral("true")});
    }
    return p;
}
} // namespace

void WdsfClient::personen(const WdsfPersonenFilter &f, WdsfRueckruf<QList<WdsfPerson>> antwort)
{
    seiten<WdsfPerson>(QStringLiteral("/person"), parameter(f, true), false, std::move(antwort), ohneTyp(liesWdsfPersonen));
}

void WdsfClient::person(int min, WdsfRueckruf<WdsfPerson> antwort)
{
    hole(QStringLiteral("/person/%1").arg(min), {}, Klasse::Einzel, lesend<WdsfPerson>(std::move(antwort), ohneTyp(liesWdsfPerson)));
}

void WdsfClient::personenExport(const WdsfPersonenFilter &f, WdsfRueckruf<QList<WdsfPerson>> antwort)
{
    hole(QStringLiteral("/person/export"), parameter(f, false), Klasse::Export,
         lesend<QList<WdsfPerson>>(std::move(antwort), ohneTyp(liesWdsfPersonen)));
}

void WdsfClient::paare(const WdsfPaarFilter &f, WdsfRueckruf<QList<WdsfPaar>> antwort)
{
    Parameter p{{QStringLiteral("name"), f.name},
                {QStringLiteral("min"), f.min},
                {QStringLiteral("nameOrMin"), f.nameOderMin},
                {QStringLiteral("ageGroup"), f.altersgruppe},
                {QStringLiteral("division"), f.division},
                {QStringLiteral("status"), f.status},
                {QStringLiteral("country"), f.land}};
    if (f.phonetisch && !f.name.isEmpty())
        p.append({QStringLiteral("phonetic"), QStringLiteral("true")});
    seiten<WdsfPaar>(QStringLiteral("/couple"), p, false, std::move(antwort), ohneTyp(liesWdsfPaare));
}

void WdsfClient::paar(const QString &id, WdsfRueckruf<WdsfPaar> antwort)
{
    hole(QStringLiteral("/couple/") + QString::fromLatin1(QUrl::toPercentEncoding(id.trimmed())), {}, Klasse::Einzel,
         lesend<WdsfPaar>(std::move(antwort), ohneTyp(liesWdsfPaar)));
}

void WdsfClient::paareExport(WdsfRueckruf<QList<WdsfPaar>> antwort)
{
    hole(QStringLiteral("/couple/export"), {}, Klasse::Export, lesend<QList<WdsfPaar>>(std::move(antwort), ohneTyp(liesWdsfPaare)));
}

void WdsfClient::teams(const QString &name, const QString &division, WdsfRueckruf<QList<WdsfTeam>> antwort)
{
    seiten<WdsfTeam>(QStringLiteral("/team"), {{QStringLiteral("name"), name}, {QStringLiteral("division"), division}}, false,
                     std::move(antwort), ohneTyp(liesWdsfTeams));
}

void WdsfClient::team(int id, WdsfRueckruf<WdsfTeam> antwort)
{
    hole(QStringLiteral("/team/%1").arg(id), {}, Klasse::Einzel, lesend<WdsfTeam>(std::move(antwort), ohneTyp(liesWdsfTeam)));
}

void WdsfClient::rangliste(const WdsfRanglistenFilter &f, WdsfRueckruf<QList<WdsfRanglistenplatz>> antwort)
{
    hole(QStringLiteral("/ranking"),
         {{QStringLiteral("ageGroup"), f.altersgruppe},
          {QStringLiteral("discipline"), f.disziplin},
          {QStringLiteral("division"), f.division},
          {QStringLiteral("form"), f.tanzform},
          {QStringLiteral("date"), f.datum.toString(Qt::ISODate)},
          {QStringLiteral("limit"), f.hoechstens > 0 ? QString::number(f.hoechstens) : QString()},
          {QStringLiteral("gender"), f.geschlecht}},
         Klasse::Gefiltert, lesend<QList<WdsfRanglistenplatz>>(std::move(antwort), liesWdsfRangliste));
}

// --- Schreiben --------------------------------------------------------------

void WdsfClient::setzeSchreibenErlaubt(bool erlaubt)
{
    m_schreibenErlaubt = erlaubt;
    if (erlaubt)
        return;
    // Was noch wartet, geht nicht mehr hinaus.
    std::deque<Auftrag> bleibt;
    std::vector<Fertig> gesperrt;
    for (Auftrag &a : m_schlange) {
        if (a.methode == Methode::Get)
            bleibt.push_back(std::move(a));
        else
            gesperrt.push_back(std::move(a.fertig));
    }
    m_schlange = std::move(bleibt);
    if (gesperrt.empty())
        return;
    for (Fertig &f : gesperrt)
        antworteSpaeter(std::move(f), {WdsfFehler::Art::SchreibenGesperrt, 0, 0, tr("Das Senden an die WDSF ist abgeschaltet. Es wurde nichts gesendet.")});
    emit wartendGeaendert();
}

void WdsfClient::sende(Methode methode, const QString &pfad, const QByteArray &typ, const QByteArray &inhalt, bool eingabeOk, Fertig fertig)
{
    using Art = WdsfFehler::Art;
    if (!m_schreibenErlaubt)
        return antworteSpaeter(std::move(fertig), {Art::SchreibenGesperrt, 0, 0, tr("Das Senden an die WDSF ist abgeschaltet. Es wurde nichts gesendet.")});
    if (m_token.isEmpty())
        return antworteSpaeter(std::move(fertig), {Art::KeinToken, 0, 0, tr("Es ist kein Token für die WDSF eingetragen.")});
    if (!eingabeOk)
        return antworteSpaeter(std::move(fertig), {Art::Eingabe, 0, 0, tr("Es fehlen Angaben für die WDSF. Es wurde nichts gesendet.")});
    QUrl url = m_basis;
    url.setPath(m_basis.path() + pfad);
    m_schlange.push_back({url, Klasse::Schreiben, QStringLiteral("schreiben"), std::move(fertig), 0, methode, typ, inhalt});
    emit wartendGeaendert();
    weiter();
}

WdsfClient::Fertig WdsfClient::geaendert(WdsfRueckruf<WdsfStatus> antwort)
{
    return [antwort = std::move(antwort)](const Roh &r) {
        WdsfErgebnis<WdsfStatus> e;
        e.fehler = r.fehler;
        if (!r.fehler)
            e.wert = liesWdsfStatus(r.inhalt); // auch ohne lesbaren Inhalt gilt der HTTP-Status
        antwort(e);
    };
}

WdsfClient::Fertig WdsfClient::angelegt(WdsfRueckruf<int> antwort)
{
    return [antwort = std::move(antwort)](const Roh &r) {
        WdsfErgebnis<int> e;
        e.fehler = r.fehler;
        if (!r.fehler) {
            e.wert = liesWdsfStatus(r.inhalt).id;
            if (e.wert <= 0) {
                e.wert = 0;
                e.fehler = {WdsfFehler::Art::Antwort, 200, 0, tr("Die WDSF hat den Eintrag angenommen, aber keine Kennung genannt.")};
            }
        }
        antwort(e);
    };
}

void WdsfClient::sendeTeilnehmer(const WdsfNeuerTeilnehmer &t, WdsfRueckruf<int> antwort)
{
    const bool wer = t.art == WdsfTeilnehmerart::Team ? t.team > 0 : t.art == WdsfTeilnehmerart::Einzel ? t.min > 0 : !t.paarId.isEmpty();
    sende(Methode::Post, QStringLiteral("/participant"), wdsfTeilnehmertyp(t.art), schreibeWdsfTeilnehmer(t), wer && t.wettbewerb > 0,
          angelegt(std::move(antwort)));
}

void WdsfClient::aendereTeilnehmer(const WdsfTeilnehmeraenderung &t, WdsfRueckruf<WdsfStatus> antwort)
{
    sende(Methode::Put, QStringLiteral("/participant/%1").arg(t.id), wdsfTeilnehmertyp(t.art), schreibeWdsfTeilnehmer(t),
          t.id > 0 && t.wettbewerb > 0, geaendert(std::move(antwort)));
}

void WdsfClient::meldeOffiziellen(const WdsfNeuerOffizieller &o, WdsfRueckruf<int> antwort)
{
    sende(Methode::Post, QStringLiteral("/official"), "application/vnd.worlddancesport.official+json", schreibeWdsfOffiziellen(o),
          o.wettbewerb > 0 && o.min > 0 && !o.aufgabe.isEmpty() && o.kennung.size() <= 2, angelegt(std::move(antwort)));
}

void WdsfClient::setzeWettbewerbStatus(int wettbewerb, const QString &status, WdsfRueckruf<WdsfStatus> antwort)
{
    sende(Methode::Put, QStringLiteral("/competition/%1").arg(wettbewerb), "application/vnd.worlddancesport.competition+json",
          schreibeWdsfWettbewerbStatus(status), wettbewerb > 0 && !status.isEmpty(), geaendert(std::move(antwort)));
}

} // namespace tz
