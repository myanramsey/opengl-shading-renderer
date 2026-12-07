#version 330 core
in  vec3 vertexColor;
out vec4 FragColor;

uniform vec3 uTint;

void main()
{
    FragColor = vec4(vertexColor * uTint, 1.0);
}
