#version 330 core
out vec4 FragColor;

in vec3 crntPos;
in vec3 normal;
in vec2 texCoord;

uniform sampler2D tex0;
uniform vec3 camPos;
uniform vec3 lightPos;
uniform vec3 hoverPos;
uniform float hoverRadius;   // 0 = cursor not on the cloth

void main()
{
    vec3 n = normalize(normal);
    if (!gl_FrontFacing) n = -n;               // light the back of the cloth too

    vec3 lightDir = normalize(lightPos - crntPos);
    float ambient = 0.2;
    float diffuse = max(dot(n, lightDir), 0.0);

    float specularStrength = 0.5;
    vec3 viewDir    = normalize(camPos - crntPos);
    vec3 reflectDir = reflect(-lightDir, n);
    float specular  = pow(max(dot(viewDir, reflectDir), 0.0), 16) * specularStrength;

    vec4 color = texture(tex0, texCoord);
    vec3 rgb = color.rgb * (ambient + diffuse) + specular;
    if (hoverRadius > 0.0)   // 60% brightness at the center, fading out to the edge
        rgb *= mix(0.6, 1.0, smoothstep(0.0, hoverRadius, distance(crntPos, hoverPos)));
    FragColor = vec4(rgb, color.a);
}
