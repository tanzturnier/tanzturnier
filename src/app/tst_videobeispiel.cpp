// Mitgelieferte Layouts aus Elementen (elementlayout) und Beispielszenen des Editors (videoBeispielszene), Feld für Feld.
// Auf ihnen bauen gespeicherte Vorlagen auf: Wer eine Einblendung zerlegt, bekommt genau diese Teile.
//
// Solldatei: tests/daten/videovorlagen.txt. Neu schreiben nur, wenn sich Layouts oder Beispiele ändern SOLLEN:
// TANZTURNIER_VIDEOVORLAGEN_NEU=1, danach die Unterschiede lesen. Bei einer Abweichung liegt die aktuelle Ausgabe
// als videovorlagen-ist.txt im Arbeitsordner des Tests. Alle Personen sind ERFUNDEN.
#include "tst_szenenabzug.h"
#include "videovorlage.h"

#include <QFile>
#include <QRegularExpression>
#include <QtTest>

#include <algorithm>

namespace tz {

// Überladungen zu tst_szenenabzug.h, deshalb im selben Namensraum.
static QString text(double d) { return QString::number(d, 'g', 10); }
static QString text(const Vorlagenfarbe &f) { return f.stil.isEmpty() ? f.farbe.name(QColor::HexArgb) : u'@' + f.stil; }

// Nur was von den Vorgaben abweicht, mit dem Namen des Felds davor.
static QString abzug(const Vorlagenelement &e)
{
    // Ein neues Feld bricht hier den Bau: Es gehört in den Abzug.
    const auto &[art, name, feld, gruppe, fassung, deckkraft, farbe, verlauf, farbeBis, verlaufSenkrecht, radius, inhalt, schrift, groesse,
                 kleinste, fett, kursiv, versalien, zweizeilig, ausrichtung, spaltenbreite, textfarbe, bild, einpassen, alsVideo, bedingung,
                 bedingungFeld, jeZeile, nachZeilen, mindestbreite, folgt, bewegung, richtung, verzoegerung, dauer, keyframes] = e;
    const Vorlagenelement v;
    Abzug a;
    a.teile << QStringLiteral("%1 %2 %3,%4 %5x%6").arg(static_cast<int>(art)).arg(name, text(feld.x()), text(feld.y()), text(feld.width()), text(feld.height()));
    const auto nenne = [&a](const char *feldname, const auto &wert, const auto &vorgabe) {
        if (!(wert == vorgabe))
            a.teile << QLatin1String(feldname) + u':' + text(wert);
    };
    nenne("gruppe", gruppe, v.gruppe);
    nenne("fassung", fassung, v.fassung);
    nenne("deckkraft", deckkraft, v.deckkraft);
    nenne("farbe", farbe, v.farbe);
    a.feld("verlauf", verlauf);
    nenne("farbeBis", farbeBis, v.farbeBis);
    a.feld("senkrecht", verlaufSenkrecht);
    nenne("radius", radius, v.radius);
    a.feld("text", inhalt).feld("schrift", schrift);
    nenne("groesse", groesse, v.groesse);
    nenne("kleinste", kleinste, v.kleinste);
    a.feld("mager", !fett).feld("kursiv", kursiv).feld("versalien", versalien).feld("zweizeilig", zweizeilig).feld("ausrichtung", ausrichtung);
    nenne("spaltenbreite", spaltenbreite, v.spaltenbreite);
    nenne("textfarbe", textfarbe, v.textfarbe);
    a.feld("bild", bild).feld("einpassen", static_cast<int>(einpassen)).feld("alsVideo", alsVideo);
    a.feld("bedingung", static_cast<int>(bedingung)).feld("bedingungFeld", bedingungFeld).feld("jeZeile", jeZeile).feld("nachZeilen", nachZeilen);
    nenne("mindestbreite", mindestbreite, v.mindestbreite);
    a.feld("folgt", folgt);
    a.teile << QStringLiteral("auftritt:%1/%2 %3+%4").arg(static_cast<int>(bewegung)).arg(static_cast<int>(richtung)).arg(text(verzoegerung), text(dauer));
    a.feld("keyframes", static_cast<int>(keyframes.size()));
    return a.teile.join(QStringLiteral(" | "));
}

static QString abzug(const Vorlagenlayout &l)
{
    return QStringLiteral("zeile:%1,%2 umbruch:%3 %4,%5 takt:%6%7")
        .arg(text(l.zeileDx), text(l.zeileDy)).arg(l.umbruchNach).arg(text(l.umbruchDx), text(l.umbruchDy), text(l.zeilentakt),
             l.zeilenVonHinten ? QStringLiteral(" von hinten") : QString());
}

static std::vector<std::pair<Videobild, const char *>> alle()
{
    std::vector<std::pair<Videobild, const char *>> l = kBilder;
    l.insert(l.end(), {{kStartnummern, "Startnummern"}, {kRandTafel, "RandTafel"}, {kRandUhr, "RandUhr"}});
    return l;
}

} // namespace tz

