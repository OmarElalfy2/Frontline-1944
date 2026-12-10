#version 330 core
// 4x4 box blur removes the random-rotation noise left by ssao.frag.
in vec2 uv;
out float occlusion;
uniform sampler2D ssaoTexture;
void main()
{
    vec2 texel = 1.0 / vec2(textureSize(ssaoTexture, 0));
    float sum = 0.0;
    for (int x = -2; x < 2; ++x)
        for (int y = -2; y < 2; ++y)
            sum += texture(ssaoTexture, uv + (vec2(x, y) + 0.5) * texel).r;
    occlusion = sum / 16.0;
}
