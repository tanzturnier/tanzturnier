// Jazz und Modern/Contemporary heißt heute JMC (TSO Teil I), früher JMD. Das Programm
// schreibt nur noch JMC, auch in den Schlüsseln der ESV („FormationJMC“, „TL-JMC“).
// Gelesen wird der alte Name weiter: aus der ESV bis zu deren Umstellung und aus Dateien
// von vor dem 2026-12-26. Dies ist die einzige Stelle dafür.
#pragma once

#include <string>

namespace tz {

inline std::string jmcStattJmd(std::string schluessel)
{
    if (const auto i = schluessel.find("JMD"); i != std::string::npos)
        schluessel.replace(i, 3, "JMC");
    return schluessel;
}

} // namespace tz
