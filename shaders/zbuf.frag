#version 330 core
// Z-buffer visualisation.
//
// The depth buffer stores z' (non-linear NDC depth mapped to [0,1]).
// We linearise it back to view-space z using the perspective near/far planes,
// then normalise to [0,1] so bright = far, dark = close.
//
// z' = (far+near)/(far-near) - (2*near*far)/((far-near)*z)  (from perspective matrix)
// Inverse: z = (2*near*far) / (far+near - z_ndc*(far-near))
//          where z_ndc = depth*2 - 1
in  vec2 TexCoords;
out vec4 FragColor;

uniform sampler2D uDepth;
uniform float     uNear;
uniform float     uFar;

float lineariseDepth(float d)
{
    float z_ndc = d * 2.0 - 1.0;
    return (2.0 * uNear * uFar) / (uFar + uNear - z_ndc * (uFar - uNear));
}

void main()
{
    float depth  = texture(uDepth, TexCoords).r;
    float linear = lineariseDepth(depth);
    // Normalise to [0,1]: 0=near (dark), 1=far (bright)
    float grey   = (linear - uNear) / (uFar - uNear);
    FragColor    = vec4(vec3(grey), 1.0);
}
