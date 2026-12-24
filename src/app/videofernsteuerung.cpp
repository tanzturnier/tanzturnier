#include "videofernsteuerung.h"

#include "videoausgabe.h"

#include <QHostAddress>
#include <QHttpServerRequest>
#include <QHttpServerResponse>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpServer>

#include <optional>

namespace tz {

namespace {

// Namen in der Adresse; bleiben fest, auch wenn sich Beschriftungen ändern.
const QList<std::pair<QString, Videobild>> &bildnamen()
{
    static const QList<std::pair<QString, Videobild>> namen = {
        {QStringLiteral("tanz"), Videobild::Tanz},
        {QStringLiteral("paar"), Videobild::Paar},
        {QStringLiteral("offizielle"), Videobild::Offizieller},
        {QStringLiteral("einteilung"), Videobild::Einteilung},
        {QStringLiteral("qualifizierte"), Videobild::Qualifizierte},
        {QStringLiteral("ausgeschiedene"), Videobild::Ausgeschiedene},
        {QStringLiteral("ergebnis"), Videobild::Ergebnis},
        {QStringLiteral("wertung"), Videobild::Wertung},
        {QStringLiteral("siegerehrung"), Videobild::Siegerehrung},
        {QStringLiteral("pause"), Videobild::Pause},
        {QStringLiteral("infotext"), Videobild::Infotext},
        {QStringLiteral("uhr"), Videobild::Uhr},
        {QStringLiteral("eroeffnung"), Videobild::Eroeffnung},
        {QStringLiteral("wertungsgericht"), Videobild::Wertungsgericht},
        {QStringLiteral("zwischenstand"), Videobild::Zwischenstand},
        {QStringLiteral("podest"), Videobild::Podest},
        {QStringLiteral("zeitplan"), Videobild::Zeitplan},
        {QStringLiteral("naechstes"), Videobild::AlsNaechstes},
        {QStringLiteral("kissandcry"), Videobild::KissAndCry},
        {QStringLiteral("tanzpunkte"), Videobild::Tanzpunkte},
    };
    return namen;
}

std::optional<Videobild> bildAus(const QString &name)
{
    for (const auto &[n, b] : bildnamen())
        if (n == name)
            return b;
    return std::nullopt;
}

QString nameVon(Videobild bild)
{
    for (const auto &[n, b] : bildnamen())
        if (b == bild)
            return n;
    return {};
}

} // namespace

VideoFernsteuerung::VideoFernsteuerung(VideoSteuerung &steuerung, QString schluessel, QObject *eltern)
    : QObject(eltern)
    , m_steuerung(steuerung)
    , m_schluessel(std::move(schluessel))
{
    auto antworte = [this](const QString &schluessel, const QStringList &befehl, const QHttpServerRequest &anfrage) {
        if (m_schluessel.isEmpty() || schluessel != m_schluessel)
            return QHttpServerResponse(QHttpServerResponse::StatusCode::Forbidden);
        const Antwort a = fuehreAus(befehl, anfrage.query());
        return QHttpServerResponse(a.inhalt, static_cast<QHttpServerResponse::StatusCode>(a.status));
    };
    m_http.route(QStringLiteral("/video/<arg>/<arg>"), QHttpServerRequest::Method::Get,
                 [antworte](const QString &s, const QString &a, const QHttpServerRequest &r) {
                     return antworte(s, {a}, r);
                 });
    m_http.route(QStringLiteral("/video/<arg>/<arg>/<arg>"), QHttpServerRequest::Method::Get,
                 [antworte](const QString &s, const QString &a, const QString &b, const QHttpServerRequest &r) {
                     return antworte(s, {a, b}, r);
                 });
}

bool VideoFernsteuerung::starte(quint16 port, bool netz)
{
    auto *tcp = new QTcpServer(this);
    if (!tcp->listen(netz ? QHostAddress(QHostAddress::AnyIPv4) : QHostAddress(QHostAddress::LocalHost), port) || !m_http.bind(tcp)) {
        delete tcp;
        return false;
    }
    m_tcp = tcp;
    m_netz = netz;
    m_port = tcp->serverPort();
    return true;
}

QString VideoFernsteuerung::neuerSchluessel()
{
    return QStringLiteral("%1").arg(QRandomGenerator::system()->generate64(), 16, 16, QLatin1Char('0'));
}

QJsonObject VideoFernsteuerung::stand() const
{
    auto bild = [](const Videowahl &w, const Videoszene &s) {
        return QJsonObject{{QStringLiteral("bild"), nameVon(w.bild)},
                           {QStringLiteral("titel"), s.titel},
                           {QStringLiteral("untertitel"), s.untertitel},
                           {QStringLiteral("hervorgehoben"), s.hervorgehoben},
                           {QStringLiteral("kennung"), s.kennung},
                           {QStringLiteral("zeigbar"), s.form != Videoform::Leer},
                           {QStringLiteral("hinweis"), s.hinweis}};
    };
    return {{QStringLiteral("ausgabe"), m_steuerung.ausgabeAktiv()},
            {QStringLiteral("tafel"), m_steuerung.ecke()},
            {QStringLiteral("vorschau"), bild(m_steuerung.wahl(), m_steuerung.szene())},
            {QStringLiteral("sendung"), bild(m_steuerung.sendewahl(), m_steuerung.sendeszene())}};
}

VideoFernsteuerung::Antwort VideoFernsteuerung::fuehreAus(const QStringList &befehl, const QUrlQuery &angaben)
{
    const QString was = befehl.value(0);
    const QString womit = befehl.value(1);
    auto unbekannt = [] {
        return Antwort{404, {{QStringLiteral("fehler"), QStringLiteral("Unbekannter Befehl.")}}};
    };
    auto gut = [this] { return Antwort{200, stand()}; };
    // 409: Das Stream Deck zeigt dann ein Warnzeichen auf der Taste.
    auto gehtNicht = [&](const QString &grund) {
        m_steuerung.meldeFernbefehl(grund); // das Warnzeichen sieht nur, wer aufs Pult schaut
        QJsonObject o = stand();
        o.insert(QStringLiteral("fehler"), grund);
        return Antwort{409, o};
    };
    auto sende = [&] {
        const Videobild b = m_steuerung.wahl().bild;
        if (m_ausgabeNoetig && !m_steuerung.ausgabeAktiv())
            return gehtNicht(QStringLiteral("Die Ausgabe ist nicht gestartet."));
        if (!m_steuerung.freigegeben(b) && m_steuerung.szene().form != Videoform::Leer)
            return gehtNicht(b == Videobild::Zwischenstand
                                 ? QStringLiteral("Dieser Zwischenstand ist im Steuerfenster noch nicht freigegeben.")
                                 : QStringLiteral("Das Ergebnis ist im Steuerfenster noch nicht freigegeben."));
        // Am Pult sieht man nicht, welche Runde gewählt ist.
        if (const QString jetzt = m_steuerung.laeuftAnderes();
            !jetzt.isEmpty() && (b == Videobild::Tanz || b == Videobild::Paar || b == Videobild::Einteilung))
            return gehtNicht(QStringLiteral("Es läuft: %1. Erst die Taste „Zur laufenden Runde“ drücken.").arg(jetzt));
        if (m_steuerung.sende())
            return gut();
        return gehtNicht(m_steuerung.szene().hinweis.isEmpty() ? QStringLiteral("In der Vorschau liegt nichts.")
                                                          : m_steuerung.szene().hinweis);
    };

    if (befehl.size() == 1) {
        if (was == QLatin1String("status"))
            return gut();
        if (was == QLatin1String("senden"))
            return sende();
        if (was == QLatin1String("laufend"))
            return m_steuerung.zurLaufendenRunde() ? gut() : gehtNicht(QStringLiteral("Es läuft kein Turnier."));
        if (was == QLatin1String("ausblenden")) {
            m_steuerung.nimmWeg();
            return gut();
        }
        if (was == QLatin1String("infotext")) {
            m_steuerung.setzeInfotext(angaben.queryItemValue(QStringLiteral("zeile1"), QUrl::FullyDecoded),
                                      angaben.queryItemValue(QStringLiteral("zeile2"), QUrl::FullyDecoded));
            m_steuerung.waehle(Videobild::Infotext);
            return gut();
        }
        if (was == QLatin1String("pause")) {
            const QString bis = angaben.queryItemValue(QStringLiteral("bis"), QUrl::FullyDecoded);
            const QString minuten = angaben.queryItemValue(QStringLiteral("minuten"), QUrl::FullyDecoded);
            QTime ende;
            bool gueltig = true;
            if (!bis.isEmpty()) {
                ende = QTime::fromString(bis, QStringLiteral("H:mm"));
                gueltig = ende.isValid();
            } else if (!minuten.isEmpty()) {
                const int m = minuten.toInt(&gueltig);
                gueltig = gueltig && m >= 0 && m <= 600;
                const QTime t = QTime::currentTime().addSecs(m * 60);
                ende = QTime(t.hour(), t.minute());
            }
            if (!gueltig)
                return Antwort{400, {{QStringLiteral("fehler"), QStringLiteral("Uhrzeit wie 15:30 oder Minuten von 0 bis 600 angeben.")}}};
            m_steuerung.setzePause(ende, angaben.queryItemValue(QStringLiteral("mit"), QUrl::FullyDecoded));
            m_steuerung.waehle(Videobild::Pause);
            return gut();
        }
        return unbekannt();
    }
    if (was == QLatin1String("weiter") || was == QLatin1String("zurueck"))
        return m_steuerung.blaettere(womit, was == QLatin1String("weiter") ? 1 : -1) ? gut() : unbekannt();
    if (was == QLatin1String("naechstes")) {
        // Ein Druck: War die gewählte zuletzt auf Sendung (auch wenn sie inzwischen
        // ausgeblendet ist), weiterblättern; dann senden.
        static const QList<std::pair<QString, Videobild>> felder = {
            {QStringLiteral("paar"), Videobild::Paar},           {QStringLiteral("tanz"), Videobild::Tanz},
            {QStringLiteral("offizieller"), Videobild::Offizieller}, {QStringLiteral("platz"), Videobild::Siegerehrung},
            {QStringLiteral("gruppe"), Videobild::Einteilung},
        };
        for (const auto &[feld, b] : felder)
            if (feld == womit) {
                m_steuerung.waehle(b);
                if (m_steuerung.zuletztGesendet(b))
                    m_steuerung.blaettere(feld, 1);
                return sende();
            }
        return unbekannt();
    }
    if (was == QLatin1String("ausgabe") && (womit == QLatin1String("an") || womit == QLatin1String("aus"))) {
        m_steuerung.setzeAusgabeAktiv(womit == QLatin1String("an"));
        return gut();
    }
    if (was == QLatin1String("ausgabe") && (womit == QLatin1String("sdi") || womit == QLatin1String("ndi") || womit == QLatin1String("schirme"))) {
        QString grund;
        return m_steuerung.starteWeg(womit, &grund) ? gut() : gehtNicht(grund);
    }
    if (was == QLatin1String("ecke") && (womit == QLatin1String("an") || womit == QLatin1String("aus"))) {
        m_steuerung.schalteEcke(womit == QLatin1String("an"));
        return gut();
    }
    const std::optional<Videobild> bild = bildAus(womit);
    if (!bild)
        return unbekannt();
    if (was == QLatin1String("vorschau")) {
        m_steuerung.waehle(*bild);
        return gut();
    }
    if (was == QLatin1String("umschalten") && m_steuerung.sendewahl().bild == *bild) {
        // Aus nur, wenn nichts anderes vorbereitet ist; sonst dorthin wechseln.
        m_steuerung.waehle(*bild);
        if (*bild == Videobild::Uhr || m_steuerung.szene() == m_steuerung.sendeszene()) {
            m_steuerung.nimmWeg();
            return gut();
        }
        return sende();
    }
    if (was == QLatin1String("direkt") || was == QLatin1String("umschalten")) {
        m_steuerung.waehle(*bild);
        return sende();
    }
    return unbekannt();
}

QList<std::pair<QString, QString>> VideoFernsteuerung::adressen() const
{
    // Fürs Netz die Adresse, unter der dieser Rechner dort heißt.
    QString rechner = QStringLiteral("127.0.0.1");
    if (m_netz)
        for (const QHostAddress &a : QNetworkInterface::allAddresses())
            if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback() && !a.isLinkLocal()) {
                rechner = a.toString();
                break;
            }
    const QString basis = QStringLiteral("http://%1:%2/video/%3/").arg(rechner).arg(m_port).arg(m_schluessel);
    QList<std::pair<QString, QString>> aus = {
        {tr("Auf Sendung (Vorschau übernehmen)"), basis + QStringLiteral("senden")},
        {tr("Ausblenden"), basis + QStringLiteral("ausblenden")},
        {tr("Zur laufenden Runde"), basis + QStringLiteral("laufend")},
    };
    for (const auto &[name, bild] : bildnamen())
        aus.append({tr("%1 ein/aus").arg(videobildName(bild)), basis + QStringLiteral("umschalten/") + name});
    for (const auto &[text, feld] : QList<std::pair<QString, QString>>{{tr("Nächstes Paar senden"), QStringLiteral("paar")},
                                                                       {tr("Nächsten Tanz senden"), QStringLiteral("tanz")},
                                                                       {tr("Nächsten Platz senden"), QStringLiteral("platz")},
                                                                       {tr("Nächste Gruppe senden"), QStringLiteral("gruppe")},
                                                                       {tr("Nächsten Offiziellen senden"), QStringLiteral("offizieller")}})
        aus.append({text, basis + QStringLiteral("naechstes/") + feld});
    for (const auto &[name, bild] : bildnamen())
        aus.append({tr("%1 senden").arg(videobildName(bild)), basis + QStringLiteral("direkt/") + name});
    for (const auto &[name, bild] : bildnamen())
        aus.append({tr("%1 in die Vorschau").arg(videobildName(bild)), basis + QStringLiteral("vorschau/") + name});
    const QList<std::pair<QString, QString>> felder = {
        {tr("Paar"), QStringLiteral("paar")},     {tr("Tanz"), QStringLiteral("tanz")},
        {tr("Platz"), QStringLiteral("platz")},   {tr("Offizieller"), QStringLiteral("offizieller")},
        {tr("Gruppe"), QStringLiteral("gruppe")}, {tr("Seite"), QStringLiteral("seite")},
        {tr("Runde"), QStringLiteral("runde")},
    };
    for (const auto &[text, feld] : felder) {
        aus.append({tr("%1 vor").arg(text), basis + QStringLiteral("weiter/") + feld});
        aus.append({tr("%1 zurück").arg(text), basis + QStringLiteral("zurueck/") + feld});
    }
    aus.append({tr("Infotext in die Vorschau"),
                basis + QStringLiteral("infotext?zeile1=Herzlich%20willkommen&zeile2=zweite%20Zeile")});
    aus.append({tr("Pause in die Vorschau, weiter in 10 Minuten"), basis + QStringLiteral("pause?minuten=10")});
    aus.append({tr("Pause in die Vorschau, weiter um 15:30 Uhr"), basis + QStringLiteral("pause?bis=15:30&mit=Endrunde")});
    aus.append({tr("Tanz oben links stehen lassen"), basis + QStringLiteral("ecke/an")});
    aus.append({tr("Tanz oben links wegnehmen"), basis + QStringLiteral("ecke/aus")});
    aus.append({tr("Ausgabe auf Bildschirm starten"), basis + QStringLiteral("ausgabe/an")});
    aus.append({tr("SDI starten"), basis + QStringLiteral("ausgabe/sdi")});
    aus.append({tr("NDI starten"), basis + QStringLiteral("ausgabe/ndi")});
    aus.append({tr("Key und Fill auf zwei Bildschirmen starten"), basis + QStringLiteral("ausgabe/schirme")});
    aus.append({tr("Alle Ausgaben beenden"), basis + QStringLiteral("ausgabe/aus")});
    aus.append({tr("Stand als JSON"), basis + QStringLiteral("status")});
    return aus;
}

} // namespace tz
