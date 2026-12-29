#include "liveexport.h"
#include "anzeigenamen.h"

#include "seiten.h"
#include "upload/zugangsdaten.h"
#ifdef TANZTURNIER_MIT_UPLOAD
#include "upload/curltransport.h"
#endif

#include <QFileInfo>
#include <QCryptographicHash>
#include <QDateTime>
#include <QEventLoop>
#include <QProgressDialog>
#include <QTimer>
#include <QDir>
#include <QLocale>
#include <QSettings>
#include <QTime>
#include <QUuid>

#include <algorithm>

namespace tz {

namespace {

QString praefix(const std::string &kennung)
{
    return QStringLiteral("htmlExport/veranstaltung/%1/").arg(QString::fromStdString(kennung));
}
QString praefix(const Veranstaltung &v) { return praefix(v.kennung); }

constexpr int kRuhe = 20 * 1000;        // nach der letzten Änderung
constexpr int kNeuversuch = 60 * 1000;  // erster Neuversuch, danach länger
constexpr int kNeuversuchMax = 10 * 60 * 1000;
constexpr int kNurBeiAenderung = -1; // Warteschlange: erst vergleichen, dann exportieren

HtmlExportOptionen optionenFuerAlles(HtmlExportOptionen o)
{
    o.umfang = HtmlUmfang::Veranstaltung;
    o.turnierId = 0;
    o.tag.clear();
    o.nurGeaenderte = true;
    o.zeitstempel = QDateTime();
    return o;
}

// Zufällige Kennung dieses Rechners (nur als Prüfwert auf dem Server).
QString rechnerkennung()
{
    QSettings s;
    const QString schluessel = QStringLiteral("htmlExport/upload/rechner");
    QString k = s.value(schluessel).toString();
    if (k.isEmpty()) {
        k = QUuid::createUuid().toString(QUuid::WithoutBraces);
        s.setValue(schluessel, k);
    }
    return k;
}

// Übertragung, die sofort mit einem festen Fehler endet (kein Kennwort,
// Programm ohne Hochladen): der Export meldet das Hochladen dann als gescheitert.
class FehlerTransport final : public UploadTransport {
public:
    explicit FehlerTransport(UploadFehler f) : m_f(std::move(f)) {}
    bool verbinde(UploadFehler &f) override { f = m_f; return false; }
    bool legeAb(const QString &, const QByteArray &, UploadFehler &f) override { f = m_f; return false; }
    bool entferne(const QString &, UploadFehler &f) override { f = m_f; return false; }
    bool lies(const QString &, QByteArray &, bool &, UploadFehler &f) override { f = m_f; return false; }
    void abbrechen() override {}

private:
    UploadFehler m_f;
};

UploadTransportFabrik fehlerFabrik(const QString &text)
{
    return [text]() -> std::unique_ptr<UploadTransport> {
        return std::make_unique<FehlerTransport>(UploadFehler{UploadFehler::Art::Konfiguration, text, {}});
    };
}

void ladeZugang(const QSettings &s, const QString &p, UploadZugang &z)
{
    z.protokoll = s.value(p + QStringLiteral("protokoll"), 0).toInt() == 1 ? UploadProtokoll::Ftpes : UploadProtokoll::Sftp;
    z.server = s.value(p + QStringLiteral("server")).toString();
    z.port = s.value(p + QStringLiteral("port"), 0).toInt();
    z.benutzer = s.value(p + QStringLiteral("benutzer")).toString();
    z.verzeichnis = s.value(p + QStringLiteral("verzeichnis")).toString();
    z.veranstaltungAnhaengen = s.value(p + QStringLiteral("veranstaltungAnhaengen"), true).toBool();
    z.unterverzeichnis = s.value(p + QStringLiteral("unterverzeichnis")).toString();
    z.webadresse = s.value(p + QStringLiteral("webadresse")).toString();
    z.schluesseldatei = s.value(p + QStringLiteral("schluesseldatei")).toString();
}

void speichereZugang(QSettings &s, const QString &p, const UploadZugang &z)
{
    s.setValue(p + QStringLiteral("protokoll"), static_cast<int>(z.protokoll));
    s.setValue(p + QStringLiteral("server"), z.server.trimmed());
    s.setValue(p + QStringLiteral("port"), z.port);
    s.setValue(p + QStringLiteral("benutzer"), z.benutzer.trimmed());
    s.setValue(p + QStringLiteral("verzeichnis"), z.verzeichnis.trimmed());
    s.setValue(p + QStringLiteral("veranstaltungAnhaengen"), z.veranstaltungAnhaengen);
    s.setValue(p + QStringLiteral("unterverzeichnis"), z.unterverzeichnis.trimmed());
    s.setValue(p + QStringLiteral("webadresse"), z.webadresse.trimmed());
    s.setValue(p + QStringLiteral("schluesseldatei"), z.schluesseldatei.trimmed());
}

} // namespace

bool exportEinstellungenMoeglich(const Veranstaltung &v) { return !v.kennung.empty(); }

std::optional<ExportEinstellungen> ladeExportEinstellungen(const Veranstaltung &v)
{
    if (!exportEinstellungenMoeglich(v))
        return std::nullopt;
    QSettings s;
    const QString p = praefix(v);
    if (!s.contains(p + QStringLiteral("ordner")))
        return std::nullopt;
    const auto wert = [&](const char *name, const QVariant &vorgabe) { return s.value(p + QLatin1String(name), vorgabe); };
    ExportEinstellungen e;
    HtmlExportOptionen &o = e.optionen;
    e.ordner = wert("ordner", QString()).toString();
    e.live = wert("live", false).toBool();
    o.titel = wert("titel", QString()).toString();
    o.untertitel = wert("untertitel", QString()).toString();
    o.logoPfad = wert("logo", QString()).toString();
    o.farbschema = static_cast<HtmlFarbschema>(wert("farbschema", static_cast<int>(HtmlFarbschema::Blau)).toInt());
    o.farbe = wert("farbe", o.farbe).toString();
    o.wertungenJeWertungsrichter = wert("wertungen", true).toBool();
    o.wertungenAuchGegenRegel = wert("wertungenAuchGegenRegel", false).toBool();
    o.vereine = wert("vereine", true).toBool();
    o.ergebnisErstNachAbschluss = wert("ergebnisErstNachAbschluss", true).toBool();
    o.suchmaschinen = wert("suchmaschinen", false).toBool();
    o.paarlisten = wert("paarlisten", true).toBool();
    o.zwischenstaende = wert("zwischenstaende", true).toBool();
    o.phasen = htmlPhasenAusText(wert("phasen", QString()).toString());
    o.nichtDurchgefuehrteAlsAusgefallen = wert("nichtDurchgefuehrtAusgefallen", false).toBool();
    o.ausgefalleneNichtExportieren = wert("ausgefalleneWeglassen", false).toBool();
    o.sprache = static_cast<HtmlSprache>(wert("sprache", static_cast<int>(HtmlSprache::Deutsch)).toInt());
    o.html = wert("formatHtml", true).toBool();
    o.text = wert("formatText", false).toBool();
    o.vorlage.ordner = wert("vorlageOrdner", QString()).toString();
    o.vorlage.cssDatei = wert("vorlageCss", QString()).toString();
    o.vorlage.kopfHtml = wert("vorlageKopf", QString()).toString();
    o.vorlage.fussHtml = wert("vorlageFuss", QString()).toString();
    o.vorlage.stilErsetzen = wert("vorlageStilErsetzen", false).toBool();
    e.hochladen = wert("hochladen", false).toBool();
    ladeZugang(s, p + QStringLiteral("upload/"), e.upload);
    return e;
}

void speichereExportEinstellungen(const Veranstaltung &v, const ExportEinstellungen &e)
{
    if (!exportEinstellungenMoeglich(v))
        return;
    QSettings s;
    const QString p = praefix(v);
    const auto setze = [&](const char *name, const QVariant &w) { s.setValue(p + QLatin1String(name), w); };
    const HtmlExportOptionen &o = e.optionen;
    setze("ordner", e.ordner);
    setze("live", e.live);
    setze("titel", o.titel);
    setze("untertitel", o.untertitel);
    setze("logo", o.logoPfad);
    setze("farbschema", static_cast<int>(o.farbschema));
    setze("farbe", o.farbe);
    setze("wertungen", o.wertungenJeWertungsrichter);
    setze("wertungenAuchGegenRegel", o.wertungenAuchGegenRegel);
    setze("vereine", o.vereine);
    setze("ergebnisErstNachAbschluss", o.ergebnisErstNachAbschluss);
    setze("suchmaschinen", o.suchmaschinen);
    setze("paarlisten", o.paarlisten);
    setze("zwischenstaende", o.zwischenstaende);
    setze("phasen", htmlPhasenText(o.phasen));
    setze("nichtDurchgefuehrtAusgefallen", o.nichtDurchgefuehrteAlsAusgefallen);
    setze("ausgefalleneWeglassen", o.ausgefalleneNichtExportieren);
    setze("sprache", static_cast<int>(o.sprache));
    setze("formatHtml", o.html);
    setze("formatText", o.text);
    setze("vorlageOrdner", o.vorlage.ordner);
    setze("vorlageCss", o.vorlage.cssDatei);
    setze("vorlageKopf", o.vorlage.kopfHtml);
    setze("vorlageFuss", o.vorlage.fussHtml);
    setze("vorlageStilErsetzen", o.vorlage.stilErsetzen);
    setze("hochladen", e.hochladen);
    speichereZugang(s, p + QStringLiteral("upload/"), e.upload);
}

UploadZugang zuletztGenutzterZugang()
{
    UploadZugang z;
    ladeZugang(QSettings(), QStringLiteral("htmlExport/upload/"), z);
    return z;
}

void merkeZugang(const UploadZugang &z)
{
    QSettings s;
    UploadZugang allgemein = z;
    allgemein.unterverzeichnis.clear(); // gehört zu dieser einen Veranstaltung
    speichereZugang(s, QStringLiteral("htmlExport/upload/"), allgemein);
}

bool hochladenVerfuegbar(QString *grund)
{
#ifdef TANZTURNIER_MIT_UPLOAD
    return CurlTransport::verfuegbar(grund);
#else
    if (grund)
        *grund = QObject::tr("Dieses Programm wurde ohne Hochladen (libcurl) gebaut.");
    return false;
#endif
}

std::shared_ptr<ExportZiel> exportZiel(const Veranstaltung &v, const ExportEinstellungen &e)
{
    if (!e.hochladen)
        return std::make_shared<LokalerOrdner>();
    const UploadZugang &z = e.upload;
    const QString fingerabdruck = z.protokoll == UploadProtokoll::Sftp
                                      ? bestaetigterHostschluessel(z.server, z.portOderVorgabe())
                                      : QString();
    const QString titel = QString::fromStdString(v.titel);
    const auto ziel = [&](UploadTransportFabrik fabrik) {
        auto s = std::make_shared<ServerZiel>(z, fingerabdruck, titel, std::move(fabrik));
        s->setzeHerkunft(v.kennung.empty() ? titel : QString::fromStdString(v.kennung), rechnerkennung());
        return s;
    };
    QString grund;
    if (!hochladenVerfuegbar(&grund))
        return ziel(fehlerFabrik(grund));
#ifdef TANZTURNIER_MIT_UPLOAD
    const bool mitSchluessel = z.protokoll == UploadProtokoll::Sftp && !z.schluesseldatei.trimmed().isEmpty();
    // Nie eine Rückfrage des Systems mitten im Turnier: nur, was schon freigegeben ist.
    const std::optional<QString> kennwort = z.vollstaendig() ? geheimspeicher().lies(z.konto(), false) : std::nullopt;
    if (!kennwort && !mitSchluessel)
        return ziel(
            fehlerFabrik(QObject::tr("Kein Kennwort für %1 vorhanden. Bitte im Exportdialog (Reiter „Hochladen“) "
                                     "eingeben und „Verbindung testen“ wählen.")
                             .arg(z.server.trimmed())));
    return ziel(curlTransportFabrik(z, kennwort.value_or(QString()), fingerabdruck));
#else
    return ziel(fehlerFabrik(grund));
#endif
}

Exportstand letzterExport(const Veranstaltung &v)
{
    Exportstand e;
    if (!exportEinstellungenMoeglich(v))
        return e;
    const QSettings s;
    const QString p = praefix(v);
    e.text = s.value(p + QStringLiteral("letzterLauf")).toString();
    e.ok = s.value(p + QStringLiteral("letzterLaufOk"), true).toBool();
    e.server = s.value(p + QStringLiteral("letzterLaufServer"), false).toBool();
    e.zuletztOk = s.value(p + QStringLiteral("zuletztOk")).toDateTime();
    e.imNetz = s.value(p + QStringLiteral("zuletztImNetz")).toDateTime();
    return e;
}

void merkeExport(const std::string &kennung, const HtmlExportErgebnis &erg, const QString &text)
{
    // Unter der Veranstaltung des Laufs, und nur, wenn ihre Einstellungen noch bestehen.
    QSettings s;
    const QString p = praefix(kennung);
    if (kennung.empty() || !s.contains(p + QStringLiteral("ordner")))
        return;
    s.setValue(p + QStringLiteral("letzterLauf"),
               QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat) + QStringLiteral(": ") + text);
    s.setValue(p + QStringLiteral("letzterLaufOk"), erg.ok);
    s.setValue(p + QStringLiteral("letzterLaufServer"), !erg.server.isEmpty());
    if (erg.ok)
        s.setValue(p + QStringLiteral("zuletztOk"), QDateTime::currentDateTime());
    if (erg.ok && !erg.server.isEmpty())
        s.setValue(p + QStringLiteral("zuletztImNetz"), QDateTime::currentDateTime());
}

