#include "videofernsteuerung.h"

#include "videoausgabe.h"
#include "videobrowser.h"
#include "videotasten.h"
#include "sprache.h"

#include <QHostAddress>
#include <QBuffer>
#include <QFile>
#include <QJsonArray>
#include <QRandomGenerator>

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
    auto antworte = [this](const QString &schluessel, const QStringList &befehl, const HttpAnfrage &anfrage) {
        if (m_schluessel.isEmpty() || schluessel != m_schluessel)
            return HttpAntwort(HttpStatus::Forbidden);
        const Antwort a = fuehreAus(befehl, anfrage.query());
        return HttpAntwort(a.inhalt, static_cast<HttpStatus>(a.status));
    };
    m_http.setzeStandardkopf("Cache-Control", "no-store");
    m_http.setzeStandardkopf("Referrer-Policy", "no-referrer"); // der Schlüssel steht in der Adresse
    m_http.setzeStandardkopf("X-Content-Type-Options", "nosniff");
    m_http.setzeStandardkopf("X-Frame-Options", "DENY");
    // Vor den Befehlen: Seite und Bilder sind kein JSON.
    m_http.route(QStringLiteral("/video/<arg>/bedienen"), HttpMethode::Get, [this](const QString &s) {
        QFile f(QStringLiteral(":/videoweb/bedienen.html"));
        if (m_schluessel.isEmpty() || s != m_schluessel || !f.open(QIODevice::ReadOnly))
            return HttpAntwort(HttpStatus::Forbidden);
        HttpAntwort a("text/html; charset=utf-8", f.readAll());
        a.setzeKopf("Content-Security-Policy", "default-src 'none'; img-src 'self' data:; connect-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline'");
        return a;
    });
    m_http.route(QStringLiteral("/video/<arg>/bild/<arg>"), HttpMethode::Get, [this](const QString &s, const QString &welches) {
        if (m_schluessel.isEmpty() || s != m_schluessel)
            return HttpAntwort(HttpStatus::Forbidden);
        const bool sendung = welches == QLatin1String("sendung");
        if (!sendung && welches != QLatin1String("vorschau"))
            return HttpAntwort(HttpStatus::NotFound);
        QByteArray png;
        QBuffer puffer(&png);
        puffer.open(QIODevice::WriteOnly);
        m_steuerung.fernbild(sendung, QSize(960, 540)).save(&puffer, "PNG", 80);
        return HttpAntwort("image/png", png);
    });
    m_http.route(QStringLiteral("/video/<arg>/<arg>"), HttpMethode::Get,
                 [antworte](const QString &s, const QString &a, const HttpAnfrage &r) {
                     return antworte(s, {a}, r);
                 });
    m_http.route(QStringLiteral("/video/<arg>/<arg>/<arg>"), HttpMethode::Get,
                 [antworte](const QString &s, const QString &a, const QString &b, const HttpAnfrage &r) {
                     return antworte(s, {a, b}, r);
                 });
}