using namespace tz;

class TestVideobeispiel : public QObject
{
    Q_OBJECT
private slots:
    void layouts()
    {
        for (const auto &[b, name] : alle()) {
            const Vorlagenlayout l = elementlayout(b);
            m_ist << QStringLiteral("## Layout ") + QLatin1String(name) << abzug(l);
            for (const Vorlagenelement &e : l.elemente)
                m_ist << abzug(e);
        }
        m_ist << QStringLiteral("## Neue Elemente");
        for (const Elementart art : {Elementart::Baustein, Elementart::Flaeche, Elementart::Text, Elementart::Bild, Elementart::Flagge, Elementart::Logo})
            m_ist << abzug(neuesElement(art));
    }

    void beispiele()
    {
        for (const auto &[b, name] : alle())
            for (const auto &[lang, zeilen] : {std::pair(false, 0), std::pair(true, 0), std::pair(false, 8)}) {
                QStringList l = tz::abzug(videoBeispielszene(b, lang, zeilen));
                if (b == Videobild::Uhr) // mit der Uhr des Rechners
                    l.replaceInStrings(QRegularExpression(QStringLiteral("\\d\\d:\\d\\d")), QStringLiteral("HH:MM"));
                m_ist << QStringLiteral("## Beispiel %1%2%3").arg(QLatin1String(name), lang ? QStringLiteral(", lange Namen") : QString(),
                                                                  zeilen ? QStringLiteral(", %1 Zeilen").arg(zeilen) : QString());
                m_ist << l;
            }
    }

    void wieInDerSolldatei()
    {
        const QByteArray ist = (m_ist.join(u'\n') + u'\n').toUtf8();
        QFile datei(QStringLiteral(TZ_TESTDATEN "/videovorlagen.txt"));
        if (qEnvironmentVariableIsSet("TANZTURNIER_VIDEOVORLAGEN_NEU")) {
            QVERIFY(datei.open(QIODevice::WriteOnly));
            datei.write(ist);
            return;
        }
        QVERIFY2(datei.open(QIODevice::ReadOnly), "tests/daten/videovorlagen.txt fehlt");
        const QByteArray soll = datei.readAll().replace("\r\n", "\n");
        if (soll == ist)
            return;
        QFile neu(QStringLiteral("videovorlagen-ist.txt"));
        QVERIFY(neu.open(QIODevice::WriteOnly));
        neu.write(ist);
        const QList<QByteArray> a = soll.split('\n'), b = ist.split('\n');
        qsizetype i = 0;
        while (i < std::min(a.size(), b.size()) && a[i] == b[i])
            ++i;
        QFAIL(qPrintable(QStringLiteral("Zeile %1\n  Soll: %2\n  Ist:  %3").arg(i + 1).arg(QString::fromUtf8(a.value(i)), QString::fromUtf8(b.value(i)))));
    }

private:
    QStringList m_ist;
};

QTEST_GUILESS_MAIN(TestVideobeispiel)
#include "tst_videobeispiel.moc"
