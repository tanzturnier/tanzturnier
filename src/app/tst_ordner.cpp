// Veranstaltungsordner: ein Unterordner je Veranstaltung (ADR-35) und das
// Einordnen von Dateien, die frühere Fassungen nebeneinander abgelegt haben.
#include "ordner.h"

#include "daten/dateisperre.h"
#include "daten/sicherung.h"
#include "daten/speicher.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSemaphore>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QElapsedTimer>
#include <QtTest>

#include <limits>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif

using namespace tz;

namespace {

void schreibe(const QString &pfad, const QByteArray &inhalt)
{
    QDir().mkpath(QFileInfo(pfad).absolutePath());
    QFile f(pfad);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(inhalt);
}

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(fehlt)");
}

void altbestand(const QDir &d, const QString &name)
{
    Veranstaltung v;
    v.titel = name.toStdString();
    v.datumVon = "2026-05-01";
    QVERIFY(speichere(v, d.filePath(name + ".json")));
}

} // namespace

class TstOrdner : public QObject {
    Q_OBJECT
private slots:
    // Prüfrunde 2026-12-31, VA-5: Lässt sich der Ordner nicht nutzen, nennt die Meldung Grund und Ausweg.
    void gesperrterOrdnerNenntDenAusweg()
    {
        QTemporaryDir tmp;
        const QDir d(tmp.path());
        const QString neu = d.filePath("Tanzturnier/Veranstaltungen");
        QCOMPARE(ordner::hindernis(neu), QString()); // entsteht erst mit der ersten Veranstaltung
        schreibe(d.filePath("Tanzturnier"), "Datei statt Ordner");
        QVERIFY2(ordner::hindernis(neu).contains("ist eine Datei, kein Ordner"), qPrintable(ordner::hindernis(neu)));
        QString fehler;
        QVERIFY(!ordner::speichereNeu(Veranstaltung(), neu + "/Ball/Ball.json", &fehler));
        QVERIFY2(fehler.contains("ist eine Datei, kein Ordner") && fehler.contains("„Ordner ändern …“"), qPrintable(fehler));
    }

    void wartenHaeltDieOberflaecheNichtAn()
    {
        // Der Zugriff steht wie bei der Rückfrage von macOS, bis die Oberfläche etwas getan hat.
        QSemaphore antwort;
        int takte = 0, hinweise = 0;
        QTimer t;
        connect(&t, &QTimer::timeout, this, [&] {
            if (++takte == 10)
                antwort.release();
        });
        t.start(10);
        bool frei = false;
        ordner::warteAufZugriff({}, [&] { ++hinweise; }, 20, [&] { frei = antwort.tryAcquire(1, 10000); });
        QVERIFY(frei);
        QVERIFY(takte >= 10);
        QCOMPARE(hinweise, 1);
        // Antwortet der Ordner sofort oder fehlt er, erscheint kein Hinweis.
        QTemporaryDir d;
        ordner::warteAufZugriff(d.path(), [&] { ++hinweise; }, 5000);
        ordner::warteAufZugriff(d.filePath("fehlt"), [&] { ++hinweise; }, 5000);
        QCOMPARE(hinweise, 1);
    }

