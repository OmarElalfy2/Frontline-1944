#version 330 core

in vec2 TexCoord;
in vec3 WorldPosition;

out vec4 FragColor;

// Material textures
uniform sampler2D diffuseTexture;
uniform sampler2D normalTexture;
uniform sampler2D roughnessTexture;

uniform bool useTexture;
uniform bool hasMaterialMaps;

uniform vec3 tint;

// Lighting properties
uniform vec3 sunDirection;
uniform vec3 sunColor;
uniform vec3 cameraPosition;

uniform float ambientStrength;
uniform float sunStrength;
uniform float normalStrength;

// Calculate surface normal
vec3 calculateNormal()
{
    vec3 dpdx = dFdx(WorldPosition);
    vec3 dpdy = dFdy(WorldPosition);

    vec3 N = normalize(cross(dpdx, dpdy));

    if (!hasMaterialMaps)
        return N;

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

    // Orthogonalize tangent
    T = normalize(T - N * dot(N, T));

    float handedness =
        dot(cross(N, T), B) < 0.0
        ? -1.0 : 1.0;

    B = normalize(cross(N, T)) * handedness;

    mat3 TBN = mat3(T, B, N);

    // Convert normal map RGB from [0,1] to [-1,1]
    vec3 mappedNormal =
        texture(normalTexture, TexCoord).rgb;

    mappedNormal = mappedNormal * 2.0 - 1.0;

    mappedNormal.xy *= normalStrength;

    return normalize(TBN * mappedNormal);
}

void main()
{
    // =========================================
    // MATERIAL COLOR
    // =========================================

    vec3 baseColor = vec3(1.0);

    if (useTexture)
    {
        baseColor =
            texture(diffuseTexture, TexCoord).rgb;
    }

    // Convert sRGB-like colors to linear space
    baseColor = pow(
        baseColor * tint,
        vec3(2.2)
    );

    // =========================================
    // NORMAL AND LIGHT DIRECTIONS
    // =========================================

    vec3 N = calculateNormal();

    vec3 L = normalize(sunDirection);

    vec3 V = normalize(
        cameraPosition - WorldPosition
    );

    vec3 H = normalize(L + V);

    // =========================================
    // AMBIENT LIGHT
    // =========================================

    vec3 ambientColor =
        vec3(0.78, 0.87, 1.0);

    vec3 ambient =
        ambientColor * ambientStrength;

    // =========================================
    // DIFFUSE SUNLIGHT
    // =========================================

    float diffuseFactor =
        max(dot(N, L), 0.0);

    vec3 diffuse =
        sunColor *
        diffuseFactor *
        sunStrength;

    // =========================================
    // ROUGHNESS
    // =========================================

    float roughness = 0.8;

    if (hasMaterialMaps)
    {
        roughness = texture(
            roughnessTexture,
            TexCoord
        ).r;
    }

    roughness = clamp(
        roughness, 0.05, 1.0
    );

    // =========================================
    // SPECULAR HIGHLIGHTS
    // =========================================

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

    // =========================================
    // FINAL COLOR
    // =========================================

    vec3 color =
        baseColor * (ambient + diffuse)
        + specular;

    // Gamma correction
    color = pow(
        max(color, vec3(0.0)),
        vec3(1.0 / 2.2)
    );

    FragColor = vec4(color, 1.0);
}