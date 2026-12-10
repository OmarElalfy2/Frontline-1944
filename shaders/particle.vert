#version 330 core
layout(location = 0) in vec3 aPosition;   // corner already expanded on the CPU
layout(location = 1) in vec2 aCorner;     // -1..1 inside the quad
layout(location = 2) in vec4 aColor;      // rgb + opacity
layout(location = 3) in vec3 aParams;     // kind, seed, normalised age

uniform mat4 view;
uniform mat4 projection;

out vec2 corner;
out vec4 color;
flat out int kind;
out float seed;
out float age;
out float viewDepth;

void main()
{
    vec4 viewPosition = view * vec4(aPosition, 1.0);
    corner = aCorner;
    color = aColor;
    kind = int(aParams.x + 0.5);
    seed = aParams.y;
    age = aParams.z;
    viewDepth = -viewPosition.z;
    gl_Position = projection * viewPosition;
}
