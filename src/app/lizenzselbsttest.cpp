// Selbsttest-Schritt Lizenz: eintragen, Fälschung ablehnen, entfernen. Die
// Schlüssel gehören einem weggeworfenen Aussteller und gelten in keinem Paket.
#include "lizenzdialog.h"

#include <QPlainTextEdit>
#include <QPushButton>

#include <functional>

namespace tz {

void lizenzTest(const std::function<void(bool, const QString &)> &pruefe)
{
    const QByteArray aussteller = QByteArray::fromBase64("FC6ACz54bB60a_WVslK-Ge6SI_mC5pzXfq4Xqr7gkn0", QByteArray::Base64UrlEncoding);
    const QString gueltig = QStringLiteral("TZ1.eyJhYiI6IjIwMjYtMDEtMDEiLCJpbmhhYmVyIjoiVFNDIE11c3RlcnN0YWR0IGUuIFYuIiwibW9kdWxlIjpbImR0diIsIndkc2YiXSwibnIiOiJURVNULTEifQ.JFSSqXEk8tEa-YiNTxt2sL018cIm0JKOWO9wLwVb-qkLvgtl6g0Uq3XxBRZRAIpwVAIdW5bXkrZDEJBo3pBsAA");
    const QString abgelaufen = QStringLiteral("TZ1.eyJhYiI6IjIwMjYtMDEtMDEiLCJiaXMiOiIyMDI2LTAxLTMwIiwiaW5oYWJlciI6IlRTQyBNdXN0ZXJzdGFkdCBlLiBWLiIsIm1vZHVsZSI6WyJkdHYiXSwibnIiOiJURVNULTIifQ.RjSqyaU8GIhygSYXjKn_A3aXnVwn9BhslUR1nzXvP7OHQvkn8d26Bc2Uw8q_MzYw-bNxymBM4DVqnHKZKecQCA");
    const QString vorher = gespeicherteLizenz(); // die echte Lizenz dieses Rechners
    speichereLizenz({});
    {
        LizenzDialog d(nullptr, {aussteller});
        pruefe(!d.eintragen()->isEnabled() && d.entfernen()->isHidden() && d.standText().contains(QStringLiteral("DTV: nicht freigeschaltet")),
               QStringLiteral("Lizenz: ohne Eintrag ist kein Modul frei"));
        QString falsch = gueltig;
        falsch[20] = falsch[20] == QLatin1Char('A') ? QLatin1Char('B') : QLatin1Char('A');
        d.eingabe()->setPlainText(falsch);
        const bool abgelehnt = !d.eintragen()->isEnabled();
        d.eingabe()->setPlainText(abgelaufen);
        pruefe(abgelehnt && !d.eintragen()->isEnabled(), QStringLiteral("Lizenz: veränderte und abgelaufene abgelehnt"));
        d.eingabe()->setPlainText(gueltig.left(70) + QStringLiteral("\n") + gueltig.mid(70));
        d.eintragen()->click();
        pruefe(d.standText().contains(QStringLiteral("TSC Musterstadt e. V.")) && d.standText().contains(QStringLiteral("DTV: freigeschaltet"))
                   && d.standText().contains(QStringLiteral("WDSF: freigeschaltet")) && !d.entfernen()->isHidden(),
               QStringLiteral("Lizenz: eingetragen, Inhaber und Module angezeigt"));
        pruefe(!eingetrageneLizenz().erlaubt(Lizenzmodul::Dtv), QStringLiteral("Lizenz: fremder Aussteller schaltet das Programm nicht frei"));
        d.entfernen()->click();
        pruefe(gespeicherteLizenz().isEmpty() && d.eintragen()->isEnabled(), QStringLiteral("Lizenz: entfernt, Schlüssel bleibt zum Wiedereintragen im Feld"));
    }
    Lizenzpruefung p{Lizenzbefund::Gueltig, {QString(), QStringLiteral("x"), {}, QDate(2027, 1, 1), QDate(2027, 12, 31)}};
    pruefe(lizenzablaufHinweis(p, QDate(2027, 11, 30)).isEmpty() && lizenzablaufHinweis(p, QDate(2027, 12, 19)).contains(QStringLiteral("12"))
               && !lizenzablaufHinweis(p, QDate(2027, 12, 31)).isEmpty(),
           QStringLiteral("Lizenz: Hinweis ab 30 Tagen vor dem Ablauf"));
    speichereLizenz(vorher);
}

} // namespace tz
