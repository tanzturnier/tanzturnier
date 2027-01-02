#include "upload.h"
#include "kern/qsatz.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace tz {

namespace {

const QString kAbgleich = QStringLiteral(".tanzturnier-hochgeladen");
// Sichtbarer Name: manche FTP-Server lehnen Dateien mit führendem Punkt ab.
const QString kKennung = QStringLiteral("tanzturnier-kennung.txt");

// Nur flache, eigene Dateinamen übertragen (kein Pfad, keine versteckte Datei).
bool uebertragbar(const QString &name)
{
    return !name.isEmpty() && !name.startsWith(QLatin1Char('.')) && !name.contains(QLatin1Char('/'))
           && !name.contains(QLatin1Char('\\'));
}

QString hashVon(const QByteArray &inhalt)
{
    return QString::fromLatin1(QCryptographicHash::hash(inhalt, QCryptographicHash::Sha256).toHex());
}

// Schlüssel des Abgleichstands: Hash statt Klartext, damit Server und
// Benutzername nicht lesbar im (womöglich öffentlich gespiegelten) Ordner stehen.
QString abgleichSchluessel(const UploadZugang &z, const QString &verzeichnis)
{
    return hashVon((z.konto() + QLatin1Char('|') + verzeichnis).toUtf8()).left(32);
}

std::map<QString, QString> ladeAbgleich(const QDir &ordner, const QString &schluessel)
{
    std::map<QString, QString> stand;
    QFile f(ordner.filePath(kAbgleich));
    if (!f.open(QIODevice::ReadOnly))
        return stand;
    const QJsonObject alles = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonObject eintrag = alles.value(schluessel).toObject();
    for (auto it = eintrag.begin(); it != eintrag.end(); ++it)
        if (uebertragbar(it.key()))
            stand[it.key()] = it.value().toString();
    return stand;
}

bool speichereAbgleich(const QDir &ordner, const QString &schluessel, const std::map<QString, QString> &stand)
{
    QJsonObject alles;
    {
        QFile f(ordner.filePath(kAbgleich));
        if (f.open(QIODevice::ReadOnly))
            alles = QJsonDocument::fromJson(f.readAll()).object();
    }
    QJsonObject eintrag;
    for (const auto &[name, hash] : stand)
        eintrag.insert(name, hash);
    alles.insert(schluessel, eintrag);
    QSaveFile f(ordner.filePath(kAbgleich));
    const QByteArray daten = QJsonDocument(alles).toJson(QJsonDocument::Indented);
    return f.open(QIODevice::WriteOnly) && f.write(daten) == daten.size() && f.commit();
}

QString verbinde(const QString &verzeichnis, const QString &name)
{
    return verzeichnis.isEmpty() ? name : verzeichnis + QLatin1Char('/') + name;
}

} // namespace

int UploadZugang::portOderVorgabe() const
{
    if (port > 0 && port < 65536)
        return port;
    return protokoll == UploadProtokoll::Sftp ? 22 : 21;
}

QString UploadZugang::konto() const
{
    return QStringLiteral("%1://%2@%3:%4")
        .arg(protokoll == UploadProtokoll::Sftp ? QStringLiteral("sftp") : QStringLiteral("ftpes"), benutzer.trimmed(),
             server.trimmed().toLower())
        .arg(portOderVorgabe());
}

QString uploadProtokollName(UploadProtokoll p)
{
    return p == UploadProtokoll::Sftp ? QStringLiteral("SFTP") : QStringLiteral("FTPES");
}

QString uploadVerzeichnisName(const QString &veranstaltung)
{
    QString s = veranstaltung.trimmed().toLower();
    s.replace(QStringLiteral("ä"), QStringLiteral("ae"));
    s.replace(QStringLiteral("ö"), QStringLiteral("oe"));
    s.replace(QStringLiteral("ü"), QStringLiteral("ue"));
    s.replace(QStringLiteral("ß"), QStringLiteral("ss"));
    s = s.normalized(QString::NormalizationForm_D);
    QString aus;
    for (const QChar c : s) {
        if ((c >= QLatin1Char('a') && c <= QLatin1Char('z')) || (c >= QLatin1Char('0') && c <= QLatin1Char('9'))
            || c == QLatin1Char('_'))
            aus += c;
        else if (c.category() == QChar::Mark_NonSpacing)
            continue; // Akzente nach der Zerlegung
        else if (!aus.endsWith(QLatin1Char('-')))
            aus += QLatin1Char('-');
    }
    while (aus.startsWith(QLatin1Char('-')))
        aus.remove(0, 1);
    aus = aus.left(60);
    while (aus.endsWith(QLatin1Char('-')))
        aus.chop(1);
    return aus.isEmpty() ? QStringLiteral("veranstaltung") : aus;
}

