// Wächter für die Zertifizierung: Jeder erfüllte (auch teilweise erfüllte oder
// bewusst abweichende) Punkt in docs/anforderungen-dtv.md,
// docs/anforderungen-dtv-2014.md, docs/anforderungen-esv-2015.md,
// docs/ueber-die-anforderungen.md und docs/anforderungen-wdsf.md nennt in der Spalte „Test“ mindestens eine Prüfung,
// und jede genannte Prüfung gibt es noch und läuft mit. Aus denselben Spalten
// entstehen die Prüfprotokolle (werkzeuge/pruefprotokoll.py).
//
// Schreibweise: `tst_name::funktion`, `ctest name`, Selbsttest „Anfang der Meldung“.
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QtTest>

namespace {

QString lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

const QString kWurzel = QStringLiteral(TZ_WURZEL);

struct Punkt {
    QString nr, stand, test;
};

QStringList spalten(const QString &zeile)
{
    QStringList l = zeile.split(QLatin1Char('|'));
    if (l.size() < 3)
        return {};
    l.removeFirst();
    l.removeLast();
    for (QString &s : l)
        s = s.trimmed();
    return l;
}

// Alle Tabellen mit den Spalten „Nr.“, „Stand“ und „Test“.
QList<Punkt> punkte(const QString &text)
{
    QList<Punkt> l;
    int nr = -1, stand = -1, test = -1;
    for (const QString &zeile : text.split(QLatin1Char('\n'))) {
        const QStringList s = zeile.startsWith(QLatin1Char('|')) ? spalten(zeile) : QStringList();
        if (s.isEmpty()) {
            nr = -1;
            continue;
        }
        if (s.contains(QStringLiteral("Nr.")) && s.contains(QStringLiteral("Stand"))) {
            nr = static_cast<int>(s.indexOf(QStringLiteral("Nr.")));
            stand = static_cast<int>(s.indexOf(QStringLiteral("Stand")));
            test = static_cast<int>(s.indexOf(QStringLiteral("Test")));
            continue;
        }
        if (nr < 0 || s[nr].startsWith(QStringLiteral("--")))
            continue;
        l.append({s[nr], s.value(stand), test < 0 ? QString() : s.value(test)});
    }
    return l;
}

bool brauchtTest(const QString &stand)
{
    return stand.startsWith(QStringLiteral("erfüllt")) || stand.startsWith(QStringLiteral("teilweise"))
           || stand.startsWith(QStringLiteral("abweichend"));
}

} // namespace

class TstNachweis : public QObject
{
    Q_OBJECT

    QHash<QString, QString> m_quellen;   // Testname → Quelltext
    QString m_selbsttest, m_cmake;

private slots:
    void initTestCase()
    {
        for (const char *ordner : {"/tests", "/src"}) {
            QDirIterator it(kWurzel + QLatin1String(ordner), {QStringLiteral("*.cpp"), QStringLiteral("CMakeLists.txt")}, QDir::Files,
                            QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString pfad = it.next(), name = it.fileInfo().baseName();
                if (it.fileName() == QLatin1String("CMakeLists.txt"))
                    m_cmake += lies(pfad);
                else if (name.startsWith(QLatin1String("tst_")))
                    m_quellen.insert(name, lies(pfad));
                else if (name.endsWith(QLatin1String("selbsttest")) || name == QLatin1String("demo"))
                    m_selbsttest += lies(pfad);
            }
        }
        // Zusammengesetzte Zeichenketten ("a" "b") als ein Text.
        m_selbsttest.replace(QRegularExpression(QStringLiteral("(?<!\\\\)\"\\s*\"")), QString());
        QVERIFY(m_quellen.size() > 40 && !m_selbsttest.isEmpty() && !m_cmake.isEmpty());
    }

