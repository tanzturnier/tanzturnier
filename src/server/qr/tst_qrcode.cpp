// Tests des QR-Erzeugers gegen Norm-Beispiele (ISO/IEC 18004) und gegen
// Muster, die mit einem unabhängigen Decoder (Apple Vision) geprüft wurden.
#include "server/qr/qrcode.h"

#include <QCryptographicHash>
#include <QFile>
#include <QTest>

using namespace tz::qr;

namespace {

QString alsText(const QrCode &c)
{
    QString s;
    for (int y = 0; y < c.groesse; ++y) {
        for (int x = 0; x < c.groesse; ++x)
            s += c.dunkel(y, x) ? QLatin1Char('#') : QLatin1Char('.');
        s += QLatin1Char('\n');
    }
    return s;
}

QByteArray pruefsumme(const QrCode &c)
{
    return QCryptographicHash::hash(alsText(c).toLatin1(), QCryptographicHash::Sha256).toHex().left(16);
}

} // namespace

class TstQrCode : public QObject {
    Q_OBJECT
private slots:
    // Norm-Beispiel „01234567“, 1-M: 16 Datencodewörter → 10 Prüfwörter.
    void reedSolomonNormBeispiel()
    {
        const std::vector<std::uint8_t> daten = {0x10, 0x20, 0x0C, 0x56, 0x61, 0x80, 0xEC, 0x11,
                                                 0xEC, 0x11, 0xEC, 0x11, 0xEC, 0x11, 0xEC, 0x11};
        const std::vector<std::uint8_t> erwartet = {0xA5, 0x24, 0xD4, 0xC1, 0xED, 0x36, 0xC7, 0x87, 0x2C, 0x55};
        QCOMPARE(reedSolomon(daten, 10), erwartet);
    }

    // Formatbits Stufe M, Masken 0..7 (Norm, Anhang C).
    void formatbits()
    {
        const int erwartet[8] = {0b101010000010010, 0b101000100100101, 0b101111001111100, 0b101101101001011,
                                 0b100010111111001, 0b100000011001110, 0b100111110010111, 0b100101010100000};
        for (int m = 0; m < 8; ++m)
            QCOMPARE(formatBits(m), erwartet[m]);
    }

    // Versionsbits (Norm, Anhang D).
    void versionsbits()
    {
        QCOMPARE(versionsBits(7), 0b000111110010010100);
        QCOMPARE(versionsBits(8), 0b001000010110111100);
        QCOMPARE(versionsBits(9), 0b001001101010011001);
        QCOMPARE(versionsBits(10), 0b001010010011010011);
    }

    // Blocktabelle gegen den Aufbau der Matrix: Codewörter füllen die freien
    // Module bis auf 0..7 Restbits.
    void blocktabellePasstZurMatrix()
    {
        const int kapazitaet[kMaxVersion + 1] = {0, 14, 26, 42, 62, 84, 106, 122, 152, 180, 213};
        for (int v = 1; v <= kMaxVersion; ++v) {
            const Blockaufbau b = blockaufbau(v);
            const int codewoerter = b.datenGesamt() + b.bloecke() * b.pruefwoerterJeBlock;
            const int frei = freieModule(v);
            QVERIFY2(frei - codewoerter * 8 >= 0 && frei - codewoerter * 8 < 8, qPrintable(QString::number(v)));
            QCOMPARE(byteKapazitaet(v), kapazitaet[v]);
        }
        QCOMPARE(freieModule(1), 208);  // 26 Codewörter, keine Restbits
        QCOMPARE(freieModule(2), 359);  // 44 Codewörter + 7 Restbits
        QCOMPARE(freieModule(7), 1568); // 196 Codewörter, keine Restbits
    }

    void datencodewoerter()
    {
        // „AB“, Byte-Modus, Version 1: 0100 00000010 01000001 01000010 0000, dann EC 11 …
        const std::vector<std::uint8_t> w = datenCodewoerter("AB", 1);
        QCOMPARE(int(w.size()), 16);
        QCOMPARE(int(w[0]), 0x40);
        QCOMPARE(int(w[1]), 0x24);
        QCOMPARE(int(w[2]), 0x14);
        QCOMPARE(int(w[3]), 0x20);
        QCOMPARE(int(w[4]), 0xEC);
        QCOMPARE(int(w[5]), 0x11);
    }

