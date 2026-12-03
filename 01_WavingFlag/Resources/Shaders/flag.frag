#version 330 core
out vec4 FragColor;

in vec2 texCoord;
in float shade;

uniform sampler2D tex0;

void main()
{
        vec4 color = texture(tex0, texCoord);

        float strength = 0.4;                     // how strong the folds look
        float light = 0.8 + shade * strength;     // 0.8 (dark fold) to 1.2 (bright fold)

        FragColor = vec4(color.rgb * light, color.a);
}