QString uploadZielverzeichnis(const UploadZugang &z, const QString &veranstaltung)
{
    QString roh = z.verzeichnis.trimmed();
    roh.replace(QLatin1Char('\\'), QLatin1Char('/'));
    const bool absolut = roh.startsWith(QLatin1Char('/'));
    QStringList teile;
    for (const QString &t : roh.split(QLatin1Char('/'), Qt::SkipEmptyParts))
        if (t != QLatin1String(".") && t != QLatin1String(".."))
            teile << t;
    if (z.veranstaltungAnhaengen)
        teile << uploadVerzeichnisName(z.unterverzeichnis.trimmed().isEmpty() ? veranstaltung : z.unterverzeichnis);
    const QString pfad = teile.join(QLatin1Char('/'));
    return absolut ? QLatin1Char('/') + pfad : pfad;
}

QString uploadWebadresse(const UploadZugang &z, const QString &veranstaltung)
{
    QString roh = z.webadresse.trimmed();
    if (roh.isEmpty())
        return {};
    if (!roh.contains(QStringLiteral("://")))
        roh.prepend(QStringLiteral("https://"));
    if (roh.endsWith(QStringLiteral("/index.html")))
        roh.chop(10);
    if (!roh.endsWith(QLatin1Char('/')))
        roh += QLatin1Char('/');
    const QString name = uploadVerzeichnisName(z.unterverzeichnis.trimmed().isEmpty() ? veranstaltung : z.unterverzeichnis) + QLatin1Char('/');
    if (z.veranstaltungAnhaengen && !roh.endsWith(QLatin1Char('/') + name))
        roh += name;
    const QUrl url(roh, QUrl::StrictMode);
    const bool web = url.scheme() == QLatin1String("https") || url.scheme() == QLatin1String("http");
    return url.isValid() && web && !url.host().isEmpty() && url.userInfo().isEmpty() ? url.toString(QUrl::FullyEncoded) : QString();
}

QString hostschluesselFingerabdruck(const QByteArray &schluessel)
{
    return QString::fromLatin1(QCryptographicHash::hash(schluessel, QCryptographicHash::Sha256).toBase64());
}

QString hostschluesselAnzeige(const QString &fingerabdruck)
{
    QString s = fingerabdruck;
    while (s.endsWith(QLatin1Char('=')))
        s.chop(1);
    return QStringLiteral("SHA256:") + s;
}

Hostschluesselpruefung pruefeHostschluessel(const QString &gespeichert, const QString &tatsaechlich)
{
    if (gespeichert.isEmpty())
        return Hostschluesselpruefung::Unbekannt;
    return gespeichert == tatsaechlich ? Hostschluesselpruefung::Bestaetigt : Hostschluesselpruefung::Geaendert;
}

QString uploadAbgleichDatei() { return kAbgleich; }
QString uploadKennungsDatei() { return kKennung; }

bool pruefeSchreibrecht(UploadTransport &transport, const QString &zielverzeichnis, UploadFehler &fehler)
{
    const QString probe = verbinde(zielverzeichnis, QStringLiteral("tanzturnier-probe.txt"));
    return transport.legeAb(probe, "Tanzturnier: Probe\n", fehler) && transport.entferne(probe, fehler);
}

// ---------------------------------------------------------------------------

ServerZiel::ServerZiel(UploadZugang zugang, QString fingerabdruck, QString veranstaltung, UploadTransportFabrik fabrik)
    : m_zugang(std::move(zugang)), m_fingerabdruck(std::move(fingerabdruck)),
      m_verzeichnis(uploadZielverzeichnis(m_zugang, veranstaltung)), m_fabrik(std::move(fabrik))
{
    setzeHerkunft(veranstaltung, {});
}

