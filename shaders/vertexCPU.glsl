#version 330 core
// Same VBO layout as vertexGPU - positions are already CPU-transformed.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;

out vec3 vertexColor;

void main()
{
    gl_Position = vec4(aPos, 1.0); // already in NDC from CPU transform
    vertexColor = aColor;
}
