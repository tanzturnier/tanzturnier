// Anbindung des Abgleichs (digihandstand.h) an Protokoll und Ablage. Teil von DigiDienst.
#include "digidienst.h"

namespace tz {

using namespace digi;

void DigiDienst::pruefeHandaenderungen(const Veranstaltung &v, const QString &wer, bool beimLaden, const QString &begruendung)
{
    if (!beimLaden)
        if (const auto ersetzt = trenneErsetzteRunden(m_stand, m_handstand, v); !ersetzt.isEmpty()) {
            protokolliere(ersetzt);
            geaendert(true);
        }
    protokolliere(handaenderungen(m_stand, m_handstand, v, {wer, begruendung, beimLaden}));
}

DigiVergleichsdaten DigiDienst::vergleichsdaten(int turnierId) const
{
    DigiVergleichsdaten v = digi::vergleichsdaten(m_stand, m_protokoll.eintraege(), turnierId);
    const DigiProtokollPruefung p = pruefeProtokoll();
    v.protokollOk = p.ok;
    if (!v.abgaben.empty() || !v.ereignisse.empty() || v.ausErsetztenRunden || !p.ok)
        v.pruefung = p.text.toStdString();
    return v;
}

} // namespace tz
