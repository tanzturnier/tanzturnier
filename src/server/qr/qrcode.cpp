#include "qrcode.h"

#include <QtEndian>

#include <algorithm>
#include <array>
#include <cstdlib>

namespace tz::qr {

namespace {

// Blockaufbau Stufe M (ISO/IEC 18004, Tabelle 9), Versionen 1..10.
constexpr std::array<Blockaufbau, kMaxVersion + 1> kBloecke = {{
    {0, 0, 0, 0, 0},
    {10, 1, 16, 0, 0},
    {16, 1, 28, 0, 0},
    {26, 1, 44, 0, 0},
    {18, 2, 32, 0, 0},
    {24, 2, 43, 0, 0},
    {16, 4, 27, 0, 0},
    {18, 4, 31, 0, 0},
    {22, 2, 38, 2, 39},
    {22, 3, 36, 2, 37},
    {26, 4, 43, 1, 44},
}};

// Mittelpunkte der Ausrichtungsmuster (Anhang E) je Version.
std::vector<int> ausrichtung(int version)
{
    static const std::array<std::vector<int>, kMaxVersion + 1> tabelle = {{
        {}, {}, {6, 18}, {6, 22}, {6, 26}, {6, 30}, {6, 34},
        {6, 22, 38}, {6, 24, 42}, {6, 26, 46}, {6, 28, 50},
    }};
    return tabelle[version];
}

std::uint8_t gfMal(std::uint8_t a, std::uint8_t b)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((b >> i) & 1) * a;
    }
    return static_cast<std::uint8_t>(z);
}

// Matrix im Aufbau: Module und Kennzeichen „Funktionsmodul“.
struct Matrix {
    int n = 0;
    std::vector<std::vector<bool>> modul;
    std::vector<std::vector<bool>> funktion;

    explicit Matrix(int groesse)
        : n(groesse)
        , modul(groesse, std::vector<bool>(groesse, false))
        , funktion(groesse, std::vector<bool>(groesse, false))
    {
    }
    // x = Spalte, y = Zeile
    void setze(int x, int y, bool dunkel)
    {
        modul[y][x] = dunkel;
        funktion[y][x] = true;
    }
};

void zeichneFormat(Matrix &m, int maske)
{
    const int bits = formatBits(maske);
    const auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
    // Erste Kopie um den Finder oben links.
    for (int i = 0; i <= 5; ++i)
        m.setze(8, i, bit(i));
    m.setze(8, 7, bit(6));
    m.setze(8, 8, bit(7));
    m.setze(7, 8, bit(8));
    for (int i = 9; i < 15; ++i)
        m.setze(14 - i, 8, bit(i));
    // Zweite Kopie, verteilt auf oben rechts und unten links.
    for (int i = 0; i < 8; ++i)
        m.setze(m.n - 1 - i, 8, bit(i));
    for (int i = 8; i < 15; ++i)
        m.setze(8, m.n - 15 + i, bit(i));
    m.setze(8, m.n - 8, true); // immer dunkles Modul
}

void zeichneFunktionsmuster(Matrix &m, int version)
{
    const int n = m.n;
    for (int i = 0; i < n; ++i) { // Taktmuster
        m.setze(6, i, i % 2 == 0);
        m.setze(i, 6, i % 2 == 0);
    }
    const auto finder = [&](int cx, int cy) {
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = cx + dx, y = cy + dy;
                if (x < 0 || y < 0 || x >= n || y >= n)
                    continue;
                const int d = std::max(std::abs(dx), std::abs(dy));
                m.setze(x, y, d != 2 && d != 4);
            }
    };
    finder(3, 3);
    finder(n - 4, 3);
    finder(3, n - 4);

    const std::vector<int> pos = ausrichtung(version);
    const int k = static_cast<int>(pos.size());
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < k; ++j) {
            // Die drei Ecken mit Findermustern auslassen.
            if ((i == 0 && j == 0) || (i == 0 && j == k - 1) || (i == k - 1 && j == 0))
                continue;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx)
                    m.setze(pos[i] + dx, pos[j] + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
        }

    zeichneFormat(m, 0); // Platzhalter, wird nach der Maskenwahl überschrieben
    if (version >= 7) {
        const int bits = versionsBits(version);
        for (int i = 0; i < 18; ++i) {
            const bool b = ((bits >> i) & 1) != 0;
            const int a = n - 11 + i % 3, c = i / 3;
            m.setze(a, c, b);
            m.setze(c, a, b);
        }
    }
}

