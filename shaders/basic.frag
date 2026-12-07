#version 330 core

in vec3 vColor;
out vec4 FragColor;

void main()
{
    // The GPU interpolates vColor across each triangle. Both triangles of a
    // cube face have the same color at every vertex, giving the face a flat finish.
    FragColor = vec4(vColor, 1.0);
}
