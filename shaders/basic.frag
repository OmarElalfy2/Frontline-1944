#version 330 core

// TASK_25_PBR

in vec2 TexCoord;
in vec3 WorldPosition;
in vec3 VertexNormal;
in vec4 LightSpacePosition;

out vec4 FragColor;

uniform sampler2D diffuseTexture;
uniform sampler2D normalTexture;
uniform sampler2D roughnessTexture;
uniform sampler2D shadowMap;

uniform bool useTexture;
uniform bool hasMaterialMaps;
uniform bool shadowsEnabled;
uniform bool useVertexNormals;

uniform vec3 tint;
uniform vec3 sunDirection;
uniform vec3 sunColor;
uniform vec3 cameraPosition;

uniform float ambientStrength;
uniform float sunStrength;
uniform float normalStrength;

const float PI = 3.14159265359;

// =========================================
// NORMAL MAPPING
// =========================================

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

    T = T - N * dot(N, T);

    if (length(T) < 0.00001)
        return N;

    T = normalize(T);

    float handedness =
        dot(cross(N, T), B) < 0.0
        ? -1.0 : 1.0;

    B = normalize(cross(N, T)) * handedness;

    vec3 mapped =
        texture(normalTexture, TexCoord).xyz
        * 2.0 - 1.0;

    mapped.xy *= normalStrength;

    return normalize(
        mat3(T, B, N) * mapped
    );
}

// =========================================
// SHADOW MAPPING
// =========================================

float calculateShadow(vec3 N, vec3 L)
{
    if (!shadowsEnabled)
        return 0.0;

    vec3 coords =
        LightSpacePosition.xyz /
        LightSpacePosition.w;

    coords = coords * 0.5 + 0.5;

    if (coords.x < 0.0 || coords.x > 1.0 ||
        coords.y < 0.0 || coords.y > 1.0 ||
        coords.z < 0.0 || coords.z > 1.0)
        return 0.0;

    float bias = max(
        0.0008 * (1.0 - max(dot(N,L),0.0)),
        0.0002
    );

    vec2 texel =
        1.0 / vec2(textureSize(shadowMap,0));

    float shadow = 0.0;

    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float closest = texture(
                shadowMap,
                coords.xy + vec2(x,y) * texel
            ).r;

            shadow +=
                coords.z - bias > closest
                ? 1.0 : 0.0;
        }
    }

    return shadow / 9.0;
}

// =========================================
// GGX MICROFACET DISTRIBUTION
// =========================================

float distributionGGX(
    vec3 N,
    vec3 H,
    float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;

    float NdotH = max(dot(N,H),0.0);
    float NdotH2 = NdotH * NdotH;

    float denominator =
        NdotH2 * (a2 - 1.0) + 1.0;

    return a2 /
        max(PI * denominator * denominator,0.00001);
}

// =========================================
// GEOMETRY AND FRESNEL
// =========================================

float geometrySchlickGGX(
    float NdotV,
    float roughness)
{
    float r = roughness + 1.0;
    float k = r * r / 8.0;

    return NdotV /
        max(NdotV * (1.0-k) + k,0.00001);
}

float geometrySmith(
    vec3 N,
    vec3 V,
    vec3 L,
    float roughness)
{
    return
        geometrySchlickGGX(
            max(dot(N,V),0.0),roughness
        ) *
        geometrySchlickGGX(
            max(dot(N,L),0.0),roughness
        );
}

vec3 fresnelSchlick(
    float cosTheta,
    vec3 F0)
{
    return F0 + (1.0-F0) *
        pow(clamp(1.0-cosTheta,0.0,1.0),5.0);
}

// =========================================
// SOFT HIGHLIGHT COMPRESSION
// =========================================

vec3 compressHighlights(vec3 color)
{
    vec3 excess = max(color-0.8,0.0);

    return min(color,0.8) +
        0.2 * (1.0-exp(-excess/0.2));
}

// =========================================
// MAIN LIGHTING
// =========================================


// TASK_26_ATMOSPHERE

uniform sampler2D fogSkyTexture;

const float FOG_START = 20.0;
const float FOG_DENSITY = 0.022;

// Read the existing HDR sky near the horizon.
vec3 getFogColor(vec3 direction)
{
    vec3 ray = normalize(
        vec3(direction.x, 0.025, direction.z)
    );

    vec2 uv = vec2(
        atan(ray.z, ray.x) /
            (2.0 * PI) + 0.5,

        asin(clamp(ray.y, -1.0, 1.0)) /
            PI + 0.5
    );

    vec3 skyHDR = textureLod(
        fogSkyTexture,
        uv,
        0.0
    ).rgb;

    // Match the current sky exposure.
    vec3 skyColor =
        vec3(1.0) - exp(-skyHDR);

    return skyColor;
}

// Exponential squared distance fog.
vec3 applyAtmosphericFog(
    vec3 color,
    vec3 worldPosition)
{
    vec3 direction =
        worldPosition - cameraPosition;

    float distanceToCamera =
        length(direction);

    float fogDistance = max(
        distanceToCamera - FOG_START,
        0.0
    );

    float amount =
        fogDistance * FOG_DENSITY;

    float fogFactor =
        1.0 - exp(-amount * amount);

    return mix(
        color,
        getFogColor(direction),
        fogFactor
    );
}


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


// TASK_27_WATER

uniform bool waterSurface;
uniform float waterTime;

// Sample the existing HDR sky in a
// reflected viewing direction.
vec3 waterReflection(vec3 direction)
{
    vec2 uv = vec2(
        atan(direction.z, direction.x) /
            (2.0 * PI) + 0.5,

        asin(clamp(direction.y, -1.0, 1.0)) /
            PI + 0.5
    );

    vec3 hdr = textureLod(
        fogSkyTexture, uv, 0.0
    ).rgb;

    return vec3(1.0) - exp(-hdr);
}