std::vector<std::uint8_t> mitFehlerkorrektur(const std::vector<std::uint8_t> &daten, int version)
{
    const Blockaufbau b = blockaufbau(version);
    std::vector<std::vector<std::uint8_t>> bloecke, pruef;
    std::size_t pos = 0;
    for (int i = 0; i < b.bloecke(); ++i) {
        const int laenge = i < b.bloeckeGruppe1 ? b.datenGruppe1 : b.datenGruppe2;
        std::vector<std::uint8_t> block(daten.begin() + static_cast<std::ptrdiff_t>(pos),
                                        daten.begin() + static_cast<std::ptrdiff_t>(pos + laenge));
        pos += static_cast<std::size_t>(laenge);
        pruef.push_back(reedSolomon(block, b.pruefwoerterJeBlock));
        bloecke.push_back(std::move(block));
    }
    std::vector<std::uint8_t> ergebnis;
    const int maxDaten = std::max(b.datenGruppe1, b.datenGruppe2);
    for (int i = 0; i < maxDaten; ++i)
        for (const auto &block : bloecke)
            if (i < static_cast<int>(block.size()))
                ergebnis.push_back(block[static_cast<std::size_t>(i)]);
    for (int i = 0; i < b.pruefwoerterJeBlock; ++i)
        for (const auto &p : pruef)
            ergebnis.push_back(p[static_cast<std::size_t>(i)]);
    return ergebnis;
}

void zeichneCodewoerter(Matrix &m, const std::vector<std::uint8_t> &wort)
{
    const std::size_t bitzahl = wort.size() * 8;
    std::size_t i = 0;
    for (int rechts = m.n - 1; rechts >= 1; rechts -= 2) {
        if (rechts == 6)
            rechts = 5; // senkrechtes Taktmuster überspringen
        const bool aufwaerts = ((rechts + 1) & 2) == 0;
        for (int v = 0; v < m.n; ++v)
            for (int j = 0; j < 2; ++j) {
                const int x = rechts - j;
                const int y = aufwaerts ? m.n - 1 - v : v;
                if (m.funktion[y][x] || i >= bitzahl)
                    continue;
                m.modul[y][x] = ((wort[i >> 3] >> (7 - (i & 7))) & 1) != 0;
                ++i;
            }
    }
    // Restbits bleiben hell (Wert 0).
}

