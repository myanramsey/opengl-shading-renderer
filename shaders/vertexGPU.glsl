#version 330 core
// VBO layout (stride = 11 floats = 44 bytes):
//   location 0: aPos    (vec3) offset  0
//   location 1: aNormal (vec3) offset 12
//   location 2: aUV     (vec2) offset 24
//   location 3: aColor  (vec3) offset 32
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;

uniform mat4 uMVP;

out vec3 vertexColor;

void main()
{
    gl_Position = uMVP * vec4(aPos, 1.0);
    vertexColor = aColor;
}
