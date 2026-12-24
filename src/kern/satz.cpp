#include "satz.h"

namespace tz {

std::string satzAus(std::string_view vorlage, std::initializer_list<std::string> werte)
{
    std::string s;
    s.reserve(vorlage.size() + 16 * werte.size());
    for (std::size_t i = 0; i < vorlage.size(); ++i) {
        std::size_t n = 0, j = i + 1;
        if (vorlage[i] == '%')
            for (; j < vorlage.size() && j <= i + 2 && vorlage[j] >= '0' && vorlage[j] <= '9'; ++j)
                n = n * 10 + static_cast<std::size_t>(vorlage[j] - '0');
        if (n >= 1 && n <= werte.size()) {
            s += *(werte.begin() + n - 1);
            i = j - 1;
        } else {
            s += vorlage[i];
        }
    }
    return s;
}

} // namespace tz
