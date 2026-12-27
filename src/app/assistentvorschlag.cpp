#include "assistentvorschlag.h"

#include "assistentschutz.h"
#include "assistentsperre.h"
#include "videoformat.h"

#include "diagnose/flugschreiber.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>

namespace tz {

namespace {

QString tr(const char *t) { return QCoreApplication::translate("tz", t); }

QJsonObject json(const Videovorschlag &v)
{
    // Bilder und Schriften stehen einmal, bei der Vorlage; die Grundlage hat dieselben.
    QJsonObject vorher = vorlageNachJson(v.vorher);
    vorher.remove(QStringLiteral("bilder"));
    vorher.remove(QStringLiteral("schriften"));
    return {{"kennung", v.kennung},
            {"name", v.name},
            {"notiz", v.notiz},
            {"grundlage", v.grundlage},
            {"zeit", v.zeit.toString(Qt::ISODate)},
            {"stand", v.stand == Videovorschlag::Stand::Uebernommen ? "uebernommen" : "offen"},
            {"vorlage", vorlageNachJson(v.vorlage)},
            {"vorher", vorher},
            {"originale", QJsonArray::fromStringList(v.originale)},
            {"uebernommenAls", v.uebernommenAls}};
}

bool ausJson(const QJsonObject &o, Videovorschlag &v)
{
    v.kennung = o["kennung"].toString();
    v.name = o["name"].toString();
    v.notiz = o["notiz"].toString();
    v.grundlage = o["grundlage"].toString();
    v.zeit = QDateTime::fromString(o["zeit"].toString(), Qt::ISODate);
    v.stand = o["stand"].toString() == QLatin1String("uebernommen") ? Videovorschlag::Stand::Uebernommen : Videovorschlag::Stand::Offen;
    v.uebernommenAls = o["uebernommenAls"].toString();
    for (const QJsonValue &x : o["originale"].toArray())
        v.originale << x.toString();
    if (v.kennung.isEmpty() || !vorlageAusJson(o["vorlage"].toObject(), v.vorlage) || !vorlageAusJson(o["vorher"].toObject(), v.vorher))
        return false;
    v.vorher.bilder = v.vorlage.bilder;
    v.vorher.schriften = v.vorlage.schriften;
    return true;
}

QJsonObject json(const Vorbereitungsvorschlag &v)
{
    return {{"kennung", v.kennung},
            {"name", v.name},
            {"notiz", v.notiz},
            {"zeit", v.zeit.toString(Qt::ISODate)},
            {"stand", v.stand == Vorbereitungsvorschlag::Stand::Uebernommen ? "uebernommen" : "offen"},
            {"inhalt", v.inhalt},
            {"zugang", v.zugang}};
}

Vorbereitungsvorschlag vorbereitungAusJson(const QJsonObject &o)
{
    Vorbereitungsvorschlag v;
    v.kennung = o["kennung"].toString();
    v.name = o["name"].toString();
    v.notiz = o["notiz"].toString();
    v.zeit = QDateTime::fromString(o["zeit"].toString(), Qt::ISODate);
    v.stand = o["stand"].toString() == QLatin1String("uebernommen") ? Vorbereitungsvorschlag::Stand::Uebernommen : Vorbereitungsvorschlag::Stand::Offen;
    v.inhalt = o["inhalt"].toObject();
    v.zugang = o["zugang"].toObject();
    return v;
}

std::string jetzt() { return QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(); }

} // namespace

Videovorlage Videovorschlag::fertig() const
{
    Videovorlage x = vorlage;
    x.name = name;
    deckeAuf(x, originale);
    return x;
}

Videovorlage Videovorschlag::fertigVorher() const
{
    Videovorlage x = vorher;
    deckeAuf(x, originale);
    return x;
}

QString Vorschlagspeicher::datei(const QString &veranstaltungspfad)
{
    if (veranstaltungspfad.isEmpty())
        return {};
    const QFileInfo f(veranstaltungspfad);
    return f.absolutePath() + QLatin1Char('/') + f.completeBaseName() + QStringLiteral(".assistent");
}

void Vorschlagspeicher::oeffne(const QString &veranstaltungspfad, const QString &veranstaltung, bool mitnehmen)
{
    const QString neu = datei(veranstaltungspfad);
    m_veranstaltung = veranstaltung;
    if (mitnehmen) {
        m_pfad = neu;
        speichere();
        return;
    }
    m_pfad = neu;
    m_alle.clear();
    m_vorbereitungen.clear();
    m_naechste = 1;
    m_gespeichert = true;
    QFile f(m_pfad);
    if (m_pfad.isEmpty() || !f.open(QIODevice::ReadOnly) || f.size() > 512LL * 1024 * 1024)
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    // Eine kopierte Veranstaltung ist eine andere: ihre Vorschläge gehören nicht dazu.
    if (o["art"].toString() != QLatin1String("tanzturnier-assistent") || o["veranstaltung"].toString() != veranstaltung)
        return;
    m_naechste = std::max(1, o["naechste"].toInt(1));
    for (const QJsonValue &w : o["videovorschlaege"].toArray())
        if (Videovorschlag v; ausJson(w.toObject(), v))
            m_alle << v;
    for (const QJsonValue &w : o["vorbereitungen"].toArray())
        if (const Vorbereitungsvorschlag v = vorbereitungAusJson(w.toObject()); !v.kennung.isEmpty())
            m_vorbereitungen << v;
}

void Vorschlagspeicher::speichere()
{
    if (m_pfad.isEmpty())
        return;
    if (leer()) {
        QFile::remove(m_pfad);
        return;
    }
    QJsonArray a, b;
    for (const Videovorschlag &v : std::as_const(m_alle))
        a.append(json(v));
    for (const Vorbereitungsvorschlag &v : std::as_const(m_vorbereitungen))
        b.append(json(v));
    QSaveFile f(m_pfad);
    m_gespeichert = f.open(QIODevice::WriteOnly)
        && f.write(QJsonDocument(QJsonObject{{"art", "tanzturnier-assistent"}, {"format", 1}, {"veranstaltung", m_veranstaltung}, {"naechste", m_naechste}, {"videovorschlaege", a}, {"vorbereitungen", b}})
                       .toJson(QJsonDocument::Compact)) >= 0
        && f.commit();
    if (!m_gespeichert)
        Flugschreiber::vermerke(QStringLiteral("FEHLER Vorschläge speichern: %1").arg(f.errorString()));
}

const Videovorschlag *Vorschlagspeicher::finde(const QString &kennung) const
{
    const auto it = std::find_if(m_alle.cbegin(), m_alle.cend(), [&](const Videovorschlag &v) { return v.kennung == kennung; });
    return it == m_alle.cend() ? nullptr : &*it;
}

const Vorbereitungsvorschlag *Vorschlagspeicher::findeVorbereitung(const QString &kennung) const
{
    const auto it = std::find_if(m_vorbereitungen.cbegin(), m_vorbereitungen.cend(), [&](const Vorbereitungsvorschlag &v) { return v.kennung == kennung; });
    return it == m_vorbereitungen.cend() ? nullptr : &*it;
}

int Vorschlagspeicher::offene() const
{
    return static_cast<int>(std::count_if(m_alle.begin(), m_alle.end(), [](const Videovorschlag &v) { return v.stand == Videovorschlag::Stand::Offen; })
                            + std::count_if(m_vorbereitungen.begin(), m_vorbereitungen.end(), [](const Vorbereitungsvorschlag &v) { return v.stand == Vorbereitungsvorschlag::Stand::Offen; }));
}

bool Vorschlagspeicher::platz(QString *fehler) const
{
    if (offene() < kOffenHoechstens)
        return true;
    if (fehler)
        *fehler = QStringLiteral("Es liegen schon %1 offene Vorschläge vor. Ändere einen davon oder verwirf einen mit vorschlag_verwerfen.").arg(kOffenHoechstens);
    return false;
}

void Vorschlagspeicher::kuerze()
{
    qsizetype zuviel = m_alle.size() + m_vorbereitungen.size() - offene() - kUebernommenHoechstens;
    m_alle.removeIf([&zuviel](const Videovorschlag &x) { return x.stand == Videovorschlag::Stand::Uebernommen && zuviel-- > 0; });
    m_vorbereitungen.removeIf([&zuviel](const Vorbereitungsvorschlag &x) { return x.stand == Vorbereitungsvorschlag::Stand::Uebernommen && zuviel-- > 0; });
}

bool Vorschlagspeicher::legeAn(Vorbereitungsvorschlag &v, QString *fehler)
{
    if (!platz(fehler))
        return false;
    v.kennung = QStringLiteral("v%1").arg(m_naechste++);
    v.zeit = QDateTime::currentDateTime();
    m_vorbereitungen << v;
    speichere();
    return true;
}

bool Vorschlagspeicher::ersetze(const Vorbereitungsvorschlag &v)
{
    const auto it = std::find_if(m_vorbereitungen.begin(), m_vorbereitungen.end(), [&](const Vorbereitungsvorschlag &x) { return x.kennung == v.kennung; });
    if (it == m_vorbereitungen.end())
        return false;
    *it = v;
    kuerze();
    speichere();
    return true;
}

bool Vorschlagspeicher::legeAn(Videovorschlag &v, QString *fehler)
{
    if (!platz(fehler))
        return false;
    // Jede Änderung schreibt die ganze Datei; große Bilder und Schriften stecken in jedem Vorschlag.
    qsizetype groesse = 0;
    const auto zaehle = [&groesse](const Videovorschlag &x) {
        for (const Vorlagenbild &b : x.vorlage.bilder)
            groesse += b.daten.size();
        for (const Vorlagenschrift &s : x.vorlage.schriften)
            groesse += s.daten.size();
    };
    zaehle(v);
    std::for_each(m_alle.cbegin(), m_alle.cend(), zaehle);
    if (groesse > kBytesHoechstens) {
        if (fehler)
            *fehler = QStringLiteral("Die Vorschläge enthalten zusammen zu große Bilder und Schriften. Verwirf einen mit vorschlag_verwerfen oder ändere einen vorhandenen.");
        return false;
    }
    v.kennung = QStringLiteral("v%1").arg(m_naechste++);
    v.zeit = QDateTime::currentDateTime();
    m_alle << v;
    speichere();
    return true;
}

bool Vorschlagspeicher::ersetze(const Videovorschlag &v)
{
    const auto it = std::find_if(m_alle.begin(), m_alle.end(), [&](const Videovorschlag &x) { return x.kennung == v.kennung; });
    if (it == m_alle.end())
        return false;
    *it = v;
    kuerze();
    speichere();
    return true;
}

bool Vorschlagspeicher::entferne(const QString &kennung)
{
    const bool weg = m_alle.removeIf([&](const Videovorschlag &v) { return v.kennung == kennung; }) + m_vorbereitungen.removeIf([&](const Vorbereitungsvorschlag &v) { return v.kennung == kennung; }) > 0;
    if (weg)
        speichere();
    return weg;
}

QString uebernimmVideovorschlag(Veranstaltung &v, const Videovorschlag &vorschlag, QString *fehler)
{
    const auto nein = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return QString();
    };
    if (vorschlag.stand != Videovorschlag::Stand::Offen)
        return nein(tr("Der Vorschlag ist schon übernommen."));
    Videovorlage x = vorschlag.fertig();
    // Noch einmal streng, wie beim Anlegen: Die Vorschlagsdatei kann inzwischen verändert sein.
    for (auto it = x.layouts.constBegin(); it != x.layouts.constEnd(); ++it)
        if (const QStringList f = vorlagenlayoutfehler(vorschlag.vorlage.layouts.value(it.key()), formatkontext(vorschlag.vorlage, static_cast<Videobild>(it.key()))); !f.isEmpty()) {
            Flugschreiber::vermerke(QStringLiteral("Vorschlag %1 abgelehnt: %2 Angaben außerhalb des Formats").arg(vorschlag.kennung).arg(f.size()));
            return nein(tr("Der Vorschlag enthält Angaben, die das Programm nicht kennt, und lässt sich nicht übernehmen."));
        }
    x.kennung = neueVorlagenkennung();
    // Gleiche Namen wären in der Auswahl nicht zu unterscheiden.
    const QString name = x.name;
    for (int i = 2; std::any_of(v.videovorlagen.begin(), v.videovorlagen.end(), [&](const Videovorlagedaten &d) { return d.name == x.name.toStdString(); }); ++i)
        x.name = QStringLiteral("%1 (%2)").arg(name).arg(i);
    entferneUnbenutzteBilder(x);