void ServerZiel::setzeHerkunft(const QString &veranstaltung, const QString &rechner)
{
    m_veranstaltung = hashVon(QStringLiteral("veranstaltung|%1").arg(veranstaltung).toUtf8()).left(32).toLatin1();
    // Je Veranstaltung ein anderer Wert: sonst wären Seiten desselben Rechners verknüpfbar.
    m_rechnerAlt = hashVon(QStringLiteral("rechner|%1").arg(rechner).toUtf8()).left(32).toLatin1();
    m_rechner = hashVon(QStringLiteral("rechner|%1|%2").arg(rechner, veranstaltung).toUtf8()).left(32).toLatin1();
}

QString ServerZiel::beschreibung() const
{
    return QStringLiteral("%1 %2%3%4")
        .arg(uploadProtokollName(m_zugang.protokoll), m_zugang.server.trimmed(),
             m_verzeichnis.startsWith(QLatin1Char('/')) || m_verzeichnis.isEmpty() ? QString() : QStringLiteral("/"),
             m_verzeichnis);
}

void ServerZiel::abbrechen()
{
    m_abbruch = true;
    std::lock_guard<std::mutex> sperre(m_mutex);
    if (m_transport)
        m_transport->abbrechen();
}

HtmlExportErgebnis ServerZiel::uebernimm(const HtmlExportPlan &plan)
{
    LokalerOrdner lokal;
    HtmlExportErgebnis erg = lokal.uebernimm(plan);
    if (!erg.ok)
        return erg; // ohne vollständigen lokalen Stand nichts hochladen
    uebernimmAbgleich(erg, gleicheAb(plan.zielordner, erg));
    erg.server = beschreibung();
    return erg;
}

UploadAbgleich ServerZiel::gleicheAb(const QString &zielordner, const HtmlExportErgebnis &lokal)
{
    return gleicheAb(zielordner, lokal, false);
}

UploadAbgleich ServerZiel::nimmVomServer(const QString &zielordner) { return gleicheAb(zielordner, {}, true); }

QByteArray ServerZiel::kennung() const
{
    return "Tanzturnier-Export\nveranstaltung " + m_veranstaltung + "\nrechner " + m_rechner + '\n';
}

// Gehört das Zielverzeichnis zu dieser Veranstaltung und diesem Rechner?
// `eigene`: Namen, die geschrieben werden sollen. Schreibt nichts.
bool ServerZiel::pruefeInhalt(UploadTransport &transport, const QStringList &eigene, const std::map<QString, QString> &stand, Dort &dort, UploadFehler &fehler)
{
    const bool eigenerStand = !stand.empty();
    dort = Dort::Unveraendert;
    QByteArray inhalt;
    bool vorhanden = false;
    if (!transport.lies(verbinde(m_verzeichnis, kKennung), inhalt, vorhanden, fehler))
        return false;
    m_kennungAktuell = vorhanden && inhalt == kennung();
    if (vorhanden)
        return eigeneKennung(inhalt, eigenerStand) || pruefeFremdeKennung(inhalt, dort, fehler);
    // Ohne Kennung: leer, eine fremde Seite oder der Export einer älteren
    // Programmversion (eigener Abgleichstand und unsere Übersicht).
    bool index = false;
    if (!transport.lies(verbinde(m_verzeichnis, QStringLiteral("index.html")), inhalt, index, fehler))
        return false;
    if (index && eigenerStand && inhalt.contains("<header class=\"kopf\">"))
        return true;
    QString fremd = index ? QStringLiteral("index.html") : QString();
    if (!index && !m_ueberschreiben && !sucheFremdeDatei(transport, eigene, stand, fremd, fehler))
        return false;
    dort = Dort::AllesNeu;
    if (fremd.isEmpty())
        return true;
    dort = Dort::StandUngueltig;
    if (m_ueberschreiben)
        return true;
    fehler = {UploadFehler::Art::FremderInhalt,
              QSATZ("Im Zielverzeichnis liegt schon eine Datei %1, die nicht von diesem Export stammt (vielleicht die Startseite des "
                    "Vereins). Es wurde nichts übertragen. Bitte ein eigenes Verzeichnis wählen.")
                  .arg(fremd),
              {}};
    return false;
}

