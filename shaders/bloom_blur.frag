#version 330 core
// Bloom step 2: separable Gaussian blur (run once horizontally, once vertically).
in vec2 uv;
out vec4 color;
uniform sampler2D image;
uniform vec2 direction;   // (1,0) or (0,1), in texels
const float WEIGHTS[5] = float[](0.2270270, 0.1945946, 0.1216216, 0.0540541, 0.0162162);
void main()
{
    vec2 texel = direction / vec2(textureSize(image, 0)) * 1.5;
    vec3 result = texture(image, uv).rgb * WEIGHTS[0];
    for (int i = 1; i < 5; ++i)
    {
        result += texture(image, uv + texel * float(i)).rgb * WEIGHTS[i];
        result += texture(image, uv - texel * float(i)).rgb * WEIGHTS[i];
    }
    color = vec4(result, 1.0);
}
