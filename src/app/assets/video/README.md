# Shader der Videoausgabe

`anzeige.vert` und `anzeige.frag` bringen das fertige Bild unverändert auf die Grafikkarte (`src/app/videogpu.cpp`).
Gebaut wird mit den fertigen `.qsb`-Dateien, das Qt-Modul ShaderTools ist zum Bauen also nicht nötig.
Nach einer Änderung neu erzeugen (`qsb` aus Qt 6.8, damit auch Qt 6.8 sie lesen kann):

```
qsb --glsl "100 es,120,150" --hlsl 50 --msl 12 -o anzeige.vert.qsb anzeige.vert
qsb --glsl "100 es,120,150" --hlsl 50 --msl 12 -o anzeige.frag.qsb anzeige.frag
```
