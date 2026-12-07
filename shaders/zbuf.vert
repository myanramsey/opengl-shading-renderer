#version 330 core
// Fullscreen quad for z-buffer visualisation.
// Vertices are in NDC [-1,1] already; UVs cover [0,1].
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;

out vec2 TexCoords;

void main()
{
    gl_Position = vec4(aPos, 0.0, 1.0);
    TexCoords   = aUV;
}