bool VideoFernsteuerung::starte(quint16 port, bool netz)
{
    if (!m_http.oeffne(netz ? QHostAddress(QHostAddress::AnyIPv4) : QHostAddress(QHostAddress::LocalHost), port))
        return false;
    m_netz = netz;
    m_port = m_http.port();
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

QJsonObject VideoFernsteuerung::seitenstand() const
{
    QJsonObject o = stand();
    o.insert(QStringLiteral("nummern"), QJsonObject{{QStringLiteral("vorschau"), QString::number(m_steuerung.fernnummer(false))},
                                                   {QStringLiteral("sendung"), QString::number(m_steuerung.fernnummer(true))}});
    o.insert(QStringLiteral("sprache"), aktiveSprache() == Oberflaechensprache::Englisch ? QStringLiteral("en") : QStringLiteral("de"));
    o.insert(QStringLiteral("blaetterfeld"), m_steuerung.blaetterfeld());
    o.insert(QStringLiteral("testbild"), m_steuerung.testbildAn());
    o.insert(QStringLiteral("rot"), QJsonArray::fromStringList(m_steuerung.rotHinweise()));
    o.insert(QStringLiteral("gelb"), QJsonArray::fromStringList(m_steuerung.gelbHinweise()));
    QJsonArray bilder; // Kennung, Name, was fehlt (leer = verfügbar), Gruppe
    for (const Videoknopfgruppe &g : videoknopfgruppen())
        for (const Videobild bild : g.bilder)
            bilder << QJsonArray{nameVon(bild), videobildName(bild), m_steuerung.fehltFuer(bild), g.name};
    o.insert(QStringLiteral("bilder"), bilder);
    QJsonArray listen;
    for (const VideoSteuerung::Fernliste &l : m_steuerung.fernlisten())
        listen << QJsonObject{{QStringLiteral("feld"), l.feld}, {QStringLiteral("name"), l.name},
                              {QStringLiteral("eintraege"), QJsonArray::fromStringList(l.eintraege)},
                              {QStringLiteral("gewaehlt"), l.gewaehlt}, {QStringLiteral("anzahl"), l.anzahl}};
    o.insert(QStringLiteral("listen"), listen);
    if (const VideoSteuerung::Rueckfrage f = m_steuerung.rueckfrage(); !f.marke.isEmpty())
        o.insert(QStringLiteral("rueckfrage"), QJsonObject{{QStringLiteral("text"), f.text}, {QStringLiteral("zusatz"), f.zusatz},
                                                          {QStringLiteral("marke"), m_freigabeErlaubt ? f.marke : QString()}});
    return o;
}

namespace {

VideoFernsteuerung::Antwort unbekannt()
{
    return {404, {{QStringLiteral("fehler"), QStringLiteral("Unbekannter Befehl.")}}};
}

} // namespace

VideoFernsteuerung::Antwort VideoFernsteuerung::gut(bool seite) const { return {200, seite ? seitenstand() : stand()}; }

// 409: Das Stream Deck zeigt dann ein Warnzeichen auf der Taste.
VideoFernsteuerung::Antwort VideoFernsteuerung::gehtNicht(bool seite, const QString &grund)
{
    m_steuerung.meldeFernbefehl(grund); // das Warnzeichen sieht nur, wer aufs Pult schaut
    QJsonObject o = seite ? seitenstand() : stand();
    o.insert(QStringLiteral("fehler"), grund);
    return Antwort{409, o};
}

VideoFernsteuerung::Antwort VideoFernsteuerung::sende(bool seite)
{
    const Videobild b = m_steuerung.wahl().bild;
    if (m_ausgabeNoetig && !m_steuerung.ausgabeAktiv())
        return gehtNicht(seite, QStringLiteral("Die Ausgabe ist nicht gestartet."));
    if (!m_steuerung.freigegeben(b) && m_steuerung.szene().form != Videoform::Leer)
        return gehtNicht(seite, b == Videobild::Tanzpunkte
                             ? QStringLiteral("Das Ergebnis nach diesem Tanz ist im Steuerfenster noch nicht freigegeben.")
                         : b == Videobild::Zwischenstand
                             ? QStringLiteral("Dieser Zwischenstand ist im Steuerfenster noch nicht freigegeben.")
                             : QStringLiteral("Das Ergebnis ist im Steuerfenster noch nicht freigegeben."));
    // Am Pult sieht man nicht, welche Runde gewählt ist.
    if (const QString jetzt = m_steuerung.laeuftAnderes();
        !jetzt.isEmpty() && (b == Videobild::Tanz || b == Videobild::Paar || b == Videobild::Einteilung))
        return gehtNicht(seite, QStringLiteral("Es läuft: %1. Erst die Taste „Zur laufenden Runde“ drücken.").arg(jetzt));
    if (m_steuerung.sende())
        return gut(seite);
    return gehtNicht(seite, m_steuerung.szene().hinweis.isEmpty() ? QStringLiteral("In der Vorschau liegt nichts.")
                                                      : m_steuerung.szene().hinweis);
}

VideoFernsteuerung::Antwort VideoFernsteuerung::fuehreAus(const QStringList &befehl, const QUrlQuery &angaben)
{
    const QString was = befehl.value(0);
    const QString womit = befehl.value(1);
    const bool seite = angaben.hasQueryItem(QStringLiteral("seite")); // Befehl der Bedienseite
    if (befehl.size() == 1)
        return einzelbefehl(was, angaben, seite);
    if (was == QLatin1String("weiter") || was == QLatin1String("zurueck"))
        return m_steuerung.blaettere(womit, was == QLatin1String("weiter") ? 1 : -1) ? gut(seite) : unbekannt();
    if (was == QLatin1String("waehlen")) {
        bool zahl = false;
        const int nr = angaben.queryItemValue(QStringLiteral("eintrag")).toInt(&zahl);
        return zahl && m_steuerung.waehleEintrag(womit, nr) ? gut(seite) : gehtNicht(seite, QStringLiteral("Diesen Eintrag gibt es nicht mehr."));
    }
    if (was == QLatin1String("naechstes"))
        return naechstes(womit, seite);
    if (const std::optional<Antwort> a = schalte(was, womit, seite))
        return *a;
    const std::optional<Videobild> bild = bildAus(womit);
    return bild ? bildbefehl(was, *bild, seite) : unbekannt();
}

// Befehle ohne Zusatz: /video/<schlüssel>/<was>
VideoFernsteuerung::Antwort VideoFernsteuerung::einzelbefehl(const QString &was, const QUrlQuery &angaben, bool seite)
{
    if (was == QLatin1String("status"))
        return gut(seite);
    if (was == QLatin1String("senden") || was == QLatin1String("freigeben"))
        return sendeVorschau(was, angaben, seite);
    if (was == QLatin1String("startnummer")) {
        const int nr = angaben.queryItemValue(QStringLiteral("nr")).toInt();
        return m_steuerung.waehleStartnummer(nr) ? gut(seite) : gehtNicht(seite, QStringLiteral("Startnummer %1 ist nicht in dieser Runde.").arg(nr));
    }
    if (was == QLatin1String("laufend"))
        return m_steuerung.zurLaufendenRunde() ? gut(seite) : gehtNicht(seite, QStringLiteral("Es läuft kein Turnier."));
    if (was == QLatin1String("ausblenden")) {
        m_steuerung.nimmWeg();
        return gut(seite);
    }
    if (was == QLatin1String("infotext")) {
        m_steuerung.setzeInfotext(angaben.queryItemValue(QStringLiteral("zeile1"), QUrl::FullyDecoded),
                                  angaben.queryItemValue(QStringLiteral("zeile2"), QUrl::FullyDecoded));
        m_steuerung.waehle(Videobild::Infotext);
        return gut(seite);
    }
    if (was == QLatin1String("pause"))
        return pause(angaben, seite);
    return unbekannt();
}

// „senden“ und „freigeben“
VideoFernsteuerung::Antwort VideoFernsteuerung::sendeVorschau(const QString &was, const QUrlQuery &angaben, bool seite)
{
    // Die Bedienseite nennt das Bild, das der Bediener vor sich hat. Hat inzwischen
    // jemand am Steuerfenster etwas anderes gewählt, geht es nicht hinaus.
    if (const QString nr = angaben.queryItemValue(QStringLiteral("nummer"));
        !nr.isEmpty() && nr != QString::number(m_steuerung.fernnummer(false)))
        return gehtNicht(seite, QStringLiteral("Die Vorschau hat sich inzwischen geändert. Bitte ansehen und noch einmal senden."));
    if (was == QLatin1String("senden"))
        return sende(seite);
    if (!m_freigabeErlaubt)
        return gehtNicht(seite, QStringLiteral("Ergebnisse gibt nur das Steuerfenster frei."));
    if (m_ausgabeNoetig && !m_steuerung.ausgabeAktiv())
        return gehtNicht(seite, QStringLiteral("Die Ausgabe ist nicht gestartet."));
    return m_steuerung.gibFreiUndSende(angaben.queryItemValue(QStringLiteral("marke")))
        ? gut(seite) : gehtNicht(seite, QStringLiteral("Die Vorschau oder das Ergebnis hat sich geändert. Bitte prüfen und noch einmal senden."));
}

VideoFernsteuerung::Antwort VideoFernsteuerung::pause(const QUrlQuery &angaben, bool seite)
{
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
    return gut(seite);
}

VideoFernsteuerung::Antwort VideoFernsteuerung::naechstes(const QString &womit, bool seite)
{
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
            return sende(seite);
        }
    return unbekannt();
}