void merkeZurueckgezogen(const std::string &kennung, const QString &text)
{
    HtmlExportErgebnis erg;
    erg.ok = true;
    merkeExport(kennung, erg, text);
    if (!kennung.empty())
        QSettings().remove(praefix(kennung) + QStringLiteral("zuletztImNetz"));
}

void merkeUnterverzeichnis(const Veranstaltung &v)
{
    QSettings s;
    const QString p = praefix(v) + QStringLiteral("upload/");
    if (exportEinstellungenMoeglich(v) && s.value(p + QStringLiteral("veranstaltungAnhaengen"), true).toBool()
        && s.contains(p + QStringLiteral("server")) && s.value(p + QStringLiteral("unterverzeichnis")).toString().isEmpty())
        s.setValue(p + QStringLiteral("unterverzeichnis"), uploadVerzeichnisName(QString::fromStdString(v.titel)));
}

bool uebernimmExportEinstellungen(const std::string &alteKennung, const std::string &neueKennung)
{
    if (alteKennung.empty() || neueKennung.empty() || alteKennung == neueKennung)
        return false;
    QSettings s;
    const QString alt = praefix(alteKennung), neu = praefix(neueKennung);
    s.beginGroup(alt.chopped(1));
    const QStringList namen = s.allKeys();
    s.endGroup();
    for (const QString &n : namen)
        if (!n.startsWith(QStringLiteral("letzter")) && !n.startsWith(QStringLiteral("zuletzt")) && n != QStringLiteral("upload/unterverzeichnis"))
            s.setValue(neu + n, s.value(alt + n));
    const bool live = s.value(alt + QStringLiteral("live"), false).toBool();
    if (!namen.isEmpty())
        s.setValue(neu + QStringLiteral("live"), false);
    return live;
}

