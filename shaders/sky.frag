#version 330 core

in vec2 screenPosition;

out vec4 FragColor;

uniform sampler2D skyTexture;

uniform mat4 inverseProjection;
uniform mat3 inverseViewRotation;

uniform float exposure;

const float PI = 3.14159265359;


vec3 gradeAtmosphere(vec3 color)
{
    // Slightly desaturated wartime palette.
    float luminance = dot(
        color,
        vec3(0.2126, 0.7152, 0.0722)
    );

    color = mix(
        color,
        vec3(luminance),
        0.12
    );

    // Subtle warm highlights.
    color *= vec3(
        1.025,
        1.0,
        0.97
    );

    // Gentle contrast adjustment.
    color =
        (color - 0.5) * 1.04 + 0.5;

    return clamp(color, 0.0, 1.0);
}

void main()
{
    // Reconstruct the camera viewing direction
    vec4 ray = inverseProjection *
        vec4(screenPosition, 1.0, 1.0);

    vec3 direction = normalize(
        inverseViewRotation * ray.xyz
    );

    // Convert 3D direction into panorama UV coordinates
    vec2 uv;

    uv.x = atan(direction.z, direction.x)
           / (2.0 * PI) + 0.5;

    uv.y = asin(clamp(direction.y, -1.0, 1.0))
           / PI + 0.5;

    // Sample the HDR panorama
    vec3 color = texture(skyTexture, uv).rgb;

    // Exposure tone mapping
    color = vec3(1.0) - exp(-color * exposure);

    // Gamma correction
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(gradeAtmosphere(color), 1.0);
}