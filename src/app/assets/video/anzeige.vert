#version 440
// Rechteck über die ganze Fläche; Lage und Texturkoordinate kommen fertig aus videogpu.cpp.
layout(location = 0) in vec2 lage;
layout(location = 1) in vec2 texturlage;
layout(location = 0) out vec2 stelle;
out gl_PerVertex { vec4 gl_Position; };
void main()
{
    stelle = texturlage;
    gl_Position = vec4(lage, 0.0, 1.0);
}
