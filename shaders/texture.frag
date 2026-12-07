#version 330 core
// Texture mapping fragment shader: samples the texture color and combines
// it with Blinn-Phong lighting.
in  vec3 fragPos;
in  vec3 fragNormal;
in  vec2 UVcoord;
out vec4 FragColor;

uniform sampler2D uTex;     // texture unit 0
uniform vec3      uLightPos;
uniform vec3      uLightColor;
uniform vec3      uViewPos;

void main()
{
    // Sample texture color at this fragment's UV coordinate
    vec3 texColor = texture(uTex, UVcoord).rgb;

    vec3 norm = normalize(fragNormal);

    vec3 ambient  = 0.15 * uLightColor;

    vec3 lightDir = normalize(uLightPos - fragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 diffuse  = diff * uLightColor;

    vec3 viewDir  = normalize(uViewPos - fragPos);
    vec3 halfVec  = normalize(lightDir + viewDir);
    float spec    = pow(max(dot(norm, halfVec), 0.0), 32.0);
    vec3 specular = 0.5 * spec * uLightColor;

    FragColor = vec4((ambient + diffuse + specular) * texColor, 1.0);
}
