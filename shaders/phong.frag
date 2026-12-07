#version 330 core
// Phong shading: Blinn-Phong model evaluated at every fragment.
// Because the normal is interpolated across the triangle (and renormalised here),
// specular highlights are smooth and correct even on low-poly meshes.
in  vec3 fragPos;
in  vec3 fragNormal;
in  vec3 vertexColor;
out vec4 FragColor;

uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uViewPos;

void main()
{
    vec3 norm = normalize(fragNormal);

    // Ambient
    vec3 ambient = 0.15 * uLightColor;

    // Diffuse
    vec3 lightDir = normalize(uLightPos - fragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 diffuse  = diff * uLightColor;

    // Specular (Blinn-Phong)
    vec3 viewDir  = normalize(uViewPos - fragPos);
    vec3 halfVec  = normalize(lightDir + viewDir);
    float spec    = pow(max(dot(norm, halfVec), 0.0), 32.0);
    vec3 specular = 0.5 * spec * uLightColor;

    FragColor = vec4((ambient + diffuse + specular) * vertexColor, 1.0);
}
