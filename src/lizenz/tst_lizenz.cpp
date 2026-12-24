// Lizenzschlüssel: ausstellen, prüfen ohne Netz, Tippfehler, Fälschungen, Laufzeit, Verzeichnis.
#include "lizenz/ausgabe.h"
#include "lizenz/lizenzablage.h"

#include <QFile>
#include <QRegularExpression>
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
    const QString m_name = QStringLiteral("TSC Müsterstadt e. V.");

    Lizenz beispiel() const { return {m_name, {"dtv", "wdsf"}, {2027, 1, 1}, {2027, 12, 31}}; }
    QString neu(const Lizenz &l) const { return lizenzschluessel(l, m_a.geheimnis()); }
    Lizenzbefund befund(const QString &s, const QDate &tag, const QString &name = {}) const
    {
        return pruefeLizenz(name.isNull() ? m_name : name, s, {m_a.geheimnis()}, tag).befund;
    }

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
        QCOMPARE(m_a.geheimnis().size(), kLizenzGeheimnisBytes);
        QCOMPARE(m_a.geheimnisText().size(), 64); // so verlangt es CMakeLists.txt
        QCOMPARE(m_a.pruefzeichen(), lizenzPruefzeichen(m_a.geheimnisText()));
        QCOMPARE(m_a.pruefzeichen().size(), 8);
    }

    void ausstellenUndPruefen()
    {
        const QString s = neu(beispiel());
        QVERIFY2(QRegularExpression("^[0-9A-HJKMNP-TV-Z]{5}(-[0-9A-HJKMNP-TV-Z]{5}){4}$").match(s).hasMatch(), qPrintable(s));
        QVERIFY(s.size() <= 32);
        const Lizenzpruefung p = pruefeLizenz(m_name, s, {m_a.geheimnis()}, m_heute);
        QCOMPARE(p.befund, Lizenzbefund::Gueltig);
        QVERIFY(p.lizenz == beispiel());
        QVERIFY(p.erlaubt(Lizenzmodul::Dtv) && p.erlaubt(Lizenzmodul::Wdsf));

        Lizenz nur = beispiel();
        nur.module = {"wdsf", "modul-7"}; // ein Modul, das erst eine spätere Fassung kennt
        const Lizenzpruefung q = pruefeLizenz(m_name, neu(nur), {m_a.geheimnis()}, m_heute);
        QVERIFY(!q.erlaubt(Lizenzmodul::Dtv) && q.erlaubt(Lizenzmodul::Wdsf));
        QCOMPARE(q.lizenz.module, nur.module);
        QVERIFY(neu(beispiel()) == s); // gleiche Angaben, gleicher Schlüssel
    }

    void name()
    {
        const QString s = neu(beispiel());
        for (const QString &gleich : {QStringLiteral("tsc müsterstadt e.v."), QStringLiteral("  TSC  Müsterstadt  e V "),
                                      QStringLiteral("TSC Mu\u0308sterstadt e. V.")}) // ü zerlegt (macOS)
            QVERIFY2(befund(s, m_heute, gleich) == Lizenzbefund::Gueltig, qPrintable(gleich));
        QCOMPARE(befund(s, m_heute, QStringLiteral("TSC Musterstadt e. V.")), Lizenzbefund::PasstNicht);
        QCOMPARE(befund(s, m_heute, QStringLiteral("TSC Müsterstadt")), Lizenzbefund::PasstNicht);
        QCOMPARE(befund(s, m_heute, QStringLiteral(" . ")), Lizenzbefund::NameFehlt);
        QCOMPARE(vergleichsname(QStringLiteral("Straße")), vergleichsname(QStringLiteral("STRASSE")));
        QCOMPARE(pruefeLizenz(m_name, s, {m_a.geheimnis()}, m_heute).lizenz.inhaber, m_name);
    }

    void eingabe()
    {
        QString s = neu(beispiel());
        QCOMPARE(befund(s.toLower(), m_heute), Lizenzbefund::Gueltig);
        QCOMPARE(befund(QString(s).remove('-'), m_heute), Lizenzbefund::Gueltig);
        QCOMPARE(befund(" " + QString(s).replace('-', ' ') + "\n", m_heute), Lizenzbefund::Gueltig);
        QCOMPARE(befund(QString(s).replace('0', 'O').replace('1', 'I'), m_heute), Lizenzbefund::Gueltig);
        QCOMPARE(befund(QString(s).replace('1', 'l'), m_heute), Lizenzbefund::Gueltig);
        QCOMPARE(befund(QString(s).replace('-', QChar(0x2013)), m_heute), Lizenzbefund::Gueltig); // Gedankenstrich aus Word
        QCOMPARE(befund(s.left(28), m_heute), Lizenzbefund::Unlesbar);
        QCOMPARE(befund(s + "A", m_heute), Lizenzbefund::Unlesbar);
        QCOMPARE(befund(s.left(28) + "U", m_heute), Lizenzbefund::Unlesbar); // U gibt es nicht
        QCOMPARE(befund(QString(10'000, 'A'), m_heute), Lizenzbefund::Unlesbar);
        QCOMPARE(befund({}, m_heute), Lizenzbefund::Fehlt);
        QCOMPARE(befund("  \n", m_heute), Lizenzbefund::Fehlt);
    }

    void tippfehler()
    {
        static const QString zeichen = QStringLiteral("0123456789ABCDEFGHJKMNPQRSTVWXYZ");
        const QString s = neu(beispiel());
        // Jedes einzeln falsche Zeichen meldet das Prüfzeichen, mit jedem anderen Zeichen.
        int faelle = 0;
        for (qsizetype i = 0; i < s.size(); ++i) {
            if (s[i] == '-')
                continue;
            for (QChar z : zeichen) {
                if (z == s[i])
                    continue;
                QString f = s;
                f[i] = z;
                QCOMPARE(befund(f, m_heute), Lizenzbefund::Tippfehler);
                ++faelle;
            }
        }
        QCOMPARE(faelle, 25 * 31);
        // Vertauschte Nachbarn werden nie angenommen.
        for (qsizetype i = 0; i + 1 < s.size(); ++i) {
            QString f = s;
            std::swap(f[i], f[i + 1]);
            if (QString(f).remove('-') != QString(s).remove('-'))
                QVERIFY(befund(f, m_heute) != Lizenzbefund::Gueltig);
        }
    }

    void faelschungen()
    {
        const QString s = neu(beispiel());
        QByteArray fremd = m_a.geheimnis();
        fremd[0] = static_cast<char>(fremd[0] ^ 1);
        QCOMPARE(pruefeLizenz(m_name, s, {fremd}, m_heute).befund, Lizenzbefund::PasstNicht);
        QVERIFY(!pruefeLizenz(m_name, s, {fremd}, m_heute).echt());
        QCOMPARE(pruefeLizenz(m_name, s, {fremd, m_a.geheimnis()}, m_heute).befund, Lizenzbefund::Gueltig); // nach einem Wechsel
        QCOMPARE(pruefeLizenz(m_name, s, {}, m_heute).befund, Lizenzbefund::KeinGeheimnis);
        QCOMPARE(pruefeLizenz(m_name, s, {QByteArray(5, 'x')}, m_heute).befund, Lizenzbefund::PasstNicht);
        // Laufzeit verlängern: andere Angaben, alter Prüfwert. Der Schlüssel ist dann ein anderer und nicht echt.
        Lizenz mehr = beispiel();
        mehr.bis = {};
        QVERIFY(neu(mehr) != s);
        QCOMPARE(befund(lizenzschluessel(beispiel(), m_a.geheimnis(), 2), m_heute), Lizenzbefund::NeueresFormat);

        // 3000 Schlüssel eines fremden Geheimnisses: keiner ist echt.
        int echt = 0;
        for (int i = 0; i < 3000; ++i) {
            Lizenz z = beispiel();
            z.ab = z.ab.addDays(i);
            const QString anderer = lizenzschluessel(z, fremd);
            echt += befund(anderer, z.ab) == Lizenzbefund::Gueltig;
        }
        QCOMPARE(echt, 0);
    }

    void laufzeit()
    {
        const QString s = neu(beispiel());
        QCOMPARE(befund(s, {2026, 12, 31}), Lizenzbefund::NochNicht);
        QCOMPARE(befund(s, {2027, 1, 1}), Lizenzbefund::Gueltig);
        QCOMPARE(befund(s, {2027, 12, 31}), Lizenzbefund::Gueltig);
        QCOMPARE(befund(s, {2028, 1, 1}), Lizenzbefund::Abgelaufen);
        const Lizenzpruefung p = pruefeLizenz(m_name, s, {m_a.geheimnis()}, {2028, 1, 1});
        QVERIFY(!p.erlaubt(Lizenzmodul::Dtv) && p.echt());
        QCOMPARE(p.lizenz.bis, QDate(2027, 12, 31)); // für die Anzeige

        Lizenz immer = beispiel();
        immer.bis = {};
        QCOMPARE(befund(neu(immer), {2099, 1, 1}), Lizenzbefund::Gueltig);
        Lizenz eintag = beispiel();
        eintag.bis = eintag.ab;
        QCOMPARE(befund(neu(eintag), eintag.ab), Lizenzbefund::Gueltig);
        QCOMPARE(befund(neu(eintag), eintag.ab.addDays(1)), Lizenzbefund::Abgelaufen);

        // Grenzen des Formats
        Lizenz l = beispiel();
        l.ab = {2025, 12, 31};
        QVERIFY(neu(l).isEmpty());
        l.ab = lizenzBeginnFruehestens();
        l.bis = l.ab;
        QCOMPARE(befund(neu(l), l.ab), Lizenzbefund::Gueltig);
        l.ab = lizenzBeginnFruehestens().addDays(32767);
        l.bis = l.ab.addDays(32766);
        QCOMPARE(befund(neu(l), l.bis), Lizenzbefund::Gueltig);
        l.bis = l.ab.addDays(32767);
        QVERIFY(neu(l).isEmpty());
        l.ab = lizenzBeginnFruehestens().addDays(32768);
        l.bis = {};
        QVERIFY(neu(l).isEmpty());
        l = beispiel();
        l.bis = l.ab.addDays(-1);
        QVERIFY(neu(l).isEmpty());
        l = beispiel();
        l.module = {"dvt"};
        QVERIFY(neu(l).isEmpty());
        l.module.clear();
        QVERIFY(neu(l).isEmpty());
        l = beispiel();
        l.inhaber = " - ";
        QVERIFY(neu(l).isEmpty());

        QCOMPARE(lizenzendeNachMonaten({2027, 1, 1}, 12), QDate(2027, 12, 31));
        QCOMPARE(lizenzendeNachMonaten({2027, 3, 15}, 1), QDate(2027, 4, 14));
        QCOMPARE(lizenzendeNachMonaten({2027, 1, 31}, 1), QDate(2027, 2, 28));
        QCOMPARE(lizenzendeNachTagen({2027, 3, 6}, 1), QDate(2027, 3, 6));
    }

    void aussteller()
    {
        QString fehler;
        QFile f(m_ordner.filePath("lizenz-geheimnis.tzg"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray inhalt = f.readAll();
        QVERIFY(!inhalt.contains(m_a.geheimnis()) && !inhalt.contains(m_a.geheimnisText().toLatin1()));
#ifndef Q_OS_WIN
        QVERIFY(!(f.permissions() & (QFile::ReadGroup | QFile::ReadOther)));
#endif
        f.close();
        QVERIFY(!Aussteller::erzeuge(m_ordner.path(), m_kennwort, &fehler)); // nie überschreiben
        QVERIFY(m_a.oeffne(m_ordner.path(), m_kennwort, &fehler));
        Aussteller b;
        for (const QString &k : {QString(), QStringLiteral("falsches Kennwort")})
            QVERIFY(!b.oeffne(m_ordner.path(), k, &fehler) && !b.offen() && b.stelleAus(beispiel(), nullptr, &fehler).isEmpty());
        QTemporaryDir leer;
        QVERIFY(!Aussteller::erzeuge(leer.path(), "kurz", &fehler) && !Aussteller::vorhanden(leer.path()));

        // Ein verändertes Byte in der Datei fällt auf (GCM).
        QTemporaryDir kopie;
        for (int stelle : {5, 30, 50, static_cast<int>(inhalt.size()) - 1}) {
            QByteArray d = inhalt;
            d[stelle] = static_cast<char>(d[stelle] ^ 0x10);
            QFile z(kopie.filePath("lizenz-geheimnis.tzg"));
            QVERIFY(z.open(QIODevice::WriteOnly | QIODevice::Truncate) && z.write(d) == d.size());
            z.close();
            QVERIFY2(!b.oeffne(kopie.path(), m_kennwort, &fehler), qPrintable(QString::number(stelle)));
        }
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
        l.inhaber = "Tanz \"Club\"; Süd";
        QString nummer;
        const QString s1 = a.stelleAus(l, &nummer, nullptr);
        QCOMPARE(nummer, j + "-0001");
        QCOMPARE(pruefeLizenz(l.inhaber, s1, {a.geheimnis()}, l.ab).befund, Lizenzbefund::Gueltig);
        QCOMPARE(a.naechsteNummer(jahr), j + "-0002");
        QCOMPARE(a.naechsteNummer(jahr + 1), QString::number(jahr + 1) + "-0001");
        // Von einer Tabellenkalkulation gespeichert: ohne Anführungszeichen und letzten Umbruch.
        QFile f(a.verzeichnis());
        QVERIFY(f.open(QIODevice::Append) && f.write((j + "-0007;Jemand;dtv").toUtf8()) > 0);
        f.close();
        l.module = {"wdsf", "dtv", "dtv"}; // Reihenfolge und Doppel egal
        const QString s = a.stelleAus(l, &nummer, nullptr);
        QCOMPARE(nummer, j + "-0008");
        QCOMPARE(s, s1);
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
        speichereLizenz("  TSC Müsterstadt   e. V. ", s.toLower());
        const GespeicherteLizenz g = gespeicherteLizenz();
        QCOMPARE(g.inhaber, m_name);
        QCOMPARE(g.schluessel, s);
        QCOMPARE(befund(g.schluessel, m_heute, g.inhaber), Lizenzbefund::Gueltig);
        if (eingebauteLizenzgeheimnisse().isEmpty())
            QCOMPARE(eingetrageneLizenz(m_heute).befund, Lizenzbefund::KeinGeheimnis);
        QVERIFY(!eingetrageneLizenz(m_heute).erlaubt(Lizenzmodul::Dtv)); // anderes Geheimnis als im Bau
        speichereLizenz(m_name, {});
        QVERIFY(gespeicherteLizenz().schluessel.isEmpty() && gespeicherteLizenz().inhaber.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstLizenz)
#include "tst_lizenz.moc"
