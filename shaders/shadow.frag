#version 330 core

in vec2 TexCoord;

uniform bool alphaCutout;
uniform sampler2D shadowAlphaTexture;

void main()
{
    if (alphaCutout)
    {
        float alpha = texture(
            shadowAlphaTexture,
            TexCoord
        ).a;

        if (alpha < 0.35)
            discard;
    }
}