    // Die Startseite liest bei jedem Start alle Dateien. Vollständig geladen dauerten 30 große Veranstaltungen Sekunden.
    void listeLaedtNichtJedeVeranstaltungGanz()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        Veranstaltung v;
        v.titel = "Großer Ball";
        v.kennung = "k-1";
        v.datumVon = "2026-05-01";
        v.datumBis = "2026-05-02";
        v.turnierstaette.ort = "Musterstadt";
        for (int i = 1; i <= 15; ++i) {
            Turnier x;
            x.id = i;
            x.titel = "Turnier";
            for (int m = 1; m <= 60; ++m) {
                Meldung e;
                e.starterId = e.startnummer = m;
                x.meldungen.push_back(e);
            }
            for (int r = 0; r < 4; ++r) {
                Runde runde;
                for (int n = 1; n <= 60; ++n)
                    runde.startnummern.push_back(n);
                x.runden.push_back(runde);
            }
            v.turniere.push_back(x);
        }
        for (int i = 1; i <= 900; ++i) {
            Starter s;
            s.id = i;
            s.partner.nachname = "Muster";
            v.starter.push_back(s);
        }
        QStringList pfade;
        for (int i = 0; i < 30; ++i) {
            pfade << d.filePath(QStringLiteral("Ball %1/Ball %1.json").arg(i));
            QVERIFY(ordner::speichereNeu(v, pfade.last()));
        }
        // Gegen dieselbe Arbeit gemessen statt gegen eine feste Zeit: der bessere von je drei Läufen.
        qint64 ganz = std::numeric_limits<qint64>::max(), nurListe = ganz;
        QList<Veranstaltungseintrag> l;
        for (int lauf = 0; lauf < 3; ++lauf) {
            QElapsedTimer uhr;
            uhr.start();
            for (const QString &p : std::as_const(pfade)) {
                Veranstaltung x;
                QVERIFY(lade(p, x));
            }
            ganz = std::min(ganz, uhr.nsecsElapsed());
            uhr.start();
            l = ordner::liste(t.path());
            nurListe = std::min(nurListe, uhr.nsecsElapsed());
        }
        QCOMPARE(l.size(), 30);
        QCOMPARE(l.first().titel, QStringLiteral("Großer Ball"));
        QCOMPARE(l.first().kennung, QStringLiteral("k-1"));
        QCOMPARE(l.first().datumVon, QStringLiteral("2026-05-01"));
        QCOMPARE(l.first().datumBis, QStringLiteral("2026-05-02"));
        QCOMPARE(l.first().ort, QStringLiteral("Musterstadt"));
        QCOMPARE(l.first().turniere, 15);
        qInfo("30 Dateien: ganz %lld ms, Liste %lld ms", ganz / 1000000, nurListe / 1000000);
        QVERIFY2(nurListe * 10 < ganz * 7, qPrintable(QStringLiteral("Liste %1 ms, vollständig %2 ms").arg(nurListe / 1000000).arg(ganz / 1000000)));
    }

    // Die Liste lehnt ab, was auch das Öffnen ablehnt, und unterscheidet beschädigt von neuer.
    void unlesbareInDerListe()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        schreibe(d.filePath("a/a.json"), "{\"format\": 3, \"titel\": \"Ba");
        schreibe(d.filePath("b/b.json"), "{\"format\": 3, \"turniere\": 5}");
        schreibe(d.filePath("c/c.json"), QStringLiteral("{\"format\": %1}").arg(kFormatHoechstens + 1).toUtf8());
        const auto l = ordner::liste(t.path());
        QCOMPARE(l.size(), 3);
        for (const Veranstaltungseintrag &e : l) {
            Veranstaltung v;
            QString fehler;
            QVERIFY(!e.lesbar && !lade(e.pfad, v, &fehler));
            QCOMPARE(e.fehler, fehler);
            QCOMPARE(e.neueresFormat, e.pfad.endsWith(QLatin1String("c.json")));
        }
    }

    void neuUndDuplizieren()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        const QString a = ordner::neu(t.path(), "Ball", "2026-05-01", "Ort");
        QCOMPARE(a, d.filePath("2026-05-01 Ball/2026-05-01 Ball.json"));
        QCOMPARE(ordner::neu(t.path(), "Ball", "2026-05-01", "Ort"), d.filePath("2026-05-01 Ball (2)/2026-05-01 Ball (2).json"));
        // Die Kopie liegt neben dem Original, nicht darin.
        QCOMPARE(ordner::dupliziere(a), d.filePath("2026-05-01 Ball (Kopie)/2026-05-01 Ball (Kopie).json"));
        QCOMPARE(ordner::liste(t.path()).size(), 3);
        // Punkt am Ende: unter Windows kein gültiger Ordnername.
        QCOMPARE(ordner::freierPfad(t.path(), "Club e.V.", ""), d.filePath("Club e.V/Club e.V.json"));
        QVERIFY(!d.exists("Club e.V")); // ein Vorschlag legt nichts an
        // Eine noch einzeln liegende Datei belegt den Namen.
        altbestand(d, "Alt");
        QCOMPARE(ordner::freierPfad(t.path(), "Alt", ""), d.filePath("Alt (2)/Alt (2).json"));
    }

    void umbenennen()
    {
        QTemporaryDir t;
        const QString a = ordner::neu(t.path(), "Ball", "2026-05-01", "Ort");
        const QString b = ordner::neu(t.path(), "Gala", "2026-05-02", "Ort");
        // Ein Feld, das dieser Programmstand nicht kennt, übersteht das Umbenennen.
        QJsonObject vorher = QJsonDocument::fromJson(lies(a)).object();
        vorher["kuenftig"] = 7;
        schreibe(a, QJsonDocument(vorher).toJson());
        QCOMPARE(ordner::anNachbartagen(ordner::liste(t.path()), QDate(2026, 5, 2), {}, b), QStringList({"Ball"}));

        QString fehler;
        QVERIFY2(ordner::benenneUm(a, " test: Ball ", &fehler), qPrintable(fehler));
        QJsonObject nachher = QJsonDocument::fromJson(lies(a)).object(); // gleicher Pfad
        QCOMPARE(nachher["titel"].toString(), QString("test: Ball"));
        nachher["titel"] = vorher["titel"];
        QCOMPARE(nachher, vorher); // sonst nichts geändert, auch nicht die Kennung
        QVERIFY(!QFile::exists(Dateisperre::sperrdatei(a)));
        // Als Testveranstaltung zählt sie nicht mehr als Nachbar.
        QVERIFY(ordner::anNachbartagen(ordner::liste(t.path()), QDate(2026, 5, 2), {}, b).isEmpty());
    }

    void umbenennenLehntAb()
    {
        QTemporaryDir t;
        const QString a = ordner::neu(t.path(), "Ball", "2026-05-01", "Ort");
        const QByteArray vorher = lies(a);
        QString fehler;
        QVERIFY(!ordner::benenneUm(a, "  ", &fehler) && !fehler.isEmpty());
        QCOMPARE(lies(a), vorher);
        { // anderswo geöffnet: Dort überschriebe das nächste Speichern den neuen Titel
            Dateisperre offen;
            QCOMPARE(offen.nimm(a), Dateisperre::Ergebnis::Gesperrt);
            fehler.clear();
            QVERIFY(!ordner::benenneUm(a, "Test: Ball", &fehler) && !fehler.isEmpty());
            QCOMPARE(lies(a), vorher);
        }
        QVERIFY(ordner::benenneUm(a, "Test: Ball"));
        for (const QByteArray &inhalt : {QByteArray("kaputt"), QByteArray("{\"format\":99,\"titel\":\"Ball\"}")}) {
            schreibe(a, inhalt);
            fehler.clear();
            QVERIFY(!ordner::benenneUm(a, "Test: Ball", &fehler) && !fehler.isEmpty());
            QCOMPARE(lies(a), inhalt);
        }
    }

    void exportUndImport()
    {
        QTemporaryDir t, post, t2;
        const QString a = ordner::neu(t.path(), "Ball", "2026-05-01", "Ort");
        schreibe(QFileInfo(a).absolutePath() + "/2026-05-01 Ball.digi", "PINs");
        const QString datei = QDir(post.path()).filePath("Ball.json");
        QString fehler;
        QVERIFY2(ordner::exportiere(t.path(), a, datei, &fehler), qPrintable(fehler));
        QCOMPARE(lies(datei), lies(a));
        QCOMPARE(QDir(post.path()).entryList(QDir::Files), QStringList({"Ball.json"})); // ohne PINs
        // In den Veranstaltungsordner exportiert, stünde sie doppelt in der Liste; auf sich selbst schon gar nicht.
        QVERIFY(!ordner::exportiere(t.path(), a, QDir(t.path()).filePath("x.json"), &fehler) && !fehler.isEmpty());
        QVERIFY(!ordner::exportiere(t.path(), a, a));
        QCOMPARE(ordner::liste(t.path()).size(), 1);
        QVERIFY(!ordner::exportiere(t.path(), a, QDir(post.path()).filePath("fehlt/x.json"), &fehler));

        // Auf dem anderen Rechner: dieselbe Veranstaltung, die gedruckten Codes gelten weiter.
        const QString b = ordner::importiere(t2.path(), datei, false, &fehler);
        QCOMPARE(b, QDir(t2.path()).filePath("2026-05-01 Ball/2026-05-01 Ball.json"));
        QCOMPARE(lies(b), lies(a));
        QVERIFY(QFile::exists(datei));
        // Kommt sie zurück: daneben, mit eigener Kennung.
        const QByteArray vorher = lies(a);
        const QString c = ordner::importiere(t.path(), datei, true, &fehler);
        Veranstaltung alt, neu;
        QVERIFY(lade(a, alt) && lade(c, neu));
        QCOMPARE(lies(a), vorher);
        QCOMPARE(neu.titel, std::string("Ball (importiert)"));
        QVERIFY(!neu.kennung.empty() && neu.kennung != alt.kennung);
        QCOMPARE(neu.checkin.codeSchluessel, alt.checkin.codeSchluessel);
        // Fremdes und Beschädigtes hinterlässt nichts.
        for (const QByteArray &inhalt : {QByteArray("kaputt"), QByteArray("{\"x\":1}")}) {
            schreibe(datei, inhalt);
            fehler.clear();
            QVERIFY(ordner::importiere(t2.path(), datei, false, &fehler).isEmpty() && !fehler.isEmpty());
        }
        QCOMPARE(QDir(t2.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size(), 1);
    }

    // Prüfrunde 4, R4-DS-1: Der Export enthält die ganze Veranstaltung und war für andere Konten lesbar.
    void exportNurFuerDasEigeneKonto()
    {
#ifdef Q_OS_WIN
        QSKIP("Unter Windows regeln das die Rechte des Ordners.");
#else
        const mode_t maske = umask(022); // sonst verdeckt eine strengere Vorgabe des Kontos den Fehler
        const auto zurueck = qScopeGuard([maske] { umask(maske); });
        QTemporaryDir t, post;
        const QString a = ordner::neu(t.path(), "Ball", "2026-05-01", "Ort");
        const QString datei = QDir(post.path()).filePath("Ball.json");
        const QFileDevice::Permissions fremde = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther | QFileDevice::WriteOther;
        QVERIFY(ordner::exportiere(t.path(), a, datei));
        QVERIFY(!(QFile::permissions(datei) & fremde));
        // Umbenennen über eine früher offen abgelegte Datei.
        QVERIFY(QFile::setPermissions(a, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther));
        QVERIFY(ordner::benenneUm(a, "Anders"));
        QVERIFY(!(QFile::permissions(a) & fremde));
#endif
    }

    void listeLiestBeideAblagen()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Alt");
        const QString neu = ordner::neu(t.path(), "Neu", "2026-06-01", "");
        Veranstaltung v;
        QVERIFY(lade(neu, v));
        QVERIFY(legeSicherungAn(v, neu, Sicherungsanlass::VonHand, {}).ok);
        QVERIFY(legeSicherungAn(v, d.filePath("Alt.json"), Sicherungsanlass::VonHand, {}).ok);
        schreibe(d.filePath("2026-06-01 Neu/fremd.json"), "{\"x\":1}");
        QCOMPARE(ordner::liste(t.path()).size(), 2); // weder Sicherungen noch fremde Dateien
        // Eine beschädigte Veranstaltung verschwindet nicht aus der Liste.
        schreibe(neu, "kaputt");
        const auto l = ordner::liste(t.path());
        QCOMPARE(l.size(), 2);
        QCOMPARE(std::ranges::count_if(l, [](const auto &e) { return !e.lesbar; }), 1);
    }

    void einordnen()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Ball");
        altbestand(d, "Ball.Herbst"); // Name des einen beginnt mit dem des anderen
        const QByteArray ball = lies(d.filePath("Ball.json"));
        for (const char *e : {"digi", "digiprotokoll", "alt-herkunft", "digi.defekt-20260101-000000"}) {
            schreibe(d.filePath(QStringLiteral("Ball.%1").arg(e)), QByteArray("ball-") + e);
            schreibe(d.filePath(QStringLiteral("Ball.Herbst.%1").arg(e)), QByteArray("herbst-") + e);
        }
        QVERIFY(QFile::setPermissions(d.filePath("Ball.digi"), QFile::ReadOwner | QFile::WriteOwner));
        Veranstaltung v;
        QVERIFY(lade(d.filePath("Ball.json"), v));
        QVERIFY(legeSicherungAn(v, d.filePath("Ball.json"), Sicherungsanlass::VonHand, {}).ok);
        schreibe(d.filePath("fremd.json"), "{\"x\":1}");
        schreibe(d.filePath("Notiz.txt"), "bleibt");

        const auto e = ordner::raeumeEin(t.path(), 0);
        QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler.join('\n')));
        QCOMPARE(e.umgezogen.size(), 2);
        QCOMPARE(e.umgezogen.value(QFileInfo(d.filePath("Ball.json")).absoluteFilePath()),
                 QFileInfo(d.filePath("Ball/Ball.json")).absoluteFilePath());
        QCOMPARE(lies(d.filePath("Ball/Ball.json")), ball);
        for (const char *n : {"digi", "digiprotokoll", "alt-herkunft", "digi.defekt-20260101-000000"}) {
            QCOMPARE(lies(d.filePath(QStringLiteral("Ball/Ball.%1").arg(n))), QByteArray("ball-") + n);
            QCOMPARE(lies(d.filePath(QStringLiteral("Ball.Herbst/Ball.Herbst.%1").arg(n))), QByteArray("herbst-") + n);
        }