LiveExport::LiveExport(const Veranstaltung &v, QObject *eltern) : QObject(eltern), m_v(v)
{
    m_pool.setMaxThreadCount(1);
    m_takt.setSingleShot(true);
    m_takt.setInterval(kRuhe);
    connect(&m_takt, &QTimer::timeout, this, [this] { aktualisiere(true); });
    m_neuversuch.setSingleShot(true);
    connect(&m_neuversuch, &QTimer::timeout, this, [this] {
        // Inzwischen ausgeschaltet oder vom Server genommen: nicht von selbst zurückholen.
        if (const auto e = ladeExportEinstellungen(m_v); e && (e->live || e->hochladen))
            aktualisiere(false);
    });
}

void LiveExport::setzeDatei(const QString &pfad)
{
    if (pfad == m_datei && m_dateiKennung == m_v.kennung)
        return;
    m_datei = pfad;
    m_dateiKennung = m_v.kennung;
    m_bisherigeDatei.clear();
    if (pfad.isEmpty() || !exportEinstellungenMoeglich(m_v))
        return;
    // Ein verschobenes Original gibt es am alten Ort nicht mehr: dann ist dies die Datei.
    const QString bisher = QSettings().value(praefix(m_v) + QStringLiteral("zuletztDatei")).toString();
    if (!bisher.isEmpty() && QFileInfo::exists(bisher)
        && QFileInfo(bisher).canonicalFilePath() != QFileInfo(pfad).canonicalFilePath())
        m_bisherigeDatei = bisher;
}