bool maskiert(int maske, int x, int y)
{
    switch (maske) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

void wendeMaskeAn(Matrix &m, int maske)
{
    for (int y = 0; y < m.n; ++y)
        for (int x = 0; x < m.n; ++x)
            if (!m.funktion[y][x] && maskiert(maske, x, y))
                m.modul[y][x] = !m.modul[y][x];
}

// Strafpunkte nach ISO/IEC 18004, 7.8.3.
long strafpunkte(const Matrix &m)
{
    const int n = m.n;
    long summe = 0;
    const auto linie = [&](bool zeilen, int k) {
        std::vector<bool> l(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            l[static_cast<std::size_t>(i)] = zeilen ? m.modul[k][i] : m.modul[i][k];
        return l;
    };
    for (int richtung = 0; richtung < 2; ++richtung)
        for (int k = 0; k < n; ++k) {
            const std::vector<bool> l = linie(richtung == 0, k);
            // Regel 1: Folgen gleicher Farbe ab 5.
            int lauf = 1;
            for (int i = 1; i <= n; ++i) {
                if (i < n && l[static_cast<std::size_t>(i)] == l[static_cast<std::size_t>(i - 1)]) {
                    ++lauf;
                    continue;
                }
                if (lauf >= 5)
                    summe += 3 + (lauf - 5);
                lauf = 1;
            }
            // Regel 3: Muster 1:1:3:1:1 mit 4 hellen Modulen davor oder danach
            // (außerhalb der Matrix gilt die Ruhezone als hell).
            std::vector<bool> p(static_cast<std::size_t>(n + 8), false);
            for (int i = 0; i < n; ++i)
                p[static_cast<std::size_t>(i + 4)] = l[static_cast<std::size_t>(i)];
            static const bool a[11] = {true, false, true, true, true, false, true, false, false, false, false};
            static const bool b[11] = {false, false, false, false, true, false, true, true, true, false, true};
            for (int i = 0; i + 11 <= n + 8; ++i) {
                bool ta = true, tb = true;
                for (int j = 0; j < 11; ++j) {
                    const bool v = p[static_cast<std::size_t>(i + j)];
                    ta = ta && v == a[j];
                    tb = tb && v == b[j];
                }
                summe += (ta ? 40 : 0) + (tb ? 40 : 0);
            }
        }
    // Regel 2: 2×2-Blöcke gleicher Farbe.
    for (int y = 0; y + 1 < n; ++y)
        for (int x = 0; x + 1 < n; ++x) {
            const bool c = m.modul[y][x];
            if (c == m.modul[y][x + 1] && c == m.modul[y + 1][x] && c == m.modul[y + 1][x + 1])
                summe += 3;
        }
    // Regel 4: Anteil dunkler Module.
    long dunkel = 0;
    for (const auto &zeile : m.modul)
        for (bool v : zeile)
            dunkel += v ? 1 : 0;
    const long gesamt = static_cast<long>(n) * n;
    const long k = (std::abs(dunkel * 20 - gesamt * 10) + gesamt - 1) / gesamt - 1;
    summe += std::max(0L, k) * 10;
    return summe;
}

std::uint32_t crc32(const QByteArray &daten)
{
    static const auto tabelle = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for (char ch : daten)
        c = tabelle[(c ^ static_cast<std::uint8_t>(ch)) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

void haengeAn32(QByteArray &ziel, std::uint32_t wert)
{
    char b[4];
    qToBigEndian(wert, b);
    ziel.append(b, 4);
}

void pngBlock(QByteArray &png, const char *typ, const QByteArray &inhalt)
{
    haengeAn32(png, static_cast<std::uint32_t>(inhalt.size()));
    QByteArray mitTyp(typ, 4);
    mitTyp.append(inhalt);
    png.append(mitTyp);
    haengeAn32(png, crc32(mitTyp));
}

} // namespace

int byteKapazitaet(int version)
{
    if (version < 1 || version > kMaxVersion)
        return 0;
    const int bits = blockaufbau(version).datenGesamt() * 8 - 4 - (version < 10 ? 8 : 16);
    return bits / 8;
}

Blockaufbau blockaufbau(int version)
{
    return (version >= 1 && version <= kMaxVersion) ? kBloecke[static_cast<std::size_t>(version)] : Blockaufbau{};
}

int freieModule(int version)
{
    Matrix m(17 + 4 * version);
    zeichneFunktionsmuster(m, version);
    int frei = 0;
    for (const auto &zeile : m.funktion)
        for (bool f : zeile)
            frei += f ? 0 : 1;
    return frei;
}

std::vector<std::uint8_t> reedSolomon(const std::vector<std::uint8_t> &daten, int pruefzahl)
{
    // Generatorpolynom (x - α^0)(x - α^1)…, führender Koeffizient weggelassen.
    std::vector<std::uint8_t> gen(static_cast<std::size_t>(pruefzahl), 0);
    gen.back() = 1;
    std::uint8_t wurzel = 1;
    for (int i = 0; i < pruefzahl; ++i) {
        for (std::size_t j = 0; j < gen.size(); ++j) {
            gen[j] = gfMal(gen[j], wurzel);
            if (j + 1 < gen.size())
                gen[j] ^= gen[j + 1];
        }
        wurzel = gfMal(wurzel, 0x02);
    }
    std::vector<std::uint8_t> rest(static_cast<std::size_t>(pruefzahl), 0);
    for (std::uint8_t b : daten) {
        const std::uint8_t faktor = b ^ rest.front();
        rest.erase(rest.begin());
        rest.push_back(0);
        for (std::size_t i = 0; i < rest.size(); ++i)
            rest[i] ^= gfMal(gen[i], faktor);
    }
    return rest;
}

int formatBits(int maske)
{
    const int daten = (0b00 << 3) | (maske & 7); // Stufe M = 00
    int rest = daten;
    for (int i = 0; i < 10; ++i)
        rest = (rest << 1) ^ ((rest >> 9) * 0x537);
    return ((daten << 10) | (rest & 0x3FF)) ^ 0x5412;
}

int versionsBits(int version)
{
    int rest = version;
    for (int i = 0; i < 12; ++i)
        rest = (rest << 1) ^ ((rest >> 11) * 0x1F25);
    return (version << 12) | (rest & 0xFFF);
}

std::vector<std::uint8_t> datenCodewoerter(const QByteArray &daten, int version)
{
    const int kapazitaetBits = blockaufbau(version).datenGesamt() * 8;
    std::vector<bool> bits;
    const auto schreibe = [&bits](unsigned wert, int laenge) {
        for (int i = laenge - 1; i >= 0; --i)
            bits.push_back(((wert >> i) & 1) != 0);
    };
    schreibe(0b0100, 4); // Byte-Modus
    schreibe(static_cast<unsigned>(daten.size()), version < 10 ? 8 : 16);
    for (char c : daten)
        schreibe(static_cast<std::uint8_t>(c), 8);
    schreibe(0, std::min(4, kapazitaetBits - static_cast<int>(bits.size()))); // Endmarke
    while (bits.size() % 8)
        bits.push_back(false);
    std::vector<std::uint8_t> woerter;
    for (std::size_t i = 0; i < bits.size(); i += 8) {
        std::uint8_t w = 0;
        for (std::size_t j = 0; j < 8; ++j)
            w = static_cast<std::uint8_t>((w << 1) | (bits[i + j] ? 1 : 0));
        woerter.push_back(w);
    }
    for (bool wechsel = true; static_cast<int>(woerter.size()) * 8 < kapazitaetBits; wechsel = !wechsel)
        woerter.push_back(wechsel ? 0xEC : 0x11);
    return woerter;
}

QrCode erzeuge(const QByteArray &daten, int maske)
{
    QrCode code;
    int version = 1;
    while (version <= kMaxVersion && byteKapazitaet(version) < daten.size())
        ++version;
    if (version > kMaxVersion)
        return code;

    Matrix basis(17 + 4 * version);
    zeichneFunktionsmuster(basis, version);
    zeichneCodewoerter(basis, mitFehlerkorrektur(datenCodewoerter(daten, version), version));

    int beste = maske;
    if (beste < 0 || beste > 7) {
        long minimum = -1;
        for (int k = 0; k < 8; ++k) {
            Matrix probe = basis;
            wendeMaskeAn(probe, k);
            zeichneFormat(probe, k);
            const long p = strafpunkte(probe);
            if (minimum < 0 || p < minimum) {
                minimum = p;
                beste = k;
            }
        }
    }
    wendeMaskeAn(basis, beste);
    zeichneFormat(basis, beste);

    code.version = version;
    code.maske = beste;
    code.groesse = basis.n;
    code.module = std::move(basis.modul);
    return code;
}

QString alsSvg(const QrCode &code, const QString &titel)
{
    if (!code.gueltig())
        return {};
    const int rand = 4;
    const int n = code.groesse + 2 * rand;
    QString pfad;
    for (int y = 0; y < code.groesse; ++y)
        for (int x = 0; x < code.groesse; ++x)
            if (code.dunkel(y, x))
                pfad += QStringLiteral("M%1 %2h1v1h-1z").arg(x + rand).arg(y + rand);
    QString t = titel.toHtmlEscaped();
    return QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %1 %1\" "
                          "shape-rendering=\"crispEdges\" role=\"img\">"
                          "%2<rect width=\"%1\" height=\"%1\" fill=\"#fff\"/>"
                          "<path fill=\"#000\" d=\"%3\"/></svg>")
        .arg(n)
        .arg(t.isEmpty() ? QString() : QStringLiteral("<title>%1</title>").arg(t), pfad);
}

QByteArray alsPng(const QrCode &code, int modulPixel)
{
    if (!code.gueltig() || modulPixel < 1)
        return {};
    const int rand = 4;
    const int seite = (code.groesse + 2 * rand) * modulPixel;
    QByteArray roh;
    roh.reserve((seite + 1) * seite);
    for (int py = 0; py < seite; ++py) {
        roh.append('\0'); // Filter „None“
        const int y = py / modulPixel - rand;
        for (int px = 0; px < seite; ++px) {
            const int x = px / modulPixel - rand;
            const bool d = y >= 0 && x >= 0 && y < code.groesse && x < code.groesse && code.dunkel(y, x);
            roh.append(d ? '\0' : '\xff');
        }
    }
    QByteArray png("\x89PNG\r\n\x1a\n", 8);
    QByteArray kopf;
    haengeAn32(kopf, static_cast<std::uint32_t>(seite));
    haengeAn32(kopf, static_cast<std::uint32_t>(seite));
    kopf.append(char(8)).append(char(0)).append(char(0)).append(char(0)).append(char(0)); // 8 Bit, Graustufen
    pngBlock(png, "IHDR", kopf);
    pngBlock(png, "IDAT", qCompress(roh, 9).mid(4)); // ohne Qts 4-Byte-Längenpräfix = zlib-Strom
    pngBlock(png, "IEND", QByteArray());
    return png;
}

} // namespace tz::qr
