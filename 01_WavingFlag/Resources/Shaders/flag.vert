#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTex;

out vec2 texCoord;
uniform float time;
out float shade;

void main()
{
        vec3 pos = aPos;

        float frequency = 3.0;   // how many waves across the flag
        float speed     = 2.0;   // how fast they move
        float amplitude = 0.02;  // how tall they are
        float phase = pos.x * frequency + time * speed;   // where along the wave this vertex is

        pos.y += sin(phase) * amplitude;

        gl_Position = vec4(pos, 1.0);
        texCoord = aTex;

        shade = cos(phase) * aTex.x;   // slope of the wave: -1 facing away, +1 facing the light
}