#ifndef Q_OS_WIN
        QCOMPARE(QFile::permissions(d.filePath("Ball/Ball.digi")) & 0x0077, QFileDevice::Permissions());
#endif
        QCOMPARE(sicherungen(d.filePath("Ball/Ball.json")).size(), 1);
        QCOMPARE(d.entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name),
                 QStringList({"Ball", "Ball.Herbst", "Notiz.txt", "fremd.json"}));
        QVERIFY(ordner::raeumeEin(t.path(), 0).umgezogen.isEmpty()); // zweiter Lauf ändert nichts
        // Den Unterordner selbst als Ordner gewählt: keine weitere Ebene.
        QVERIFY(ordner::raeumeEin(d.filePath("Ball"), 0).umgezogen.isEmpty());
        QVERIFY(QFile::exists(d.filePath("Ball/Ball.json")));
    }

    void geradeBeschriebenesBleibtLiegen()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Ball");
        schreibe(d.filePath("Ball.digi"), "zustand");
        const auto altere = [&](const QString &name) {
            QFile f(d.filePath(name));
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(-3600), QFileDevice::FileModificationTime));
        };
        altere("Ball.json"); // die Datei ruht, der Digi-Zustand noch nicht
        QVERIFY(ordner::raeumeEin(t.path()).umgezogen.isEmpty());
        QVERIFY(QFile::exists(d.filePath("Ball.json")) && !d.exists("Ball"));
        altere("Ball.digi");
        QCOMPARE(ordner::raeumeEin(t.path()).umgezogen.size(), 1);
    }

    // In einem anderen Fenster offen: nicht unter ihm wegräumen oder löschen.
    void geoeffnetesBleibtLiegen()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Ball");
        Dateisperre s;
        QCOMPARE(s.nimm(d.filePath("Ball.json")), Dateisperre::Ergebnis::Gesperrt);
        QVERIFY(ordner::raeumeEin(t.path(), 0).umgezogen.isEmpty());
        QString fehler;
        QVERIFY(!ordner::inPapierkorb(d.filePath("Ball.json"), &fehler) && fehler.contains("geöffnet"));
        QVERIFY(QFile::exists(d.filePath("Ball.json")));
        s.gib();
        QCOMPARE(ordner::raeumeEin(t.path(), 0).umgezogen.size(), 1);
    }

    void einordnenUeberschreibtNichts()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Ball");
        schreibe(d.filePath("Ball.digi"), "oben");
        schreibe(d.filePath("Ball/Ball.json"), "schon da");
        const auto e = ordner::raeumeEin(t.path(), 0);
        QCOMPARE(e.fehler.size(), 1);
        QVERIFY(e.umgezogen.isEmpty());
        QCOMPARE(lies(d.filePath("Ball/Ball.json")), QByteArray("schon da"));
        QCOMPARE(lies(d.filePath("Ball.digi")), QByteArray("oben"));
        QVERIFY(QFile::exists(d.filePath("Ball.json")));
    }

    void abgebrochenerUmzugGehtWeiter()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Ball");
        schreibe(d.filePath("Ball/Ball.digi"), "schon umgezogen");
        schreibe(d.filePath("Ball.digiprotokoll"), "noch oben");
        QCOMPARE(ordner::raeumeEin(t.path(), 0).umgezogen.size(), 1);
        QCOMPARE(lies(d.filePath("Ball/Ball.digi")), QByteArray("schon umgezogen"));
        QCOMPARE(lies(d.filePath("Ball/Ball.digiprotokoll")), QByteArray("noch oben"));
    }

    void ganzOderGarNicht()
    {
#ifdef Q_OS_WIN
        QSKIP("Rechte sperren das Verschieben nur unter Unix");
#else
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Ball");
        schreibe(d.filePath("Ball.digi"), "zustand");
        QDir().mkpath(d.filePath("Ball"));
        QVERIFY(QFile::setPermissions(d.filePath("Ball"), QFile::ReadOwner | QFile::ExeOwner));
        if (QFile probe(d.filePath("Ball/probe")); probe.open(QIODevice::WriteOnly))
            QSKIP("Rechte wirken hier nicht (root)");
        const auto e = ordner::raeumeEin(t.path(), 0);
        QFile::setPermissions(d.filePath("Ball"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QCOMPARE(e.fehler.size(), 1);
        QVERIFY(QFile::exists(d.filePath("Ball.json")) && QFile::exists(d.filePath("Ball.digi")));
        QVERIFY(QDir(d.filePath("Ball")).isEmpty());
#endif
    }

    // Scheitert der Umzug, bleibt auch kein leerer Ordner zurück, der eigens dafür angelegt wurde.
    void gescheiterterUmzugOhneLeerenOrdner()
    {
#ifdef Q_OS_WIN
        QSKIP("Rechte sperren das Verschieben nur unter Unix");
#else
        QTemporaryDir t;
        const QDir d(t.path());
        altbestand(d, "Ball");
        schreibe(d.filePath("Ball.ablage/x"), "zustand");
        QVERIFY(QFile::setPermissions(d.filePath("Ball.ablage"), QFile::ReadOwner | QFile::ExeOwner));
        const auto frei = qScopeGuard([&] { QFile::setPermissions(d.filePath("Ball.ablage"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); });
        if (QFile probe(d.filePath("Ball.ablage/probe")); probe.open(QIODevice::WriteOnly))
            QSKIP("Rechte wirken hier nicht (root)");
        const auto e = ordner::raeumeEin(t.path(), 0);
        QCOMPARE(e.fehler.size(), 1);
        QVERIFY(QFile::exists(d.filePath("Ball.json")));
        QCOMPARE(lies(d.filePath("Ball.ablage/x")), QByteArray("zustand"));
        QVERIFY(!QFileInfo::exists(d.filePath("Ball")));
#endif
    }

    void speichervorgabeImmerMitOrdner()
    {
        QTemporaryDir t;
        qputenv("TANZTURNIER_VERANSTALTUNGEN", t.path().toUtf8());
        const QString gemerkt = ordner::speichervorgabe("a.pdf");
        qputenv("TANZTURNIER_VERANSTALTUNGEN", QDir(t.path()).filePath("fehlt").toUtf8());
        const QString fehlt = ordner::speichervorgabe("a.pdf");
        qunsetenv("TANZTURNIER_VERANSTALTUNGEN");
        QCOMPARE(gemerkt, QDir(t.path()).filePath("a.pdf"));
        QCOMPARE(fehlt, QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath("a.pdf"));
        QCOMPARE(ordner::speichervorgabe("a.pdf", t.path()), QDir(t.path()).filePath("a.pdf"));
    }

    void papierkorbNurEigenerOrdner()
    {
        QTemporaryDir t;
        const QDir d(t.path());
        const QString a = ordner::neu(t.path(), "Ball", "2026-05-01", "");
        QVERIFY(ordner::ordnerGehtMit(a));
        altbestand(QDir(QFileInfo(a).absolutePath()), "Zweite");
        QVERIFY(!ordner::ordnerGehtMit(a)); // sonst ginge die zweite mit
        // Sammelordner heißt zufällig wie eine Datei darin.
        const QString sammel = d.dirName();
        altbestand(d, sammel);
        QVERIFY(!ordner::ordnerGehtMit(d.filePath(sammel + ".json")));
    }
};

QTEST_GUILESS_MAIN(TstOrdner)
#include "tst_ordner.moc"