    void jederPunktHatSeinenTest_data()
    {
        QTest::addColumn<QString>("datei");
        QTest::addColumn<int>("anzahl"); // Zeilen der Tabellen: fällt eine weg, fällt es auf
        QTest::newRow("DTV") << QStringLiteral("/docs/anforderungen-dtv.md") << 49;
        QTest::newRow("DTV 2014") << QStringLiteral("/docs/anforderungen-dtv-2014.md") << 32;
        QTest::newRow("ESV 2015") << QStringLiteral("/docs/anforderungen-esv-2015.md") << 30;
        QTest::newRow("Darüber hinaus") << QStringLiteral("/docs/ueber-die-anforderungen.md") << 15;
        QTest::newRow("WDSF") << QStringLiteral("/docs/anforderungen-wdsf.md") << 71;
    }
    void jederPunktHatSeinenTest()
    {
        QFETCH(QString, datei);
        QFETCH(int, anzahl);
        const QList<Punkt> l = punkte(lies(kWurzel + datei));
        QStringList fehler;
        static const QRegularExpression funktion(QStringLiteral("`(tst_\\w+)::(\\w+)`")), lauf(QStringLiteral("`ctest (\\w+)`")),
            selbst(QStringLiteral("Selbsttest „([^“]+)“"));
        static const QStringList staende{QStringLiteral("erfüllt"), QStringLiteral("teilweise"), QStringLiteral("abweichend"), QStringLiteral("fehlt"),
                                         QStringLiteral("gegenstandslos"), QStringLiteral("beschrieben"), QStringLiteral("nur mit WDSF klärbar")};
        for (const Punkt &p : l) {
            if (std::none_of(staende.begin(), staende.end(), [&](const QString &s) { return p.stand.startsWith(s); }))
                fehler << QStringLiteral("%1: Stand „%2“ unbekannt").arg(p.nr, p.stand);
            int n = 0;
            for (auto it = funktion.globalMatch(p.test); it.hasNext(); ++n) {
                const auto m = it.next();
                const QString quelle = m_quellen.value(m.captured(1));
                qsizetype da = quelle.indexOf(QStringLiteral("    void %1()\n").arg(m.captured(2)));
                if (da < 0) // in der Klasse nur erklärt, der Rumpf steht darunter
                    da = quelle.indexOf(QRegularExpression(QStringLiteral("(?m)^void Tst\\w*::%1\\(\\)$").arg(m.captured(2))));
                if (da < 0)
                    fehler << QStringLiteral("%1: Test %2::%3 gibt es nicht").arg(p.nr, m.captured(1), m.captured(2));
                else if (quelle.mid(da, quelle.indexOf(QStringLiteral("\n    }\n"), da) - da).contains(QStringLiteral("QSKIP")))
                    fehler << QStringLiteral("%1: Test %2::%3 kann sich überspringen").arg(p.nr, m.captured(1), m.captured(2));
                if (!m_cmake.contains(QRegularExpression(QStringLiteral("\\b%1\\b").arg(m.captured(1)))))
                    fehler << QStringLiteral("%1: Test %2 wird nicht gebaut").arg(p.nr, m.captured(1));
            }
            for (auto it = lauf.globalMatch(p.test); it.hasNext(); ++n)
                if (const auto m = it.next(); !m_cmake.contains(QStringLiteral("add_test(NAME %1 ").arg(m.captured(1))))
                    fehler << QStringLiteral("%1: ctest %2 gibt es nicht").arg(p.nr, m.captured(1));
            for (auto it = selbst.globalMatch(p.test); it.hasNext(); ++n)
                if (const auto m = it.next(); !m_selbsttest.contains(QLatin1Char('"') + m.captured(1)))
                    fehler << QStringLiteral("%1: Selbsttest „%2“ gibt es nicht").arg(p.nr, m.captured(1));
            if (brauchtTest(p.stand) && n == 0)
                fehler << QStringLiteral("%1 (%2): kein Test genannt").arg(p.nr, p.stand);
        }
        QVERIFY2(fehler.isEmpty(), qPrintable(QLatin1Char('\n') + fehler.join(QLatin1Char('\n'))));
        QCOMPARE(l.size(), anzahl);
    }

    // Der englische Prüfbericht für die WDSF nimmt den Wortlaut aus docs/nachweise/wdsf-points.md: gleiche Punkte in beiden Listen.
    void englischeFassungVollstaendig()
    {
        static const QRegularExpression nr(QStringLiteral("^\\| (?:\\d+ \\()?(\\d+\\.\\d+)\\)? \\| "), QRegularExpression::MultilineOption);
        const auto nummern = [](const QString &text) {
            QStringList l;
            for (auto it = nr.globalMatch(text); it.hasNext();)
                l << it.next().captured(1);
            return l;
        };
        const QStringList deutsch = nummern(lies(kWurzel + QStringLiteral("/docs/anforderungen-wdsf.md")));
        QCOMPARE(deutsch.size(), 71);
        QCOMPARE(nummern(lies(kWurzel + QStringLiteral("/docs/nachweise/wdsf-points.md"))), deutsch);
    }
};

QTEST_GUILESS_MAIN(TstNachweis)
#include "tst_nachweis.moc"
