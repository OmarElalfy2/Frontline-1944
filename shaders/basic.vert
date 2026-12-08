#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec2 aTexCoord;

out vec2 TexCoord;
out vec3 WorldPosition;
out vec4 LightSpacePosition;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 lightSpaceMatrix;

void main()
{
    vec4 worldPosition =
        model * vec4(aPosition, 1.0);

    WorldPosition = worldPosition.xyz;

    TexCoord = aTexCoord;

    LightSpacePosition =
        lightSpaceMatrix * worldPosition;

    gl_Position =
        projection * view * worldPosition;
}