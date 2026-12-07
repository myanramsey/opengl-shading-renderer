#version 330 core
// Phong shading: pass world-space position and normal to the fragment shader
// so that lighting is evaluated per fragment (higher quality than Gouraud).
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;

uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;

out vec3 fragPos;
out vec3 fragNormal;
out vec3 vertexColor;

void main()
{
    gl_Position = uMVP * vec4(aPos, 1.0);
    fragPos     = vec3(uModel * vec4(aPos, 1.0));
    fragNormal  = uNormalMat * aNormal;  // normalise in frag shader
    vertexColor = aColor;
}