void LiveExport::uebernimmDatei()
{
    m_bisherigeDatei.clear();
    if (!m_datei.isEmpty() && exportEinstellungenMoeglich(m_v))
        QSettings().setValue(praefix(m_v) + QStringLiteral("zuletztDatei"), m_datei);
}

void LiveExport::aenderung()
{
    if (const auto e = ladeExportEinstellungen(m_v); e && e->live && !e->ordner.trimmed().isEmpty())
        m_takt.start(); // beginnt bei jeder Änderung neu
    else
        m_takt.stop();
}

bool LiveExport::aktualisiere(bool nurBeiAenderung)
{
    m_takt.stop();
    const auto e = ladeExportEinstellungen(m_v);
    if (!e || e->ordner.trimmed().isEmpty() || (nurBeiAenderung && (!e->live || andereDatei())))
        return false;
    if (!nurBeiAenderung)
        return ausloesen(0);
    if (m_laeuft || m_pause)
        merkeVor(kNurBeiAenderung);
    else
        pruefe(*e);
    return true;
}

// Abdruck aller Seiten mit festem Zeitstempel: nur ein geänderter Inhalt zählt.
void LiveExport::pruefe(const ExportEinstellungen &e)
{
    HtmlExportOptionen o = optionenFuerAlles(e.optionen);
    o.nurGeaenderte = false;
    o.zeitstempel = QDateTime(QDate(2000, 1, 1), QTime(0, 0));
    // Auch ein anderes Ziel ist eine Änderung (Hochladen eben eingeschaltet, neuer Server).
    const UploadZugang &z = e.upload;
    const QString ziel = e.ordner + QLatin1Char('|')
                         + (e.hochladen ? z.konto() + QLatin1Char('|') + uploadZielverzeichnis(z, QString::fromStdString(m_v.titel)) : QString());
    m_laeuft = m_prueft = true;
    m_pool.start([this, lauf = ++m_pruefung, stand = std::make_shared<const Veranstaltung>(m_v), ordner = e.ordner, o, ziel] {
        QCryptographicHash h(QCryptographicHash::Sha256);
        for (const auto &[name, inhalt] : planeHtmlExport(*stand, ordner, o).dateien) {
            h.addData(name.toUtf8());
            h.addData(inhalt);
        }
        h.addData(ziel.toUtf8());
        QMetaObject::invokeMethod(
            this, [this, lauf, stand, abdruck = h.result()] { geprueft(lauf, stand, abdruck); }, Qt::QueuedConnection);
    });
}

