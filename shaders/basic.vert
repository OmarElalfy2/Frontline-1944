#version 330 core

// Vertex attributes supplied by the Vertex Array Object (VAO).
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;

// Model, View, and Projection matrices transform vertices from local space
// -> world space -> camera (view) space -> 2D clip space.
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

out vec3 vColor;

void main()
{
    gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);
    vColor = aColor;
}
