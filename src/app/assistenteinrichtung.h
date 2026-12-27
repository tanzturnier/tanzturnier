// Trägt Tanzturnier in die Einstellungsdatei von Claude Desktop oder ChatGPT ein (ADR-37). Andere Einträge
// bleiben, eine unlesbare Datei wird nicht angefasst, vor jeder Änderung entsteht eine Kopie.
#pragma once

#include <QString>
#include <QStringList>

namespace tz::einrichtung {

// Dieses Programm, wie ein anderes es starten kann. `hinweis`: warum der Ort nicht taugt
// (AppImage in „Downloads“, Mac-Programm noch im Abbild), sonst leer.
struct Programmort {
    QString pfad;
    QString hinweis;
};
Programmort programmort();

// Einstellungsdateien der installierten Claude-Desktop-Fassungen; leer = nicht installiert.
// TANZTURNIER_ASSISTENT_CLAUDE nennt stattdessen einen Ordner (Tests).
QStringList claudeDateien();

enum class Eintrag { Fehlt, Vorhanden, AndererOrt, Unlesbar, Fremdform /* nur ChatGPT: nicht sicher zu ändern */ };
Eintrag eintrag(const QString &datei, const QString &programm);
// `kopie`: Pfad der Sicherung, leer, wenn es keine Datei gab.
bool trageEin(const QString &datei, const QString &programm, QString *kopie, QString *fehler);
bool entferne(const QString &datei, QString *fehler);

// Dasselbe für die ChatGPT-App (TOML, siehe assistent/tomleintrag.h). Mehrere Dateien, wenn
// CODEX_HOME gesetzt ist. TANZTURNIER_ASSISTENT_CHATGPT nennt stattdessen einen Ordner (Tests).
// `AndererOrt` heißt hier auch: abgeschaltet oder andere Argumente.
QStringList chatgptDateien();
Eintrag chatgptEintrag(const QString &datei, const QString &programm);
bool trageEinChatgpt(const QString &datei, const QString &programm, QString *kopie, QString *fehler);
bool entferneChatgpt(const QString &datei, QString *fehler);

QString eintragstext(const QString &programm);   // JSON für andere KI-Programme
QString claudeCodeBefehl(const QString &programm); // eine Zeile für das Terminal

} // namespace tz::einrichtung