    Veranstaltung kopie = v;
    kopie.videovorlagen.push_back({x.kennung.toStdString(), x.name.toStdString(), vorlageAlsText(x).toStdString()});
    kopie.assistentProtokoll.push_back({jetzt(), "Videoeinblendungen", "übernommen", QStringLiteral("Vorlage „%1“ hinzugefügt").arg(x.name).toStdString()});
    if (const QString feld = gesperrteAenderung(v, kopie, Assistentbereich::Video); !feld.isEmpty()) {
        Flugschreiber::vermerke(QStringLiteral("FEHLER Sperre des Assistenten: %1").arg(feld));
        return nein(tr("Der Vorschlag würde gesperrte Angaben ändern und wurde nicht übernommen."));
    }
    v.videovorlagen = std::move(kopie.videovorlagen);
    v.assistentProtokoll = std::move(kopie.assistentProtokoll);
    return x.kennung;
}

bool nimmVideovorschlagZurueck(Veranstaltung &v, const Videovorschlag &vorschlag, QString *fehler)
{
    const auto nein = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return false;
    };
    const std::string kennung = vorschlag.uebernommenAls.toStdString();
    const auto it = std::find_if(v.videovorlagen.begin(), v.videovorlagen.end(), [&](const Videovorlagedaten &d) { return d.kennung == kennung; });
    if (kennung.empty() || it == v.videovorlagen.end())
        return nein(tr("Die Vorlage gibt es nicht mehr. Es ist nichts rückgängig zu machen."));
    if (v.videovorlage == kennung)
        return nein(tr("Die Vorlage „%1“ ist gerade für die Videoausgabe gewählt. Wählen Sie dort zuerst eine andere, dann geht „Rückgängig“.").arg(QString::fromStdString(it->name)));
    Videovorlage jetzige, damals = vorschlag.fertig();
    entferneUnbenutzteBilder(damals);
    if (vorlageAusText(QByteArray::fromStdString(it->inhalt), jetzige)) {
        jetzige.kennung = damals.kennung;
        jetzige.name = damals.name; // ein neuer Name allein ist keine Arbeit, die verloren ginge
        if (!(jetzige == damals))
            return nein(tr("Die Vorlage „%1“ wurde nach dem Übernehmen bearbeitet. Damit diese Arbeit nicht verloren geht, löschen Sie sie bei Bedarf selbst im Vorlageneditor.")
                            .arg(QString::fromStdString(it->name)));
    }
    Veranstaltung kopie = v;
    const std::string name = it->name;
    std::erase_if(kopie.videovorlagen, [&](const Videovorlagedaten &d) { return d.kennung == kennung; });
    kopie.assistentProtokoll.push_back({jetzt(), "Videoeinblendungen", "zurückgenommen", "Vorlage „" + name + "“ entfernt"});
    if (const QString feld = gesperrteAenderung(v, kopie, Assistentbereich::Video, kennung); !feld.isEmpty()) {
        Flugschreiber::vermerke(QStringLiteral("FEHLER Sperre des Assistenten: %1").arg(feld));
        return nein(tr("Das lässt sich nicht rückgängig machen."));
    }
    v.videovorlagen = std::move(kopie.videovorlagen);
    v.assistentProtokoll = std::move(kopie.assistentProtokoll);
    return true;
}

} // namespace tz
