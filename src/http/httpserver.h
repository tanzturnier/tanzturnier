// Kleiner HTTP/1.1-Server für die eingebauten Seiten und Schnittstellen,
// nur auf Qt Network (ADR-27). Bewusst schmal: feste Routen, vollständig
// gelesene Anfragen, fertige Antworten. TLS auf Wunsch als zweiter Zugang zu
// denselben Routen (oeffneTls). Kein Chunked-Empfang, keine Dateien vom Datenträger, kein Protokollwechsel (WebSocket hat einen eigenen Port).
//
// Alles läuft im Faden des Servers. Ein Handler darf eine Ereignisschleife
// öffnen (Rückfrage) und dabei den Server schließen oder löschen.
#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrlQuery>

#include <cstddef>
#include <functional>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

class QSslConfiguration;
class QTcpServer;

namespace tz {

enum class HttpMethode { Get, Head, Post, Put, Delete, Options, Patch };

enum class HttpStatus {
    Ok = 200,
    NoContent = 204,
    TemporaryRedirect = 307,
    BadRequest = 400,
    Unauthorized = 401,
    Forbidden = 403,
    NotFound = 404,
    RequestTimeout = 408,
    Conflict = 409,
    PayloadTooLarge = 413,
    UnprocessableEntity = 422,
    TooManyRequests = 429,
    RequestHeaderFieldsTooLarge = 431,
    NotImplemented = 501,
    ServiceUnavailable = 503,
    VersionNotSupported = 505,
};

using HttpKoepfe = QList<std::pair<QByteArray, QByteArray>>;

class HttpAnfrage {
public:
    HttpMethode methode() const { return m_methode; }
    QUrlQuery query() const { return m_query; }
    const QByteArray &body() const { return m_rumpf; }
    QHostAddress remoteAddress() const { return m_gegenstelle; }
    bool verschluesselt() const { return m_verschluesselt; } // kam über den TLS-Zugang
    // Erster Kopf dieses Namens (Groß-/Kleinschreibung egal), sonst leer.
    QByteArray value(QByteArrayView name) const;

private:
    friend class HttpServer;
    friend class HttpVerbindung;
    HttpMethode m_methode = HttpMethode::Get;
    QStringList m_pfad; // Abschnitte, einzeln entschlüsselt
    QUrlQuery m_query;
    HttpKoepfe m_koepfe;
    QByteArray m_rumpf;
    QHostAddress m_gegenstelle;
    bool m_verschluesselt = false;
};

class HttpAntwort {
public:
    HttpAntwort(HttpStatus status) : m_status(status) {}
    HttpAntwort(const QJsonObject &inhalt, HttpStatus status = HttpStatus::Ok);
    HttpAntwort(const QByteArray &typ, const QByteArray &inhalt, HttpStatus status = HttpStatus::Ok);

    // Ersetzt einen gleichnamigen Kopf. Namen oder Werte mit Steuerzeichen
    // werden verworfen (kein Einschleusen weiterer Köpfe).
    void setzeKopf(const QByteArray &name, const QByteArray &wert);

    HttpStatus status() const { return m_status; }
    const HttpKoepfe &koepfe() const { return m_koepfe; }
    const QByteArray &inhalt() const { return m_inhalt; }

private:
    HttpStatus m_status;
    HttpKoepfe m_koepfe;
    QByteArray m_inhalt;
};

// Grenzen gegen kaputte oder böswillige Gegenstellen im Hallennetz.
struct HttpGrenzen {
    qsizetype kopfBytes = 16 * 1024;      // Anfragezeile und Köpfe
    qsizetype rumpfBytes = 1024 * 1024;
    int verbindungen = 512;               // gleichzeitig, weitere bekommen 503
    int verbindungenJeAdresse = 256;      // damit ein Gerät nicht alle belegt
    int anfrageMs = 20'000;               // ganze Anfrage, zählt nicht je Byte neu
    int leerlaufMs = 60'000;              // offen ohne Anfrage
    int sendenMs = 30'000;                // Gegenstelle nimmt nichts ab
    int nachlaufMs = 1'000;               // nach einem Fehler noch annehmen, damit die Antwort ankommt
};

class HttpServer : public QObject {
    Q_OBJECT
public:
    explicit HttpServer(QObject *eltern = nullptr);
    ~HttpServer() override;

