#version 330 core
// Gouraud shading: full Blinn-Phong lighting computed per vertex.
// The resulting color is interpolated across the triangle by the rasteriser.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;

uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;  // transpose(inverse(mat3(uModel)))
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uViewPos;

out vec3 gouraudColor;

void main()
{
    gl_Position = uMVP * vec4(aPos, 1.0);

    // World-space position and normal for lighting
    vec3 fragPos = vec3(uModel * vec4(aPos, 1.0));
    vec3 norm    = normalize(uNormalMat * aNormal);

    // Ambient
    vec3 ambient = 0.15 * uLightColor;

    // Diffuse
    vec3 lightDir = normalize(uLightPos - fragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 diffuse  = diff * uLightColor;

    // Specular (Blinn-Phong half-vector)
    vec3 viewDir  = normalize(uViewPos - fragPos);
    vec3 halfVec  = normalize(lightDir + viewDir);
    float spec    = pow(max(dot(norm, halfVec), 0.0), 32.0);
    vec3 specular = 0.5 * spec * uLightColor;

    gouraudColor = (ambient + diffuse + specular) * aColor;
}