// Ausgabe und Ecktafel; nichts, wenn es keiner dieser Befehle ist.
std::optional<VideoFernsteuerung::Antwort> VideoFernsteuerung::schalte(const QString &was, const QString &womit, bool seite)
{
    if (was == QLatin1String("ausgabe") && (womit == QLatin1String("an") || womit == QLatin1String("aus"))) {
        m_steuerung.setzeAusgabeAktiv(womit == QLatin1String("an"));
        return gut(seite);
    }
    if (was == QLatin1String("ausgabe") && (womit == QLatin1String("sdi") || womit == QLatin1String("ndi") || womit == QLatin1String("omt") || womit == QLatin1String("browser") || womit == QLatin1String("schirme"))) {
        QString grund;
        return m_steuerung.starteWeg(womit, &grund) ? gut(seite) : gehtNicht(seite, grund);
    }
    if (was == QLatin1String("ecke") && (womit == QLatin1String("an") || womit == QLatin1String("aus"))) {
        m_steuerung.schalteEcke(womit == QLatin1String("an"));
        return gut(seite);
    }
    return std::nullopt;
}

// Befehle mit einer Einblendung: /video/<schlüssel>/<was>/<bild>
VideoFernsteuerung::Antwort VideoFernsteuerung::bildbefehl(const QString &was, Videobild bild, bool seite)
{
    if (was == QLatin1String("vorschau")) {
        m_steuerung.waehle(bild);
        return gut(seite);
    }
    if (was == QLatin1String("umschalten") && m_steuerung.sendewahl().bild == bild) {
        // Aus nur, wenn nichts anderes vorbereitet ist; sonst dorthin wechseln.
        m_steuerung.waehle(bild);
        if (bild == Videobild::Uhr || m_steuerung.szene() == m_steuerung.sendeszene()) {
            m_steuerung.nimmWeg();
            return gut(seite);
        }
        return sende(seite);
    }
    if (was == QLatin1String("direkt") || was == QLatin1String("umschalten")) {
        m_steuerung.waehle(bild);
        return sende(seite);
    }
    return unbekannt();
}

