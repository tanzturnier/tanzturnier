#include "liveexport.h"
#include "anzeigenamen.h"

#include "seiten.h"
#include "upload/zugangsdaten.h"
#ifdef TANZTURNIER_MIT_UPLOAD
#include "upload/curltransport.h"
#endif

#include <QDateTime>
#include <QEventLoop>
#include <QProgressDialog>
#include <QTimer>
#include <QDir>
#include <QLocale>
#include <QSettings>
#include <QTime>

#include <algorithm>

namespace tz {

namespace {

QString praefix(const std::string &kennung)
{
    return QStringLiteral("htmlExport/veranstaltung/%1/").arg(QString::fromStdString(kennung));
}
QString praefix(const Veranstaltung &v) { return praefix(v.kennung); }

// Übertragung, die sofort mit einem festen Fehler endet (kein Kennwort,
// Programm ohne Hochladen): der Export meldet das Hochladen dann als gescheitert.
class FehlerTransport final : public UploadTransport {
public:
    explicit FehlerTransport(UploadFehler f) : m_f(std::move(f)) {}
    bool verbinde(UploadFehler &f) override { f = m_f; return false; }
    bool legeAb(const QString &, const QByteArray &, UploadFehler &f) override { f = m_f; return false; }
    bool entferne(const QString &, UploadFehler &f) override { f = m_f; return false; }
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
    z.veranstaltungAnhaengen = s.value(p + QStringLiteral("veranstaltungAnhaengen"), false).toBool();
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
    o.vereine = wert("vereine", true).toBool();
    o.zwischenstaende = wert("zwischenstaende", true).toBool();
    o.phasen = htmlPhasenAusText(wert("phasen", QString()).toString());
    o.endergebnisErstNachAbschluss = wert("endergebnisErstNachAbschluss", false).toBool();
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
    setze("vereine", o.vereine);
    setze("zwischenstaende", o.zwischenstaende);
    setze("phasen", htmlPhasenText(o.phasen));
    setze("endergebnisErstNachAbschluss", o.endergebnisErstNachAbschluss);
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
    speichereZugang(s, QStringLiteral("htmlExport/upload/"), z);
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
    QString grund;
    if (!hochladenVerfuegbar(&grund))
        return std::make_shared<ServerZiel>(z, fingerabdruck, titel, fehlerFabrik(grund));
#ifdef TANZTURNIER_MIT_UPLOAD
    const bool mitSchluessel = z.protokoll == UploadProtokoll::Sftp && !z.schluesseldatei.trimmed().isEmpty();
    // Nie eine Rückfrage des Systems mitten im Turnier: nur, was schon freigegeben ist.
    const std::optional<QString> kennwort = z.vollstaendig() ? geheimspeicher().lies(z.konto(), false) : std::nullopt;
    if (!kennwort && !mitSchluessel)
        return std::make_shared<ServerZiel>(
            z, fingerabdruck, titel,
            fehlerFabrik(QObject::tr("Kein Kennwort für %1 vorhanden. Bitte im Exportdialog (Reiter „Hochladen“) "
                                     "eingeben und „Verbindung testen“ wählen.")
                             .arg(z.server.trimmed())));
    return std::make_shared<ServerZiel>(z, fingerabdruck, titel,
                                        curlTransportFabrik(z, kennwort.value_or(QString()), fingerabdruck));
#else
    return std::make_shared<ServerZiel>(z, fingerabdruck, titel, fehlerFabrik(grund));
#endif
}

QString letzterLiveExport(const Veranstaltung &v)
{
    if (!exportEinstellungenMoeglich(v))
        return {};
    return QSettings().value(praefix(v) + QStringLiteral("letzterLauf")).toString();
}

LiveExport::LiveExport(const Veranstaltung &v, QObject *eltern) : QObject(eltern), m_v(v)
{
    m_pool.setMaxThreadCount(1);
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
    if (!e || !e->live)
        return false;
    if (e->ordner.trimmed().isEmpty()) {
        emit meldung(tr("Automatischer Webseiten-Export: kein Zielordner eingestellt."), true);
        return false;
    }
    if (m_laeuft || m_pause) {
        const std::pair<std::string, int> eintrag{m_v.kennung, turnierId};
        if (std::find(m_warteschlange.begin(), m_warteschlange.end(), eintrag) == m_warteschlange.end())
            m_warteschlange.push_back(eintrag);
        return true;
    }
    // Inhalte hier erzeugen (Modell, Kern-Kataloge), nur das Schreiben im Arbeits-Thread.
    // Der Plan liest das Verzeichnis des Zielordners; deshalb erst planen, wenn
    // der vorige Schreibvorgang fertig ist.
    HtmlExportPlan plan = planeHtmlExport(m_v, e->ordner, liveExportOptionen(e->optionen, turnierId));
    m_laeuft = true;
    emit gestartet(turnierId);
    const QString ordner = e->ordner;
    const std::string kennung = m_v.kennung;
    std::shared_ptr<ExportZiel> ziel = exportZiel(m_v, *e);
    m_aktiv = ziel;
    m_pool.start([this, ziel, plan = std::move(plan), kennung, turnierId, ordner] {
        const HtmlExportErgebnis erg = ziel->uebernimm(plan);
        QMetaObject::invokeMethod(
            this, [this, kennung, turnierId, ordner, erg] { abgeschlossen(kennung, turnierId, ordner, erg); },
            Qt::QueuedConnection);
    });
    return true;
}

void LiveExport::warte() { m_pool.waitForDone(); }

void LiveExport::abbrechen()
{
    if (m_aktiv)
        m_aktiv->abbrechen();
}

void LiveExport::warteBedienbar(QWidget *eltern)
{
    if (!m_laeuft)
        return;
    QEventLoop schleife;
    connect(this, &LiveExport::fertig, &schleife, &QEventLoop::quit);
    QProgressDialog anzeige(tr("Der automatische Webseiten-Export läuft noch …"), tr("Abbrechen"), 0, 0, eltern);
    anzeige.setWindowTitle(tr("Webseiten-Export"));
    anzeige.setWindowModality(Qt::WindowModal);
    anzeige.setMinimumDuration(500);
    connect(&anzeige, &QProgressDialog::canceled, this, &LiveExport::abbrechen);
    // Rückfallebene, falls die Rückmeldung schon vor dem Verbinden zugestellt war.
    QTimer pruefen;
    connect(&pruefen, &QTimer::timeout, &schleife, [this, &schleife] {
        if (!m_laeuft)
            schleife.quit();
    });
    pruefen.start(200);
    if (m_laeuft)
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
        if (kennung == m_v.kennung && ausloesen(naechster) && m_laeuft)
            return; // nächster läuft; der Rest folgt nach dessen Ende
    }
}

void LiveExport::abgeschlossen(const std::string &kennung, int turnierId, const QString &ordner, const HtmlExportErgebnis &erg)
{
    m_laeuft = false;
    m_aktiv.reset();
    QString name = tr("Turnier %1").arg(turnierId);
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
    // Unter der Veranstaltung des Laufs, und nur, wenn ihre Einstellungen noch bestehen.
    if (QSettings einst; !kennung.empty() && einst.contains(praefix(kennung) + QStringLiteral("ordner")))
        einst.setValue(praefix(kennung) + QStringLiteral("letzterLauf"), text);
    emit meldung(text, !erg.ok);
    emit fertig(erg);
    if (!m_pause)
        naechsterAusSchlange();
}

} // namespace tz
