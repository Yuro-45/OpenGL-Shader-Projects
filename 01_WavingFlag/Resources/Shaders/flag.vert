#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTex;

out vec2 texCoord;
uniform float time;

void main()
{
        vec3 pos = aPos;

        float frequency = 4.0;   // how many waves across the flag
        float speed     = 3.0;   // how fast they move
        float amplitude = 0.05;  // how tall they are

        pos.y += sin(pos.x * frequency + time * speed) * amplitude * aTex.x;

        gl_Position = vec4(pos, 1.0);
        texCoord = aTex;
}