bool ServerZiel::eigeneKennung(const QByteArray &inhalt, bool eigenerStand) const
{
    // Leer oder gekürzt: der eigene letzte Lauf ist beim Schreiben der Kennung abgerissen.
    return m_kennungAktuell || (eigenerStand && kennung().startsWith(inhalt))
           || inhalt == "Tanzturnier-Export\nveranstaltung " + m_veranstaltung + "\nrechner " + m_rechnerAlt + '\n';
}

bool ServerZiel::pruefeFremdeKennung(const QByteArray &inhalt, Dort &dort, UploadFehler &fehler) const
{
    const bool veranstaltungGleich = inhalt.contains("veranstaltung " + m_veranstaltung);
    // Übernahme: was dort liegt, stammt nicht von hier. Der eigene Stand
    // sagt darüber nichts, bei einer fremden Veranstaltung auch nicht, was zu entfernen ist.
    dort = veranstaltungGleich ? Dort::AllesNeu : Dort::StandUngueltig;
    if (m_ueberschreiben)
        return true;
    fehler = {UploadFehler::Art::FremderInhalt,
              veranstaltungGleich
                  ? QSATZ("Diese Veranstaltung wird schon von einem anderen Rechner aus ins Netz gestellt. Damit sich die "
                          "Rechner nicht gegenseitig überschreiben, wurde nichts übertragen.")
                  : QSATZ("Im Zielverzeichnis liegt eine andere Veranstaltung. Damit sie erhalten bleibt, wurde nichts "
                          "übertragen. Bitte ein eigenes Verzeichnis wählen."),
              {}};
    return false;
}

// Erste Datei im Zielverzeichnis, die dieser Export überschriebe oder verdeckte und die nicht von ihm stammt.
bool ServerZiel::sucheFremdeDatei(UploadTransport &transport, const QStringList &eigene, const std::map<QString, QString> &stand, QString &fremd, UploadFehler &fehler) const
{
    // Startseiten anderer Bauart und gleichnamige Dateien; turnier-*.html ist unser Muster.
    QStringList namen{QStringLiteral("index.php"), QStringLiteral("index.htm"), QStringLiteral("default.html"), QStringLiteral("default.htm")};
    for (const QString &n : eigene)
        if (!n.startsWith(QStringLiteral("turnier-")) && n != QStringLiteral("index.html"))
            namen << n;
    for (const QString &n : namen) {
        QByteArray inhalt;
        bool da = false;
        if (!transport.lies(verbinde(m_verzeichnis, n), inhalt, da, fehler))
            return false;
        // Übersicht und Kennung fehlen, aber diese Datei ist noch unsere?
        const auto it = stand.find(n);
        if (da && (it == stand.end() || (!it->second.isEmpty() && it->second != hashVon(inhalt)))) {
            fremd = n;
            return true;
        }
    }
    return true;
}

// Ein Lauf: was zu tun ist und was schon geschafft ist.
struct ServerZiel::Lauf {
    UploadAbgleich a;
    QDir ordner;
    QString schluessel;             // des Abgleichstands
    std::set<QString> eigene;       // Dateien des aktuellen Exports
    std::map<QString, QString> stand;
    std::vector<std::pair<QString, QByteArray>> hoch;
    QStringList weg;

