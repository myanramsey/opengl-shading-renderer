#version 330 core
// flat qualifier: no interpolation - the provoking vertex's value fills the triangle.
flat in  vec3 flatColor;
out      vec4 FragColor;

void main()
{
    FragColor = vec4(flatColor, 1.0);
}
