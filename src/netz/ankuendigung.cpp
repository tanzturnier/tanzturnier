#include "netz/ankuendigung.h"

#include <QNetworkInterface>

namespace tz::netz {

bool vomEigenenRechner(const QString &adresse)
{
    const QHostAddress a(adresse);
    return a.isLoopback() || QNetworkInterface::allAddresses().contains(a);
}

UdpKanal::UdpKanal(QObject *eltern) : AnkuendigungsKanal(eltern), m_rundruf(kAnkuendigungMaxBytes)
{
    connect(&m_rundruf, &Rundruf::empfangen, this, [this](const QByteArray &daten, const QString &adresse) {
        if (auto a = Ankuendigung::dekodieren(daten)) {
            if (vomEigenenRechner(adresse))
                a->lauf.clear();
            emit empfangen(*a, adresse);
        }
    });
}

Speicherkanal *Speichernetz::neuerKanal(QObject *eltern)
{
    auto *k = new Speicherkanal(this, eltern);
    m_kanaele.append(k);
    return k;
}

void Speichernetz::verteilen(const Speicherkanal *von, const Ankuendigung &a)
{
    // Über die Kodierung, damit das Format mitgeprüft wird.
    const auto kopie = Ankuendigung::dekodieren(a.kodieren());
    if (!kopie)
        return;
    const auto kanaele = m_kanaele; // Kopie: Empfänger dürfen Kanäle anlegen
    for (const auto &k : kanaele)
        if (k && k != von && !k->abgeschnitten())
            emit k->empfangen(*kopie, QStringLiteral("127.0.0.1"));
}

void Speicherkanal::senden(const Ankuendigung &a)
{
    if (m_netz && !m_abgeschnitten)
        m_netz->verteilen(this, a);
}

} // namespace tz::netz
