#version 330 core

in vec2 TexCoord;

out vec4 FragColor;

uniform sampler2D diffuseTexture;

uniform vec3 tint;
uniform bool useTexture;

void main()
{
    vec4 baseColor = vec4(1.0);

    if (useTexture)
    {
        baseColor = texture(
            diffuseTexture, TexCoord
        );
    }

    FragColor = vec4(
        baseColor.rgb * tint,
        baseColor.a
    );
}