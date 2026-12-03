#version 330 core
out vec4 FragColor;

in vec3 crntPos;
in vec3 normal;
in vec2 texCoord;

uniform sampler2D tex0;
uniform vec3 camPos;
uniform vec3 lightPos;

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
    FragColor = vec4(color.rgb * (ambient + diffuse) + specular, color.a);
}
