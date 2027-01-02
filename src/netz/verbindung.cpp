#include "netz/verbindung.h"
#include "kern/qsatz.h"

#include <QNetworkProxy>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QSet>
#include <QSslCipher>
#include <QSslConfiguration>
#include <QSslError>
#include <QSslSocket>
#include <QUrl>
#include <QWebSocket>

#include <algorithm>

namespace tz::netz {

namespace {
constexpr qint64 kMaxNachricht = 64 * 1024 * 1024; // vollständiger Abzug großer Veranstaltungen
constexpr int kAnmeldefristMs = 5000;
// R2-DS-2: Obergrenzen. Bis 30 Rechner müssen weiter gehen, auch hinter einer gemeinsamen Adresse.
constexpr int kSitzungenHoechstens = 200;
constexpr int kUnangemeldetJeAdresse = 40;
// Große Nachrichten gehen in kleinen Rahmen hinaus (für WebSocket eine Nachricht wie zuvor). Jeder angekommene Rahmen ist ein
// Lebenszeichen: Ein ganzer Stand kann auf einer langsamen Leitung länger dauern als rotAbMs.
constexpr quint64 kRahmenBytes = 16 * 1024;

// Sperrbereich in Nachrichten (2026-12-21): „bereich“, bei Turnieren zusätzlich
// „turnier“ (int) für ältere Programmstände; gelesen wird ersatzweise „turnier“.
QJsonObject sperrbereichJson(const QString &bereich)
{
    QJsonObject o;
    o[QStringLiteral("bereich")] = bereich;
    if (const auto t = turnierAusBereich(bereich))
        o[QStringLiteral("turnier")] = *t;
    return o;
}

QString sperrbereichAus(const QJsonObject &o)
{
    const QString b = o.value(QStringLiteral("bereich")).toString();
    if (!b.isEmpty())
        return b;
    const int t = o.value(QStringLiteral("turnier")).toInt();
    return t > 0 ? turnierSperrbereich(t) : QString();
}

QString klartext(const QJsonObject &o)
{
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

std::optional<QJsonObject> ausKlartext(const QString &t)
{
    const QJsonDocument d = QJsonDocument::fromJson(t.toUtf8());
    if (!d.isObject())
        return std::nullopt;
    return d.object();
}

QString zahl(quint64 v) { return QString::number(v); }
quint64 zahlAus(const QJsonValue &v) { return v.toString().toULongLong(); }

// Der Fingerabdruck des TLS-Zertifikats ist Teil von Nachweis und
// Sitzungsschlüssel (Kanalbindung gegen einen Mittelsmann).
QByteArray halloText(const QByteArray &nonceS, const QByteArray &nonceC, const QString &rechner,
                     const QString &veranstaltung, const QString &fp)
{
    return "hallo|" + nonceS + '|' + nonceC + '|' + rechner.toUtf8() + '|' + veranstaltung.toUtf8()
        + '|' + fp.toLatin1();
}

QByteArray sitzungsschluessel(const QByteArray &k, const QByteArray &nonceS, const QByteArray &nonceC,
                              const QString &fp)
{
    return hmac(k, "sitzung|" + nonceS + '|' + nonceC + '|' + fp.toLatin1());
}

QSslConfiguration tlsGrundlage()
{
    QSslConfiguration c = QSslConfiguration::defaultConfiguration();
    c.setProtocol(QSsl::TlsV1_2OrLater);
    // Keine Zertifizierungsstelle: Vertrauen über angehefteten Fingerabdruck.
    c.setPeerVerifyMode(QSslSocket::VerifyNone);
    return c;
}

// TLS-Diagnose: jeder Text einmal ins Protokoll (sonst flutet ein
// wiederholter Handshake-Fehler das Protokoll), immer als Rückgabe fürs Signal.
QString tlsText(const char *wer, const QString &was)
{
    const QString t = QSATZ("%1 [TLS-Backend %2]: %3")
                          .arg(QLatin1String(wer), QSslSocket::activeBackend(), was);
    static QSet<QString> gemeldet;
    if (!gemeldet.contains(t) && gemeldet.size() < 200) {
        gemeldet.insert(t);
        qWarning().noquote() << "Netz:" << t;
    }
    return t;
}

QString fehlerListe(const QList<QSslError> &l)
{
    QStringList s;
    for (const QSslError &e : l)
        s << e.errorString();
    return s.join(QStringLiteral("; "));
}
QJsonObject diagnoseFrage(quint64 nr)
{
    return {{QStringLiteral("typ"), QStringLiteral("diagnose")}, {QStringLiteral("nr"), zahl(nr)}};
}

// Auch ohne Protokolle antworten, sonst wartet der andere Rechner bis zum Ablauf der Frist.
// Leer, wenn dieselbe Gegenseite gerade erst gefragt hat oder ihre vorige Antwort noch nicht
// abgeholt ist: Eine Antwort hat mehrere MB, viele Fragen füllten sonst den Speicher.
QJsonObject diagnoseAntwort(const QJsonObject &frage, std::function<QByteArray()> quelle, const QWebSocket *ws, QDeadlineTimer &pause)
{
    constexpr int kPauseMs = 10'000;
    constexpr qint64 kUngelesen = 256 * 1024;
    if (!pause.hasExpired() || (ws && ws->bytesToWrite() > kUngelesen))
        quelle = nullptr;
    else
        pause.setRemainingTime(kPauseMs);
    return {{QStringLiteral("typ"), QStringLiteral("diagnoseAntwort")},
            {QStringLiteral("nr"), frage.value(QStringLiteral("nr"))},
            {QStringLiteral("daten"), QString::fromLatin1((quelle ? quelle() : QByteArray()).toBase64())}};
}

QByteArray diagnoseDaten(const QJsonObject &o)
{
    return QByteArray::fromBase64(o.value(QStringLiteral("daten")).toString().toLatin1());
}

} // namespace

// ---------------------------------------------------------------- Hauptrechner

HauptrechnerDienst::HauptrechnerDienst(QString veranstaltung, QString ich, QString name,
                                       QByteArray schluessel, const Identitaet &identitaet,
                                       Aenderungsprotokoll &protokoll, Sperrverwaltung &sperren,
                                       const Uhr &uhr, Zeiten zeiten, QObject *eltern)
    : QObject(eltern), m_veranstaltung(std::move(veranstaltung)), m_ich(std::move(ich)),
      m_name(std::move(name)), m_schluessel(std::move(schluessel)), m_protokoll(protokoll),
      m_sperren(sperren), m_uhr(uhr), m_zeiten(zeiten),
      m_server(QStringLiteral("tanzturnier-hauptrechner"), QWebSocketServer::SecureMode)
{
    setzeIdentitaet(identitaet);
    m_server.setProxy(QNetworkProxy::NoProxy); // lokales Netz: nie über einen System-Proxy lauschen
    m_server.setMaxPendingConnections(64);
    connect(&m_server, &QWebSocketServer::newConnection, this, &HauptrechnerDienst::neueVerbindung);
    // Diagnose: jeder TLS-/Handshake-Fehler ins Protokoll und als Signal.
    const auto melde = [this](const QString &was) { emit tlsFehler(tlsText("Hauptrechner", was)); };
    connect(&m_server, &QWebSocketServer::sslErrors, this,
            [melde](const QList<QSslError> &l) { melde(QStringLiteral("SSL-Fehler: %1").arg(fehlerListe(l))); });
    connect(&m_server, &QWebSocketServer::peerVerifyError, this,
            [melde](const QSslError &e) { melde(QStringLiteral("Prüffehler: %1").arg(e.errorString())); });
    connect(&m_server, &QWebSocketServer::handshakeInterruptedOnError, this,
            [melde](const QSslError &e) { melde(QSATZ("Handshake abgebrochen: %1").arg(e.errorString())); });
    connect(&m_server, &QWebSocketServer::acceptError, this, [this, melde](QAbstractSocket::SocketError) {
        melde(QStringLiteral("Annahmefehler: %1").arg(m_server.errorString()));
    });
    connect(&m_server, &QWebSocketServer::serverError, this, [this, melde](QWebSocketProtocol::CloseCode c) {
        melde(QSATZ("Serverfehler %1: %2").arg(int(c)).arg(m_server.errorString()));
    });
    connect(&m_server, &QWebSocketServer::alertSent, this,
            [melde](QSsl::AlertLevel, QSsl::AlertType, const QString &d) { melde(QSATZ("Alert gesendet: %1").arg(d)); });
    connect(&m_server, &QWebSocketServer::alertReceived, this,
            [melde](QSsl::AlertLevel, QSsl::AlertType, const QString &d) { melde(QSATZ("Alert empfangen: %1").arg(d)); });
}

HauptrechnerDienst::~HauptrechnerDienst() { stoppe(); }

void HauptrechnerDienst::setzeIdentitaet(const Identitaet &identitaet)
{
    QSslConfiguration c = tlsGrundlage();
    c.setLocalCertificate(identitaet.zertifikat);
    c.setPrivateKey(identitaet.schluessel);
    m_server.setSslConfiguration(c);
    m_fingerabdruck = identitaet.fingerabdruck();
}

bool HauptrechnerDienst::starte(const QHostAddress &adresse, quint16 port)
{
    if (m_server.isListening())
        return true;
    const QSslKey k = m_server.sslConfiguration().privateKey();
    static bool umgebungGemeldet = false; // einmal je Prozess genügt
    if (!umgebungGemeldet) {
        umgebungGemeldet = true;
        qInfo().noquote() << "Netz: Hauptrechner startet –" << tlsUmgebung() << "– Serverschlüssel:"
                          << (k.isNull() ? QStringLiteral("keiner")
                                         : (k.algorithm() == QSsl::Rsa ? QStringLiteral("RSA %1").arg(k.length())
                                                                       : QStringLiteral("EC %1").arg(k.length())));
    }
    if (!k.isNull() && k.algorithm() != QSsl::Rsa && QSslSocket::activeBackend() != QLatin1String("openssl"))
        emit tlsFehler(tlsText("Hauptrechner", QSATZ("Serverschlüssel ist kein RSA-Schlüssel; dieses Backend "
                                                              "kann ihn vermutlich nicht verwenden (Identität neu erzeugen)")));
    if (!m_server.listen(adresse, port)) {
        emit tlsFehler(tlsText("Hauptrechner", QSATZ("listen fehlgeschlagen: %1").arg(m_server.errorString())));
        return false;
    }
    return true;
}

void HauptrechnerDienst::stoppe()
{
    m_server.close();
    const auto sitzungen = m_sitzungen;
    m_sitzungen.clear();
    for (const Sitzung &s : sitzungen) {
        s.ws->disconnect(this);
        s.ws->abort();
        s.ws->deleteLater();
        if (s.angemeldet && !s.verstummt)
            emit arbeitsplatzGetrennt(s.rechner);
    }
}

QStringList HauptrechnerDienst::arbeitsplaetze() const
{
    QStringList l;
    for (const Sitzung &s : m_sitzungen)
        if (s.angemeldet && !s.verstummt)
            l.append(s.rechner);
    l.sort();
    return l;
}

void HauptrechnerDienst::verstummtePruefen()
{
    QStringList weg;
    for (Sitzung &s : m_sitzungen)
        if (s.angemeldet && !s.verstummt && m_uhr.jetztMs() - s.letzteNachricht >= m_zeiten.rotAbMs) {
            s.verstummt = true;
            weg << s.rechner;
        }
    for (const QString &r : std::as_const(weg))
        emit arbeitsplatzGetrennt(r);
}

QString HauptrechnerDienst::programmVon(const QString &rechner) const
{
    for (const Sitzung &s : m_sitzungen)
        if (s.angemeldet && s.rechner == rechner)
            return s.programm;
    return {};
}

void HauptrechnerDienst::neueVerbindung()
{
    while (m_server.hasPendingConnections()) {
        QWebSocket *ws = m_server.nextPendingConnection();
        if (!ws)
            break;
        ws->setParent(this);
        const QHostAddress adresse = ws->peerAddress();
        const auto unangemeldet = std::count_if(m_sitzungen.cbegin(), m_sitzungen.cend(), [&](const Sitzung &x) {
            return !x.angemeldet && x.ws->peerAddress() == adresse;
        });
        if (m_sitzungen.size() >= kSitzungenHoechstens || unangemeldet >= kUnangemeldetJeAdresse) {
            ws->abort();
            ws->deleteLater();
            continue;
        }
        ws->setMaxAllowedIncomingMessageSize(kMaxNachricht);
        ws->setOutgoingFrameSize(kRahmenBytes);
        Sitzung s;
        s.ws = ws;
        s.nonce = zufall(16).toHex();
        m_sitzungen.insert(ws, s);
        connect(ws, &QWebSocket::textMessageReceived, this,
                [this, ws](const QString &t) { textEmpfangen(ws, t); });
        connect(ws, &QWebSocket::textFrameReceived, this, [this, ws](const QString &, bool letzter) {
            if (!letzter)
                teilEmpfangen(ws);
        });
        connect(ws, &QWebSocket::disconnected, this, [this, ws] { getrennt(ws); });
        QJsonObject h;
        h[QStringLiteral("typ")] = QStringLiteral("herausforderung");
        h[QStringLiteral("protokoll")] = kProtokollVersion;
        h[QStringLiteral("veranstaltung")] = m_veranstaltung;
        h[QStringLiteral("rechner")] = m_ich;
        h[QStringLiteral("name")] = m_name;
        h[QStringLiteral("amtszeit")] = zahl(m_amtszeit);
        h[QStringLiteral("nonce")] = QString::fromLatin1(s.nonce);
        h[QStringLiteral("programm")] = m_programm; // vor der Anmeldung: hilft auch bei anderem Protokoll
        ws->sendTextMessage(klartext(h));
        QPointer<QWebSocket> p(ws);
        QTimer::singleShot(kAnmeldefristMs, this, [this, p] {
            if (p && m_sitzungen.contains(p) && !m_sitzungen.value(p).angemeldet)
                p->close();
        });
    }
}

void HauptrechnerDienst::getrennt(QWebSocket *ws)
{
    const auto it = m_sitzungen.find(ws);
    if (it != m_sitzungen.end()) {
        const bool war = it->angemeldet && !it->verstummt;
        const QString rechner = it->rechner;
        m_sitzungen.erase(it);
        if (war)
            emit arbeitsplatzGetrennt(rechner);
    }
    ws->deleteLater();
}

void HauptrechnerDienst::ablehnen(QWebSocket *ws, const QString &grund)
{
    QJsonObject o;
    o[QStringLiteral("typ")] = QStringLiteral("abgelehnt");
    o[QStringLiteral("grund")] = grund;
    ws->sendTextMessage(klartext(o));
    ws->close();
}

void HauptrechnerDienst::senden(QWebSocket *ws, const QJsonObject &o)
{
    auto it = m_sitzungen.find(ws);
    if (it != m_sitzungen.end() && it->angemeldet)
        ws->sendTextMessage(it->schutz.verpacken(o));
}

void HauptrechnerDienst::anAlle(const QJsonObject &o)
{
    for (auto it = m_sitzungen.begin(); it != m_sitzungen.end(); ++it)
        if (it->angemeldet)
            it->ws->sendTextMessage(it->schutz.verpacken(o));
}

void HauptrechnerDienst::lebenszeichen(Sitzung &s)
{
    m_sperren.herzschlag(s.rechner);
    s.letzteNachricht = m_uhr.jetztMs();
    if (std::exchange(s.verstummt, false))
        emit arbeitsplatzVerbunden(s.rechner, s.name);
}

// Der Arbeitsplatz sendet etwas Großes. Seine Herzschläge stehen dahinter an, ohne Antwort hielte er die Verbindung für tot.
void HauptrechnerDienst::teilEmpfangen(QWebSocket *ws)
{
    const auto it = m_sitzungen.find(ws);
    if (it == m_sitzungen.end() || !it->angemeldet)
        return;
    lebenszeichen(*it);
    if (const qint64 jetzt = m_uhr.jetztMs(); jetzt - it->letzterTeilpuls >= m_zeiten.herzschlagMs) {
        it->letzterTeilpuls = jetzt;
        senden(ws, puls());
    }
}

void HauptrechnerDienst::textEmpfangen(QWebSocket *ws, const QString &text)
{
    auto it = m_sitzungen.find(ws);
    if (it == m_sitzungen.end())
        return;
    if (!it->angemeldet) {
        const auto o = ausKlartext(text);
        if (o && o->value(QStringLiteral("typ")).toString() == QLatin1String("hallo"))
            hallo(ws, *o);
        else
            ws->close();
        return;
    }
    const auto o = it->schutz.entpacken(text);
    if (!o) {
        ws->close(QWebSocketProtocol::CloseCodePolicyViolated, QSATZ("Rahmen ungültig"));
        return;
    }
    lebenszeichen(*it);
    nachricht(ws, *o);
}

void HauptrechnerDienst::hallo(QWebSocket *ws, const QJsonObject &o)
{
    Sitzung &s = m_sitzungen[ws];
    const QString rechner = o.value(QStringLiteral("rechner")).toString();
    const QString veranstaltung = o.value(QStringLiteral("veranstaltung")).toString();
    const QByteArray nonceC = o.value(QStringLiteral("nonce")).toString().toLatin1();
    const QByteArray nachweis =
        QByteArray::fromHex(o.value(QStringLiteral("nachweis")).toString().toLatin1());
    if (veranstaltung != m_veranstaltung) {
        ablehnen(ws, QSATZ("andere Veranstaltung"));
        return;
    }
    if (rechner.isEmpty() || nonceC.size() < 32
        || !gleichKonstant(nachweis, hmac(m_schluessel, halloText(s.nonce, nonceC, rechner,
                                                                  veranstaltung, m_fingerabdruck)))) {
        emit anmeldungAbgelehnt(QSATZ("Kopplungscode falsch"));
        ablehnen(ws, QStringLiteral("kopplung"));
        return;
    }
    if (zahlAus(o.value(QStringLiteral("amtszeit"))) > m_amtszeit) {
        ablehnen(ws, QStringLiteral("veraltet")); // Arbeitsplatz kennt neueren Hauptrechner
        return;
    }
    // Ältere Sitzung desselben Rechners ablösen.
    for (auto it = m_sitzungen.begin(); it != m_sitzungen.end(); ++it) {
        if (it.key() != ws && it->angemeldet && it->rechner == rechner) {
            it->angemeldet = false;
            it->ws->close();
        }
    }
    s.schutz = Rahmenschutz(sitzungsschluessel(m_schluessel, s.nonce, nonceC, m_fingerabdruck));
    s.angemeldet = true;
    s.letzteNachricht = m_uhr.jetztMs();
    s.rechner = rechner;
    s.name = o.value(QStringLiteral("name")).toString().simplified().left(64); // steht in Fragen und im Protokoll
    s.programm = o.value(QStringLiteral("programm")).toString().left(32);
    m_sperren.herzschlag(rechner);
    QJsonObject w;
    w[QStringLiteral("typ")] = QStringLiteral("willkommen");
    w[QStringLiteral("programm")] = m_programm;
    senden(ws, w);
    abgleichen(ws, {zahlAus(o.value(QStringLiteral("stand"))),
                    zahlAus(o.value(QStringLiteral("standAmtszeit"))),
                    o.value(QStringLiteral("standOrdner")).toString()});
    senden(ws, puls());
    emit arbeitsplatzVerbunden(s.rechner, s.name);
}

void HauptrechnerDienst::abgleichen(QWebSocket *ws, const Position &p)
{
    if (m_protokoll.passt(p)) {
        QJsonArray l;
        for (const Aenderung &a : m_protokoll.ab(p.nummer))
            l.append(a.alsJson());
        QJsonObject o;
        o[QStringLiteral("typ")] = QStringLiteral("aenderungen");
        o[QStringLiteral("liste")] = l;
        senden(ws, o);
    } else {
        QJsonObject o;
        o[QStringLiteral("typ")] = QStringLiteral("abzug");
        o[QStringLiteral("abzug")] = m_protokoll.abzug().alsJson();
        senden(ws, o);
    }
}

QJsonObject HauptrechnerDienst::puls() const
{
    const Position p = m_protokoll.position();
    QJsonObject o;
    o[QStringLiteral("typ")] = QStringLiteral("puls");
    o[QStringLiteral("rechner")] = m_ich;
    o[QStringLiteral("name")] = m_name;
    o[QStringLiteral("amtszeit")] = zahl(m_amtszeit);
    o[QStringLiteral("stand")] = zahl(p.nummer);
    o[QStringLiteral("nimmtAn")] = m_annahme;
    o[QStringLiteral("sperren")] = m_sperren.alsJson();
    return o;
}

void HauptrechnerDienst::nachricht(QWebSocket *ws, const QJsonObject &o)
{
    const QString typ = o.value(QStringLiteral("typ")).toString();
    const Sitzung s = m_sitzungen.value(ws);
    if (typ == QLatin1String("herzschlag")) {
        senden(ws, puls());
    } else if (typ == QLatin1String("auftrag")) {
        auftragEmpfangen(ws, o, s);
    } else if (typ == QLatin1String("nachholen")) {
        abgleichen(ws, {zahlAus(o.value(QStringLiteral("stand"))),
                        zahlAus(o.value(QStringLiteral("standAmtszeit"))),
                        o.value(QStringLiteral("standOrdner")).toString()});
    } else if (typ == QLatin1String("sperreAnfordern")) {
        const QString b = sperrbereichAus(o);
        if (b.isEmpty())
            return;
        sperreBeantworten(ws, b);
    } else if (typ == QLatin1String("sperreFreigeben")) {
        const QString b = sperrbereichAus(o);
        m_sitzungen[ws].wartend.removeAll(b);
        if (!b.isEmpty())
            sperreFreigeben(b, s.rechner);
    } else if (typ == QLatin1String("diagnose")) {
        senden(ws, diagnoseAntwort(o, m_diagnose, ws, m_sitzungen[ws].diagnosePause));
    } else if (typ == QLatin1String("diagnoseAntwort")) {
        emit diagnoseEmpfangen(zahlAus(o.value(QStringLiteral("nr"))), s.name, diagnoseDaten(o));
    }
}

void HauptrechnerDienst::auftragEmpfangen(QWebSocket *ws, const QJsonObject &o, const Sitzung &s)
{
    auto a = Auftrag::ausJson(o.value(QStringLiteral("auftrag")).toObject());
    AnordnungsErgebnis e;
    quint64 nr = 0;
    if (!a || a->urheber != s.rechner) {
        e = {Anordnung::Ungueltig, 0, anordnungText(Anordnung::Ungueltig)};
        nr = zahlAus(o.value(QStringLiteral("auftrag")).toObject().value(QStringLiteral("auftragNr")));
    } else {
        nr = a->auftragNr;
        switch (freigabe(a->bereich, s)) {
        case Freigabe::Erlaubt: e = auftragAusfuehren(*a); break;
        case Freigabe::Offen: // bleibt im Ausgang, bis die Turnierleitung entschieden hat
            e = {Anordnung::NimmtNichtAn, 0, anordnungText(Anordnung::NimmtNichtAn)};
            break;
        case Freigabe::Verweigert:
            e = {Anordnung::Gesperrt, 0, QSATZ("Der Hauptrechner lässt diesen Rechner keine Turniere führen")};
            break;
        }
    }
    QJsonObject r;
    r[QStringLiteral("typ")] = QStringLiteral("ergebnis");
    r[QStringLiteral("auftragNr")] = zahl(nr);
    r[QStringLiteral("art")] = static_cast<int>(e.art);
    r[QStringLiteral("nummer")] = zahl(e.nummer);
    r[QStringLiteral("grund")] = e.grund;
    if (m_speicherpruefung && (e.art == Anordnung::Angenommen || e.art == Anordnung::Doppelt))
        if (const QString g = m_speicherpruefung(); !g.isEmpty())
            r[QStringLiteral("ungesichert")] = g;
    senden(ws, r);
}

HauptrechnerDienst::Freigabe HauptrechnerDienst::freigabe(const QString &bereich, const Sitzung &s) const
{
    // Wer die Sperre hält, führt das Turnier zu Ende, auch wenn die Freigabe inzwischen zurückgenommen ist.
    if (!m_freigabe || !turnierAusBereich(bereich) || (m_sperren.gesperrt(bereich) && m_sperren.inhaber(bereich) == s.rechner))
        return Freigabe::Erlaubt;
    return m_freigabe(s.rechner, s.name);
}

void HauptrechnerDienst::sperreBeantworten(QWebSocket *ws, const QString &bereich)
{
    const Sitzung s = m_sitzungen.value(ws);
    QJsonObject r = sperrbereichJson(bereich);
    // Hält es ein anderer, gibt es nichts zu entscheiden.
    const bool fremd = m_sperren.gesperrt(bereich) && m_sperren.inhaber(bereich) != s.rechner;
    const Freigabe f = fremd ? Freigabe::Erlaubt : freigabe(bereich, s);
    if (f == Freigabe::Offen) {
        if (QStringList &w = m_sitzungen[ws].wartend; !w.contains(bereich))
            w.append(bereich);
        r[QStringLiteral("typ")] = QStringLiteral("sperreFragt"); // ältere Programmstände warten einfach weiter
        senden(ws, r);
        return;
    }
    Sperrverwaltung::Ergebnis e;
    if (f == Freigabe::Erlaubt && m_vorErteilung && !m_sperren.gesperrt(bereich))
        m_vorErteilung(bereich, s.rechner);
    if (f == Freigabe::Erlaubt)
        e = sperreAnfordern(bereich, s.rechner, s.name);
    r[QStringLiteral("typ")] = QStringLiteral("sperre");
    r[QStringLiteral("erteilt")] = e.erteilt;
    r[QStringLiteral("inhaberName")] = e.inhaberName;
    if (f == Freigabe::Verweigert)
        r[QStringLiteral("verweigert")] = true;
    senden(ws, r);
}

void HauptrechnerDienst::freigabeEntschieden(const QString &rechner)
{
    for (auto it = m_sitzungen.begin(); it != m_sitzungen.end(); ++it) {
        if (!it->angemeldet || it->rechner != rechner)
            continue;
        QWebSocket *ws = it.key();
        const QStringList wartend = std::exchange(it->wartend, {});
        for (const QString &b : wartend)
            sperreBeantworten(ws, b);
        return;
    }
}

int HauptrechnerDienst::frageDiagnose(quint64 nr)
{
    anAlle(diagnoseFrage(nr));
    return static_cast<int>(arbeitsplaetze().size());
}

AnordnungsErgebnis HauptrechnerDienst::auftragAusfuehren(const Auftrag &a)
{
    if (const auto alt = m_protokoll.nummerVon(a.urheber, a.auftragNr))
        return {Anordnung::Doppelt, *alt, anordnungText(Anordnung::Doppelt)};
    if (!m_annahme)
        return {Anordnung::NimmtNichtAn, 0, anordnungText(Anordnung::NimmtNichtAn)};
    // Stand-Marke des Hauptrechners selbst (leere Nutzlast, 2026-12-21): zählt
    // den Bereichsstand eines Kopf-Ausschnitts hoch, wenn der Hauptrechner ihn
    // geändert hat – unabhängig von Sperren (er ist die maßgebliche Stelle).
    const bool marke = a.urheber == m_ich && a.nutzlast.isEmpty() && sperreVerlangt(a.bereich);
    if (const QString b = sperrbereichFuerAuftrag(a.bereich); !b.isEmpty() && !marke) {
        // Turnier (Stufe 2b): abgelehnt wird nur, wenn ein ANDERER Rechner das
        // Turnier hält. Ein freies Turnier (z. B. Turnierliste am Hauptrechner)
        // darf geändert werden; die Versionsprüfung schützt vor Veraltetem.
        // Kopf-Teil (2026-12-21): der Urheber muss die Sperre selbst halten.
        const bool fremd = m_sperren.gesperrt(b) && m_sperren.inhaber(b) != a.urheber;
        if (fremd || (sperreVerlangt(a.bereich) && !m_sperren.gesperrt(b))) {
            const bool turnier = turnierAusBereich(b).has_value();
            const QString grund =
                fremd ? (turnier ? QSATZ("Turnier ist bei %1 geöffnet")
                                 : QSATZ("wird gerade an %1 bearbeitet"))
                            .arg(m_sperren.inhaberName(b))
                      : QSATZ("Bearbeiten ist an diesem Rechner nicht (mehr) freigegeben");
            return {Anordnung::Gesperrt, 0, grund};
        }
    }
    Auftrag geprueft = a;
    if (m_pruefung) {
        if (const QString grund = m_pruefung(geprueft); !grund.isEmpty())
            return {Anordnung::Gesperrt, 0, grund};
    }
    const AnordnungsErgebnis e =
        m_protokoll.anordnen(geprueft, m_amtszeit, QDateTime::currentMSecsSinceEpoch(), m_ich);
    if (e.art == Anordnung::Angenommen) {
        const Aenderung &n = m_protokoll.aenderungen().last();
        QJsonObject o;
        o[QStringLiteral("typ")] = QStringLiteral("aenderung");
        o[QStringLiteral("aenderung")] = n.alsJson();
        anAlle(o);
        emit aenderungVerteilt(n);
    }
    return e;
}

Sperrverwaltung::Ergebnis HauptrechnerDienst::sperreAnfordern(const QString &bereich, const QString &rechner,
                                                              const QString &name)
{
    const bool vorher = m_sperren.gesperrt(bereich);
    const auto e = m_sperren.anfordern(bereich, rechner, name);
    if (e.erteilt && !vorher)
        sperrenVerteilen();
    return e;
}

bool HauptrechnerDienst::sperreFreigeben(const QString &bereich, const QString &rechner)
{
    const bool ok = m_sperren.freigeben(bereich, rechner);
    if (ok)
        sperrenVerteilen();
    return ok;
}

Sperrverwaltung::Loesung HauptrechnerDienst::sperreVonHandLoesen(const QString &bereich, bool auchAktiv)
{
    const auto l = m_sperren.vonHandLoesen(bereich, auchAktiv);
    if (l == Sperrverwaltung::Loesung::Geloest)
        sperrenVerteilen();
    return l;
}

int HauptrechnerDienst::sperrenVerfallenLassen()
{
    const QList<Sperre> weg = m_sperren.verfallenLassen(m_zeiten.sperreVerfaelltAbMs, m_ich);
    if (!weg.isEmpty())
        sperrenVerteilen();
    return static_cast<int>(weg.size());
}

void HauptrechnerDienst::sperrenVerteilen()
{
    QJsonObject o;
    o[QStringLiteral("typ")] = QStringLiteral("sperren");
    o[QStringLiteral("liste")] = m_sperren.alsJson();
    anAlle(o);
    emit sperrenGeaendert();
}

// ---------------------------------------------------------------- Arbeitsplatz

ArbeitsplatzVerbindung::ArbeitsplatzVerbindung(QString veranstaltung, QString ich, QString name,
                                               QByteArray schluessel, Aenderungsprotokoll &kopie,
                                               const Uhr &uhr, Zeiten zeiten, QObject *eltern)
    : QObject(eltern), m_veranstaltung(std::move(veranstaltung)), m_ich(std::move(ich)),
      m_name(std::move(name)), m_schluessel(std::move(schluessel)), m_kopie(kopie), m_uhr(uhr),
      m_zeiten(zeiten)
{
    m_takt.setInterval(static_cast<int>(std::max<qint64>(10, m_zeiten.herzschlagMs)));
    connect(&m_takt, &QTimer::timeout, this, &ArbeitsplatzVerbindung::takt);
    m_takt.start();
}

ArbeitsplatzVerbindung::~ArbeitsplatzVerbindung() { schliessen(); }

void ArbeitsplatzVerbindung::verbindeMit(const QString &adresse, quint16 port,
                                         const QString &fingerabdruck)
{
    // Ein nachgereichter Fingerabdruck, der dem schon geprüften entspricht,
    // erzwingt keinen neuen Aufbau.
    const bool gleichesZiel = adresse == m_adresse && port == m_port
        && (fingerabdruck == m_erwartet || (m_erwartet.isEmpty() && fingerabdruck == m_fpAktuell));
    m_adresse = adresse;
    m_port = port;
    m_erwartet = fingerabdruck;
    m_manuellGetrennt = false;
    m_kopplungGescheitert = false;
    m_andererRechner = false;
    if (!m_takt.isActive())
        m_takt.start();
    if (!gleichesZiel || !m_ws)
        neuVerbinden();
}

void ArbeitsplatzVerbindung::vergessen(const QString &hauptrechner)
{
    m_angeheftet.remove(hauptrechner);
    if (m_kopplungGescheitert && !m_manuellGetrennt) {
        m_kopplungGescheitert = false;
        neuVerbinden();
    }
}

QString ArbeitsplatzVerbindung::verschluesselung() const
{
    if (!m_ws || !m_angemeldet)
        return {};
    const QSslConfiguration c = m_ws->sslConfiguration();
    if (c.sessionCipher().isNull())
        return {};
    return c.sessionCipher().name() + QStringLiteral(" / ") + c.sessionCipher().protocolString();
}

void ArbeitsplatzVerbindung::trennen()
{
    m_manuellGetrennt = true;
    m_takt.stop();
    schliessen();
    ampelPruefen();
}

void ArbeitsplatzVerbindung::schliessen()
{
    const bool war = m_angemeldet;
    if (m_ws) {
        m_ws->disconnect(this);
        if (war)
            m_ws->flush(); // z. B. Freigabe der Sperren beim Trennen noch hinaus (2026-12-21)
        m_ws->abort();
        m_ws->deleteLater();
        m_ws = nullptr;
    }
    m_angemeldet = false;
    m_schutz = Rahmenschutz();
    if (war)
        emit angemeldetGeaendert(false);
}

void ArbeitsplatzVerbindung::neuVerbinden()
{
    schliessen();
    if (m_adresse.isEmpty() || m_port == 0)
        return;
    m_ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    m_ws->setProxy(QNetworkProxy::NoProxy); // Saalnetz: nie über den Internet-Proxy des Rechners
    m_ws->setMaxAllowedIncomingMessageSize(kMaxNachricht);
    m_ws->setOutgoingFrameSize(kRahmenBytes);
    m_ws->setSslConfiguration(tlsGrundlage());
    m_fpAktuell.clear();
    connect(m_ws, &QWebSocket::textMessageReceived, this, &ArbeitsplatzVerbindung::textEmpfangen);
    connect(m_ws, &QWebSocket::textFrameReceived, this, [this](const QString &, bool letzter) {
        if (!letzter)
            teilEmpfangen();
    });
    connect(m_ws, &QWebSocket::disconnected, this, [this] {
        schliessen();
        ampelPruefen();
    });
    // Diagnose und Backend-Unabhängigkeit: Vertrauen entsteht allein über den
    // angehefteten Fingerabdruck (geprüft bei „herausforderung“, nach dem
    // Handshake). Zertifikatsfehler – je Backend verschieden gemeldet, z. B.
    // „selbstsigniert“ bei Schannel – werden protokolliert und übergangen.
    QWebSocket *ws = m_ws;
    const auto melde = [this](const QString &was) { emit tlsFehler(tlsText("Arbeitsplatz", was)); };
    connect(ws, &QWebSocket::sslErrors, this, [ws, melde](const QList<QSslError> &l) {
        melde(QSATZ("SSL-Fehler (übergangen, Anheften entscheidet): %1").arg(fehlerListe(l)));
        ws->ignoreSslErrors();
    });
    connect(ws, &QWebSocket::errorOccurred, this, [ws, melde](QAbstractSocket::SocketError e) {
        if (e != QAbstractSocket::RemoteHostClosedError)
            melde(QSATZ("Verbindungsfehler %1: %2").arg(int(e)).arg(ws->errorString()));
    });
    connect(ws, &QWebSocket::handshakeInterruptedOnError, this,
            [melde](const QSslError &e) { melde(QSATZ("Handshake abgebrochen: %1").arg(e.errorString())); });
    connect(ws, &QWebSocket::alertReceived, this,
            [melde](QSsl::AlertLevel, QSsl::AlertType, const QString &d) { melde(QSATZ("Alert empfangen: %1").arg(d)); });
    m_letzterVersuch = m_uhr.jetztMs();
    const QString host = m_adresse.contains(QLatin1Char(':'))
        ? QLatin1Char('[') + m_adresse + QLatin1Char(']') : m_adresse;
    m_ws->open(QUrl(QStringLiteral("wss://%1:%2/").arg(host).arg(m_port)));
}

void ArbeitsplatzVerbindung::takt()
{
    const qint64 jetzt = m_uhr.jetztMs();
    if (m_angemeldet && m_ampel == Ampelfarbe::Rot && ampel() == Ampelfarbe::Rot && jetzt - m_letzterVersuch >= m_zeiten.rotAbMs) {
        // Seit mindestens einem Takt rot: Nach längerer Funkstille wartet TCP mit der Wiederholung immer länger, im
        // schlechtesten Fall Minuten. Eine neue Verbindung steht sofort, sobald die Strecke wieder da ist.
        neuVerbinden();
    } else if (m_angemeldet) {
        QJsonObject o;
        o[QStringLiteral("typ")] = QStringLiteral("herzschlag");
        o[QStringLiteral("stand")] = zahl(m_kopie.position().nummer);
        senden(o);
    } else if (!m_manuellGetrennt && !m_kopplungGescheitert && !m_adresse.isEmpty()) {
        const qint64 seit = jetzt - m_letzterVersuch;
        // Hängender Aufbau (z. B. WLAN weg) wird nach rotAbMs neu versucht.
        if (seit >= (m_andererRechner ? m_zeiten.rotAbMs : m_zeiten.wiederverbindenMs) && (!m_ws || seit >= m_zeiten.rotAbMs))
            neuVerbinden();
    }
    ampelPruefen();
}

Ampelfarbe ArbeitsplatzVerbindung::ampel() const
{
    AmpelEingabe e;
    e.verbunden = m_angemeldet;
    e.msSeitLetzterAntwort = msSeitLebenszeichen();
    e.lokalerStand = m_kopie.position().nummer;
    e.standHauptrechner = m_standHR;
    const Ampelfarbe f = tz::netz::ampel(e, m_zeiten);
    // Es kommt etwas Großes: verbunden, aber der Stand hier ist noch nicht der neueste.
    return f == Ampelfarbe::Gruen && m_uhr.jetztMs() - m_letzteAntwort >= m_zeiten.gelbAbMs ? Ampelfarbe::Gelb : f;
}

void ArbeitsplatzVerbindung::ampelPruefen()
{
    const Ampelfarbe f = ampel();
    if (f != m_ampel) {
        m_ampel = f;
        emit ampelGeaendert(f);
    }
}

void ArbeitsplatzVerbindung::senden(const QJsonObject &o)
{
    if (m_ws && m_angemeldet)
        m_ws->sendTextMessage(m_schutz.verpacken(o));
}

void ArbeitsplatzVerbindung::ablehnungBehandeln(const QString &grund)
{
    if (grund == QLatin1String("kopplung") || grund == QLatin1String("andere Veranstaltung")
        || grund == QLatin1String("fingerabdruck"))
        m_kopplungGescheitert = true; // erst nach neuem verbindeMit wieder versuchen
    emit anmeldungAbgelehnt(grund);
    schliessen();
}

void ArbeitsplatzVerbindung::textEmpfangen(const QString &text)
{
    if (!m_angemeldet) {
        if (!m_schutz.aktiv() || text.startsWith(QLatin1Char('{')))
            herausgefordert(text);
        else
            willkommen(text);
        return;
    }
    const auto o = m_schutz.entpacken(text);
    if (!o) {
        schliessen();
        return;
    }
    m_letzteAntwort = m_letztesLebenszeichen = m_uhr.jetztMs();
    nachricht(*o);
    ampelPruefen();
}

void ArbeitsplatzVerbindung::herausgefordert(const QString &text)
{
    const auto o = ausKlartext(text);
    if (!o) {
        schliessen();
        return;
    }
    const QString typ = o->value(QStringLiteral("typ")).toString();
    if (typ == QLatin1String("abgelehnt")) {
        ablehnungBehandeln(o->value(QStringLiteral("grund")).toString());
        return;
    }
    if (typ != QLatin1String("herausforderung") || m_schutz.aktiv()) {
        schliessen();
        return;
    }
    if (o->value(QStringLiteral("veranstaltung")).toString() != m_veranstaltung) {
        ablehnungBehandeln(QSATZ("andere Veranstaltung"));
        return;
    }
    const quint64 amtszeit = zahlAus(o->value(QStringLiteral("amtszeit")));
    if (amtszeit < m_hoechsteAmtszeit) {
        schliessen(); // veralteter Hauptrechner: nicht folgen
        return;
    }
    const QString rechner = o->value(QStringLiteral("rechner")).toString();
    const QString name = o->value(QStringLiteral("name")).toString().left(64);
    const QString fp = geprueftesZertifikat(rechner, name);
    if (fp.isEmpty())
        return;
    m_fpAktuell = fp;
    m_amtszeitHR = amtszeit;
    m_hrRechner = rechner;
    m_hrName = name;
    // Erst jetzt, damit die Programmversion vom richtigen Rechner stammt. Bis hierher
    // muss die Herausforderung in jeder Protokollversion gleich bleiben.
    if (o->value(QStringLiteral("protokoll")).toInt() != kProtokollVersion) {
        if (const QString p = o->value(QStringLiteral("programm")).toString().left(32); !p.isEmpty())
            emit programmGemeldet(p, false);
        ablehnungBehandeln(QSATZ("andere Protokollversion"));
        return;
    }
    halloSenden(o->value(QStringLiteral("nonce")).toString().toLatin1());
}

// Fingerabdruck des Hauptrechners; leer, wenn ihm nicht zu trauen ist (dann schon gemeldet und getrennt).
QString ArbeitsplatzVerbindung::geprueftesZertifikat(const QString &rechner, const QString &name)
{
    // Zertifikat prüfen: angehefteter oder angekündigter Fingerabdruck.
    const QString fp = fingerabdruck(m_ws->sslConfiguration().peerCertificate());
    const QString angeheftet = m_angeheftet.value(rechner);
    const QString soll = !angeheftet.isEmpty() ? angeheftet : m_erwartet;
    if (fp.isEmpty())
        emit tlsFehler(tlsText("Arbeitsplatz", QSATZ("kein Zertifikat des Hauptrechners verfügbar")));
    if (fp.isEmpty() || (!soll.isEmpty() && soll != fp)) {
        if (angeheftet.isEmpty() && !m_angemeldetBei.isEmpty() && rechner != m_angemeldetBei) {
            m_andererRechner = true;
            emit andererRechnerAntwortet(rechner, name);
            schliessen();
            return {};
        }
        emit fingerabdruckAbgelehnt(rechner, soll, fp);
        ablehnungBehandeln(QStringLiteral("fingerabdruck"));
        return {};
    }
    return fp;
}

void ArbeitsplatzVerbindung::halloSenden(const QByteArray &nonceS)
{
    const QByteArray nonceC = zufall(16).toHex();
    const Position p = m_kopie.position();
    QJsonObject h;
    h[QStringLiteral("typ")] = QStringLiteral("hallo");
    h[QStringLiteral("rechner")] = m_ich;
    h[QStringLiteral("name")] = m_name;
    h[QStringLiteral("programm")] = m_programm;
    h[QStringLiteral("veranstaltung")] = m_veranstaltung;
    h[QStringLiteral("amtszeit")] = zahl(m_hoechsteAmtszeit);
    h[QStringLiteral("stand")] = zahl(p.nummer);
    h[QStringLiteral("standAmtszeit")] = zahl(p.amtszeit);
    h[QStringLiteral("standOrdner")] = p.ordner;
    h[QStringLiteral("nonce")] = QString::fromLatin1(nonceC);
    h[QStringLiteral("nachweis")] = QString::fromLatin1(
        hmac(m_schluessel, halloText(nonceS, nonceC, m_ich, m_veranstaltung, m_fpAktuell)).toHex());
    m_ws->sendTextMessage(klartext(h));
    m_schutz = Rahmenschutz(sitzungsschluessel(m_schluessel, nonceS, nonceC, m_fpAktuell));
}

void ArbeitsplatzVerbindung::willkommen(const QString &text)
{
    const auto o = m_schutz.entpacken(text);
    if (!o || o->value(QStringLiteral("typ")).toString() != QLatin1String("willkommen")) {
        ablehnungBehandeln(QSATZ("Hauptrechner kennt den Kopplungscode nicht"));
        m_kopplungGescheitert = true;
        return;
    }
    m_angemeldet = true;
    m_andererRechner = false;
    m_angemeldetBei = m_hrRechner;
    m_letzteAntwort = m_letztesLebenszeichen = m_uhr.jetztMs();
    if (!m_angeheftet.contains(m_hrRechner)) {
        // Kopplung bestätigt diesen Fingerabdruck (Kanalbindung): anheften.
        m_angeheftet.insert(m_hrRechner, m_fpAktuell);
        emit fingerabdruckAngeheftet(m_hrRechner, m_fpAktuell);
    }
    m_hoechsteAmtszeit = std::max(m_hoechsteAmtszeit, m_amtszeitHR);
    if (const QString p = o->value(QStringLiteral("programm")).toString().left(32); !p.isEmpty())
        emit programmGemeldet(p, true); // vor angemeldetGeaendert
    for (Eintrag &e : m_ausgang)
        e.gesendet = false; // neue Sitzung: alles noch einmal (Doppelte erkennt der HR)
    // Stufe 2b: gehaltene Sperren zuerst erneut anfordern (gleicher Rechner:
    // wird wieder erteilt, solange sie nicht verfallen oder vergeben ist).
    QStringList gew = m_gewuenscht.values();
    std::sort(gew.begin(), gew.end());
    for (const QString &b : std::as_const(gew)) {
        QJsonObject s = sperrbereichJson(b);
        s[QStringLiteral("typ")] = QStringLiteral("sperreAnfordern");
        senden(s);
    }
    geisterFreigeben(); // Stand der Sperren aus der letzten Sitzung
    emit angemeldetGeaendert(true);
    ausgangSenden();
    ampelPruefen();
}

void ArbeitsplatzVerbindung::teilEmpfangen()
{
    if (!m_angemeldet)
        return;
    const qint64 jetzt = m_letztesLebenszeichen = m_uhr.jetztMs();
    if (jetzt - m_letzterTeilpuls >= m_zeiten.herzschlagMs) { // auch der Rollenautomat soll ihn nicht für verloren halten
        m_letzterTeilpuls = jetzt;
        emit puls(hauptrechner());
    }
    ampelPruefen();
}

HauptrechnerInfo ArbeitsplatzVerbindung::hauptrechner() const
{
    HauptrechnerInfo h;
    h.rechner = m_hrRechner;
    h.name = m_hrName;
    h.adresse = m_adresse;
    h.port = m_port;
    h.amtszeit = m_amtszeitHR;
    h.stand = m_standHR;
    h.nimmtAn = m_hrNimmtAn;
    h.fingerabdruck = m_fpAktuell;
    return h;
}

int ArbeitsplatzVerbindung::frageDiagnose(quint64 nr)
{
    senden(diagnoseFrage(nr));
    return m_ws && m_angemeldet ? 1 : 0;
}

void ArbeitsplatzVerbindung::nachricht(const QJsonObject &o)
{
    const QString typ = o.value(QStringLiteral("typ")).toString();
    if (typ == QLatin1String("diagnose"))
        senden(diagnoseAntwort(o, m_diagnose, m_ws, m_diagnosePause));
    else if (typ == QLatin1String("diagnoseAntwort"))
        emit diagnoseEmpfangen(zahlAus(o.value(QStringLiteral("nr"))), m_hrName, diagnoseDaten(o));
    if (typ == QLatin1String("puls")) {
        pulsEmpfangen(o);
    } else if (typ == QLatin1String("aenderungen")) {
        for (const QJsonValue &v : o.value(QStringLiteral("liste")).toArray())
            if (auto a = Aenderung::ausJson(v.toObject()))
                uebernehmeEine(*a);
    } else if (typ == QLatin1String("aenderung")) {
        if (auto a = Aenderung::ausJson(o.value(QStringLiteral("aenderung")).toObject()))
            uebernehmeEine(*a);
    } else if (typ == QLatin1String("abzug")) {
        if (auto z = Abzug::ausJson(o.value(QStringLiteral("abzug")).toObject())) {
            const QList<Aenderung> verwaist = m_kopie.uebernehmeAbzug(*z);
            m_uebernahmeliste.append(verwaist);
            emit abzugEmpfangen(verwaist);
        }
    } else if (typ == QLatin1String("ergebnis")) {
        ergebnisEmpfangen(o);
    } else if (typ == QLatin1String("sperre")) {
        sperreEmpfangen(o);
    } else if (typ == QLatin1String("sperreFragt")) {
        emit freigabeOffen(sperrbereichAus(o), false);
    } else if (typ == QLatin1String("sperren")) {
        m_sperren = o.value(QStringLiteral("liste")).toArray();
        emit sperrenGeaendert();
        geisterFreigeben();
    }
}

void ArbeitsplatzVerbindung::pulsEmpfangen(const QJsonObject &o)
{
    m_standHR = zahlAus(o.value(QStringLiteral("stand")));
    m_amtszeitHR = zahlAus(o.value(QStringLiteral("amtszeit")));
    const bool vorher = m_hrNimmtAn;
    m_hrNimmtAn = o.value(QStringLiteral("nimmtAn")).toBool();
    const QJsonArray sp = o.value(QStringLiteral("sperren")).toArray();
    if (sp != m_sperren) {
        m_sperren = sp;
        emit sperrenGeaendert();
        geisterFreigeben();
    }
    HauptrechnerInfo h = hauptrechner();
    h.rechner = o.value(QStringLiteral("rechner")).toString();
    h.name = o.value(QStringLiteral("name")).toString();
    emit puls(h);
    if (m_hrNimmtAn && !vorher)
        ausgangSenden();
    if (m_kopie.position().nummer < m_standHR)
        sendeNachholen(); // verlorene Einzeländerung nachholen
}

void ArbeitsplatzVerbindung::ergebnisEmpfangen(const QJsonObject &o)
{
    const quint64 nr = zahlAus(o.value(QStringLiteral("auftragNr")));
    const auto art = static_cast<Anordnung>(o.value(QStringLiteral("art")).toInt());
    for (qsizetype i = 0; i < m_ausgang.size(); ++i) {
        if (m_ausgang[i].a.auftragNr != nr)
            continue;
        if (art == Anordnung::NimmtNichtAn) {
            m_ausgang[i].gesendet = false; // bleibt im Ausgang
            m_hrNimmtAn = false;
        } else if (art == Anordnung::Angenommen || art == Anordnung::Doppelt) {
            m_ausgang.removeAt(i);
            emit auftragErledigt(nr, zahlAus(o.value(QStringLiteral("nummer"))), o.value(QStringLiteral("ungesichert")).toString());
        } else {
            const Auftrag a = m_ausgang.takeAt(i).a;
            const QString grund = o.value(QStringLiteral("grund")).toString();
            m_abgelehnt.append({a, grund}); // Prüfliste, nichts geht still verloren
            emit auftragAbgelehnt(a, grund);
        }
        break;
    }
}

void ArbeitsplatzVerbindung::sperreEmpfangen(const QJsonObject &o)
{
    const QString b = sperrbereichAus(o);
    const bool erteilt = o.value(QStringLiteral("erteilt")).toBool();
    if (!erteilt)
        m_gewuenscht.remove(b);
    if (o.value(QStringLiteral("verweigert")).toBool())
        emit freigabeOffen(b, true);
    emit sperreBeantwortet(b, erteilt, o.value(QStringLiteral("inhaberName")).toString());
}

// Geistersperre (2026-12-21): Sperren, die der Hauptrechner diesem Rechner
// zuschreibt, die hier aber nicht (mehr) gewünscht sind – etwa weil die
// Freigabe ohne Verbindung nicht hinausging –, werden freigegeben.
void ArbeitsplatzVerbindung::geisterFreigeben()
{
    if (!m_angemeldet)
        return;
    for (const QJsonValue &v : std::as_const(m_sperren)) {
        const QJsonObject s = v.toObject();
        if (s.value(QStringLiteral("inhaber")).toString() != m_ich)
            continue;
        QString b = s.value(QStringLiteral("bereich")).toString();
        if (b.isEmpty() && s.value(QStringLiteral("turnier")).toInt() > 0)
            b = turnierSperrbereich(s.value(QStringLiteral("turnier")).toInt());
        if (b.isEmpty() || m_gewuenscht.contains(b))
            continue;
        QJsonObject o = sperrbereichJson(b);
        o[QStringLiteral("typ")] = QStringLiteral("sperreFreigeben");
        senden(o);
    }
}

void ArbeitsplatzVerbindung::sendeNachholen()
{
    const Position p = m_kopie.position();
    QJsonObject o;
    o[QStringLiteral("typ")] = QStringLiteral("nachholen");
    o[QStringLiteral("stand")] = zahl(p.nummer);
    o[QStringLiteral("standAmtszeit")] = zahl(p.amtszeit);
    o[QStringLiteral("standOrdner")] = p.ordner;
    senden(o);
}

void ArbeitsplatzVerbindung::uebernehmeEine(const Aenderung &a)
{
    switch (m_kopie.uebernehmen(a)) {
    case Aenderungsprotokoll::Uebernahme::Uebernommen:
        emit aenderungEmpfangen(a);
        break;
    case Aenderungsprotokoll::Uebernahme::Luecke:
    case Aenderungsprotokoll::Uebernahme::Abweichung:
        sendeNachholen(); // Hauptrechner liefert Rest oder vollständigen Abzug
        break;
    case Aenderungsprotokoll::Uebernahme::SchonVorhanden:
    case Aenderungsprotokoll::Uebernahme::FremdeVeranstaltung:
        break;
    }
}

quint64 ArbeitsplatzVerbindung::auftrag(const QString &bereich, const QByteArray &nutzlast,
                                         qint64 erwartet)
{
    quint64 nr = std::max(m_letzteNr, m_kopie.hoechsterAuftrag(m_ich));
    for (const Eintrag &e : std::as_const(m_ausgang))
        nr = std::max(nr, e.a.auftragNr);
    for (const auto &p : std::as_const(m_abgelehnt))
        nr = std::max(nr, p.first.auftragNr);
    m_letzteNr = ++nr;
    Auftrag a;
    a.urheber = m_ich;
    a.urheberName = m_name;
    a.auftragNr = nr;
    a.bereich = bereich;
    a.erwarteterBereichsstand = erwartet;
    a.nutzlast = nutzlast;
    m_ausgang.append({a, false});
    ausgangSenden();
    return nr;
}

QList<Auftrag> ArbeitsplatzVerbindung::ausgang() const
{
    QList<Auftrag> l;
    for (const Eintrag &e : m_ausgang)
        l.append(e.a);
    return l;
}

QList<Auftrag> ArbeitsplatzVerbindung::ausgangEntnehmen()
{
    QList<Auftrag> l = ausgang();
    m_ausgang.clear();
    return l;
}

void ArbeitsplatzVerbindung::ausgangSenden()
{
    if (!m_angemeldet || !m_hrNimmtAn)
        return;
    for (Eintrag &e : m_ausgang) {
        if (e.gesendet)
            continue;
        QJsonObject o;
        o[QStringLiteral("typ")] = QStringLiteral("auftrag");
        o[QStringLiteral("auftrag")] = e.a.alsJson();
        senden(o);
        e.gesendet = true;
    }
}

void ArbeitsplatzVerbindung::sperreAnfordern(const QString &bereich)
{
    m_gewuenscht.insert(bereich);
    if (!m_angemeldet)
        return; // wird nach dem Anmelden angefordert
    QJsonObject o = sperrbereichJson(bereich);
    o[QStringLiteral("typ")] = QStringLiteral("sperreAnfordern");
    senden(o);
}

void ArbeitsplatzVerbindung::sperreFreigeben(const QString &bereich)
{
    m_gewuenscht.remove(bereich);
    if (!m_angemeldet)
        return; // geht nach dem nächsten Anmelden hinaus (geisterFreigeben)
    QJsonObject o = sperrbereichJson(bereich);
    o[QStringLiteral("typ")] = QStringLiteral("sperreFreigeben");
    senden(o);
}

} // namespace tz::netz
