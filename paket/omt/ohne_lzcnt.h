// Vor vmxcodec.cpp und vmxcodec_x86.cpp eingebunden (paket/omt): Nullen zählen ohne den
// Befehl LZCNT. Prozessoren vor 2013 führen ihn als BSR aus und liefern dann falsche Zahlen.
// Den schnellen Weg mit AVX2 und LZCNT wählt libvmx zur Laufzeit, er steckt in vmxcodec_avx2.cpp.
#pragma once
#if defined(_WIN32)
#include <intrin.h>
#else
#include <x86intrin.h>
#endif

static inline unsigned long long tzNullen64(unsigned long long x) { return x ? static_cast<unsigned long long>(__builtin_clzll(x)) : 64ULL; }

#undef __lzcnt64
#define __lzcnt64(x) tzNullen64(x)
#if !defined(__GNUC__) // sonst setzt libvmx es selbst
#undef __lzcnt
#define __lzcnt(x) static_cast<unsigned int>(__builtin_clz(x))
#endif
