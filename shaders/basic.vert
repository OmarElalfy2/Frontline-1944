#version 330 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in vec3 aNormal;

out vec2 TexCoord;
out vec3 WorldPosition;
out vec3 VertexNormal;
out vec4 LightSpacePosition;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 lightSpaceMatrix;

void main()
{
    vec4 world = model * vec4(aPosition, 1.0);

    WorldPosition = world.xyz;
    TexCoord = aTexCoord;

    VertexNormal =
        mat3(transpose(inverse(model))) * aNormal;

    LightSpacePosition =
        lightSpaceMatrix * world;

    gl_Position =
        projection * view * world;
}
