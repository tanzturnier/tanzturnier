// Einstellbare Uhr für den Mehrplatzbetrieb. Alle Zeitschwellen (Herzschlag,
// Ampel, hängende Sperre, verlorener Hauptrechner) laufen über diese
// Schnittstelle, damit die Logik ohne echtes Warten testbar ist.
// Monoton: Wanduhr-Abweichungen zwischen Rechnern spielen keine Rolle.
#pragma once

#include <QElapsedTimer>
#include <QtGlobal>

namespace tz::netz {

class Uhr {
public:
    virtual ~Uhr() = default;
    // Millisekunden seit einem beliebigen, festen Startpunkt (monoton).
    virtual qint64 jetztMs() const = 0;
};

class Systemuhr final : public Uhr {
public:
    Systemuhr() { m_start.start(); }
    qint64 jetztMs() const override { return m_start.elapsed(); }

private:
    QElapsedTimer m_start;
};

class Testuhr final : public Uhr {
public:
    qint64 jetztMs() const override { return m_ms; }
    void vor(qint64 ms) { m_ms += ms; }

private:
    qint64 m_ms = 1000;
};

} // namespace tz::netz
