#version 330 core
// Texture mapping: passes UV coordinates to the fragment shader alongside
// world-space position and normal for Phong lighting combined with the texture.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;

uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;

out vec3 fragPos;
out vec3 fragNormal;
out vec2 UVcoord;   // passed to fragment shader as required by assignment spec

void main()
{
    gl_Position = uMVP * vec4(aPos, 1.0);
    fragPos     = vec3(uModel * vec4(aPos, 1.0));
    fragNormal  = uNormalMat * aNormal;
    UVcoord     = aUV;
}
