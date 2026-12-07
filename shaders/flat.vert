#version 330 core
// Flat shading (bonus): lighting computed per vertex, but the 'flat' qualifier
// disables interpolation – the value from the provoking vertex is used for the
// entire triangle, giving the faceted / polygon look characteristic of flat shading.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;

uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uViewPos;

flat out vec3 flatColor;

void main()
{
    gl_Position = uMVP * vec4(aPos, 1.0);

    vec3 fragPos = vec3(uModel * vec4(aPos, 1.0));
    vec3 norm    = normalize(uNormalMat * aNormal);

    vec3 ambient  = 0.15 * uLightColor;

    vec3 lightDir = normalize(uLightPos - fragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 diffuse  = diff * uLightColor;

    vec3 viewDir  = normalize(uViewPos - fragPos);
    vec3 halfVec  = normalize(lightDir + viewDir);
    float spec    = pow(max(dot(norm, halfVec), 0.0), 32.0);
    vec3 specular = 0.5 * spec * uLightColor;

    flatColor = (ambient + diffuse + specular) * aColor;
}