    // Was zu tun ist: Inhalt abweichend → hochladen; im Stand, aber nicht mehr eigen → entfernen.
    // Entfernt wird nur, was laut Abgleichstand von hier hochgeladen wurde.
    void stelleZusammen()
    {
        hoch.clear();
        weg.clear();
        a.offen.clear();
        for (const QString &name : eigene) {
            QFile f(ordner.filePath(name));
            if (!f.open(QIODevice::ReadOnly)) {
                a.offen << name;
                continue;
            }
            QByteArray inhalt = f.readAll();
            const auto it = stand.find(name);
            if (it == stand.end() || it->second != hashVon(inhalt))
                hoch.emplace_back(name, std::move(inhalt));
        }
        // Übersicht zuletzt: verlinkte Seiten liegen dann schon auf dem Server.
        std::stable_partition(hoch.begin(), hoch.end(),
                              [](const auto &e) { return !e.first.startsWith(QLatin1String("index.")); });
        for (const auto &[name, hash] : stand)
            if (!eigene.count(name))
                weg << name;
    }
    void allesOffen()
    {
        for (const auto &e : hoch)
            a.offen << e.first;
    }
    bool uebersichtOffen() const
    {
        return std::any_of(a.offen.begin(), a.offen.end(), [](const QString &n) { return n.startsWith(QLatin1String("index.")); });
    }
};

UploadFehler ServerZiel::pruefeZugang() const
{
    if (!m_zugang.vollstaendig())
        return {UploadFehler::Art::Konfiguration, QSATZ("Server oder Benutzer fehlt."), {}};
    if (m_zugang.protokoll == UploadProtokoll::Sftp && m_fingerabdruck.isEmpty()) {
        // Nie ohne bestätigten Hostschlüssel verbinden (Bestätigung nur im Dialog).
        return {UploadFehler::Art::HostschluesselUnbekannt,
                QSATZ("Der Hostschlüssel des Servers ist noch nicht bestätigt. Bitte im Exportdialog "
                               "„Verbindung testen“ wählen und den Fingerabdruck prüfen."),
                {}};
    }
    return {};
}

UploadAbgleich ServerZiel::gleicheAb(const QString &zielordner, const HtmlExportErgebnis &lokal, bool raeumen)
{
    Lauf l;
    l.ordner = QDir(zielordner);
    // Eigene Dateien des aktuellen Exports: geschrieben oder unverändert stehen geblieben.
    for (const QStringList *liste : {&lokal.dateien, &lokal.behalten})
        for (const QString &name : *liste)
            if (uebertragbar(name))
                l.eigene.insert(name);
    l.a.fehler = pruefeZugang();
    l.schluessel = abgleichSchluessel(m_zugang, m_verzeichnis);
    l.stand = ladeAbgleich(l.ordner, l.schluessel);
    l.stelleZusammen();

    if (l.a.fehler) {
        l.allesOffen();
        return l.a;
    }
    // Gesperrte Datei (Virenscanner): nicht als vollständig melden.
    const bool unlesbar = !l.a.offen.isEmpty();
    if (l.hoch.empty() && l.weg.isEmpty()) {
        if (unlesbar)
            l.a.fehler = {UploadFehler::Art::Datei, QSATZ("Eine Seite im Zielordner ließ sich nicht lesen."), {}};
        return l.a;
    }

    const std::unique_ptr<UploadTransport> transport = m_fabrik ? m_fabrik() : nullptr;
    if (!transport) {
        l.a.fehler = {UploadFehler::Art::Konfiguration, QSATZ("Hochladen ist in diesem Programm nicht verfügbar."), {}};
        l.allesOffen();
        return l.a;
    }
    uebertrage(l, *transport, raeumen);
    if (unlesbar && !l.a.fehler)
        l.a.fehler = {UploadFehler::Art::Datei, QSATZ("Eine Seite im Zielordner ließ sich nicht lesen."), {}};
    if (!l.a.hochgeladen.isEmpty() || !l.a.entfernt.isEmpty())
        speichereAbgleich(l.ordner, l.schluessel, l.stand);
    return l.a;
}

void ServerZiel::uebertrage(Lauf &l, UploadTransport &transport, bool raeumen)
{
    {
        std::lock_guard<std::mutex> sperre(m_mutex);
        m_transport = &transport;
    }
    bool weiter = !abgebrochen(l.a) && beginne(l, transport, raeumen);
    weiter = ladeHoch(l, transport, weiter);
    // Entfernen erst nach dem Hochladen und nur mit neuer Übersicht: sonst zeigte
    // die alte noch auf eine entfernte Seite. Eine einzelne abgelehnte Datei hält
    // das Zurückziehen anderer Seiten nicht auf.
    if (weiter && !l.uebersichtOffen())
        entferneAlte(l, transport, raeumen);
    std::lock_guard<std::mutex> sperre(m_mutex);
    m_transport = nullptr;
}

