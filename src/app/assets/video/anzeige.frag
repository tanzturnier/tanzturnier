#version 440
// Fertiges Bild unverändert ausgeben. Die Textur enthält die Bytes von
// QImage::Format_RGB32 (Blau, Grün, Rot, unbenutzt), deshalb der Tausch.
layout(location = 0) in vec2 stelle;
layout(location = 0) out vec4 farbe;
layout(binding = 0) uniform sampler2D bild;
void main()
{
    farbe = vec4(texture(bild, stelle).bgr, 1.0);
}
