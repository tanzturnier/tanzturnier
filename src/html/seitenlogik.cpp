#include "html/seitenlogik.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>

namespace tz::htmlseiten {

namespace {

class Skatingrechner
{
public:
    Skatingrechner(const std::vector<std::vector<int>> &wertungen, const std::vector<int> &paare, int wertungsrichter)
        : paare_(paare), feld_(static_cast<int>(paare.size())), mehrheit_(wertungsrichter / 2 + 1)
    {
        const std::size_t n = wertungen.size();
        w_.anzahl.assign(n, std::vector<int>(n, 0));
        w_.summe = w_.anzahl;
        w_.bis.assign(n, feld_);
        w_.mitSumme.assign(n, std::vector<bool>(n, false));
        for (int i : paare_)
            zaehle(i, wertungen[static_cast<std::size_t>(i)], wertungsrichter);
    }

    Skatingweg rechne()
    {
        std::vector<int> uebrig(paare_);
        for (int c = 1; c <= feld_ && !uebrig.empty(); ++c) {
            std::vector<int> gruppe, rest;
            for (int i : uebrig)
                (anzahl(i, c) >= mehrheit_ ? gruppe : rest).push_back(i);
            if (!gruppe.empty())
                trenne(gruppe, c);
            uebrig = rest;
        }
        return std::move(w_);
    }

private:
    const std::vector<int> &paare_;
    int feld_, mehrheit_;
    Skatingweg w_;

    int anzahl(int i, int c) const { return w_.anzahl[static_cast<std::size_t>(i)][static_cast<std::size_t>(c) - 1]; }
    int summe(int i, int c) const { return w_.summe[static_cast<std::size_t>(i)][static_cast<std::size_t>(c) - 1]; }

    void zaehle(int i, const std::vector<int> &plaetze, int wertungsrichter)
    {
        const auto ui = static_cast<std::size_t>(i);
        for (int c = 1; c <= feld_; ++c)
            for (int k = 0; k < wertungsrichter; ++k)
                if (const int platz = plaetze[static_cast<std::size_t>(k)]; platz <= c) {
                    ++w_.anzahl[ui][static_cast<std::size_t>(c) - 1];
                    w_.summe[ui][static_cast<std::size_t>(c) - 1] += platz;
                }
    }

    // Paare mit Mehrheit in Spalte c trennen: mehr Wertungen, dann kleinere
    // Summe; wer auch dann gleichauf ist, geht zusammen in die nächste Spalte.
    void trenne(const std::vector<int> &gruppe, int c)
    {
        std::map<std::pair<int, int>, std::vector<int>> gleiche;
        std::map<int, int> jeAnzahl;
        for (int i : gruppe) {
            w_.bis[static_cast<std::size_t>(i)] = c;
            gleiche[{-anzahl(i, c), summe(i, c)}].push_back(i);
            ++jeAnzahl[anzahl(i, c)];
        }
        for (int i : gruppe)
            w_.mitSumme[static_cast<std::size_t>(i)][static_cast<std::size_t>(c) - 1] = jeAnzahl[anzahl(i, c)] > 1;
        for (const auto &[wert, g] : gleiche)
            if (g.size() > 1 && c < feld_)
                trenne(g, c + 1);
    }
};

} // namespace

Skatingweg skatingweg(const std::vector<std::vector<int>> &wertungen, const std::vector<int> &paare, int wertungsrichter)
{
    return Skatingrechner(wertungen, paare, wertungsrichter).rechne();
}

int kleinsteSumme(const std::vector<int> &startnummern, const std::vector<int> &summen, const std::vector<int> &weiter)
{
    int grenze = -1;
    for (std::size_t i = 0; i < startnummern.size() && i < summen.size(); ++i)
        if (std::find(weiter.begin(), weiter.end(), startnummern[i]) != weiter.end() && (grenze < 0 || summen[i] < grenze))
            grenze = summen[i];
    return grenze;
}

QString rundenkuerzel(const QString &name, bool ersteAuswahl, bool englisch)
{
    if (name == (englisch ? QStringLiteral("Final") : QStringLiteral("Endrunde")))
        return englisch ? QStringLiteral("F") : QStringLiteral("ER");
    if (ersteAuswahl)
        return englisch ? QStringLiteral("1R") : QStringLiteral("VR");
    if (name.endsWith(QStringLiteral(". Zwischenrunde")))
        return name.section(u'.', 0, 0) + QStringLiteral(". ZR");
    if (name.startsWith(QStringLiteral("Intermediate round ")))
        return name.mid(19) + QStringLiteral("I");
    if (name.contains(QStringLiteral("Zwischenrunde")))
        return QStringLiteral("ZR");
    static const std::map<QString, QString> fest = {
        {QStringLiteral("Halbfinale"), QStringLiteral("HF")},     {QStringLiteral("Viertelfinale"), QStringLiteral("VF")},
        {QStringLiteral("Hoffnungsrunde"), QStringLiteral("HR")}, {QStringLiteral("Kleines Finale"), QStringLiteral("KF")},
        {QStringLiteral("Großes Finale"), QStringLiteral("GF")}};
    if (const auto it = fest.find(name); it != fest.end())
        return it->second;
    if (!englisch)
        return name.left(6);
    QString anfang; // „Semi-final“ → „SF“
    for (const QString &wort : name.split(QRegularExpression(QStringLiteral("[ -]")), Qt::SkipEmptyParts))
        anfang += wort.at(0).toUpper();
    return anfang;
}

QString sortierschluessel(QString text)
{
    text = text.toLower().normalized(QString::NormalizationForm_D);
    text.remove(QRegularExpression(QStringLiteral("\\p{Mn}")));
    return text.replace(QStringLiteral("ß"), QStringLiteral("ss"));
}

QString anfangsbuchstabe(const QString &schluessel)
{
    const QChar b = schluessel.isEmpty() ? QChar(u'#') : schluessel.at(0).toUpper();
    return b.unicode() < 128 && b.isLetter() ? QString(b) : QStringLiteral("#");
}

QString mitNaechsterRunde(const QString &zustand, const QString &naechste)
{
    const QString runde = naechste.section(QStringLiteral(", "), 0, 0);
    return naechste.isEmpty()        ? zustand
           : zustand.endsWith(runde) ? zustand + naechste.mid(runde.size())
                                     : zustand + QStringLiteral(" (") + naechste + u')';
}

} // namespace tz::htmlseiten
