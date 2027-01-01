// Reine Logik des Mehrplatzbetriebs, ohne Netz: Ankündigungsformat,
// Rahmenschutz, Rollenautomat, Sperren, Änderungsfolge, Ampel.
#include "netz/aenderungsprotokoll.h"
#include "netz/ampel.h"
#include "netz/identitaet.h"
#include "netz/protokoll.h"
#include "netz/rollenautomat.h"
#include "netz/sperrverwaltung.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace tz::netz;

namespace {
const QString kV = QStringLiteral("veranstaltung-A");
const QString kW = QStringLiteral("veranstaltung-B");

Ankuendigung hr(const QString &rechner, quint64 amtszeit, const QString &v = kV)
{
    Ankuendigung a;
    a.veranstaltung = v;
    a.veranstaltungName = QStringLiteral("Ball");
    a.rechner = rechner;
    a.rechnerName = rechner;
    a.amtszeit = amtszeit;
    a.port = 47801;
    return a;
}

Auftrag auftrag(const QString &urheber, quint64 nr, const QString &bereich = QStringLiteral("starter:1"),
                qint64 erwartet = -1)
{
    Auftrag a;
    a.urheber = urheber;
    a.auftragNr = nr;
    a.bereich = bereich;
    a.erwarteterBereichsstand = erwartet;
    a.nutzlast = QByteArray("{\"x\":") + QByteArray::number(nr) + '}';
    return a;
}
} // namespace

class TestNetzlogik : public QObject {
    Q_OBJECT
private slots:
    // ------------------------------------------------------------ Format
    void ankuendigung_hinUndZurueck()
    {
        Ankuendigung a = hr(QStringLiteral("r1"), 3);
        a.veranstaltungDatum = QStringLiteral("2027-03-14");
        a.fingerabdruck = QStringLiteral("ab12");
        a.stand = 4711;
        a.nimmtAn = false;
        const auto b = Ankuendigung::dekodieren(a.kodieren());
        QVERIFY(b);
        QCOMPARE(b->veranstaltung, a.veranstaltung);
        QCOMPARE(b->veranstaltungDatum, a.veranstaltungDatum);
        QCOMPARE(b->rechner, a.rechner);
        QCOMPARE(b->amtszeit, quint64(3));
        QCOMPARE(b->port, quint16(47801));
        QCOMPARE(b->stand, quint64(4711));
        QCOMPARE(b->fingerabdruck, a.fingerabdruck);
        QCOMPARE(b->nimmtAn, false);
        QVERIFY(a.kodieren().size() < kAnkuendigungMaxBytes);
    }

    void ankuendigung_fremdesWirdVerworfen()
    {
        QVERIFY(!Ankuendigung::dekodieren("hallo"));
        QVERIFY(!Ankuendigung::dekodieren("{\"k\":\"ANDERS\",\"p\":1}"));
        QByteArray d = hr(QStringLiteral("r1"), 1).kodieren();
        const QByteArray p = "\"p\":" + QByteArray::number(kProtokollVersion);
        QVERIFY(d.contains(p));
        QVERIFY(!Ankuendigung::dekodieren(QByteArray(d).replace(p, "\"p\":0")));
        QVERIFY(!Ankuendigung::dekodieren(QByteArray(d).replace("\"a\":\"1\"", "\"a\":\"0\"")));
        QVERIFY(!Ankuendigung::dekodieren(QByteArray(2000, '{')));
    }

    // Rückmeldung 2027-01-01: Die Top-Turnier-Bridge sendet keine Programmversion. Passte ihr Protokoll nicht,
    // verschwand sie still, und niemand wusste, warum.
    void ankuendigung_anderesProtokollOhneProgrammversion()
    {
        for (const int p : {3, kProtokollVersion - 1, kProtokollVersion + 1}) {
            Ankuendigung a = hr(QStringLiteral("r1"), 1);
            a.protokoll = p;
            QVERIFY(a.programm.isEmpty());
            const auto b = Ankuendigung::dekodieren(a.kodieren());
            QVERIFY(b);
            QCOMPARE(b->protokoll, p);
        }
    }

    // Programmversion (ADR-34): stört den MAC nicht.
    void ankuendigung_programmversion()
    {
        const QByteArray k = kopplungsschluessel(QStringLiteral("ABC-DEF"), kV);
        Ankuendigung a = hr(QStringLiteral("r1"), 1);
        a.signieren(k);
        const QByteArray mac = a.mac;
        a.programm = QStringLiteral("26.1226.1900");
        a.signieren(k);
        QCOMPARE(a.mac, mac); // sonst hielten ältere Stände sie für unecht
        auto b = Ankuendigung::dekodieren(a.kodieren());
        QVERIFY(b && b->echt(k));
        QCOMPARE(b->programm, a.programm);
        a.protokoll = kProtokollVersion + 1;
        b = Ankuendigung::dekodieren(a.kodieren());
        QVERIFY(b);
        QCOMPARE(b->protokoll, kProtokollVersion + 1);
        a.protokoll = 0;
        QVERIFY(!Ankuendigung::dekodieren(a.kodieren()));
    }

    void ankuendigung_macNurMitKopplungsschluessel()
    {
        const QByteArray k = kopplungsschluessel(QStringLiteral("ABC-DEF"), kV);
        Ankuendigung a = hr(QStringLiteral("r1"), 2);
        a.fingerabdruck = QString(64, QLatin1Char('f'));
        a.signieren(k);
        const auto b = Ankuendigung::dekodieren(a.kodieren());
        QVERIFY(b);
        QVERIFY(b->echt(k));
        QVERIFY(!b->echt(kopplungsschluessel(QStringLiteral("XYZ"), kV)));
        QVERIFY(!b->echt(kopplungsschluessel(QStringLiteral("ABC-DEF"), kW)));
        Ankuendigung c = *b;
        c.amtszeit = 3; // verfälscht
        QVERIFY(!c.echt(k));
        Ankuendigung ohne = hr(QStringLiteral("r1"), 2);
        QVERIFY(!ohne.echt(k));
    }