void LiveExport::geprueft(int lauf, const Stand &stand, const QByteArray &abdruck)
{
    m_laeuft = m_prueft = false;
    const auto e = ladeExportEinstellungen(m_v);
    // Inzwischen verworfen, andere Veranstaltung geöffnet oder ausgeschaltet?
    const bool gilt = lauf == m_pruefung && stand->kennung == m_v.kennung && e && e->live && !e->ordner.trimmed().isEmpty() && !andereDatei();
    if (gilt && m_pause) {
        merkeVor(kNurBeiAenderung); // die Einstellungen können sich gerade ändern: danach neu vergleichen
    } else if (gilt && (abdruck != m_abdruck || m_abdruckKennung != stand->kennung)) {
        uebernimmDatei();
        // Genau der verglichene Stand geht hinaus. Ein neuerer passte nicht zum
        // Abdruck: Nähme jemand die Änderung zurück, bliebe sie im Netz.
        starte(0, *e, stand);
        m_abdruck = abdruck;
        m_abdruckKennung = stand->kennung;
        return;
    }
    if (!m_pause)
        naechsterAusSchlange();
}

LiveExport::~LiveExport()
{
    // Vorgemerktes verfällt; ein angefangener Schreibvorgang wird zu Ende
    // geführt (atomar je Datei), die Rückmeldung an dieses Objekt entfällt.
    m_warteschlange.clear();
    abbrechen(); // Hochladen nicht zu Ende führen: nur kurz warten
    m_pool.waitForDone();
}

