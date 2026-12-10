#version 330 core

// HDR sky. Writes LINEAR HDR colour into the scene framebuffer;
// tone mapping and gamma happen once, in composite.frag.

in vec2 screenPosition;
out vec4 FragColor;

uniform sampler2D skyTexture;
uniform mat4 inverseProjection;
uniform mat3 inverseViewRotation;
uniform float skyIntensity;
uniform vec3 sunDirection;
uniform vec3 sunColor;
uniform float sunStrength;

const float PI = 3.14159265359;

void main()
{
    // Reconstruct the camera ray for this pixel.
    vec4 ray = inverseProjection * vec4(screenPosition, 1.0, 1.0);
    vec3 direction = normalize(inverseViewRotation * ray.xyz);

    // Below the horizon the panorama is empty: reuse a mirrored, hazy
    // horizon instead so distant gaps never show a black band.
    vec3 lookup = direction;
    lookup.y = abs(lookup.y) * (direction.y < 0.0 ? 0.15 : 1.0);

    vec2 uv = vec2(atan(lookup.z, lookup.x) / (2.0 * PI) + 0.5,
                   asin(clamp(lookup.y, -1.0, 1.0)) / PI + 0.5);

    vec3 color = textureLod(skyTexture, uv, 0.0).rgb * skyIntensity;

    // A soft glow around the sun direction (the HDR's own sun is kept).
    float sunAmount = max(dot(direction, normalize(sunDirection)), 0.0);
    color += sunColor * sunStrength * (0.35 * pow(sunAmount, 32.0) + 0.06 * pow(sunAmount, 4.0));

    FragColor = vec4(color, 1.0);
}
