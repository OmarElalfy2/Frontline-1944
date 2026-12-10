#version 330 core

out vec2 screenPosition;

void main()
{
    // A triangle covering the entire screen
    vec2 vertices[3] = vec2[3](
        vec2(-1.0, -1.0),
        vec2( 3.0, -1.0),
        vec2(-1.0,  3.0)
    );

    screenPosition = vertices[gl_VertexID];

    gl_Position = vec4(
        screenPosition, 1.0, 1.0
    );
}