vec3 renderWater()
{
    vec2 p = WorldPosition.xz;

    float t = waterTime;

    // Intersecting waves.
    float wave1 =
        p.x * 7.0 + p.y * 3.0 + t * 1.8;

    float wave2 =
        p.x * -4.0 + p.y * 9.0 - t * 2.2;

    float wave3 =
        p.x * 12.0 - p.y * 5.0 + t * 2.8;

    // Circular ripples from the fountain center.
    float radius = length(p);

    float ripple =
        radius * 12.0 - t * 3.4;

    vec2 radial = p / max(radius, 0.001);

    vec2 slope =
        0.045 * cos(wave1) * vec2(0.9, 0.4) +
        0.035 * cos(wave2) * vec2(-0.4, 0.9) +
        0.018 * cos(wave3) * vec2(0.9, -0.4) +
        0.04 * cos(ripple) * radial;

    // Animated surface normal.
    vec3 N = normalize(
        vec3(-slope.x, 1.0, -slope.y)
    );

    vec3 V = normalize(
        cameraPosition - WorldPosition
    );

    vec3 R = reflect(-V, N);

    R.y = max(R.y, 0.015);

    vec3 reflectedSky =
        waterReflection(normalize(R));

    // Fresnel effect:
    // stronger reflection at shallow angles.
    float facing =
        clamp(dot(N, V), 0.0, 1.0);

    float fresnel =
        0.02 + 0.98 *
        pow(1.0 - facing, 5.0);

    // Deep blue-green water.
    vec3 deepColor =
        vec3(0.025, 0.13, 0.12);

    float waveBrightness =
        0.94 + 0.06 * sin(ripple);

    vec3 color = mix(
        deepColor * waveBrightness,
        reflectedSky,
        fresnel
    );

    // Small sunlight reflections.
    vec3 L = normalize(sunDirection);
    vec3 H = normalize(L + V);

    float highlight =
        pow(max(dot(N, H), 0.0), 160.0);

    float shadow = calculateShadow(
        vec3(0.0, 1.0, 0.0), L
    );

    color +=
        highlight * sunColor *
        0.45 * (1.0 - shadow);

    color = compressHighlights(
        max(color, vec3(0.0))
    );

    color = applyAtmosphericFog(
        color, WorldPosition
    );

    color = pow(
        color, vec3(1.0 / 2.2)
    );

    return gradeAtmosphere(color);
}

void main()
{
    if (waterSurface)
    {
        FragColor = vec4(renderWater(), 1.0);
        return;
    }

    vec4 sampleColor = vec4(1.0);

    if (useTexture)
        sampleColor =
            texture(diffuseTexture,TexCoord);

    vec3 baseColor = pow(
        max(sampleColor.rgb * tint,vec3(0.0)),
        vec3(2.2)
    );

    vec3 faceNormal = normalize(
        cross(
            dFdx(WorldPosition),
            dFdy(WorldPosition)
        )
    );

    vec3 geometricNormal = faceNormal;

    if (useVertexNormals &&
        length(VertexNormal) > 0.001)
    {
        geometricNormal = normalize(VertexNormal);

        if (dot(geometricNormal,faceNormal)<0.0)
            geometricNormal = -geometricNormal;
    }

    vec3 N = calculateNormal(geometricNormal);

    float roughness = 0.8;

    if (hasMaterialMaps)
        roughness =
            texture(roughnessTexture,TexCoord).r;

    // Reduce excessive gloss on stone,
    // foliage and aged wooden surfaces.
    roughness = clamp(roughness,0.38,1.0);

    // Preserve foliage transparency.
    if (sampleColor.a < 0.35)
        discard;

    vec3 V = normalize(
        cameraPosition - WorldPosition
    );

    vec3 L = normalize(sunDirection);
    vec3 H = normalize(V + L);

    float NdotL = max(dot(N,L),0.0);
    float NdotV = max(dot(N,V),0.0);

    // Most village materials are dielectrics.
    vec3 F0 = vec3(0.04);

    float D = distributionGGX(N,H,roughness);

    float G = geometrySmith(
        N,V,L,roughness
    );

    vec3 F = fresnelSchlick(
        max(dot(H,V),0.0),F0
    );

    vec3 specular =
        D * G * F /
        max(4.0*NdotV*NdotL,0.001);

    vec3 diffuse =
        (1.0-F) * baseColor / PI;

    // Preserve compatibility with existing
    // sunlight intensity settings.
    vec3 radiance =
        sunColor * sunStrength * PI;

    float shadow = calculateShadow(
        faceNormal,L
    );

    vec3 direct =
        (diffuse + specular) *
        radiance * NdotL *
        (1.0-shadow);

    // Sky and ground ambient illumination.
    vec3 skyAmbient =
        vec3(0.86,0.94,1.0);

    vec3 groundAmbient =
        vec3(0.66,0.58,0.46);

    float hemisphere = clamp(
        geometricNormal.y*0.5+0.5,
        0.0,1.0
    );

    vec3 ambient =
        mix(groundAmbient,skyAmbient,hemisphere)
        * ambientStrength *
        baseColor;

    vec3 color = ambient + direct;

    color = compressHighlights(
        max(color,vec3(0.0))
    );

    // Convert back to display color space.
    color = applyAtmosphericFog(
        color,
        WorldPosition
    );

    color = pow(color,vec3(1.0/2.2));

    FragColor = vec4(gradeAtmosphere(color), 1.0);
}