bool ServerZiel::abgebrochen(UploadAbgleich &a) const
{
    if (!m_abbruch)
        return false;
    if (!a.fehler.beendetLauf())
        a.fehler = {UploadFehler::Art::Abgebrochen, QSATZ("Hochladen abgebrochen."), {}};
    return true;
}

// Verbinden, Zielverzeichnis prüfen, Kennung schreiben. false: Der Lauf ist zu Ende.
bool ServerZiel::beginne(Lauf &l, UploadTransport &transport, bool raeumen)
{
    UploadFehler f;
    Dort dort = Dort::Unveraendert;
    if (!transport.verbinde(f) || !pruefeInhalt(transport, QStringList(l.eigene.begin(), l.eigene.end()), l.stand, dort, f)) {
        l.a.fehler = f;
        return false;
    }
    if (raeumen) {
        if (dort == Dort::StandUngueltig)
            l.weg.clear(); // dort liegt inzwischen etwas anderes: nichts anfassen
        return true;
    }
    if (dort != Dort::Unveraendert) {
        // Alles neu übertragen. Zuerst festhalten, dass der alte Stand nicht
        // mehr gilt: bräche der Lauf nach der Kennung ab, hielte ihn der nächste sonst für gültig.
        if (dort == Dort::StandUngueltig)
            l.stand.clear();
        for (auto &[name, hash] : l.stand)
            hash.clear();
        speichereAbgleich(l.ordner, l.schluessel, l.stand);
        l.stelleZusammen();
    }
    if (!m_kennungAktuell && !transport.legeAb(verbinde(m_verzeichnis, kKennung), kennung(), f)) {
        l.a.fehler = f;
        return false;
    }
    return true;
}

// Mit `weiter` = false wird nur festgehalten, was offen bleibt. Liefert, ob der Lauf weitergeht.
bool ServerZiel::ladeHoch(Lauf &l, UploadTransport &transport, bool weiter)
{
    std::size_t i = 0;
    for (; weiter && i < l.hoch.size(); ++i) {
        if (abgebrochen(l.a)) {
            weiter = false;
            break;
        }
        const auto &[name, inhalt] = l.hoch[i];
        UploadFehler f;
        if (transport.legeAb(verbinde(m_verzeichnis, name), inhalt, f)) {
            l.stand[name] = hashVon(inhalt);
            l.a.hochgeladen << name;
        } else {
            l.a.offen << name;
            l.a.fehler = f;
            if (f.beendetLauf())
                weiter = false;
        }
    }
    for (std::size_t j = i; j < l.hoch.size(); ++j)
        if (!l.a.offen.contains(l.hoch[j].first))
            l.a.offen << l.hoch[j].first;
    return weiter;
}

void ServerZiel::entferneAlte(Lauf &l, UploadTransport &transport, bool raeumen)
{
    for (const QString &name : std::as_const(l.weg)) {
        if (abgebrochen(l.a))
            break;
        UploadFehler f;
        if (transport.entferne(verbinde(m_verzeichnis, name), f)) {
            l.stand.erase(name);
            l.a.entfernt << name;
        } else {
            l.a.fehler = f;
            if (f.beendetLauf())
                break;
        }
    }
    UploadFehler f;
    if (raeumen && !l.a.fehler && !m_abbruch && !transport.entferne(verbinde(m_verzeichnis, kKennung), f))
        l.a.fehler = f;
}

void uebernimmAbgleich(HtmlExportErgebnis &erg, const UploadAbgleich &a)
{
    erg.hochgeladen = a.hochgeladen;
    erg.serverEntfernt = a.entfernt;
    erg.erneutVersuchen = a.fehler.voruebergehend();
    if (a.fehler) {
        QString text = QStringLiteral("Hochladen: %1").arg(a.fehler.text);
        if (!a.offen.isEmpty())
            text += QSATZ(" (%1 Dateien nicht übertragen; der nächste Export holt sie nach.)").arg(a.offen.size());
        erg.fehler << text;
        erg.ok = false;
    }
}

} // namespace tz
