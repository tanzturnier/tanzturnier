#include "kern/strichcode.h"

namespace tz {

namespace {

// Breitenmuster der Werte 0–106 (Code 128). 103–105: Start A/B/C, 106: Stopp.
constexpr const char *kMuster[107] = {
    "212222", "222122", "222221", "121223", "121322", "131222", "122213", "122312", "132212", "221213",
    "221312", "231212", "112232", "122132", "122231", "113222", "123122", "123221", "223211", "221132",
    "221231", "213212", "223112", "312131", "311222", "321122", "321221", "312212", "322112", "322211",
    "212123", "212321", "232121", "111323", "131123", "131321", "112313", "132113", "132311", "211313",
    "231113", "231311", "112133", "112331", "132131", "113123", "113321", "133121", "313121", "211331",
    "231131", "213113", "213311", "213131", "311123", "311321", "331121", "312113", "312311", "332111",
    "314111", "221411", "431111", "111224", "111422", "121124", "121421", "141122", "141221", "112214",
    "112412", "122114", "122411", "142112", "142211", "241211", "221114", "413111", "241112", "134111",
    "111242", "121142", "121241", "114212", "124112", "124211", "411212", "421112", "421211", "212141",
    "214121", "412121", "111143", "111341", "131141", "114113", "114311", "411113", "411311", "113141",
    "114131", "311141", "411131", "211412", "211214", "211232", "2331112",
};

constexpr int kStartB = 104;
constexpr int kStopp = 106;

} // namespace

const char *code128Muster(int wert) { return wert >= 0 && wert <= kStopp ? kMuster[wert] : nullptr; }

int code128Pruefziffer(const std::vector<int> &datenwerte)
{
    long long summe = kStartB;
    long long position = 1;
    for (int w : datenwerte)
        summe += position++ * w;
    return static_cast<int>(summe % 103);
}

std::vector<int> code128BWerte(const std::string &text)
{
    std::vector<int> daten;
    for (char c : text) {
        const int a = static_cast<unsigned char>(c);
        if (a < 32 || a > 126)
            return {};
        daten.push_back(a - 32);
    }
    if (daten.empty())
        return {};
    std::vector<int> werte;
    werte.reserve(daten.size() + 3);
    werte.push_back(kStartB);
    for (const int d : daten) // nicht insert(): GCC 13 meldet dort fälschlich -Wstringop-overflow
        werte.push_back(d);
    werte.push_back(code128Pruefziffer(daten));
    werte.push_back(kStopp);
    return werte;
}

std::vector<bool> code128Module(const std::vector<int> &werte, int ruhezone)
{
    std::vector<bool> m;
    if (werte.empty())
        return m;
    m.assign(static_cast<std::size_t>(ruhezone > 0 ? ruhezone : 0), false);
    for (int w : werte) {
        const char *muster = code128Muster(w);
        if (!muster)
            return {};
        bool strich = true;
        for (const char *p = muster; *p; ++p, strich = !strich)
            m.insert(m.end(), static_cast<std::size_t>(*p - '0'), strich);
    }
    m.insert(m.end(), static_cast<std::size_t>(ruhezone > 0 ? ruhezone : 0), false);
    return m;
}

} // namespace tz