    // Vor dem Öffnen setzen.
    void setzeGrenzen(const HttpGrenzen &g) { m_grenzen = g; }
    // Kopf für jede Antwort, auch für Fehler.
    void setzeStandardkopf(const QByteArray &name, const QByteArray &wert);

    // Port 0 = freien wählen. Ein offener Server wird vorher geschlossen.
    bool oeffne(const QHostAddress &adresse, quint16 port);
    // Zusätzlicher Zugang über TLS (Digi-App). `oeffne` und `schliesse` beenden auch ihn.
    bool oeffneTls(const QHostAddress &adresse, quint16 port, const QSslConfiguration &tls);
    void schliesseTls();
    quint16 tlsPort() const;
    // Nimmt nichts mehr an; begonnene Antworten gehen noch hinaus.
    void schliesse();
    quint16 port() const;

    // Pfad mit <arg> je Abschnitt. Der Handler nimmt die Abschnitte der Reihe
    // nach als int oder QString und dahinter auf Wunsch die Anfrage:
    //   route("/api/turnier/<arg>", HttpMethode::Get, [](int id, const HttpAnfrage &a) { … });
    // Passt eine Zahl nicht, gilt die Route als nicht getroffen (404).
    template <typename F>
    void route(const QString &pfad, HttpMethode methode, F handler)
    {
        route0(pfad, methode, std::move(handler), &F::operator());
    }

private:
    friend class HttpVerbindung;
    using Handler = std::function<std::optional<HttpAntwort>(const QStringList &, const HttpAnfrage &)>;
    struct Route {
        QStringList pfad;
        HttpMethode methode;
        Handler handler;
    };

    template <typename T>
    static bool lies(const QString &text, T &ziel)
    {
        if constexpr (std::is_same_v<T, int>) {
            bool ok = false;
            ziel = text.toInt(&ok);
            return ok;
        } else {
            static_assert(std::is_same_v<T, QString>, "Pfadangaben sind int oder QString");
            ziel = text;
            return true;
        }
    }
    template <typename F, typename K, typename... A>
    void route0(const QString &pfad, HttpMethode methode, F handler, HttpAntwort (K::*)(A...) const)
    {
        using Alle = std::tuple<std::decay_t<A>...>;
        constexpr std::size_t n = sizeof...(A);
        constexpr bool mitAnfrage = [] {
            if constexpr (n > 0)
                return std::is_same_v<std::tuple_element_t<n - 1, Alle>, HttpAnfrage>;
            else
                return false;
        }();
        constexpr std::size_t zahl = mitAnfrage ? n - 1 : n;
        trageEin(pfad, methode, static_cast<int>(zahl),
                 [handler = std::move(handler)](const QStringList &angaben, const HttpAnfrage &a) {
                     return rufe<mitAnfrage, Alle>(handler, angaben, a, std::make_index_sequence<zahl>());
                 });
    }
    template <bool mitAnfrage, typename Alle, typename F, std::size_t... I>
    static std::optional<HttpAntwort> rufe(const F &handler, [[maybe_unused]] const QStringList &angaben,
                                           [[maybe_unused]] const HttpAnfrage &a, std::index_sequence<I...>)
    {
        [[maybe_unused]] std::tuple<std::tuple_element_t<I, Alle>...> werte;
        if (!(lies(angaben.at(static_cast<qsizetype>(I)), std::get<I>(werte)) && ...))
            return std::nullopt;
        if constexpr (mitAnfrage)
            return handler(std::get<I>(werte)..., a);
        else
            return handler(std::get<I>(werte)...);
    }

    void trageEin(const QString &pfad, HttpMethode methode, int angaben, Handler handler);
    HttpAntwort beantworte(const HttpAnfrage &a) const;
    void neueVerbindung(QTcpServer *von);
    static void gibFrei(QTcpServer *&s);

    HttpGrenzen m_grenzen;
    HttpKoepfe m_standard;
    QList<Route> m_routen;
    QTcpServer *m_tcp = nullptr;
    QTcpServer *m_tls = nullptr;
};

} // namespace tz
