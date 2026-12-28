// SHA-256 (FIPS 180-4) für den Kern, der ohne Qt und OpenSSL auskommt.
// Gebraucht für den Zusatz der gedruckten Check-in-Codes (checkin.h).
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace tz {
std::array<std::uint8_t, 32> sha256(const std::string &daten);
} // namespace tz