    void identitaet_erzeugenSpeichernLaden()
    {
        QString fehler;
        const auto id = identitaetErzeugen(QStringLiteral("Büro 1"), &fehler);
        QVERIFY2(id, qPrintable(fehler));
        QCOMPARE(id->fingerabdruck().size(), 64);
        QVERIFY(id->zertifikat.isSelfSigned());
        QCOMPARE(id->zertifikat.subjectInfo(QSslCertificate::CommonName).value(0), QStringLiteral("Büro 1"));
        QVERIFY(id->fingerabdruck() != identitaetErzeugen(QStringLiteral("Büro 1"))->fingerabdruck());
        QTemporaryDir dir;
        const QString pfad = dir.filePath(QStringLiteral("netz"));
        const auto a = identitaetLadenOderErzeugen(pfad, QStringLiteral("R"), &fehler);
        QVERIFY2(a, qPrintable(fehler));
        const QFileInfo key(QDir(pfad).filePath(QStringLiteral("netz-schluessel.pem")));
        QVERIFY(key.exists());
#ifdef Q_OS_WIN
        // Unix-Rechte wirken unter Windows nicht (Qt meldet ohne NTFS-Abfrage
        // pauschal lesbar); der Schlüssel liegt im Benutzerprofil (arc42-Risiko).
        QVERIFY(key.isReadable());
#else
        QCOMPARE(key.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther
                                      | QFileDevice::WriteGroup | QFileDevice::WriteOther),
                 QFileDevice::Permissions());
#endif
        const auto b = identitaetLadenOderErzeugen(pfad, QStringLiteral("R"), &fehler);
        QVERIFY(b);
        QCOMPARE(b->fingerabdruck(), a->fingerabdruck()); // stabil über Neustarts
        QVERIFY(!identitaetBeschaedigt(pfad));
        QVERIFY(!identitaetBeschaedigt(dir.filePath(QStringLiteral("leer")))); // wird beim Start angelegt
        // Unlesbare Datei wird nicht still ersetzt.
        QFile f(key.filePath());
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("kaputt");
        f.close();
        QVERIFY(!identitaetLadenOderErzeugen(pfad, QStringLiteral("R"), &fehler));
        QVERIFY(!fehler.isEmpty());
        QVERIFY(identitaetBeschaedigt(pfad));
        // Der Rat aus „Verbindung prüfen“: beide umbenennen und neu starten.
        for (const char *n : {"netz-schluessel.pem", "netz-zertifikat.pem"})
            QVERIFY(QFile::rename(QDir(pfad).filePath(QLatin1String(n)), QDir(pfad).filePath(QLatin1String(n) + QStringLiteral(".alt"))));
        QVERIFY(!identitaetBeschaedigt(pfad));
        QVERIFY(identitaetLadenOderErzeugen(pfad, QStringLiteral("R"), &fehler));
    }

    void kopplung_codeUndSchluessel()
    {
        const QString c = kopplungscodeErzeugen();
        QCOMPARE(c.size(), 15); // 12 Zeichen + 3 Striche
        QVERIFY(!c.contains(QLatin1Char('O')) && !c.contains(QLatin1Char('0')));
        QCOMPARE(kopplungscodeNormalisieren(QStringLiteral("abc-def ghj")), QStringLiteral("ABCDEFGHJ"));
        QCOMPARE(kopplungsschluessel(QStringLiteral("abc-def"), kV),
                 kopplungsschluessel(QStringLiteral("ABCDEF"), kV));
        QVERIFY(kopplungsschluessel(QStringLiteral("ABCDEF"), kV)
                != kopplungsschluessel(QStringLiteral("ABCDEF"), kW));
    }

    void rahmenschutz_verfaelschtUndWiederholt()
    {
        const QByteArray k = zufall(32);
        Rahmenschutz senderSeite(k), empfaenger(k);
        QJsonObject o;
        o[QStringLiteral("typ")] = QStringLiteral("x");
        const QString r1 = senderSeite.verpacken(o);
        const QString r2 = senderSeite.verpacken(o);
        QVERIFY(empfaenger.entpacken(r1));
        QVERIFY(!empfaenger.entpacken(r1)); // wiedereingespielt
        QString falsch = r2;
        falsch.replace(QStringLiteral("\"x\""), QStringLiteral("\"y\""));
        QVERIFY(!empfaenger.entpacken(falsch)); // verfälscht
        QVERIFY(empfaenger.entpacken(r2));
        Rahmenschutz fremd(zufall(32));
        QVERIFY(!fremd.entpacken(senderSeite.verpacken(o))); // anderer Schlüssel
    }

    // ------------------------------------------------------------ Rollenautomat
    void rolle_startGetrenntUndFolgt()
    {
        Testuhr u;
        Rollenautomat r(QStringLiteral("ich"), kV, u);
        QCOMPARE(r.rolle(), Rolle::Getrennt);
        QVERIFY(!r.nimmtAenderungenAn());
        r.ankuendigungEmpfangen(hr(QStringLiteral("m"), 1), QStringLiteral("10.0.0.2"));
        QCOMPARE(r.rolle(), Rolle::Arbeitsplatz);
        QCOMPARE(r.gefolgterHauptrechner()->adresse, QStringLiteral("10.0.0.2"));
        QVERIFY(!r.nimmtAenderungenAn());
    }

    void rolle_hauptrechnerVerlorenNieAutomatischUebernehmen()
    {
        Testuhr u;
        Zeiten z;
        Rollenautomat r(QStringLiteral("ich"), kV, u, z);
        r.ankuendigungEmpfangen(hr(QStringLiteral("m"), 1), QStringLiteral("a"));
        u.vor(z.hauptrechnerVerlorenMs - 1);
        QCOMPARE(r.rolle(), Rolle::Arbeitsplatz);
        u.vor(1);
        QCOMPARE(r.rolle(), Rolle::Getrennt);
        u.vor(600000);
        QCOMPARE(r.rolle(), Rolle::Getrennt); // wird nie von selbst Hauptrechner
        QVERIFY(!r.binHauptrechner());
    }

    void rolle_ernennungNurVonHandMitHoehererAmtszeit()
    {
        Testuhr u;
        Zeiten z;
        Rollenautomat r(QStringLiteral("ich"), kV, u, z);
        r.ankuendigungEmpfangen(hr(QStringLiteral("m"), 4), QStringLiteral("a"));
        QCOMPARE(r.ernennen(), Rollenautomat::Ernennung::AndererHauptrechnerAktiv);
        QCOMPARE(r.rolle(), Rolle::Arbeitsplatz);
        u.vor(z.hauptrechnerVerlorenMs);
        QCOMPARE(r.ernennen(), Rollenautomat::Ernennung::Ernannt);
        QCOMPARE(r.rolle(), Rolle::Hauptrechner);
        QCOMPARE(r.eigeneAmtszeit(), quint64(5));
        QVERIFY(r.nimmtAenderungenAn());
    }

    void rolle_ernennungTrotzAktivemErzeugtAbloesung()
    {
        Testuhr u;
        Rollenautomat r(QStringLiteral("ich"), kV, u);
        r.ankuendigungEmpfangen(hr(QStringLiteral("m"), 1), QStringLiteral("a"));
        QCOMPARE(r.ernennen(true), Rollenautomat::Ernennung::Ernannt);
        QCOMPARE(r.eigeneAmtszeit(), quint64(2));
        // Der alte meldet sich noch mit Amtszeit 1: ich bleibe Hauptrechner.
        r.ankuendigungEmpfangen(hr(QStringLiteral("m"), 1), QStringLiteral("a"));
        QCOMPARE(r.rolle(), Rolle::Hauptrechner);
        QCOMPARE(r.andereHauptrechner().size(), 1); // Hinweis auf den veralteten
    }

    void rolle_gleicheAmtszeitIstKonfliktBisAufloesungVonHand()
    {
        Testuhr u;
        Zeiten z;
        Rollenautomat r(QStringLiteral("ich"), kV, u, z);
        r.ernennen();
        QCOMPARE(r.eigeneAmtszeit(), quint64(1));
        r.ankuendigungEmpfangen(hr(QStringLiteral("zwilling"), 1), QStringLiteral("a"));
        QCOMPARE(r.rolle(), Rolle::Konflikt);
        QVERIFY(!r.nimmtAenderungenAn());
        u.vor(z.hauptrechnerVerlorenMs * 10);
        QCOMPARE(r.rolle(), Rolle::Konflikt); // Zwilling verstummt: bleibt Konflikt
        QCOMPARE(r.ernennen(true), Rollenautomat::Ernennung::Ernannt);
        QCOMPARE(r.rolle(), Rolle::Hauptrechner);
        QCOMPARE(r.eigeneAmtszeit(), quint64(2));
    }

    void protokoll_zwillingeGleicherAmtszeitBrauchenAbzug()
    {
        Aenderungsprotokoll m1(kV), m2(kV);
        m1.anordnen(auftrag(QStringLiteral("a"), 1), 1, 0, QStringLiteral("M1"));
        m2.anordnen(auftrag(QStringLiteral("b"), 1), 1, 0, QStringLiteral("M2"));
        QVERIFY(!m1.passt(m2.position())); // gleiche Nummer und Amtszeit, anderer Verlauf
        QCOMPARE(m2.uebernehmen(m1.aenderungen()[0]), Aenderungsprotokoll::Uebernahme::Abweichung);
        const auto verwaist = m2.uebernehmeAbzug(m1.abzug());
        QCOMPARE(verwaist.size(), 1);
        QCOMPARE(verwaist[0].urheber, QStringLiteral("b"));
    }

    void rolle_hoehereAmtszeitLoestAbDauerhaft()
    {
        Testuhr u;
        Zeiten z;
        Rollenautomat r(QStringLiteral("ich"), kV, u, z);
        r.ernennen();
        r.ankuendigungEmpfangen(hr(QStringLiteral("neu"), 2), QStringLiteral("a"));
        QCOMPARE(r.rolle(), Rolle::Konflikt);
        QVERIFY(r.abgeloest());
        u.vor(z.hauptrechnerVerlorenMs * 10);
        QCOMPARE(r.rolle(), Rolle::Konflikt); // lebt nicht von selbst wieder auf
        r.zuruecktreten();
        QCOMPARE(r.rolle(), Rolle::Getrennt);
        r.ankuendigungEmpfangen(hr(QStringLiteral("neu"), 2), QStringLiteral("a"));
        QCOMPARE(r.rolle(), Rolle::Arbeitsplatz);
        QCOMPARE(r.gefolgterHauptrechner()->rechner, QStringLiteral("neu"));
    }

    // Verstummt der spätere, bleibt der abgelöste abgelöst; nur ein ausdrücklicher Abschied zählt.
    void rolle_abschiedDesSpaeteren()
    {
        Testuhr u;
        Zeiten z;
        Rollenautomat r(QStringLiteral("ich"), kV, u, z);
        Netzuebersicht l(u, z);
        r.ernennen();
        Ankuendigung a = hr(QStringLiteral("spaeter"), 2);
        r.ankuendigungEmpfangen(a, QStringLiteral("a"));
        l.ankuendigungEmpfangen(a, QStringLiteral("a"));
        QVERIFY(r.abgeloest() && !r.abloesendeVerabschiedet());
        u.vor(z.hauptrechnerVerlorenMs * 10);
        QVERIFY(r.andereHauptrechner().isEmpty());
        QVERIFY(!r.abloesendeVerabschiedet());
        r.ankuendigungEmpfangen(a, QStringLiteral("a"));
        l.ankuendigungEmpfangen(a, QStringLiteral("a"));
        QCOMPARE(l.veranstaltungen().size(), 1);
        a.port = 0;
        const auto gelesen = Ankuendigung::dekodieren(a.kodieren());
        QVERIFY(gelesen && gelesen->abschied());
        r.ankuendigungEmpfangen(*gelesen, QStringLiteral("a"));
        l.ankuendigungEmpfangen(*gelesen, QStringLiteral("a"));
        QVERIFY(r.abloesendeVerabschiedet() && r.andereHauptrechner().isEmpty());
        QCOMPARE(r.rolle(), Rolle::Konflikt); // entscheidet, wer den Automaten benutzt
        QVERIFY(l.veranstaltungen().isEmpty());
        r.kenneAmtszeit(9); // aus der Datei: von wem, ist nicht bekannt
        QVERIFY(!r.abloesendeVerabschiedet());
    }

    void rolle_arbeitsplatzFolgtHoechsterNieAelterer()
    {
        Testuhr u;
        Zeiten z;
        Rollenautomat r(QStringLiteral("ich"), kV, u, z);
        r.ankuendigungEmpfangen(hr(QStringLiteral("alt"), 1), QStringLiteral("a"));
        r.ankuendigungEmpfangen(hr(QStringLiteral("neu"), 2), QStringLiteral("b"));
        QCOMPARE(r.rolle(), Rolle::Arbeitsplatz);
        QCOMPARE(r.gefolgterHauptrechner()->rechner, QStringLiteral("neu"));
        // Der neue fällt aus, der alte meldet sich weiter: nicht folgen.
        for (int i = 0; i < 5; ++i) {
            u.vor(z.ankuendigungMs);
            r.ankuendigungEmpfangen(hr(QStringLiteral("alt"), 1), QStringLiteral("a"));
        }
        QCOMPARE(r.rolle(), Rolle::Getrennt);
    }

    void rolle_arbeitsplatzSiehtZweiGleicheAlsKonflikt()
    {
        Testuhr u;
        Rollenautomat r(QStringLiteral("ich"), kV, u);
        r.ankuendigungEmpfangen(hr(QStringLiteral("m1"), 3), QStringLiteral("a"));
        r.ankuendigungEmpfangen(hr(QStringLiteral("m2"), 3), QStringLiteral("b"));
        QCOMPARE(r.rolle(), Rolle::Konflikt);
        QVERIFY(!r.gefolgterHauptrechner());
    }

    void rolle_andereVeranstaltungUndEigeneWerdenIgnoriert()
    {
        Testuhr u;
        Rollenautomat r(QStringLiteral("ich"), kV, u);
        r.ankuendigungEmpfangen(hr(QStringLiteral("m"), 1, kW), QStringLiteral("a"));
        r.ankuendigungEmpfangen(hr(QStringLiteral("ich"), 9), QStringLiteral("a"));
        QCOMPARE(r.rolle(), Rolle::Getrennt);
        QCOMPARE(r.hoechsteAmtszeit(), quint64(0));
        r.ernennen();
        r.ankuendigungEmpfangen(hr(QStringLiteral("m"), 1, kW), QStringLiteral("a"));
        QCOMPARE(r.rolle(), Rolle::Hauptrechner); // anderer Hauptrechner, andere Veranstaltung
    }

    void rolle_lebenszeichenOhneUdp()
    {
        Testuhr u;
        Rollenautomat r(QStringLiteral("ich"), kV, u);
        HauptrechnerInfo h;
        h.rechner = QStringLiteral("m");
        h.amtszeit = 1;
        h.adresse = QStringLiteral("10.0.0.9");
        h.port = 47801;
        r.lebenszeichen(h);
        QCOMPARE(r.rolle(), Rolle::Arbeitsplatz);
    }

    void rolle_kenneAmtszeitAusDatei()
    {
        Testuhr u;
        Rollenautomat r(QStringLiteral("ich"), kV, u);
        r.kenneAmtszeit(7);
        r.ankuendigungEmpfangen(hr(QStringLiteral("alt"), 6), QStringLiteral("a"));
        QCOMPARE(r.rolle(), Rolle::Getrennt);
        r.ernennen();
        QCOMPARE(r.eigeneAmtszeit(), quint64(8));
    }

    void uebersicht_mehrereVeranstaltungen()
    {
        Testuhr u;
        Zeiten z;
        Netzuebersicht n(u, z);
        n.ankuendigungEmpfangen(hr(QStringLiteral("m1"), 1, kV), QStringLiteral("a"));
        Ankuendigung b = hr(QStringLiteral("m2"), 4, kW);
        b.veranstaltungName = QStringLiteral("Ball"); // gleicher Name, andere Kennung
        n.ankuendigungEmpfangen(b, QStringLiteral("b"));
        const auto l = n.veranstaltungen();
        QCOMPARE(l.size(), 2);
        QVERIFY(l[0].kennung != l[1].kennung);
        QCOMPARE(l[0].hauptrechner.size(), 1);
        u.vor(z.hauptrechnerVerlorenMs);
        QCOMPARE(n.veranstaltungen().size(), 0);
    }

    // ------------------------------------------------------------ Sperren
    void sperre_exklusivUndWiederaufnahme()
    {
        Testuhr u;
        Sperrverwaltung s(u);
        QVERIFY(s.anfordern(7, QStringLiteral("a"), QStringLiteral("A")).erteilt);
        const auto e = s.anfordern(7, QStringLiteral("b"), QStringLiteral("B"));
        QVERIFY(!e.erteilt);
        QCOMPARE(e.inhaberName, QStringLiteral("A"));
        QVERIFY(s.anfordern(7, QStringLiteral("a"), QStringLiteral("A")).erteilt); // gleicher Rechner
        QVERIFY(s.anfordern(8, QStringLiteral("b"), QStringLiteral("B")).erteilt); // anderes Turnier
        QVERIFY(!s.freigeben(7, QStringLiteral("b")));
        QVERIFY(s.freigeben(7, QStringLiteral("a")));
        QVERIFY(s.anfordern(7, QStringLiteral("b"), QStringLiteral("B")).erteilt);
    }

    void sperre_haengendLaeuftNieAb()
    {
        Testuhr u;
        Zeiten z;
        Sperrverwaltung s(u, z);
        s.anfordern(7, QStringLiteral("a"), QStringLiteral("A"));
        QCOMPARE(s.vonHandLoesen(7), Sperrverwaltung::Loesung::NichtHaengend);
        u.vor(z.sperreHaengendAbMs - 1);
        s.herzschlag(QStringLiteral("a"));
        u.vor(z.sperreHaengendAbMs - 1);
        QVERIFY(!s.haengend(7));
        u.vor(1);
        QVERIFY(s.haengend(7));
        u.vor(3600000);
        QVERIFY(s.gesperrt(7)); // keine Selbstauflösung
        QVERIFY(!s.anfordern(7, QStringLiteral("b"), QStringLiteral("B")).erteilt);
        // Inhaber meldet sich wieder: Sperre wieder aktiv.
        s.herzschlag(QStringLiteral("a"));
        QVERIFY(!s.haengend(7));
        u.vor(z.sperreHaengendAbMs);
        QCOMPARE(s.vonHandLoesen(8), Sperrverwaltung::Loesung::NichtGesperrt);
        QCOMPARE(s.vonHandLoesen(7), Sperrverwaltung::Loesung::Geloest);
        QVERIFY(s.anfordern(7, QStringLiteral("b"), QStringLiteral("B")).erteilt);
    }

    // Verfall nach Frist nur für Kopfbereiche (nie Turniere, nie der Hauptrechner selbst) und
    // erzwungenes Lösen einer aktiven Sperre.
    void sperre_verfallUndErzwungenesLoesen()
    {
        Testuhr u;
        Zeiten z;
        Sperrverwaltung s(u, z);
        s.anfordern(7, QStringLiteral("a"), QStringLiteral("A"));
        s.anfordern(QStringLiteral("flaechen"), QStringLiteral("a"), QStringLiteral("A"));
        s.anfordern(8, QStringLiteral("hr"), QStringLiteral("HR"));
        s.anfordern(QStringLiteral("veranstaltung"), QStringLiteral("hr"), QStringLiteral("HR"));
        QVERIFY(s.verfallenLassen(0, QStringLiteral("hr")).isEmpty()); // 0 = nie
        u.vor(9999);
        QVERIFY(s.verfallenLassen(10000, QStringLiteral("hr")).isEmpty());
        u.vor(1);
        const auto weg = s.verfallenLassen(10000, QStringLiteral("hr"));
        QCOMPARE(weg.size(), 1);
        QCOMPARE(weg.first().bereich, QStringLiteral("flaechen"));
        QVERIFY(s.gesperrt(7)); // dort wird vielleicht ohne Verbindung weitergewertet
        QVERIFY(s.gesperrt(8) && s.gesperrt(QStringLiteral("veranstaltung"))); // Hauptrechner selbst verfällt nicht
        QCOMPARE(s.vonHandLoesen(8), Sperrverwaltung::Loesung::Geloest); // hängt seit 10 s
        s.anfordern(9, QStringLiteral("b"), QStringLiteral("B"));
        QCOMPARE(s.vonHandLoesen(9), Sperrverwaltung::Loesung::NichtHaengend);
        QCOMPARE(s.vonHandLoesen(9, true), Sperrverwaltung::Loesung::Geloest);
        QVERIFY(!s.gesperrt(9));
    }

    void sperre_uebernahmeDurchNeuenHauptrechner()
    {
        Testuhr u;
        Zeiten z;
        Sperrverwaltung alt(u, z);
        alt.anfordern(3, QStringLiteral("a"), QStringLiteral("A"));
        u.vor(z.sperreHaengendAbMs * 3);
        QVERIFY(alt.haengend(3));
        Sperrverwaltung neu(u, z);
        neu.uebernehmen(alt.alsJson());
        QCOMPARE(neu.inhaber(3), QStringLiteral("a"));
        QVERIFY(!neu.haengend(3)); // Frist beginnt neu
    }

    // 2026-12-21 (Nutzervorgabe „netzwerkweites Locking“): Sperrbereiche als
    // Text – Stammdaten, Flächen, Turnierliste und Turniere getrennt.
    void sperre_bereicheAlsText()
    {
        Testuhr u;
        Zeiten z;
        Sperrverwaltung s(u, z);
        QVERIFY(s.anfordern(QStringLiteral("flaechen"), QStringLiteral("ap1"), QStringLiteral("AP1")).erteilt);
        const auto e = s.anfordern(QStringLiteral("flaechen"), QStringLiteral("hr"), QStringLiteral("HR"));
        QVERIFY(!e.erteilt);
        QCOMPARE(e.inhaberName, QStringLiteral("AP1"));
        QCOMPARE(s.inhaberName(QStringLiteral("flaechen")), QStringLiteral("AP1"));
        // Andere Bereiche sind davon unabhängig, auch das Turnier.
        QVERIFY(s.anfordern(QStringLiteral("veranstaltung"), QStringLiteral("hr"), QStringLiteral("HR")).erteilt);
        QVERIFY(s.anfordern(QStringLiteral("turniere"), QStringLiteral("hr"), QStringLiteral("HR")).erteilt);
        QVERIFY(s.anfordern(4, QStringLiteral("hr"), QStringLiteral("HR")).erteilt);
        QVERIFY(s.gesperrt(QStringLiteral("turnier:4"))); // int und Text meinen dasselbe
        QVERIFY(!s.anfordern(QStringLiteral("turnier:4"), QStringLiteral("ap1"), QStringLiteral("AP1")).erteilt);
        QCOMPARE(s.liste().size(), 4);
        for (const Sperre &x : s.liste())
            QCOMPARE(x.turnier, x.bereich == QLatin1String("turnier:4") ? 4 : 0);
        // Nur der Inhaber gibt frei; danach bekommt der andere die Sperre.
        QVERIFY(!s.freigeben(QStringLiteral("flaechen"), QStringLiteral("hr")));
        QVERIFY(s.freigeben(QStringLiteral("flaechen"), QStringLiteral("ap1")));
        QVERIFY(s.anfordern(QStringLiteral("flaechen"), QStringLiteral("hr"), QStringLiteral("HR")).erteilt);
        // Übernahme durch einen neuen Hauptrechner: alle Bereiche bleiben.
        Sperrverwaltung neu(u, z);
        neu.uebernehmen(s.alsJson());
        QCOMPARE(neu.liste().size(), 4);
        QCOMPARE(neu.inhaber(QStringLiteral("flaechen")), QStringLiteral("hr"));
        QCOMPARE(neu.inhaber(4), QStringLiteral("hr"));
        // Von Hand lösen (Turnierleitung) wirkt je Bereich.
        QCOMPARE(neu.vonHandLoesen(QStringLiteral("veranstaltung"), true), Sperrverwaltung::Loesung::Geloest);
        QVERIFY(!neu.gesperrt(QStringLiteral("veranstaltung")));
        QVERIFY(neu.gesperrt(QStringLiteral("turniere")));
    }

    void sperre_altformatUndAuftragsbereiche()
    {
        // Stand eines älteren Programms: nur „turnier“ (int).
        const QJsonArray alt{QJsonObject{{QStringLiteral("turnier"), 12},
                                         {QStringLiteral("inhaber"), QStringLiteral("a")},
                                         {QStringLiteral("inhaberName"), QStringLiteral("A")}}};
        const auto l = Sperrverwaltung::ausJson(alt);
        QCOMPARE(l.size(), 1);
        QCOMPARE(l.first().bereich, QStringLiteral("turnier:12"));
        QCOMPARE(l.first().turnier, 12);
        Testuhr u;
        Sperrverwaltung s(u);
        s.uebernehmen(alt);
        QCOMPARE(s.inhaber(12), QStringLiteral("a"));
        // Geschrieben wird „bereich“ und für Turniere weiter „turnier“.
        s.anfordern(QStringLiteral("flaechen"), QStringLiteral("b"), QStringLiteral("B"));
        for (const QJsonValue &w : s.alsJson()) {
            const QJsonObject o = w.toObject();
            if (o.value(QStringLiteral("bereich")).toString() == QLatin1String("turnier:12"))
                QCOMPARE(o.value(QStringLiteral("turnier")).toInt(), 12);
            else
                QVERIFY(!o.contains(QStringLiteral("turnier")));
        }
        // Welche Aufträge welcher Sperre unterliegen.
        QCOMPARE(sperrbereichFuerAuftrag(QStringLiteral("turnier:3")), QStringLiteral("turnier:3"));
        QCOMPARE(sperrbereichFuerAuftrag(QStringLiteral("kopf:flaechen")), QStringLiteral("flaechen"));
        QCOMPARE(sperrbereichFuerAuftrag(QStringLiteral("kopf:veranstaltung")), QStringLiteral("veranstaltung"));
        QVERIFY(sperrbereichFuerAuftrag(QStringLiteral("veranstaltung")).isEmpty()); // vollständiger Stand
        QVERIFY(sperrbereichFuerAuftrag(QStringLiteral("stand:kopf")).isEmpty());
        QVERIFY(sperrbereichFuerAuftrag(QStringLiteral("startgeld:4")).isEmpty());
        QVERIFY(sperreVerlangt(QStringLiteral("kopf:turniere")));
        QVERIFY(!sperreVerlangt(QStringLiteral("turnier:3")));
    }

    // ------------------------------------------------------------ Änderungen
    void protokoll_fortlaufendUndDoppelt()
    {
        Aenderungsprotokoll p(kV);
        auto e1 = p.anordnen(auftrag(QStringLiteral("a"), 1), 1, 0);
        auto e2 = p.anordnen(auftrag(QStringLiteral("b"), 1), 1, 0);
        QCOMPARE(e1.art, Anordnung::Angenommen);
        QCOMPARE(e1.nummer, quint64(1));
        QCOMPARE(e2.nummer, quint64(2));
        QCOMPARE(p.aenderungen().at(1).urheber, QStringLiteral("b"));
        const auto d = p.anordnen(auftrag(QStringLiteral("a"), 1), 1, 0);
        QCOMPARE(d.art, Anordnung::Doppelt);
        QCOMPARE(d.nummer, quint64(1));
        QCOMPARE(p.position().nummer, quint64(2));
        QCOMPARE(p.hoechsterAuftrag(QStringLiteral("a")), quint64(1));
    }

    void protokoll_versionJeBereich()
    {
        Aenderungsprotokoll p(kV);
        p.anordnen(auftrag(QStringLiteral("a"), 1, QStringLiteral("starter:5"), 0), 1, 0);
        QCOMPARE(p.bereichsstand(QStringLiteral("starter:5")), quint64(1));
        // b kannte noch Stand 0 -> veraltet
        QCOMPARE(p.anordnen(auftrag(QStringLiteral("b"), 1, QStringLiteral("starter:5"), 0), 1, 0).art,
                 Anordnung::VersionVeraltet);
        QCOMPARE(p.anordnen(auftrag(QStringLiteral("b"), 2, QStringLiteral("starter:5"), 1), 1, 0).art,
                 Anordnung::Angenommen);
        QCOMPARE(p.anordnen(auftrag(QStringLiteral("b"), 3, QStringLiteral("starter:6"), 0), 1, 0).art,
                 Anordnung::Angenommen);
    }

    void protokoll_kopieMitAbbruchUndNachholen()
    {
        Aenderungsprotokoll hrp(kV), kopie(kV);
        for (quint64 i = 1; i <= 3; ++i)
            hrp.anordnen(auftrag(QStringLiteral("a"), i), 1, 0);
        QCOMPARE(kopie.uebernehmen(hrp.aenderungen()[0]), Aenderungsprotokoll::Uebernahme::Uebernommen);
        // Abbruch: Änderung 2 geht verloren, 3 kommt an -> Lücke
        QCOMPARE(kopie.uebernehmen(hrp.aenderungen()[2]), Aenderungsprotokoll::Uebernahme::Luecke);
        QVERIFY(hrp.passt(kopie.position()));
        for (const Aenderung &a : hrp.ab(kopie.position().nummer))
            QCOMPARE(kopie.uebernehmen(a), Aenderungsprotokoll::Uebernahme::Uebernommen);
        QCOMPARE(kopie.position(), hrp.position());
        QCOMPARE(kopie.uebernehmen(hrp.aenderungen()[1]), Aenderungsprotokoll::Uebernahme::SchonVorhanden);
        // Kopie kann selbst weiter ordnen (Hauptrechnerwechsel).
        QCOMPARE(kopie.anordnen(auftrag(QStringLiteral("b"), 1), 2, 0).nummer, quint64(4));
    }

    void protokoll_abweichenderVerlaufBrauchtAbzug()
    {
        // Gemeinsamer Stand 1–2, dann Teilung: alt ordnet 3–4 (Amtszeit 1),
        // neu ordnet 3 (Amtszeit 2).
        Aenderungsprotokoll alt(kV);
        alt.anordnen(auftrag(QStringLiteral("a"), 1), 1, 0);
        alt.anordnen(auftrag(QStringLiteral("a"), 2), 1, 0);
        Aenderungsprotokoll neu(kV);
        for (const Aenderung &a : alt.aenderungen())
            neu.uebernehmen(a);
        alt.anordnen(auftrag(QStringLiteral("alt"), 1), 1, 0);
        alt.anordnen(auftrag(QStringLiteral("alt"), 2), 1, 0);
        neu.anordnen(auftrag(QStringLiteral("neu"), 1), 2, 0);
        QVERIFY(!neu.passt(alt.position()));
        QCOMPARE(alt.uebernehmen(neu.aenderungen()[2]), Aenderungsprotokoll::Uebernahme::Abweichung);
        const QList<Aenderung> verwaist = alt.uebernehmeAbzug(neu.abzug());
        QCOMPARE(verwaist.size(), 2);
        QCOMPARE(verwaist[0].urheber, QStringLiteral("alt"));
        QCOMPARE(alt.position(), neu.position());
        QVERIFY(neu.passt(alt.position()));
    }

    void protokoll_abzugJsonUndVerdichten()
    {
        Aenderungsprotokoll p(kV);
        for (quint64 i = 1; i <= 4; ++i)
            p.anordnen(auftrag(QStringLiteral("a"), i), 1, 0);
        p.setzeBasis({2, 1, {}}, QByteArray("SCHNAPPSCHUSS"));
        QVERIFY(!p.passt({1, 1, {}}));
        QVERIFY(p.passt({2, 1, {}}));
        const auto z = Abzug::ausJson(QJsonDocument::fromJson(
            QJsonDocument(p.abzug().alsJson()).toJson()).object());
        QVERIFY(z);
        QCOMPARE(z->basisNutzlast, QByteArray("SCHNAPPSCHUSS"));
        QCOMPARE(z->aenderungen.size(), 2);
        Aenderungsprotokoll neu(kV);
        QVERIFY(neu.uebernehmeAbzug(*z).isEmpty());
        QCOMPARE(neu.position(), p.position());
        Aenderungsprotokoll fremd(kW);
        fremd.uebernehmeAbzug(*z);
        QCOMPARE(fremd.position().nummer, quint64(0)); // andere Veranstaltung: nichts
    }

    // Stufe 2b: Verdichten behält Bereichsstände und Doppelterkennung, auch
    // in einer Kopie, die den Abzug übernimmt.
    void protokoll_verdichtenBehaeltVersionUndDoppelterkennung()
    {
        Aenderungsprotokoll p(kV);
        Auftrag a1 = auftrag(QStringLiteral("ap"), 1);
        a1.bereich = QStringLiteral("turnier:5");
        QCOMPARE(p.anordnen(a1, 1, 0).art, Anordnung::Angenommen);
        Auftrag a2 = auftrag(QStringLiteral("ap"), 2);
        a2.bereich = QStringLiteral("turnier:5");
        a2.erwarteterBereichsstand = 1;
        QCOMPARE(p.anordnen(a2, 1, 0).art, Anordnung::Angenommen);
        p.anordnen(auftrag(QStringLiteral("hr"), 1), 1, 0); // anderer Bereich, Nr. 3
        p.setzeBasis(p.position(), QByteArray("STAND"));
        QVERIFY(p.aenderungen().isEmpty());
        QCOMPARE(p.bereichsstand(QStringLiteral("turnier:5")), quint64(2));
        QCOMPARE(p.hoechsterAuftrag(QStringLiteral("ap")), quint64(2));
        // Wiederholung nach Wiederverbinden: doppelt, nicht neu eingetragen.
        QCOMPARE(p.anordnen(a2, 1, 0).art, Anordnung::Doppelt);
        // Veralteter Stand wird abgelehnt, aktueller angenommen.
        Auftrag a3 = auftrag(QStringLiteral("ap"), 3);
        a3.bereich = QStringLiteral("turnier:5");
        a3.erwarteterBereichsstand = 1;
        QCOMPARE(p.anordnen(a3, 1, 0).art, Anordnung::VersionVeraltet);
        a3.erwarteterBereichsstand = 2;
        QCOMPARE(p.anordnen(a3, 1, 0).art, Anordnung::Angenommen);
        // Kopie über den Abzug (JSON): gleiche Indizes.
        const auto z = Abzug::ausJson(QJsonDocument::fromJson(QJsonDocument(p.abzug().alsJson()).toJson()).object());
        QVERIFY(z);
        Aenderungsprotokoll kopie(kV);
        kopie.uebernehmeAbzug(*z);
        QCOMPARE(kopie.bereichsstand(QStringLiteral("turnier:5")), quint64(4));
        QCOMPARE(kopie.bereichsstand(QStringLiteral("veranstaltung")), p.bereichsstand(QStringLiteral("veranstaltung")));
        QCOMPARE(kopie.hoechsterAuftrag(QStringLiteral("ap")), quint64(3));
        QCOMPARE(kopie.hoechsterAuftrag(QStringLiteral("hr")), quint64(1));
        kopie.setzeBasis(kopie.position(), QByteArray("STAND2"));
        QCOMPARE(kopie.bereichsstand(QStringLiteral("turnier:5")), quint64(4));
        QCOMPARE(kopie.anordnen(a3, 1, 0).art, Anordnung::Doppelt);
    }

    // R2-NP-01: Ein zurückgestellter Auftrag (Freigabe offen) wird von späteren überholt. Nach dem Verdichten galt er als
    // doppelt, also als bestätigt, und stand nirgends.
    void protokoll_ueberholterAuftragIstNachVerdichtenNeu()
    {
        const QString ap = QStringLiteral("ap");
        Aenderungsprotokoll p(kV);
        for (const quint64 nr : {2, 3, 7}) {
            QCOMPARE(p.anordnen(auftrag(ap, nr), 1, 0).art, Anordnung::Angenommen);
            p.setzeBasis(p.position(), QByteArray("STAND"));
        }
        for (const quint64 nr : {2, 3, 7})
            QCOMPARE(p.anordnen(auftrag(ap, nr), 1, 0).art, Anordnung::Doppelt);
        // Auch über den Abzug: Wer daraus Hauptrechner wird, weiß dasselbe.
        const auto z = Abzug::ausJson(QJsonDocument::fromJson(QJsonDocument(p.abzug().alsJson()).toJson()).object());
        QVERIFY(z);
        Aenderungsprotokoll kopie(kV);
        kopie.uebernehmeAbzug(*z);
        for (Aenderungsprotokoll *x : {&p, &kopie}) {
            for (const quint64 nr : {5, 1, 4, 6}) { // 5 teilt die Lücke 4 bis 6
                QCOMPARE(x->anordnen(auftrag(ap, nr), 1, 0).art, Anordnung::Angenommen);
                QCOMPARE(x->anordnen(auftrag(ap, nr), 1, 0).art, Anordnung::Doppelt); // vor dem Verdichten …
                x->setzeBasis(x->position(), QByteArray("STAND"));
                QCOMPARE(x->anordnen(auftrag(ap, nr), 1, 0).art, Anordnung::Doppelt); // … und danach
            }
            for (quint64 nr = 1; nr <= 7; ++nr)
                QCOMPARE(x->anordnen(auftrag(ap, nr), 1, 0).art, Anordnung::Doppelt);
            QCOMPARE(x->position().nummer, quint64(7));
            QCOMPARE(x->hoechsterAuftrag(ap), quint64(7));
        }
    }

    void protokoll_turnierbereich()
    {
        QCOMPARE(turnierAusBereich(QStringLiteral("turnier:12")), std::optional<int>(12));
        QCOMPARE(turnierAusBereich(QStringLiteral("turnier:12/runde:3")), std::optional<int>(12));
        QVERIFY(!turnierAusBereich(QStringLiteral("starter:12")));
    }

    // ------------------------------------------------------------ Ampel
    void ampel_schwellen()
    {
        Zeiten z;
        AmpelEingabe e;
        e.verbunden = true;
        QCOMPARE(ampel(e, z), Ampelfarbe::Gruen);
        e.msSeitLetzterAntwort = z.gelbAbMs;
        QCOMPARE(ampel(e, z), Ampelfarbe::Gelb);
        e.msSeitLetzterAntwort = z.rotAbMs;
        QCOMPARE(ampel(e, z), Ampelfarbe::Rot);
        e.msSeitLetzterAntwort = 0;
        e.lokalerStand = 3;
        e.standHauptrechner = 5;
        QCOMPARE(ampel(e, z), Ampelfarbe::Gelb); // holt Stand nach
        e.verbunden = false;
        QCOMPARE(ampel(e, z), Ampelfarbe::Rot);
        AmpelEingabe h;
        h.istHauptrechner = true;
        QCOMPARE(ampel(h, z), Ampelfarbe::Gruen);
        h.konflikt = true;
        QCOMPARE(ampel(h, z), Ampelfarbe::Rot);
    }
};

QTEST_GUILESS_MAIN(TestNetzlogik)
#include "tst_netzlogik.moc"
