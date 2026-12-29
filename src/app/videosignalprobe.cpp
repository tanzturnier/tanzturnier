// Proben und Messungen zum Bildgeber (videosignal.h), für `--video-signale`.
#include "videobrowser.h"
#include "videosaetze.h"
#include "videosignalzeile.h"

#include "demo.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QPainter>
#include <QPushButton>
#include <QUrl>
#include <QWebSocket>

#include <algorithm>
#include <cstring>
#include <cmath>
#include <mutex>
#include <vector>

namespace tz {

namespace {

// Nimmt Bilder entgegen und merkt sich Nummern, Zeitpunkte und auf Wunsch die Bilder.
struct Mitschrift {
    std::mutex sperre;
    std::vector<qint64> nummern;
    std::vector<double> ms;
    std::vector<QImage> bilder;
};
class Probesenke final : public Videosenke {
public:
    Probesenke(Mitschrift &m, bool bilder) : m_m(m), m_bilder(bilder) { m_uhr.start(); }
    bool sende(const QImage &bild, qint64 nr, QString *) override
    {
        const std::lock_guard halt(m_m.sperre);
        m_m.nummern.push_back(nr);
        m_m.ms.push_back(static_cast<double>(m_uhr.nsecsElapsed()) / 1e6);
        if (m_bilder)
            m_m.bilder.push_back(bild.copy());
        return true;
    }

private:
    Mitschrift &m_m;
    const bool m_bilder;
    QElapsedTimer m_uhr;
};

// Deckung nur 0 oder 255 und Schwarz, wo nichts deckt.
bool sauberesAlpha(const QImage &b)
{
    for (int y = 0; y < b.height(); ++y) {
        const auto *z = reinterpret_cast<const quint32 *>(b.constScanLine(y));
        for (int x = 0; x < b.width(); ++x)
            if (z[x] != 0 && (z[x] >> 24) != 255)
                return false;
    }
    return true;
}

} // namespace

QStringList pruefeVideosignale(int *fehler, const QString &nur)
{
    QStringList bericht;
    *fehler = 0;
    auto probe = [&](bool gut, const QString &was) {
        if (!gut)
            ++*fehler;
        bericht << (gut ? QStringLiteral("Signalprobe in Ordnung: %1") : QStringLiteral("FEHLER: Signalprobe %1")).arg(was);
    };

    const Veranstaltung v = druckDemo();
    QList<Videoszene> szenen;
    for (const Videobild b : {Videobild::Tanz, Videobild::Paar, Videobild::Ergebnis, Videobild::Wertung, Videobild::Podest,
                              Videobild::Siegerehrung, Videobild::Eroeffnung, Videobild::Uhr, Videobild::Nichts}) {
        Videowahl w;
        w.turnier = 0;
        w.runde = static_cast<int>(v.turniere.at(0).runden.size()) - 1;
        w.startnummer = v.turniere.at(0).runden.back().startnummern.at(0);
        w.bild = b;
        w.platz = 0;
        szenen << baueVideoszene(v, w);
    }
    Videogestaltung g;
    g.hintergrund = Videohintergrund::Durchsichtig;

    const auto dran = [&nur](const char *teil) { return nur.isEmpty() || nur == QLatin1String(teil); };

    if (dran("bild")) {
    // Jeder Übergang an mehreren Stellen: Alpha sauber, Streifen gleich dem Ganzen.
    bool alpha = true, streifen = true;
    for (const QSize &groesse : {QSize(1920, 1080), QSize(3840, 2160)}) {
        QImage ganz(groesse, QImage::Format_ARGB32_Premultiplied), geteilt(groesse, QImage::Format_ARGB32_Premultiplied);
        for (qsizetype i = 0; i < szenen.size(); ++i) {
            const Videoszene &von = i ? szenen.at(i - 1) : Videoszene();
            const Videoszene &nach = szenen.at(i);
            const double dauer = std::max(1.0, videouebergangDauer(von, nach));
            for (const double anteil : {0.13, 0.37, 0.71, 1.0}) {
                auto male = [&](QPainter &p, const QRect &r) { zeichneVideouebergang(p, r, von, nach, anteil * dauer, g); };
                {
                    QPainter p(&ganz);
                    male(p, ganz.rect());
                }
                zeichneInStreifen(geteilt, male);
                alpha = alpha && sauberesAlpha(ganz);
                if (ganz != geteilt) {
                    int zeile = 0;
                    while (std::memcmp(ganz.constScanLine(zeile), geteilt.constScanLine(zeile), static_cast<std::size_t>(ganz.bytesPerLine())) == 0)
                        ++zeile;
                    bericht << QStringLiteral("Abweichung %1×%2: „%3“, Anteil %4, Zeile %5")
                                   .arg(groesse.width()).arg(groesse.height()).arg(nach.titel).arg(anteil).arg(zeile);
                    streifen = false;
                }
            }
        }
    }
    probe(alpha, QStringLiteral("Einblendungen sind ganz deckend oder ganz durchsichtig, auch in Bewegung"));
    probe(streifen, QStringLiteral("auf mehreren Kernen gezeichnet entsteht dasselbe Bild"));
    {
        QImage b(1920, 1080, QImage::Format_ARGB32_Premultiplied);
        QPainter p(&b);
        zeichneVideoszene(p, b.rect(), szenen.at(1), g);
        p.end();
        const QImage k = keybild(b);
        probe(qRed(k.pixel(200, 960)) == 255 && qRed(k.pixel(960, 200)) == 0, QStringLiteral("die Matte ist weiß, wo die Grafik deckt"));
        Videogestaltung schwarz = g;
        schwarz.hintergrund = Videohintergrund::Schwarz;
        QImage s(b.size(), QImage::Format_RGB32);
        QPainter q(&s);
        zeichneVideoszene(q, s.rect(), szenen.at(1), schwarz);
        q.end();
        b.reinterpretAsFormat(QImage::Format_RGB32);
        s = s.convertToFormat(QImage::Format_RGB32);
        bool gleich = true;
        for (int y = 0; gleich && y < b.height(); ++y)
            for (int x = 0; gleich && x < b.width(); ++x)
                gleich = (b.pixel(x, y) & 0xffffff) == (s.pixel(x, y) & 0xffffff);
        probe(gleich, QStringLiteral("der Fill ist das Bild auf Schwarz"));
    }
    }

    // Durchlauf: so lange senden, wie die Bewegungen dauern. Der Aufrufer wartet hier.
    auto laufe = [&](std::unique_ptr<Videosenke> senke, const Videoformat &f, int ms, const QString &testbild) {
        Videosignal signal(std::move(senke), f, true);
        QString grund;
        QObject::connect(&signal, &Videosignal::gefallen, &signal, [&](const QString &x) { grund = x; }, Qt::DirectConnection);
        signal.setzeTestbild(!testbild.isEmpty(), testbild);
        signal.zeige(Videoszene(), g);
        signal.start(QThread::TimeCriticalPriority);
        QElapsedTimer uhr;
        uhr.start();
        for (qsizetype i = 0; uhr.elapsed() < ms && signal.isRunning(); ++i) {
            signal.zeige(szenen.at(i % szenen.size()), g);
            QThread::msleep(static_cast<unsigned long>(ms / szenen.size()));
        }
        Videosignal::Stand s = signal.stand();
        signal.halteAn();
        if (!grund.isEmpty())
            s.senke = QStringLiteral("GEFALLEN: ") + grund;
        return s;
    };

    if (dran("takt")) {
    for (const QString &name : {QStringLiteral("1080p50"), QStringLiteral("1080i50"), QStringLiteral("2160p50"), QStringLiteral("2160p60")}) {
        const Videoformat f = videoformat(name);
        Mitschrift m;
        const Videosignal::Stand s = laufe(std::make_unique<Probesenke>(m, false), f, 3600, {});
        bool steigend = !m.nummern.empty();
        std::vector<double> abstand;
        for (std::size_t i = 1; i < m.nummern.size(); ++i) {
            steigend = steigend && m.nummern[i] > m.nummern[i - 1];
            abstand.push_back(m.ms[i] - m.ms[i - 1]);
        }
        std::sort(abstand.begin(), abstand.end());
        const double p95 = abstand.empty() ? 0 : abstand[abstand.size() * 95 / 100];
        bericht << QStringLiteral("%1: %2 Bilder gesendet, %3 ausgefallen; Zeichnen Mittel %4 ms, längstes %5 ms; Bildabstand "
                                  "Soll %6 ms, 95 % unter %7 ms")
                       .arg(name).arg(s.bilder).arg(s.ausgefallen)
                       .arg(s.zeichnenMs, 0, 'f', 1).arg(s.zeichnenMaxMs, 0, 'f', 1).arg(f.dauerMs(), 0, 'f', 1).arg(p95, 0, 'f', 1);
        probe(steigend && s.bilder > 0, QStringLiteral("%1: Bildnummern steigen, nichts wird doppelt gezählt").arg(name));
    }

    // Halbbilder: In der Bewegung stammen gerade und ungerade Zeilen aus verschiedenen Zeitpunkten.
    {
        const Videoformat f = videoformat(QStringLiteral("1080i50"));
        Mitschrift m;
        {
            Videosignal signal(std::make_unique<Probesenke>(m, true), f, true);
            signal.zeige(Videoszene(), g);
            signal.start();
            QThread::msleep(120);
            signal.zeige(szenen.at(0), g);
            QThread::msleep(400);
        }
        bool kamm = false, ruhig = true;
        for (const QImage &b : m.bilder) {
            const auto *a = reinterpret_cast<const quint32 *>(b.constScanLine(960));
            const auto *c = reinterpret_cast<const quint32 *>(b.constScanLine(961));
            int breite[2] = {0, 0};
            for (int x = 0; x < b.width(); ++x) {
                breite[0] += (a[x] >> 24) == 255;
                breite[1] += (c[x] >> 24) == 255;
            }
            kamm = kamm || breite[1] > breite[0];
            ruhig = ruhig && breite[1] >= breite[0];
        }
        probe(kamm && ruhig, QStringLiteral("1080i50: das untere Halbbild ist in der Bewegung weiter als das obere"));
    }
    }

    // Hintergrundvideo: Auch ohne Bewegung geht jedes neue Bild hinaus, in allen Streifen dasselbe.
    if (dran("video")) {
        const auto satz = std::make_shared<const Videovorlage>(mitHintergrundvideo(*videosatz(QStringLiteral("satz:dtv"))));
        const Videoszene ergebnis = mitVorlage(szenen.at(2), satz);
        probe(zeigtHintergrundvideo(ergebnis), QStringLiteral("die Liste der Ergebnisse steht vor dem Hintergrundvideo"));
        class Stehsenke final : public Videosenke { // kommt mit Video nicht mit
        public:
            explicit Stehsenke(std::vector<QImage> &b) : m_b(b) {}
            bool sende(const QImage &bild, qint64, QString *) override
            {
                m_b.push_back(bild.copy(0, 1040, 1920, 40));
                return true;
            }
            bool kannVideo() const override { return false; }

        private:
            std::vector<QImage> &m_b;
        };
        const auto quelle = std::make_shared<Videoquelle>();
        Videogestaltung mitVideo = g;
        mitVideo.video = quelle;
        Mitschrift m;
        std::vector<QImage> fest;
        {
            Videosignal bewegt(std::make_unique<Probesenke>(m, true), videoformat(QStringLiteral("1080p25")), true);
            Videosignal steht(std::make_unique<Stehsenke>(fest), videoformat(QStringLiteral("1080p25")), true);
            for (Videosignal *s : {&bewegt, &steht}) {
                s->zeige(ergebnis, mitVideo);
                s->start();
            }
            for (int i = 0; i < 40; ++i) {
                QImage b(1280, 720, QImage::Format_RGB32);
                b.fill(i % 2 ? QColor(200, 0, 0) : QColor(0, 0, 200));
                quelle->lege(b);
                QThread::msleep(50);
            }
        }
        int rot = 0, blau = 0;
        bool einheitlich = true;
        for (std::size_t i = m.bilder.size() / 2; i < m.bilder.size(); ++i) { // die erste Hälfte gehört dem Auftritt
            const QRgb oben = m.bilder[i].pixel(2, 2), unten = m.bilder[i].pixel(2, 1077), rechts = m.bilder[i].pixel(1917, 540);
            einheitlich = einheitlich && oben == unten && oben == rechts;
            rot += oben == qRgb(200, 0, 0);
            blau += oben == qRgb(0, 0, 200);
        }
        probe(rot > 3 && blau > 3, QStringLiteral("das Hintergrundvideo läuft hinter der stehenden Liste (%1 und %2 Bilder)").arg(rot).arg(blau));
        probe(einheitlich, QStringLiteral("alle Teile eines Bilds zeigen dasselbe Videobild"));
        bool still = fest.size() > 10;
        for (std::size_t i = fest.size() * 3 / 4; i < fest.size(); ++i)
            still = still && fest[i] == fest.back() && fest[i].pixel(2, 20) != qRgb(200, 0, 0) && fest[i].pixel(2, 20) != qRgb(0, 0, 200);
        probe(still, QStringLiteral("wo kein Video geht, steht das Hintergrundbild der Vorlage"));

        // Eine Datei wirklich abspielen: für die Prüfung der fertigen Pakete (paket/ci) und zum Messen.
        if (const QString pfad = qEnvironmentVariable("TZ_HINTERGRUNDVIDEO"); !pfad.isEmpty()) {
            Hintergrundvideo film(pfad);
            QElapsedTimer uhr;
            uhr.start();
            quint64 anfang = 0;
            qint64 ab = 0;
            while (uhr.elapsed() < 8000 && film.fehler().isEmpty() && (ab == 0 || uhr.elapsed() - ab < 3000)) {
                QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 10);
                if (ab == 0 && film.quelle()->nummer() > 0) {
                    anfang = film.quelle()->nummer();
                    ab = std::max<qint64>(uhr.elapsed(), 1);
                }
            }
            QImage b;
            const auto bilder = film.quelle()->hole(&b) - anfang;
            probe(ab > 0 && bilder > 20 && !b.isNull() && film.fehler().isEmpty(),
                  QStringLiteral("„%1“ läuft: %2×%3, erstes Bild nach %4 ms, dann %5 Bilder je Sekunde %6")
                      .arg(pfad).arg(b.width()).arg(b.height()).arg(ab).arg(static_cast<double>(bilder) / 3.0, 0, 'f', 1).arg(film.fehler()));
            if (const QString ziel = qEnvironmentVariable("TZ_HINTERGRUNDVIDEO_BILD"); !ziel.isEmpty())
                b.save(ziel);
            mitVideo.video = film.quelle();
            Mitschrift takt;
            Videosignal signal(std::make_unique<Probesenke>(takt, false), videoformat(QStringLiteral("1080p50")), true);
            signal.zeige(ergebnis, mitVideo);
            signal.start();
            QThread::msleep(3000);
            const Videosignal::Stand s = signal.stand();
            bericht << QStringLiteral("1080p50 mit Hintergrundvideo: %1 Bilder, %2 ausgefallen; Zeichnen Mittel %3 ms, längstes %4 ms")
                           .arg(s.bilder).arg(s.ausgefallen).arg(s.zeichnenMs, 0, 'f', 1).arg(s.zeichnenMaxMs, 0, 'f', 1);
        }
    }

