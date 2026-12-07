#version 330 core

in vec3 vColor;
out vec4 FragColor;

void main()
{
    // Output the interpolated vertex color with full opacity.
    FragColor = vec4(vColor, 1.0);
}
