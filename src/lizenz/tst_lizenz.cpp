// Lizenzschlüssel: ausstellen, prüfen ohne Netz, Fälschungen, Laufzeit, Verzeichnis.
#include "lizenz/ausgabe.h"
#include "lizenz/lizenzablage.h"

#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;

class TstLizenz : public QObject {
    Q_OBJECT

    QTemporaryDir m_ordner, m_einstellungen;
    Aussteller m_a;
    const QString m_kennwort = QStringLiteral("nur für den Test ß");
    const QDate m_heute{2027, 3, 6};

    Lizenz beispiel() const
    {
        return {QStringLiteral("2027-0042"), QStringLiteral("TSC Müsterstadt e. V."), {"dtv", "wdsf"}, {2027, 1, 1}, {2027, 12, 31}};
    }
    QString neu(const Lizenz &l)
    {
        QString fehler;
        const QString s = m_a.stelleAus(l, &fehler);
        if (s.isEmpty())
            qWarning("%s", qPrintable(fehler));
        return s;
    }
    Lizenzbefund befund(const QString &s, const QDate &tag) { return pruefeLizenz(s, {m_a.oeffentlich()}, tag).befund; }

private slots:
    void initTestCase()
    {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_einstellungen.path());
        QCoreApplication::setOrganizationName("tst");
        QCoreApplication::setApplicationName("tst_lizenz");
        QString fehler;
        QVERIFY2(Aussteller::erzeuge(m_ordner.path(), m_kennwort, &fehler), qPrintable(fehler));
        QVERIFY2(m_a.oeffne(m_ordner.path(), m_kennwort, &fehler), qPrintable(fehler));
        QCOMPARE(m_a.oeffentlich().size(), 32);
        QCOMPARE(m_a.oeffentlichText().size(), 43); // so verlangt es CMakeLists.txt
    }

    void ausstellenUndPruefen()
    {
        const Lizenzpruefung p = pruefeLizenz(neu(beispiel()), {m_a.oeffentlich()}, m_heute);
        QCOMPARE(p.befund, Lizenzbefund::Gueltig);
        QVERIFY(p.lizenz == beispiel());
        QVERIFY(p.erlaubt(Lizenzmodul::Dtv) && p.erlaubt(Lizenzmodul::Wdsf));

        Lizenz nur = beispiel();
        nur.module = {"wdsf", "kuenftig"}; // unbekanntes Modul stört nicht
        const Lizenzpruefung q = pruefeLizenz(neu(nur), {m_a.oeffentlich()}, m_heute);
        QVERIFY(!q.erlaubt(Lizenzmodul::Dtv) && q.erlaubt(Lizenzmodul::Wdsf));
        QCOMPARE(q.lizenz.module, nur.module);
    }

    void laufzeit()
    {
        const QString s = neu(beispiel());
        QCOMPARE(befund(s, {2026, 12, 31}), Lizenzbefund::NochNicht);
        QCOMPARE(befund(s, {2027, 1, 1}), Lizenzbefund::Gueltig);
        QCOMPARE(befund(s, {2027, 12, 31}), Lizenzbefund::Gueltig);
        QCOMPARE(befund(s, {2028, 1, 1}), Lizenzbefund::Abgelaufen);
        const Lizenzpruefung p = pruefeLizenz(s, {m_a.oeffentlich()}, {2028, 1, 1});
        QVERIFY(!p.erlaubt(Lizenzmodul::Dtv));
        QCOMPARE(p.lizenz.inhaber, beispiel().inhaber); // für die Anzeige

        Lizenz immer = beispiel();
        immer.bis = {};
        QCOMPARE(befund(neu(immer), {2099, 1, 1}), Lizenzbefund::Gueltig);

        QCOMPARE(lizenzendeNachMonaten({2027, 1, 1}, 12), QDate(2027, 12, 31));
        QCOMPARE(lizenzendeNachMonaten({2027, 3, 15}, 1), QDate(2027, 4, 14));
        QCOMPARE(lizenzendeNachMonaten({2027, 1, 31}, 1), QDate(2027, 2, 28));
        QCOMPARE(lizenzendeNachTagen({2027, 3, 6}, 1), QDate(2027, 3, 6));
    }

    void ausDerMail()
    {
        const QString s = neu(beispiel());
        QString umbrochen = QStringLiteral("Hallo,\r\nhier der Schlüssel:\r\n\r\n");
        for (qsizetype i = 0; i < s.size(); i += 60)
            umbrochen += s.mid(i, 60) + QStringLiteral(" \r\n");
        QCOMPARE(befund(umbrochen + QStringLiteral("\r\nViele Grüße"), m_heute), Lizenzbefund::Gueltig);
    }

    void faelschungen()
    {
        const QString s = neu(beispiel());
        const QStringList t = s.split(QLatin1Char('.'));
        // Jedes einzelne veränderte Zeichen fällt auf (das letzte trägt nur zum Teil Bits).
        for (qsizetype i = 0; i < s.size() - 1; ++i) {
            QString f = s;
            f[i] = f[i] == QLatin1Char('A') ? QLatin1Char('B') : QLatin1Char('A');
            const Lizenzpruefung p = pruefeLizenz(f, {m_a.oeffentlich()}, m_heute);
            QVERIFY2(p.befund != Lizenzbefund::Gueltig && !p.echt(), qPrintable(QString::number(i)));
        }
        // Längere Laufzeit mit der alten Unterschrift.
        Lizenz mehr = beispiel();
        mehr.bis = {2099, 12, 31};
        const QString b64 = QString::fromLatin1(lizenzAngaben(mehr).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
        QCOMPARE(befund(t[0] + '.' + b64 + '.' + t[2], m_heute), Lizenzbefund::Unterschrift);

        // Anderer Aussteller; nach einem Schlüsselwechsel gelten beide.
        QTemporaryDir fremd;
        Aussteller b;
        QVERIFY(Aussteller::erzeuge(fremd.path(), m_kennwort, nullptr) && b.oeffne(fremd.path(), m_kennwort, nullptr));
        QCOMPARE(pruefeLizenz(s, {b.oeffentlich()}, m_heute).befund, Lizenzbefund::Unterschrift);
        QCOMPARE(pruefeLizenz(s, {b.oeffentlich(), m_a.oeffentlich()}, m_heute).befund, Lizenzbefund::Gueltig);

        QCOMPARE(befund({}, m_heute), Lizenzbefund::Fehlt);
        QCOMPARE(befund("  \n", m_heute), Lizenzbefund::Fehlt);
        QCOMPARE(befund("hallo", m_heute), Lizenzbefund::Unlesbar);
        QCOMPARE(befund(s.left(s.size() - 1), m_heute), Lizenzbefund::Unlesbar);
        QCOMPARE(befund(QString(200'000, 'A'), m_heute), Lizenzbefund::Unlesbar);
        QCOMPARE(befund("TZ2.abcdefghijklmnop.xyz", m_heute), Lizenzbefund::NeueresFormat);
        QCOMPARE(pruefeLizenz(s, {}, m_heute).befund, Lizenzbefund::KeinAussteller);
    }

    void aussteller()
    {
        QString fehler;
        QFile f(m_ordner.filePath("lizenz-geheim.pem"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().startsWith("-----BEGIN ENCRYPTED PRIVATE KEY-----"));
#ifndef Q_OS_WIN
        QVERIFY(!(f.permissions() & (QFile::ReadGroup | QFile::ReadOther)));
#endif
        QVERIFY(!Aussteller::erzeuge(m_ordner.path(), m_kennwort, &fehler)); // nie überschreiben
        QVERIFY(m_a.oeffne(m_ordner.path(), m_kennwort, &fehler));
        Aussteller b;
        for (const QString &k : {QString(), QStringLiteral("falsches Kennwort")})
            QVERIFY(!b.oeffne(m_ordner.path(), k, &fehler) && !b.offen() && b.stelleAus(beispiel(), &fehler).isEmpty());
        QTemporaryDir leer;
        QVERIFY(!Aussteller::erzeuge(leer.path(), "kurz", &fehler) && !Aussteller::vorhanden(leer.path()));

        Lizenz l = beispiel();
        l.inhaber = "  ";
        QVERIFY(m_a.stelleAus(l, &fehler).isEmpty());
        l = beispiel();
        l.module.clear();
        QVERIFY(m_a.stelleAus(l, &fehler).isEmpty());
        l = beispiel();
        l.bis = {2026, 1, 1};
        QVERIFY(m_a.stelleAus(l, &fehler).isEmpty());
    }

    void verzeichnis()
    {
        QTemporaryDir o;
        Aussteller a;
        QVERIFY(Aussteller::erzeuge(o.path(), m_kennwort, nullptr) && a.oeffne(o.path(), m_kennwort, nullptr));
        const int jahr = QDate::currentDate().year();
        const QString j = QString::number(jahr);
        QCOMPARE(a.naechsteNummer(jahr), j + "-0001");
        Lizenz l = beispiel();
        l.nummer.clear();
        l.inhaber = "Tanz \"Club\"; Süd";
        QVERIFY(!a.stelleAus(l, nullptr).isEmpty());
        QCOMPARE(a.naechsteNummer(jahr), j + "-0002");
        QCOMPARE(a.naechsteNummer(jahr + 1), QString::number(jahr + 1) + "-0001");
        // Von einer Tabellenkalkulation gespeichert: ohne Anführungszeichen und letzten Umbruch.
        QFile f(a.verzeichnis());
        QVERIFY(f.open(QIODevice::Append) && f.write((j + "-0007;Jemand;dtv").toUtf8()) > 0);
        f.close();
        const QString s = a.stelleAus(l, nullptr);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString alles = QString::fromUtf8(f.readAll());
        QVERIFY(alles.contains("\"Tanz \"\"Club\"\"; Süd\""));
        QVERIFY(alles.contains("\n\"" + j + "-0008\";") && alles.endsWith(s + "\n"));
        QCOMPARE(alles.count('\n'), 4);
    }

    void ablage()
    {
        QCOMPARE(eingetrageneLizenz().befund, Lizenzbefund::Fehlt);
        const QString s = neu(beispiel());
        speichereLizenz(s.left(50) + "\n" + s.mid(50) + "\n");
        QCOMPARE(befund(gespeicherteLizenz(), m_heute), Lizenzbefund::Gueltig);
        // Der Bau kennt diesen Aussteller nicht.
        QVERIFY(!eingetrageneLizenz(m_heute).erlaubt(Lizenzmodul::Dtv));
        speichereLizenz({});
        QCOMPARE(gespeicherteLizenz(), QString());
    }
};

QTEST_GUILESS_MAIN(TstLizenz)
#include "tst_lizenz.moc"