QString VideoFernsteuerung::basis() const
{
    // Fürs Netz die Adresse, unter der dieser Rechner dort heißt.
    return QStringLiteral("http://%1:%2/video/%3/").arg(m_netz ? eigeneNetzadresse() : QStringLiteral("127.0.0.1")).arg(m_port).arg(m_schluessel);
}

QString VideoFernsteuerung::seitenadresse() const { return basis() + QStringLiteral("bedienen"); }

QList<std::pair<QString, QString>> VideoFernsteuerung::adressen() const
{
    const QString basis = this->basis();
    QList<std::pair<QString, QString>> aus = {
        {tr("Auf Sendung (Vorschau übernehmen)"), basis + QStringLiteral("senden")},
        {tr("Ausblenden"), basis + QStringLiteral("ausblenden")},
        {tr("Zur laufenden Runde"), basis + QStringLiteral("laufend")},
    };
    const QList<Videobild> bilder = videoknopfbilder();
    for (const Videobild bild : bilder)
        aus.append({tr("%1 ein/aus").arg(videobildName(bild)), basis + QStringLiteral("umschalten/") + nameVon(bild)});
    for (const auto &[text, feld] : QList<std::pair<QString, QString>>{{tr("Nächstes Paar senden"), QStringLiteral("paar")},
                                                                       {tr("Nächsten Tanz senden"), QStringLiteral("tanz")},
                                                                       {tr("Nächsten Platz senden"), QStringLiteral("platz")},
                                                                       {tr("Nächste Gruppe senden"), QStringLiteral("gruppe")},
                                                                       {tr("Nächsten Offiziellen senden"), QStringLiteral("offizieller")}})
        aus.append({text, basis + QStringLiteral("naechstes/") + feld});
    for (const Videobild bild : bilder)
        aus.append({tr("%1 senden").arg(videobildName(bild)), basis + QStringLiteral("direkt/") + nameVon(bild)});
    for (const Videobild bild : bilder)
        aus.append({tr("%1 in die Vorschau").arg(videobildName(bild)), basis + QStringLiteral("vorschau/") + nameVon(bild)});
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
    aus.append({tr("OMT starten"), basis + QStringLiteral("ausgabe/omt")});
    aus.append({tr("Browserquelle starten"), basis + QStringLiteral("ausgabe/browser")});
    aus.append({tr("Key und Fill auf zwei Bildschirmen starten"), basis + QStringLiteral("ausgabe/schirme")});
    aus.append({tr("Alle Ausgaben beenden"), basis + QStringLiteral("ausgabe/aus")});
    aus.append({tr("Stand als JSON"), basis + QStringLiteral("status")});
    return aus;
}

} // namespace tz
