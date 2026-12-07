#version 330 core
// Gouraud: fragment just outputs the already-interpolated vertex lighting color.
in  vec3 gouraudColor;
out vec4 FragColor;

void main()
{
    FragColor = vec4(gouraudColor, 1.0);
}