    void versionswahl()
    {
        QCOMPARE(erzeuge(QByteArray(14, 'a')).version, 1);
        QCOMPARE(erzeuge(QByteArray(15, 'a')).version, 2);
        QCOMPARE(erzeuge(QByteArray(106, 'a')).version, 6);
        QCOMPARE(erzeuge(QByteArray(107, 'a')).version, 7);
        QCOMPARE(erzeuge(QByteArray(213, 'a')).version, 10);
        QVERIFY(!erzeuge(QByteArray(214, 'a')).gueltig());
        QCOMPARE(erzeuge("x").groesse, 21);
        QCOMPARE(erzeuge(QByteArray(200, 'a')).groesse, 57);
    }

    void funktionsmuster()
    {
        const QrCode c = erzeuge("http://192.168.178.23:8080/digi#t=K7Q2M9X4P8R3", 3);
        const int n = c.groesse;
        // Finder oben links: Ring außen dunkel, Separator hell.
        for (int i = 0; i < 7; ++i) {
            QVERIFY(c.dunkel(0, i));
            QVERIFY(c.dunkel(6, i));
            QVERIFY(c.dunkel(i, n - 1));
            QVERIFY(c.dunkel(n - 1, i));
            QVERIFY(!c.dunkel(7, i));
        }
        for (int i = 8; i < n - 8; ++i) { // Taktmuster
            QCOMPARE(c.dunkel(6, i), i % 2 == 0);
            QCOMPARE(c.dunkel(i, 6), i % 2 == 0);
        }
        QVERIFY(c.dunkel(n - 8, 8)); // dunkles Modul
        // Formatbits oben links (Zeile 8, Spalten 0..5) = Bits 14..9.
        const int f = formatBits(3);
        for (int i = 0; i < 6; ++i)
            QCOMPARE(c.dunkel(8, i), ((f >> (14 - i)) & 1) != 0);
    }

    // Mit Apple Vision (VNDetectBarcodesRequest) dekodiert und dann
    // eingefroren: Änderungen am Erzeuger fallen hier auf.
    void festeMuster()
    {
        // Mit QR_PNG_ORDNER=… werden die Bilder zur Prüfung mit einem Decoder abgelegt.
        if (const QByteArray ordner = qgetenv("QR_PNG_ORDNER"); !ordner.isEmpty()) {
            const QList<QPair<QString, QByteArray>> faelle = {
                {"v1", "TZ"},
                {"url", "http://192.168.178.23:8080/digi#t=K7Q2M9X4P8R3"},
                {"v7", QByteArray(120, 'z')},
                {"v10", QByteArray(213, 'q')},
                {"v6", QByteArray(106, 'y')}};
            for (const auto &[name, daten] : faelle)
                for (int m = -1; m < 8; ++m) {
                    QFile f(QString::fromLocal8Bit(ordner) + "/" + name + "_m" + QString::number(m) + ".png");
                    QVERIFY(f.open(QIODevice::WriteOnly));
                    f.write(alsPng(erzeuge(daten, m), 6));
                }
        }
        QCOMPARE(pruefsumme(erzeuge("TZ", 0)), QByteArray("b910c78b8bda799e"));
        QCOMPARE(pruefsumme(erzeuge("http://192.168.178.23:8080/digi#t=K7Q2M9X4P8R3")), QByteArray("90d4a908f94b8b5a"));
        QCOMPARE(pruefsumme(erzeuge(QByteArray(120, 'z'))), QByteArray("4d18df75c33b2121"));
    }

    // Die Maske mit der geringsten Strafpunktzahl, für Texte verschiedener Länge. Die Regeln 1 bis 3 ändern die Folge; der Anteil
    // dunkler Module (Regel 4) gibt hier nie den Ausschlag.
    void gewaehlteMasken()
    {
        QString masken;
        for (int i = 1; i <= 60; ++i)
            masken += QString::number(erzeuge(QByteArray("http://192.168.178.23:8080/digi#t=").left(i) + QByteArray::number(i * 7919)).maske);
        QCOMPARE(masken, QStringLiteral("426272262666342222662223532452244222222242622222222226042222"));
    }

    void ausgaben()
    {
        const QrCode c = erzeuge("TZ");
        const QString svg = alsSvg(c, "Anmeldung <A>");
        QVERIFY(svg.startsWith("<svg"));
        QVERIFY(svg.contains("viewBox=\"0 0 29 29\""));
        QVERIFY(svg.contains("Anmeldung &lt;A&gt;"));
        const QByteArray png = alsPng(c, 4);
        QVERIFY(png.startsWith("\x89PNG\r\n\x1a\n"));
        QVERIFY(png.contains("IHDR"));
        QVERIFY(png.endsWith(QByteArray("IEND\xae\x42\x60\x82", 8))); // CRC von IEND ist fest
    }
};

QTEST_GUILESS_MAIN(TstQrCode)
#include "tst_qrcode.moc"