bool LiveExport::ausloesen(int turnierId)
{
    const auto e = ladeExportEinstellungen(m_v);
    if (!e || (turnierId != 0 && (!e->live || andereDatei())))
        return false;
    if (e->ordner.trimmed().isEmpty()) {
        emit meldung(tr("Automatischer Webseiten-Export: kein Zielordner eingestellt."), true);
        return false;
    }
    // Was jetzt hinausgeht, kennt der Abdruck nicht: sonst gälte ein sofort wieder
    // zurückgenommenes Ergebnis als „unverändert“ und bliebe im Netz.
    m_abdruck.clear();
    if (!andereDatei())
        uebernimmDatei();
    if (m_laeuft || m_pause)
        merkeVor(turnierId);
    else
        starte(turnierId, *e, std::make_shared<const Veranstaltung>(m_v));
    return true;
}

void LiveExport::merkeVor(int turnierId)
{
    const std::pair<std::string, int> eintrag{m_v.kennung, turnierId};
    if (std::find(m_warteschlange.begin(), m_warteschlange.end(), eintrag) == m_warteschlange.end())
        m_warteschlange.push_back(eintrag);
}

void LiveExport::starte(int turnierId, const ExportEinstellungen &e, Stand stand)
{
    m_laeuft = true;
    m_neuversuch.stop();
    emit gestartet(turnierId);
    std::shared_ptr<ExportZiel> ziel = exportZiel(*stand, e);
    m_aktiv = ziel;
    // Der Plan liest das Verzeichnis des Zielordners; der vorige Schreibvorgang
    // ist fertig, denn es läuft immer nur einer.
    m_pool.start([this, ziel, stand = std::move(stand), turnierId, ordner = e.ordner,
                  o = turnierId ? liveExportOptionen(e.optionen, turnierId) : optionenFuerAlles(e.optionen)] {
        const HtmlExportErgebnis erg = ziel->uebernimm(planeHtmlExport(*stand, ordner, o));
        QMetaObject::invokeMethod(
            this, [this, kennung = stand->kennung, turnierId, ordner, erg] { abgeschlossen(kennung, turnierId, ordner, erg); },
            Qt::QueuedConnection);
    });
    emit zustandGeaendert();
}

void LiveExport::warte() { m_pool.waitForDone(); }

void LiveExport::abbrechen()
{
    if (m_aktiv)
        m_aktiv->abbrechen();
    if (m_prueft) { // noch nichts geschrieben: gar nicht erst anfangen
        ++m_pruefung;
        const auto e = ladeExportEinstellungen(m_v);
        m_hochladenGescheitert = e && e->hochladen; // im Netz steht womöglich ein alter Stand
    }
}

void LiveExport::warteBedienbar(QWidget *eltern)
{
    if (m_laeuft)
        warteSchleife(eltern, tr("Der automatische Webseiten-Export läuft noch …"), false);
}

void LiveExport::verwirf()
{
    m_warteschlange.clear();
    ++m_pruefung;
    m_takt.stop();
    m_neuversuch.stop();
    m_fehlversuche = 0;
    m_hochladenGescheitert = false;
    m_abdruck.clear();
}

bool LiveExport::schliesseAb(QWidget *eltern)
{
    // Trifft beim Warten noch eine Änderung ein (Arbeitsplatz), geht auch sie mit.
    for (int i = 0; i < 3 && (m_takt.isActive() || !untaetig()); ++i) {
        if (m_takt.isActive())
            aktualisiere(true);
        if (!untaetig())
            warteSchleife(eltern, tr("Die Webseiten werden noch aktualisiert. „Abbrechen“ lässt den alten Stand im Netz."), true);
    }
    const bool offen = m_hochladenGescheitert;
    m_hochladenGescheitert = false;
    m_takt.stop();
    m_neuversuch.stop();
    m_fehlversuche = 0;
    return offen;
}