    // Echte Wege, soweit auf diesem Rechner vorhanden.
    QString grund;
    if (!dran("ndi")) {
    } else if (ndiVorhanden(&grund)) {
        const Videosignal::Stand s = laufe(ndiSenke(QStringLiteral("Tanzturnier Probe")), videoformat(QStringLiteral("1080p50")), 4000,
                                           QStringLiteral("NDI-Probe 1080p50"));
        probe(s.bilder > 100 && !s.senke.startsWith(QLatin1String("GEFALLEN")),
              QStringLiteral("NDI: %1 Bilder gesendet, %2").arg(s.bilder).arg(s.senke));
    } else {
        bericht << QStringLiteral("NDI übersprungen: %1").arg(grund);
    }
    // Für die Prüfung der fertigen Pakete (paket/ci): Dort müssen die Bibliotheken da sein und ein Bild übertragen.
    const bool omtPaket = qEnvironmentVariableIsSet("TZ_OMT_PAKET");
    if (!dran("omt")) {
    } else if (omtVorhanden(&grund)) {
        // Unmittelbar an die Senke, ohne Bildgeber: halb deckendes Rot muss mit einfachem Alpha ankommen.
        const Videoformat f = videoformat(QStringLiteral("1080p50"));
        QImage halb(f.breite, f.hoehe, QImage::Format_ARGB32_Premultiplied);
        halb.fill(qPremultiply(qRgba(255, 0, 0, 128)));
        const std::unique_ptr<Videosenke> senke = omtSenke(QStringLiteral("Tanzturnier Probe"), true);
        QString warum;
        bool laeuft = senke->oeffne(f, &warum);
        std::unique_ptr<OmtRueckweg> rueckweg;
        if (laeuft && omtPaket)
            rueckweg = std::make_unique<OmtRueckweg>();
        QRgb mitte = 0;
        int empfangen = 0;
        for (qint64 nr = 0; laeuft && nr < 100; ++nr) {
            nr = senke->warte(nr);
            laeuft = senke->sende(halb, nr, &warum);
            if (rueckweg && rueckweg->hole(&mitte))
                ++empfangen;
        }
        const bool empfaenger = senke->aufSendung() >= 0;
        probe(laeuft, QStringLiteral("OMT: sendet, %1").arg(laeuft ? senke->stand() : warum));
        // Die Attrappe aus tests/ gibt Rotlicht nur, wenn jedes Bild richtig ankam.
        if (qEnvironmentVariableIsSet("TZ_OMT_ATTRAPPE"))
            probe(empfaenger && senke->aufSendung() == 1, QStringLiteral("OMT: Bildaufbau, Zeitstempel und einfaches Alpha stimmen"));
        if (rueckweg) {
            const auto nah = [](int ist, int soll) { return std::abs(ist - soll) <= 8; }; // die Kompression ist nicht verlustfrei
            probe(empfangen > 10 && nah(qRed(mitte), 255) && nah(qGreen(mitte), 0) && nah(qBlue(mitte), 0) && nah(qAlpha(mitte), 128),
                  QStringLiteral("OMT: %1 Bilder zurück empfangen, Bildmitte Rot %2, Grün %3, Blau %4, Deckung %5")
                      .arg(empfangen).arg(qRed(mitte)).arg(qGreen(mitte)).arg(qBlue(mitte)).arg(qAlpha(mitte)));
        }
        rueckweg.reset();
        senke->schliesse();
    } else if (omtPaket) {
        probe(false, QStringLiteral("OMT: %1").arg(grund));
    } else {
        bericht << QStringLiteral("OMT übersprungen: %1").arg(grund);
    }
    if (dran("browser")) {
        // Kodierung: jede Einblendung mitten im Auftritt und fertig, eine nach der anderen.
        QImage vorher, beimEmpfaenger;
        bool gleich = true;
        qsizetype groesste = 0, ganze = 0;
        double laengste = 0;
        for (const Videoszene &s : szenen) {
            for (const double ms : {120.0, 300.0, 5000.0}) {
                Videogestaltung durchsichtig = g;
                durchsichtig.hintergrund = Videohintergrund::Durchsichtig;
                QImage b(1920, 1080, QImage::Format_ARGB32_Premultiplied);
                b.fill(Qt::transparent);
                {
                    QPainter p(&b);
                    zeichneVideouebergang(p, b.rect(), Videoszene(), s, ms, durchsichtig);
                }
                QElapsedTimer uhr;
                uhr.start();
                const QByteArray n = kodiereBildwechsel(vorher, b, ms);
                laengste = std::max(laengste, static_cast<double>(uhr.nsecsElapsed()) / 1e6);
                groesste = std::max(groesste, n.size());
                ganze = std::max(ganze, kodiereBildwechsel(QImage(), b, ms).size());
                gleich = gleich && (n.isEmpty() || dekodiereBildwechsel(n, beimEmpfaenger)) && beimEmpfaenger == b.convertToFormat(QImage::Format_RGBA8888);
                gleich = gleich && kodiereBildwechsel(b, b, ms).isEmpty();
                vorher = b;
            }
        }
        probe(gleich, QStringLiteral("Browserquelle: beim Empfänger steht Bildpunkt für Bildpunkt dasselbe Bild"));
        bericht << QStringLiteral("Browserquelle: Wechsel höchstens %1 KB, ganzes Bild höchstens %2 KB, Kodieren höchstens %3 ms")
                       .arg(groesste / 1024).arg(ganze / 1024).arg(laengste, 0, 'f', 1);
        // Halbdurchsichtiges aus Vorlagen kommt mit einfachem Alpha an, kaputte Nachrichten stören nicht.
        QImage halb(8, 2, QImage::Format_ARGB32_Premultiplied);
        halb.fill(qPremultiply(qRgba(200, 100, 50, 128)));
        QImage an;
        const QByteArray n = kodiereBildwechsel(QImage(), halb, 0);
        probe(dekodiereBildwechsel(n, an) && std::abs(qRed(an.pixel(3, 1)) - 200) <= 1 && qAlpha(an.pixel(3, 1)) == 128
                  && !dekodiereBildwechsel(n + QByteArray(8, '\xff'), an),
              QStringLiteral("Browserquelle: halbdurchsichtige Teile mit einfachem Alpha, Kaputtes wird abgewiesen"));

        // Echte Verbindung: Wer mitten in der Sendung dazukommt, hat gleich das ganze Bild.
        constexpr quint16 port = 18794;
        const Videoformat f = videoformat(QStringLiteral("1080p50"));
        Videosignal signal(browserSenke(QStringLiteral("probe"), false, port), f, true);
        QString gefallen;
        QObject::connect(&signal, &Videosignal::gefallen, qApp, [&](const QString &x) { gefallen = x; });
        signal.zeige(szenen.at(0), g);
        signal.start(QThread::TimeCriticalPriority);
        auto warteAuf = [&](int ms, auto &&bis) {
            QElapsedTimer uhr;
            uhr.start();
            while (uhr.elapsed() < ms && !bis())
                QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            return bis();
        };
        warteAuf(1500, [] { return false; });
        QImage gesehen;
        int bilder = 0, zeichen = 0;
        bool sauber = true, fremderWeg = false;
        QWebSocket ws, fremd;
        QObject::connect(&ws, &QWebSocket::binaryMessageReceived, &ws, [&](const QByteArray &x) {
            sauber = dekodiereBildwechsel(x, gesehen) && sauber;
            ++bilder;
        });
        QObject::connect(&ws, &QWebSocket::textMessageReceived, &ws, [&](const QString &) { ++zeichen; });
        QObject::connect(&fremd, &QWebSocket::disconnected, &fremd, [&] { fremderWeg = true; });
        ws.open(QUrl(QStringLiteral("ws://127.0.0.1:%1/probe").arg(port + 1)));
        fremd.open(QUrl(QStringLiteral("ws://127.0.0.1:%1/falsch").arg(port + 1)));
        const auto fertig = [&](const Videoszene &s) {
            QImage b(1920, 1080, QImage::Format_ARGB32_Premultiplied);
            b.fill(Qt::transparent);
            QPainter p(&b);
            Videogestaltung durchsichtig = g;
            durchsichtig.hintergrund = Videohintergrund::Durchsichtig;
            zeichneVideoszene(p, b.rect(), s, durchsichtig);
            p.end();
            return b.convertToFormat(QImage::Format_RGBA8888);
        };
        const QImage erstes = fertig(szenen.at(0)), letztes = fertig(szenen.at(1));
        const bool gleichDa = warteAuf(2000, [&] { return bilder > 0; }) && gesehen == erstes;
        probe(gleichDa && bilder == 1, QStringLiteral("Browserquelle: spät dazugekommen, sofort das ganze Bild"));
        warteAuf(1200, [&] { return zeichen > 0 && fremderWeg; });
        probe(fremderWeg && zeichen > 0 && bilder == 1,
              QStringLiteral("Browserquelle: falscher Schlüssel fliegt raus, ein stehendes Bild kostet nur das Lebenszeichen"));
        signal.zeige(szenen.at(1), g);
        const bool angekommen = warteAuf(3000, [&] { return gesehen == letztes; });
        probe(angekommen && sauber && bilder > 10, QStringLiteral("Browserquelle: Übergang in %1 Bildern, am Ende steht das neue Bild").arg(bilder));
        ws.sendTextMessage(QStringLiteral("aktiv"));
        probe(warteAuf(2500, [&] { return signal.stand().aufSendung == 1; }), QStringLiteral("Browserquelle: Rotlicht aus OBS kommt an"));
        // Zweites Programm auf demselben Rechner: Meldung statt Absturz.
        Videosignal zweites(browserSenke(QStringLiteral("probe"), false, port), f, true);
        QString grundZwei;
        QObject::connect(&zweites, &Videosignal::gefallen, qApp, [&](const QString &x) { grundZwei = x; });
        zweites.start();
        probe(warteAuf(2000, [&] { return !grundZwei.isEmpty(); }) && gefallen.isEmpty(), QStringLiteral("Browserquelle: belegter Port wird gemeldet"));
        ws.close();
        signal.halteAn();
    }
    if (!dran("sdi"))
        return bericht;
    const QList<Decklinkgeraet> karten = decklinkGeraete(&grund);
    if (karten.isEmpty())
        bericht << QStringLiteral("DeckLink übersprungen: %1").arg(grund);
    for (const Decklinkgeraet &k : karten)
        bericht << QStringLiteral("DeckLink gefunden: %1%2").arg(k.name, k.keyFill ? QStringLiteral(", Key und Fill möglich") : QString());
    if (!karten.isEmpty()) {
        const bool kf = karten.first().keyFill;
        for (const QString &name : {QStringLiteral("1080i50"), QStringLiteral("2160p50")}) {
            const Videosignal::Stand s = laufe(decklinkSenke(0, kf), videoformat(name), 2500, {});
            probe(s.bilder > 40 && !s.senke.startsWith(QLatin1String("GEFALLEN")),
                  QStringLiteral("DeckLink %1%2: %3 Bilder, %4 ausgefallen, %5")
                      .arg(name, kf ? QStringLiteral(" mit Key") : QString()).arg(s.bilder).arg(s.ausgefallen).arg(s.senke));
        }
    }
    // Gerät im Betrieb abziehen und wieder anstecken; geht nur mit der Attrappe aus tests/.
    const QString weg = qEnvironmentVariable("TZ_DECKLINK_WEG");
    if (!karten.isEmpty() && !weg.isEmpty()) {
        QFile::remove(weg);
        VideoSignalzeile z(VideoSignalzeile::Art::Sdi);
        z.zeige(szenen.at(1), g);
        auto warteAuf = [&](int ms, auto &&bis) {
            QElapsedTimer uhr;
            uhr.start();
            while (uhr.elapsed() < ms && !bis()) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                QThread::msleep(5);
            }
            return bis();
        };
        for (QPushButton *k : z.findChildren<QPushButton *>())
            if (k->text() == VideoSignalzeile::tr("Starten"))
                k->click();
        warteAuf(1500, [] { return false; });
        const bool lief = z.aktiv() && z.stoerung().isEmpty();
        QFile datei(weg);
        const bool gelegt = datei.open(QIODevice::WriteOnly);
        datei.close();
        const bool gemeldet = warteAuf(6000, [&] { return !z.stoerung().isEmpty(); });
        const bool bleibt = z.aktiv();
        QFile::remove(weg);
        const bool wieder = warteAuf(8000, [&] { return z.stoerung().isEmpty(); });
        probe(gelegt && lief && gemeldet && bleibt && wieder,
              QStringLiteral("SDI-Gerät abgezogen und wieder angesteckt: gemeldet, dann läuft es von selbst weiter"));
        z.beende();
    }
    return bericht;
}

} // namespace tz
