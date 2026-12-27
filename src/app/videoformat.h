// Strenge Prüfung und Beschreibung des Vorlagenformats, beides aus einer Tabelle.
//
// Das Laden (videovorlage.h) ist nachsichtig, damit alte und neue Fassungen sich vertragen:
// Es überliest Unbekanntes und ersetzt falsche Werte. Wer eine Vorlage schreibt, ohne sie
// zu sehen (KI-Assistent, ADR-37), braucht das Gegenteil: jede Abweichung mit ihrer Stelle.
// Die Texte hier sind für den Assistenten, nicht für die Oberfläche, und deshalb nur deutsch.
#pragma once

#include "videovorlage.h"

#include <QJsonArray>
#include <QJsonObject>

namespace tz {

struct Formatkontext {
    Videobild einblendung{};
    QStringList bilder;    // Kennungen, auf die ein Element oder das Logo verweisen darf
    QStringList schriften; // Familien, die es auf jedem Rechner oder in der Vorlage gibt
};
// `kennung` ohne Klammern; „flagge,!wert1“
bool platzhalterBekannt(const QString &n);
bool bedingungBekannt(const QString &t);

// Bilder und benutzte Schriften der Vorlage, dazu die mitgelieferte Schrift.
Formatkontext formatkontext(const Videovorlage &v, Videobild b);

inline constexpr int kElementeHoechstens = 120;

// Jede Liste: ein Satz je Fehler, leer = in Ordnung. Geprüft wird nur, was in `felder` steht.
QStringList stilfehler(const QJsonObject &felder, const Formatkontext &k, const QString &pfad);
QStringList layoutfehler(const QJsonObject &felder, const QString &pfad); // ohne "elemente"
QStringList elementfehler(const QJsonObject &felder, Elementart art, const Formatkontext &k, const QString &pfad);
// Was erst am ganzen Element auffällt: {mitte} ohne `jeZeile`, frei ohne Stützpunkte …
QStringList zusammenhangsfehler(const Vorlagenelement &e, const Formatkontext &k, const QString &pfad);
// Alles an einem Layout.
QStringList vorlagenlayoutfehler(const Vorlagenlayout &l, const Formatkontext &k);

// Zahlenbereiche der Elementschlüssel, für den Abgleich mit dem Lader im Selbsttest.
struct Formatgrenze {
    QString schluessel;
    Elementart art; // eine, bei der es den Schlüssel gibt
    double von = 0, bis = 0;
};
QList<Formatgrenze> elementgrenzen();

// Beschreibung: Schlüssel mit Art, Bereich, Vorgabe; Farben des Stils; Regeln.
QJsonObject formatbeschreibung();
// Zu einer Einblendung: Form, Zeilenzahl, Platzhalter mit Beispielinhalt.
QJsonObject einblendungsbeschreibung(Videobild b);

} // namespace tz