void LiveExport::warteSchleife(QWidget *eltern, const QString &text, bool alles)
{
    const auto fertigGewartet = [this, alles] { return alles ? untaetig() : !m_laeuft; };
    QEventLoop schleife;
    if (!alles)
        connect(this, &LiveExport::fertig, &schleife, &QEventLoop::quit);
    QProgressDialog anzeige(text, tr("Abbrechen"), 0, 0, eltern);
    anzeige.setWindowTitle(tr("Webseiten-Export"));
    anzeige.setWindowModality(Qt::WindowModal);
    // Ohne Gesamtzahl erscheint der Dialog sonst erst nach vier Sekunden.
    QTimer::singleShot(500, &anzeige, &QWidget::show);
    connect(&anzeige, &QProgressDialog::canceled, this, [this, alles] {
        if (alles)
            m_warteschlange.clear();
        abbrechen();
    });
    // Rückfallebene, falls die Rückmeldung schon vor dem Verbinden zugestellt war.
    QTimer pruefen;
    connect(&pruefen, &QTimer::timeout, &schleife, [fertigGewartet, &schleife] {
        if (fertigGewartet())
            schleife.quit();
    });
    pruefen.start(200);
    if (!fertigGewartet())
        schleife.exec();
}

void LiveExport::pausiere(bool an)
{
    m_pause = an;
    if (!an && !m_laeuft)
        naechsterAusSchlange();
}

void LiveExport::naechsterAusSchlange()
{
    while (!m_warteschlange.empty()) {
        const auto [kennung, naechster] = m_warteschlange.front();
        m_warteschlange.erase(m_warteschlange.begin());
        if (kennung == m_v.kennung && (naechster == kNurBeiAenderung ? aktualisiere(true) : ausloesen(naechster)) && m_laeuft)
            return; // nächster läuft; der Rest folgt nach dessen Ende
    }
}

void LiveExport::abgeschlossen(const std::string &kennung, int turnierId, const QString &ordner, const HtmlExportErgebnis &erg)
{
    m_laeuft = false;
    m_aktiv.reset();
    QString name = turnierId ? tr("Turnier %1").arg(turnierId) : tr("ganze Veranstaltung");
    for (std::size_t i = 0; kennung == m_v.kennung && i < m_v.turniere.size(); ++i)
        if (m_v.turniere[i].id == turnierId)
            name = anzeigeTitel(m_v.turniere[i], static_cast<int>(i));
    const QString zeit = QLocale().toString(QTime::currentTime(), QLocale::ShortFormat);
    QString text;
    if (erg.ok && !erg.server.isEmpty())
        text = tr("Webseiten automatisch aktualisiert (%1, %2): %3 Dateien nach %4, %5 hochgeladen nach %6")
                   .arg(name, zeit)
                   .arg(erg.dateien.size())
                   .arg(QDir::toNativeSeparators(ordner))
                   .arg(erg.hochgeladen.size())
                   .arg(erg.server);
    else if (erg.ok)
        text = tr("Webseiten automatisch aktualisiert (%1, %2): %3 Dateien nach %4")
                   .arg(name, zeit)
                   .arg(erg.dateien.size())
                   .arg(QDir::toNativeSeparators(ordner));
    else if (!erg.server.isEmpty())
        text = tr("Webseiten lokal aktualisiert, Hochladen nach %1 fehlgeschlagen (%2, %3): %4")
                   .arg(erg.server, name, zeit, kernText(erg.fehler.value(0, tr("unbekannter Fehler"))));
    else
        text = tr("Automatischer Webseiten-Export fehlgeschlagen (%1, %2): %3")
                   .arg(name, zeit, kernText(erg.fehler.value(0, tr("unbekannter Fehler"))));
    if (kennung == m_v.kennung)
        m_hochladenGescheitert = !erg.ok && !erg.server.isEmpty();
    if (!erg.ok)
        m_abdruck.clear(); // auch ohne neue Änderung erneut versuchen, sobald sich eine Gelegenheit ergibt
    if (erg.ok && !erg.server.isEmpty() && kennung == m_v.kennung)
        merkeUnterverzeichnis(m_v);
    if (erg.ok) {
        m_fehlversuche = 0;
    } else if (erg.erneutVersuchen && kennung == m_v.kennung) {
        const int wartezeit = std::min(kNeuversuch << std::min(m_fehlversuche, 4), kNeuversuchMax);
        ++m_fehlversuche;
        m_neuversuch.start(wartezeit);
        text += QLatin1Char(' ') + tr("Neuer Versuch in %1 min.").arg(wartezeit / 60000);
    }
    merkeExport(kennung, erg, text);
    emit meldung(text, !erg.ok);
    emit zustandGeaendert();
    emit fertig(erg);
    if (!m_pause)
        naechsterAusSchlange();
}

} // namespace tz
