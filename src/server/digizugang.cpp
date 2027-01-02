#include "digizugang.h"
#include "digidienst.h"
#include "digifilm.h"
#include "digihilfen.h"
#include "digitexte.h"
#include "digianzeige.h"

#include "kern/qsatz.h"
#include "kern/stammdaten.h"

#include <QRandomGenerator>
#include <QRegularExpression>

#include <algorithm>

namespace tz {

using namespace digi;

QString zufallsKennung(int zeichen)
{
    // Ohne leicht verwechselbare Zeichen (0/O, 1/I/L).
    static const char kAlphabet[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    QString s;
    for (int i = 0; i < zeichen; ++i)
        s += QLatin1Char(kAlphabet[QRandomGenerator::system()->bounded(int(sizeof(kAlphabet) - 1))]);
    return s;
}

// Kennungen wie Spalten sortieren: "B" vor "AA".
static bool kennungKleiner(const std::string &a, const std::string &b)
{
    return a.size() != b.size() ? a.size() < b.size() : a < b;
}

DigiZugang::DigiZugang(const DigiStand &stand, Umgebung umgebung)
    : m_stand(stand)
    , m_umgebung(std::move(umgebung))
{
}

void DigiZugang::melde(const QString &art, const QString &text, const QJsonObject &daten)
{
    m_umgebung.protokolliere(art, text, daten);
    m_umgebung.geaendert(true);
    m_umgebung.statusGeaendert();
}

QString DigiZugang::wrText(int wertungsrichterId) const { return digi::wrText(m_stand.veranstaltung, wertungsrichterId); }

void DigiZugang::leere()
{
    m_digisVon = m_rechner;
    m_fehlversuche.clear();
    m_pinFragen.clear();
    m_scheine.clear();
    m_digis.clear();
    m_sitzungen.clear();
    m_verdraengt.clear();
    m_beendet.clear();
    m_bindungen.clear();
    m_pins.clear();
    m_tokens.clear();
}

// --- Ablage ----------------------------------------------------------------------------------------------------

static QJsonArray liste(const QHash<QString, int> &ehemalige)
{
    QJsonArray a;
    for (auto it = ehemalige.cbegin(); it != ehemalige.cend(); ++it)
        a.append(QJsonObject{{"token", it.key()}, {"wr", it.value()}});
    return a;
}

void DigiZugang::schreibe(QJsonObject &o) const
{
    QJsonArray pins, tokens, sitzungen, bindungen, digis;
    for (auto it = m_pins.cbegin(); it != m_pins.cend(); ++it)
        pins.append(QJsonObject{{"wr", it.key()}, {"pin", it.value()}});
    for (auto it = m_tokens.cbegin(); it != m_tokens.cend(); ++it)
        tokens.append(QJsonObject{{"wr", it.key()}, {"token", it.value()}});
    for (const DigiSitzung &s : m_sitzungen)
        sitzungen.append(QJsonObject{{"token", s.token},
                                     {"wr", s.wertungsrichterId},
                                     {"geraet", s.geraet},
                                     {"adresse", s.adresse},
                                     {"letzterKontakt", double(s.letzterKontakt)}});
    for (auto it = m_bindungen.cbegin(); it != m_bindungen.cend(); ++it)
        bindungen.append(QJsonObject{{"wr", it.key()}, {"geraet", it->geraet}, {"name", it->name}});
    for (auto it = m_digis.cbegin(); it != m_digis.cend(); ++it)
        digis.append(QJsonObject{{"geraet", it.key()}, {"digi", it->digi}, {"name", it->name}, {"fest", it->fest}});
    o["pins"] = pins;
    o["tokens"] = tokens;
    o["sitzungen"] = sitzungen;
    o["verdraengt"] = liste(m_verdraengt);
    o["beendet"] = liste(m_beendet);
    o["bindungen"] = bindungen;
    o["digis"] = digis;        // additiv 2026-12-25
    o["rechner"] = m_digisVon; // additiv 2026-12-25: für ihn gelten die Kennungen in digis
}

void DigiZugang::lade(const QJsonObject &o)
{
    m_pins.clear();
    m_digis.clear();
    m_tokens.clear();
    m_sitzungen.clear();
    m_verdraengt.clear();
    m_beendet.clear();
    m_bindungen.clear();
    for (const QJsonValue &v : o["pins"].toArray())
        if (const QString pin = v["pin"].toString(); !pin.isEmpty())
            m_pins.insert(v["wr"].toInt(), pin);
    for (const QJsonValue &v : o["tokens"].toArray())
        if (const QString t = v["token"].toString(); !t.isEmpty())
            m_tokens.insert(v["wr"].toInt(), t);
    for (const QJsonValue &v : o["sitzungen"].toArray()) {
        DigiSitzung s;
        s.token = v["token"].toString();
        s.wertungsrichterId = v["wr"].toInt();
        s.geraet = v["geraet"].toString();
        s.adresse = v["adresse"].toString();
        s.letzterKontakt = v["letzterKontakt"].toInteger();
        s.verbunden = false; // erst mit dem nächsten Kontakt
        if (!s.token.isEmpty())
            m_sitzungen.insert(s.token, s);
    }
    for (const QJsonValue &v : o["verdraengt"].toArray())
        m_verdraengt.insert(v["token"].toString(), v["wr"].toInt());
    for (const QJsonValue &v : o["beendet"].toArray())
        m_beendet.insert(v["token"].toString(), v["wr"].toInt());
    for (const QJsonValue &v : o["bindungen"].toArray())
        if (const QString g = v["geraet"].toString(); !g.isEmpty())
            m_bindungen.insert(v["wr"].toInt(), Bindung{g, v["name"].toString()});
    for (const QJsonValue &v : o["digis"].toArray())
        if (const QString g = v["geraet"].toString(); !g.isEmpty())
            m_digis.insert(g, {v["digi"].toString(), v["name"].toString(), v["fest"].toBool()});
    m_digisVon = o["rechner"].toString();
}

void DigiZugang::setzeRechnerkennung(const QString &k)
{
    m_rechner = k;
    pruefeDigiHerkunft();
}

void DigiZugang::pruefeDigiHerkunft()
{
    if (m_rechner.isEmpty() || m_digisVon == m_rechner)
        return;
    m_digisVon = m_rechner;
    // Bindungen aus dem Browser (andere Form der Kennung) gelten weiter.
    static const QRegularExpression app(QStringLiteral("^[A-Z0-9]{1,8}-[0-9a-f]{16}$"));
    const auto geloest = m_bindungen.removeIf([&](const auto &e) { return app.match(e->geraet).hasMatch(); });
    if (geloest || !m_digis.isEmpty()) {
        m_digis.clear();
        m_umgebung.protokolliere(QStringLiteral("digi_bindungen_geloest"),
                                 QSATZ("Ablage eines anderen Turnierrechners: feste Bindungen der Digi-Apps gelöst, bitte neu zuordnen"),
                                 QJsonObject{{"zuordnungen", int(geloest)}});
        m_umgebung.statusGeaendert();
    }
    m_umgebung.geaendert(false);
}

// --- PINs und QR-Codes -----------------------------------------------------------------------------------------

QString DigiZugang::neuePin() const
{
    QString pin;
    do
        pin = QStringLiteral("%1").arg(QRandomGenerator::system()->bounded(1000000), 6, 10, QLatin1Char('0'));
    while (std::find(m_pins.cbegin(), m_pins.cend(), pin) != m_pins.cend());
    return pin;
}

void DigiZugang::ergaenzePins()
{
    const auto vorher = m_pins.size();
    for (const Wertungsrichter &w : m_stand.veranstaltung.wertungsrichter)
        if (!m_pins.contains(w.id))
            m_pins.insert(w.id, neuePin());
    if (m_pins.size() != vorher)
        m_umgebung.geaendert(false);
}

void DigiZugang::erzeugePins()
{
    m_pins.clear();
    m_tokens.clear();
    m_scheine.clear();
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        m_verdraengt.insert(it.key(), it->wertungsrichterId);
    m_sitzungen.clear();
    ergaenzePins();
    melde(QStringLiteral("pins_neu"), QSATZ("Neue PINs für alle Wertungsrichter, alle Geräte abgemeldet"), {});
}

bool DigiZugang::erneuerePin(int wertungsrichterId, const QString &wer)
{
    if (!findeWertungsrichter(m_stand.veranstaltung, wertungsrichterId))
        return false;
    m_pins[wertungsrichterId] = neuePin();
    m_tokens[wertungsrichterId] = zufallsKennung(16);
    beendeSitzungenVon(wertungsrichterId);
    melde(QStringLiteral("pin_neu"), QSATZ("%1: neue PIN von %2").arg(wrText(wertungsrichterId), wer.trimmed()),
          QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    return true;
}

QString DigiZugang::anmeldeToken(int wertungsrichterId)
{
    if (!findeWertungsrichter(m_stand.veranstaltung, wertungsrichterId))
        return {};
    QString &t = m_tokens[wertungsrichterId];
    if (t.isEmpty()) {
        t = zufallsKennung(16);
        m_umgebung.geaendert(false); // gedruckte QR-Codes müssen einen Neustart überstehen
    }
    return t;
}

QJsonArray DigiZugang::pinListe() const
{
    std::vector<const Wertungsrichter *> liste;
    for (const Wertungsrichter &w : m_stand.veranstaltung.wertungsrichter)
        liste.push_back(&w);
    std::stable_sort(liste.begin(), liste.end(),
                     [](const Wertungsrichter *a, const Wertungsrichter *b) { return kennungKleiner(a->kennung, b->kennung); });
    QJsonArray a;
    for (const Wertungsrichter *w : liste) {
        QJsonObject o = wrJson(m_stand.veranstaltung, w->id);
        o["pin"] = m_pins.value(w->id);
        a.append(o);
    }
    return a;
}

// --- Digi-App --------------------------------------------------------------------------------------------------

QJsonObject DigiZugang::stelleScheinAus(int wertungsrichterId, const QString &geraet)
{
    const qint64 nun = m_umgebung.jetzt();
    m_scheine.removeIf([nun](const auto &e) { return e->bis < nun; });
    const QString schein = zufallsKennung(24);
    m_scheine.insert(schein, {wertungsrichterId, geraet, nun + 120000});
    QJsonArray turniere;
    for (const Turnier *t : pinfreieTurniere(m_stand, wertungsrichterId))
        turniere.append(q(t->titel));
    const QJsonObject wr = wrJson(m_stand.veranstaltung, wertungsrichterId);
    return {{"gefunden", true}, {"schein", schein}, {"turniere", turniere},
            {"wr", QJsonObject{{"kennung", wr["kennung"]}, {"name", wr["name"]}}}};
}

int DigiZugang::Pinbremse::fehlversuch(qint64 nun, int grenze)
{
    fehler.removeIf([nun](qint64 t) { return nun - t > 60'000; });
    gueltig.removeIf([nun](const QHash<int, qint64>::iterator &x) { return nun - x.value() > 600'000; });
    fehler.append(nun);
    const int n = static_cast<int>(fehler.size());
    if (n >= grenze + gueltig.size()) {
        fehler.clear();
        gesperrtBis = nun + 30'000;
    }
    return n;
}

QJsonObject DigiZugang::fragePin(const QString &pin, const QString &geraet, const QHostAddress &von)
{
    const qint64 nun = m_umgebung.jetzt();
    Pinbremse &bremse = m_pinFragen[von.toString()];
    if (bremse.gesperrtBis > nun)
        return {{"gefunden", false}, {"sekunden", bremse.restSekunden(nun)}};
    const QString p = pin.trimmed();
    const int wrId = p.isEmpty() || geraet.isEmpty() ? 0 : m_pins.key(p, 0);
    if (wrId && findeWertungsrichter(m_stand.veranstaltung, wrId) && !pinfreieTurniere(m_stand, wrId).empty()) {
        bremse.gueltig.insert(wrId, nun);
        return stelleScheinAus(wrId, geraet);
    }
    // Eine PIN für den anderen Saal ist kein Angriff: mehr Spielraum als bei der
    // Anmeldung, aber zu wenig zum Durchprobieren von einer Million PINs.
    bremse.fehlversuch(nun, 10);
    return {{"gefunden", false}};
}

QJsonObject DigiZugang::werteOhnePin(const QString &geraet)
{
    const int wrId = digiWertungsrichter(geraet);
    return wrId && digiFest(geraet) && bereit(m_stand, wrId) ? stelleScheinAus(wrId, geraet) : QJsonObject{{"gefunden", false}};
}

int DigiZugang::digiWertungsrichter(const QString &geraet) const
{
    for (auto it = m_bindungen.cbegin(); it != m_bindungen.cend(); ++it)
        if (it->geraet == geraet && findeWertungsrichter(m_stand.veranstaltung, it.key()))
            return it.key();
    return 0;
}

QJsonObject DigiZugang::digiStand(const QString &geraet) const
{
    const int wrId = digiFest(geraet) ? digiWertungsrichter(geraet) : 0;
    const QJsonObject wr = wrId ? wrJson(m_stand.veranstaltung, wrId) : QJsonObject();
    QStringList freigaben;
    for (const DigiFreigabe &f : m_stand.freigaben)
        freigaben << f.id + (f.passt ? QLatin1Char('+') : QLatin1Char('-'));
    return {{"turniere", offeneTurniere(m_stand)},
            {"wr", wrId ? QJsonValue(QJsonObject{{"kennung", wr["kennung"]}, {"name", wr["name"]}}) : QJsonValue()},
            {"bereit", wrId && bereit(m_stand, wrId)},
            {"name", m_digis.value(geraet).name},
            {"freigaben", freigaben.join(QLatin1Char(' '))}};
}

QString DigiZugang::digiText(const QString &geraet) const
{
    const GebundenesDigi d = m_digis.value(geraet);
    return d.name.isEmpty() ? d.digi : d.name + QStringLiteral(" (") + d.digi + QLatin1Char(')');
}

void DigiZugang::digiZurueck(const QString &geraet)
{
    QStringList offen;
    for (const DigiSitzung &s : std::as_const(m_sitzungen))
        if (s.geraet == geraet)
            offen << s.token;
    for (const QString &token : std::as_const(offen))
        abmelden(token);
}

void DigiZugang::bindeDigi(const QString &geraet, const QString &digi, const QString &wer)
{
    GebundenesDigi &d = m_digis[geraet];
    d.digi = digi;
    if (d.fest)
        return;
    d.fest = true;
    melde(QStringLiteral("digi_gebunden"), QSATZ("Digi %1 fest an diesen Turnierrechner gebunden von %2").arg(digiText(geraet), wer.trimmed()),
          QJsonObject{{"digi", digi}, {"name", d.name}, {"wer", wer.trimmed()}});
}

bool DigiZugang::ordneDigiZu(const QString &geraet, const QString &digi, int wertungsrichterId, const QString &wer)
{
    if (geraet.isEmpty() || !findeWertungsrichter(m_stand.veranstaltung, wertungsrichterId))
        return false;
    bindeDigi(geraet, digi, wer);
    m_bindungen.removeIf([&](const auto &e) { return e->geraet == geraet; });
    m_bindungen[wertungsrichterId] = Bindung{geraet, m_digis.value(geraet).name};
    melde(QStringLiteral("digi_zugeordnet"), QSATZ("Digi %1 fest %2 zugeordnet von %3").arg(digiText(geraet), wrText(wertungsrichterId), wer.trimmed()),
          QJsonObject{{"digi", digi}, {"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    return true;
}

bool DigiZugang::loeseDigi(const QString &geraet, const QString &grund)
{
    const auto it = m_digis.find(geraet);
    if (it == m_digis.end() || !it->fest)
        return false;
    it->fest = false;
    m_bindungen.removeIf([&](const auto &e) { return e->geraet == geraet; });
    melde(QStringLiteral("digi_geloest"), QSATZ("Digi %1 nicht mehr fest an diesen Turnierrechner gebunden: %2").arg(digiText(geraet), grund.trimmed()),
          QJsonObject{{"digi", it->digi}, {"grund", grund.trimmed()}});
    return true;
}

void DigiZugang::benenneDigi(const QString &geraet, const QString &digi, const QString &name, const QString &wer)
{
    const QString neu = name.trimmed().left(40);
    GebundenesDigi &d = m_digis[geraet];
    d.digi = digi;
    if (d.name == neu)
        return;
    d.name = neu;
    for (Bindung &b : m_bindungen)
        if (b.geraet == geraet)
            b.name = neu;
    melde(QStringLiteral("digi_benannt"), QSATZ("Digi %1 heißt jetzt „%2“ (%3)").arg(digi, neu, wer.trimmed()),
          QJsonObject{{"digi", digi}, {"name", neu}, {"wer", wer.trimmed()}});
}

// --- Bindung eines Wertungsrichters an sein Gerät --------------------------------------------------------------

QString DigiZugang::geraetText(int wertungsrichterId, const QString &geraet) const
{
    const QString name = m_bindungen.value(wertungsrichterId).name;
    return name.isEmpty() ? geraet : geraet + QStringLiteral(" (") + name + QLatin1Char(')');
}

bool DigiZugang::bindeGeraet(int wertungsrichterId, const QString &name, const QString &wer, QString *fehler)
{
    const QStringList tokens = sitzungenVon(wertungsrichterId);
    if (tokens.isEmpty()) {
        if (fehler)
            *fehler = QSATZ("Der Wertungsrichter ist nicht angemeldet.");
        return false;
    }
    const QString geraet = m_sitzungen.value(tokens.front()).geraet, kurz = name.trimmed().left(80);
    m_bindungen[wertungsrichterId] = Bindung{geraet, kurz};
    melde(QStringLiteral("geraet_gebunden"),
          QSATZ("%1 an %2 gebunden von %3").arg(wrText(wertungsrichterId), geraetText(wertungsrichterId, geraet), wer.trimmed()),
          QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"geraet", geraet}, {"name", kurz}, {"wer", wer.trimmed()}});
    return true;
}

bool DigiZugang::loeseBindung(int wertungsrichterId, const QString &wer)
{
    if (!m_bindungen.remove(wertungsrichterId))
        return false;
    melde(QStringLiteral("bindung_geloest"), QSATZ("Gerätebindung von %1 durch %2 gelöst").arg(wrText(wertungsrichterId), wer.trimmed()),
          QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    return true;
}

bool DigiZugang::setzeGeraetename(int wertungsrichterId, const QString &name, const QString &wer)
{
    const auto it = m_bindungen.find(wertungsrichterId);
    if (it == m_bindungen.end())
        return false;
    it->name = name.trimmed().left(80);
    melde(QStringLiteral("geraetename"), QSATZ("Gerätename für %1 von %2 geändert").arg(wrText(wertungsrichterId), wer.trimmed()),
          QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"name", it->name}, {"wer", wer.trimmed()}});
    return true;
}

// --- Anmelden --------------------------------------------------------------------------------------------------

DigiZugang::Ausweis DigiZugang::pruefeAusweis(const QJsonObject &anfrage, int ausSchein) const
{
    const QString pin = anfrage["pin"].toString().trimmed();
    const QString token = anfrage["token"].toString().trimmed();
    int wrId = ausSchein;
    if (!wrId && !pin.isEmpty())
        wrId = m_pins.key(pin, 0);
    const bool perToken = !wrId && !token.isEmpty() && (wrId = m_tokens.key(token, 0));
    return {findeWertungsrichter(m_stand.veranstaltung, wrId) ? wrId : 0, perToken};
}

DigiAntwort DigiZugang::weiseAb(Pinbremse &bremse, qint64 nun, bool mitToken, const QString &geraet, const QString &adresse)
{
    const int versuch = bremse.fehlversuch(nun, 5);
    // Eingegebene PINs und Tokens nie ins Protokoll.
    m_umgebung.protokolliere(QStringLiteral("anmeldung_fehlgeschlagen"),
                             QSATZ("Anmeldung abgelehnt (%1, %2. Fehlversuch) von %3, Gerät %4")
                                 .arg(mitToken ? QSATZ("QR-Code ungültig") : QSATZ("PIN unbekannt"))
                                 .arg(versuch)
                                 .arg(adresse, geraet),
                             QJsonObject{{"grund", mitToken ? "token_ungueltig" : "pin_falsch"}, {"versuch", versuch}, {"geraet", geraet}, {"adresse", adresse}});
    if (bremse.gesperrtBis > nun)
        m_umgebung.protokolliere(QStringLiteral("anmeldung_gesperrt"),
                                 QSATZ("Adresse %1 nach %2 Fehlversuchen für 30 s gesperrt").arg(adresse).arg(versuch),
                                 QJsonObject{{"adresse", adresse}, {"geraet", geraet}, {"sekunden", 30}});
    return mitToken ? fehlerAntwort(401, "token_ungueltig", QSATZ("Der QR-Code ist nicht mehr gültig. Bitte PIN eingeben."))
                    : fehlerAntwort(401, "pin_falsch", QSATZ("PIN unbekannt."));
}

// Gebunden an ein anderes Gerät oder dort schon angemeldet? Verdrängt wird erst nach Rückfrage.
std::optional<DigiAntwort> DigiZugang::besetzt(int wertungsrichterId, const QString &geraet, bool ersetzen)
{
    if (const auto gebunden = m_bindungen.constFind(wertungsrichterId); gebunden != m_bindungen.cend() && gebunden->geraet != geraet) {
        m_umgebung.protokolliere(QStringLiteral("anmeldung_abgewiesen"),
                                 QSATZ("%1: Anmeldung von gebundenem Gerät %2 abgewiesen (gebunden an %3)")
                                     .arg(wrText(wertungsrichterId), geraet, gebunden->geraet),
                                 QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"geraet", geraet},
                                             {"gebundenesGeraet", gebunden->geraet}, {"grund", "gebunden"}});
        return fehlerAntwort(409, "geraet_gebunden", QSATZ("Dieser Wertungsrichter ist an ein anderes Gerät gebunden."));
    }
    bool anderesGeraet = false, andererVerbunden = false;
    for (const DigiSitzung &s : std::as_const(m_sitzungen))
        if (s.wertungsrichterId == wertungsrichterId && s.geraet != geraet) {
            anderesGeraet = true;
            andererVerbunden = andererVerbunden || s.verbunden;
        }
    if (!anderesGeraet || ersetzen)
        return std::nullopt;
    DigiAntwort a = fehlerAntwort(409, "bereits_angemeldet", QSATZ("Dieser Wertungsrichter ist schon auf einem anderen Gerät angemeldet."));
    a.inhalt["wertungsrichter"] = wrJson(m_stand.veranstaltung, wertungsrichterId);
    a.inhalt["andererVerbunden"] = andererVerbunden;
    return a;
}

void DigiZugang::verdraenge(int wertungsrichterId, const QString &geraet, const QString &adresse)
{
    for (const QString &alt : sitzungenVon(wertungsrichterId)) {
        const DigiSitzung vorher = m_sitzungen.value(alt);
        if (vorher.geraet != geraet) {
            m_verdraengt.insert(alt, wertungsrichterId);
            m_umgebung.protokolliere(QStringLiteral("verdraengt"),
                                     QSATZ("%1: Gerät %2 (%3) durch Gerät %4 (%5) ersetzt")
                                         .arg(wrText(wertungsrichterId), vorher.geraet, vorher.adresse, geraet, adresse),
                                     QJsonObject{{"wertungsrichterId", wertungsrichterId},
                                                 {"altesGeraet", vorher.geraet},
                                                 {"alteAdresse", vorher.adresse},
                                                 {"geraet", geraet},
                                                 {"adresse", adresse}});
        }
        m_sitzungen.remove(alt);
    }
}

DigiAntwort DigiZugang::anmelden(const QJsonObject &anfrage, const QHostAddress &von)
{
    const qint64 nun = m_umgebung.jetzt();
    const QString adresse = von.toString();
    Pinbremse &bremse = m_fehlversuche[adresse];
    if (bremse.gesperrtBis > nun) {
        DigiAntwort a = fehlerAntwort(429, "zu_viele_versuche", QSATZ("Zu viele falsche Eingaben. Bitte kurz warten."));
        a.inhalt["sekunden"] = bremse.restSekunden(nun);
        m_umgebung.protokolliere(QStringLiteral("anmeldung_abgewiesen"),
                                 QSATZ("Anmeldeversuch von %1 während der Sperre abgewiesen").arg(adresse),
                                 QJsonObject{{"adresse", adresse}, {"geraet", anfrage["geraet"].toString().left(64)}});
        return a;
    }
    const QString schein = anfrage["schein"].toString();
    const Schein ausgestellt = schein.isEmpty() ? Schein{} : m_scheine.value(schein);
    if (!schein.isEmpty() && (ausgestellt.bis < nun || !findeWertungsrichter(m_stand.veranstaltung, ausgestellt.wertungsrichterId)))
        return fehlerAntwort(401, "schein_ungueltig", QSATZ("Bitte die PIN noch einmal eingeben."));
    // Mit Schein zählt die Kennung der App: Ein Gerät heißt überall gleich.
    const QString geraet = schein.isEmpty() ? anfrage["geraet"].toString().left(64) : ausgestellt.geraet;
    if (geraet.isEmpty())
        return fehlerAntwort(400, "geraet_fehlt", QSATZ("Gerätekennung fehlt."));

    const Ausweis ausweis = pruefeAusweis(anfrage, ausgestellt.wertungsrichterId);
    const int wrId = ausweis.wertungsrichterId;
    if (!wrId)
        return weiseAb(bremse, nun, !anfrage["token"].toString().trimmed().isEmpty(), geraet, adresse);
    bremse.gueltig.insert(wrId, nun);
    if (const auto a = besetzt(wrId, geraet, anfrage["ersetzen"].toBool()))
        return *a;
    verdraenge(wrId, geraet, adresse);
    if (ausweis.perToken)
        m_tokens[wrId] = zufallsKennung(16); // Einmal-Token verbraucht
    m_scheine.remove(schein);
    m_umgebung.protokolliere(QStringLiteral("anmeldung"),
                             QSATZ("%1 angemeldet (%2) von %3, Gerät %4")
                                 .arg(wrText(wrId), ausweis.perToken ? QSATZ("QR-Code") : schein.isEmpty() ? QSATZ("PIN") : QSATZ("Digi-App"), adresse, geraet),
                             QJsonObject{{"wertungsrichterId", wrId},
                                         {"weg", ausweis.perToken ? "token" : schein.isEmpty() ? "pin" : "app"},
                                         {"geraet", geraet},
                                         {"adresse", adresse}});
    m_umgebung.geaendert(false);

    DigiSitzung s;
    s.token = zufallsKennung(32);
    s.wertungsrichterId = wrId;
    s.geraet = geraet;
    s.adresse = adresse;
    s.letzterKontakt = nun;
    m_sitzungen.insert(s.token, s);
    m_umgebung.statusGeaendert();
    return {200, QJsonObject{{"version", kDigiSchnittstelle}, {"sitzung", s.token}, {"wertungsrichter", wrJson(m_stand.veranstaltung, wrId)}}};
}

DigiAntwort DigiZugang::abmelden(const QString &token)
{
    const DigiSitzung s = m_sitzungen.value(token);
    if (!m_sitzungen.remove(token))
        return fehlerAntwort(401, "sitzung_unbekannt", QSATZ("Bitte neu anmelden."));
    m_umgebung.protokolliere(QStringLiteral("abmeldung"), QSATZ("%1 abgemeldet, Gerät %2").arg(wrText(s.wertungsrichterId), s.geraet),
                             QJsonObject{{"wertungsrichterId", s.wertungsrichterId}, {"geraet", s.geraet}, {"adresse", s.adresse}});
    m_umgebung.geaendert(false);
    m_umgebung.statusGeaendert();
    return {200, QJsonObject{{"abgemeldet", true}}};
}

// --- Sitzungen -------------------------------------------------------------------------------------------------

QStringList DigiZugang::sitzungenVon(int wertungsrichterId) const
{
    QStringList tokens;
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        if (it->wertungsrichterId == wertungsrichterId)
            tokens << it.key();
    return tokens;
}

void DigiZugang::beendeSitzungenVon(int wertungsrichterId)
{
    for (const QString &token : sitzungenVon(wertungsrichterId)) {
        m_beendet.insert(token, wertungsrichterId);
        m_sitzungen.remove(token);
    }
}

bool DigiZugang::beendeSitzung(int wertungsrichterId, const QString &wer)
{
    if (sitzungenVon(wertungsrichterId).isEmpty())
        return false;
    beendeSitzungenVon(wertungsrichterId);
    melde(QStringLiteral("sitzung_beendet"), QSATZ("%1: Sitzung beendet von %2").arg(wrText(wertungsrichterId), wer.trimmed()),
          QJsonObject{{"wertungsrichterId", wertungsrichterId}, {"wer", wer.trimmed()}});
    return true;
}

DigiSitzung *DigiZugang::sitzung(const QString &token, DigiAntwort *fehler)
{
    const auto it = m_sitzungen.find(token);
    if (it == m_sitzungen.end()) {
        *fehler = m_beendet.contains(token)
                      ? fehlerAntwort(401, "sitzung_beendet", QSATZ("Diese Sitzung wurde am Turnierrechner beendet."))
                      : m_verdraengt.contains(token)
                      ? fehlerAntwort(401, "verdraengt", QSATZ("Auf einem anderen Gerät angemeldet."))
                      : fehlerAntwort(401, "sitzung_unbekannt", QSATZ("Bitte neu anmelden."));
        return nullptr;
    }
    DigiSitzung &s = *it;
    s.letzterKontakt = m_umgebung.jetzt();
    if (!s.verbunden) {
        s.verbunden = true;
        m_umgebung.statusGeaendert();
    }
    return &s;
}

void DigiZugang::pruefeVerbindungen(qint64 frist)
{
    const qint64 nun = m_umgebung.jetzt();
    bool geaendert = false;
    for (DigiSitzung &s : m_sitzungen) {
        const bool v = nun - s.letzterKontakt <= frist;
        geaendert = geaendert || v != s.verbunden;
        s.verbunden = v;
    }
    if (geaendert)
        m_umgebung.statusGeaendert();
}

QJsonObject DigiZugang::geraetestatus(int wertungsrichterId, qint64 nun) const
{
    QJsonObject o = wrJson(m_stand.veranstaltung, wertungsrichterId);
    const QStringList tokens = sitzungenVon(wertungsrichterId);
    const DigiSitzung s = tokens.isEmpty() ? DigiSitzung{} : m_sitzungen.value(tokens.back());
    const bool da = !tokens.isEmpty();
    o["angemeldet"] = da;
    o["verbunden"] = da && s.verbunden;
    o["letzterKontakt"] = da ? QJsonValue(double(s.letzterKontakt)) : QJsonValue();
    o["sekundenSeitKontakt"] = da ? QJsonValue(double((nun - s.letzterKontakt) / 1000)) : QJsonValue();
    o["akku"] = s.akku >= 0 ? QJsonValue(s.akku) : QJsonValue();
    o["laedt"] = s.laedt >= 0 ? QJsonValue(s.laedt == 1) : QJsonValue();
    o["geraet"] = s.geraet;
    o["adresse"] = s.adresse;
    return o;
}

std::optional<DigiZugang::Filmsitzung> DigiZugang::sitzungDesFilms(const QByteArray &filmkennung) const
{
    for (auto it = m_sitzungen.cbegin(); it != m_sitzungen.cend(); ++it)
        if (filmKennung(it.key()) == filmkennung)
            return Filmsitzung{it.key(), it->wertungsrichterId};
    for (const auto *liste : {&m_verdraengt, &m_beendet})
        for (auto it = liste->cbegin(); it != liste->cend(); ++it)
            if (filmKennung(it.key()) == filmkennung)
                return Filmsitzung{it.key(), it.value()};
    return std::nullopt;
}

} // namespace tz
