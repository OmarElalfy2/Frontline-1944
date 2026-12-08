#version 330 core

in vec2 TexCoord;
in vec3 WorldPosition;
in vec4 LightSpacePosition;

out vec4 FragColor;

// Material textures
uniform sampler2D diffuseTexture;
uniform sampler2D normalTexture;
uniform sampler2D roughnessTexture;

// Shadow texture
uniform sampler2D shadowMap;

uniform bool useTexture;
uniform bool hasMaterialMaps;
uniform bool shadowsEnabled;

uniform vec3 tint;

// Lighting
uniform vec3 sunDirection;
uniform vec3 sunColor;
uniform vec3 cameraPosition;

uniform float ambientStrength;
uniform float sunStrength;
uniform float normalStrength;

// =============================================
// NORMAL MAPPING
// =============================================

vec3 calculateNormal(vec3 N)
{
    if (!hasMaterialMaps || normalStrength <= 0.0)
        return N;

    vec3 dpdx = dFdx(WorldPosition);
    vec3 dpdy = dFdy(WorldPosition);

    vec2 duvdx = dFdx(TexCoord);
    vec2 duvdy = dFdy(TexCoord);

    float determinant =
        duvdx.x * duvdy.y -
        duvdx.y * duvdy.x;

    if (abs(determinant) < 0.0000001)
        return N;

    vec3 T =
        (dpdx * duvdy.y -
         dpdy * duvdx.y) / determinant;

    vec3 B =
        (dpdy * duvdx.x -
         dpdx * duvdy.x) / determinant;

    T = normalize(T - N * dot(N, T));

    float handedness =
        dot(cross(N, T), B) < 0.0
        ? -1.0 : 1.0;

    B = normalize(cross(N, T)) * handedness;

    mat3 TBN = mat3(T, B, N);

    vec3 mappedNormal =
        texture(normalTexture, TexCoord).rgb;

    mappedNormal = mappedNormal * 2.0 - 1.0;

    mappedNormal.xy *= normalStrength;

    return normalize(TBN * mappedNormal);
}

// =============================================
// SHADOW CALCULATION
// =============================================

float calculateShadow(vec3 N, vec3 L)
{
    if (!shadowsEnabled)
        return 0.0;

    // Perspective division
    vec3 coords =
        LightSpacePosition.xyz /
        LightSpacePosition.w;

    // Transform from [-1, 1] to [0, 1]
    coords = coords * 0.5 + 0.5;

    // Ignore fragments outside shadow map
    if (coords.z > 1.0 || coords.z < 0.0 ||
        coords.x > 1.0 || coords.x < 0.0 ||
        coords.y > 1.0 || coords.y < 0.0)
    {
        return 0.0;
    }

    float currentDepth = coords.z;

    // Reduce shadow acne
    float bias = max(
        0.0008 * (1.0 - max(dot(N, L), 0.0)),
        0.0002
    );

    // Percentage Closer Filtering
    float shadow = 0.0;

    vec2 texelSize =
        1.0 / vec2(textureSize(shadowMap, 0));

    // Sample a 3x3 neighborhood
    for (int x = -1; x <= 1; x++)
    {
        for (int y = -1; y <= 1; y++)
        {
            float closestDepth = texture(
                shadowMap,
                coords.xy +
                vec2(x, y) * texelSize
            ).r;

            shadow +=
                currentDepth - bias > closestDepth
                ? 1.0 : 0.0;
        }
    }

    return shadow / 9.0;
}

// =============================================
// MAIN FRAGMENT SHADER
// =============================================

void main()
{
    // Material color
    vec4 diffuseSample = vec4(1.0);
    vec3 baseColor = vec3(1.0);

    if (useTexture)
    {
        diffuseSample =
            texture(diffuseTexture, TexCoord);

        // Alpha-cutout materials such as leaves
        if (diffuseSample.a < 0.35)
            discard;

        baseColor = diffuseSample.rgb;
    }

    // Convert to linear color space
    baseColor = pow(
        baseColor * tint,
        vec3(2.2)
    );

    // Geometric surface normal
    vec3 geometricNormal = normalize(
        cross(
            dFdx(WorldPosition),
            dFdy(WorldPosition)
        )
    );

    // Normal-mapped surface normal
    vec3 N = calculateNormal(geometricNormal);

    vec3 L = normalize(sunDirection);

    vec3 V = normalize(
        cameraPosition - WorldPosition
    );

    vec3 H = normalize(L + V);

    // Ambient light
    // Hemisphere lighting: cooler sky above,
    // warmer reflected ground light below.
    vec3 skyAmbient = vec3(0.86, 0.94, 1.0);
    vec3 groundAmbient = vec3(0.66, 0.58, 0.46);

    float hemisphere = clamp(
        geometricNormal.y * 0.5 + 0.5,
        0.0, 1.0
    );

    vec3 ambientColor = mix(
        groundAmbient,
        skyAmbient,
        hemisphere
    );

    vec3 ambient =
        ambientColor * ambientStrength;

    // Diffuse sunlight
    float diffuseFactor =
        max(dot(N, L), 0.0);

    vec3 diffuse =
        sunColor *
        diffuseFactor *
        sunStrength;

    // Roughness
    float roughness = 0.8;

    if (hasMaterialMaps)
    {
        roughness = texture(
            roughnessTexture, TexCoord
        ).r;
    }

    roughness = clamp(
        roughness, 0.05, 1.0
    );

    // Specular highlights
    float shininess =
        mix(96.0, 8.0, roughness);

    float specularFactor = pow(
        max(dot(N, H), 0.0),
        shininess
    );

    float specularStrength =
        mix(0.18, 0.015, roughness);

    vec3 specular =
        sunColor *
        specularFactor *
        specularStrength *
        diffuseFactor *
        sunStrength;

    // Use the geometric normal for shadow bias
    float shadow = calculateShadow(
        geometricNormal, L
    );

    // Ambient lighting remains inside shadows.
    // Direct sunlight is blocked.
    vec3 color =
        baseColor *
        (ambient + (1.0 - shadow) * diffuse)
        + (1.0 - shadow) * specular;

    // Gamma correction
    color = pow(
        max(color, vec3(0.0)),
        vec3(1.0 / 2.2)
    );

    FragColor = vec4(color, 1.0);
}