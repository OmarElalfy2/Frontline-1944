#version 330 core

// =====================================================================
// FRONTLINE 1944 - HD REMASTER WORLD SHADER
//
// Physically based lighting for every static surface in the village.
// IMPORTANT: this shader writes LINEAR HDR colour (values may exceed 1.0)
// into a floating-point framebuffer. Tone mapping, gamma correction,
// bloom and ambient occlusion happen later in shaders/composite.frag.
//
// Texture units used here:
//   0 albedo   1 normal   2 roughness (or packed AO/Roughness/Metal)
//   3 shadow map (sampler2DShadow)   4 HDR sky (equirectangular)
//   5-13 extra terrain layers (dirt, grass, gravel)
// =====================================================================

in vec2 TexCoord;
in vec3 WorldPosition;
in vec3 VertexNormal;
in vec4 LightSpacePosition;

out vec4 FragColor;

uniform sampler2D diffuseTexture;
uniform sampler2D normalTexture;
uniform sampler2D roughnessTexture;
uniform sampler2DShadow shadowMap;   // hardware depth comparison
uniform sampler2D fogSkyTexture;      // the HDR panorama

// Terrain layers (layer 0 = cobblestone uses units 0-2).
uniform sampler2D dirtAlbedo, dirtNormal, dirtARM;
uniform sampler2D grassAlbedo, grassNormal, grassARM;
uniform sampler2D gravelAlbedo, gravelNormal, gravelARM;

uniform bool useTexture;
uniform bool hasMaterialMaps;
uniform bool packedARM;        // roughness map is a Poly Haven ARM map
uniform bool shadowsEnabled;
uniform bool useVertexNormals;
uniform bool whiteKeyCutout;  // foliage decal painted on white
uniform int surfaceType;       // 0 = regular surface, 1 = terrain

uniform vec3 tint;
uniform vec3 sunDirection;
uniform vec3 sunColor;
uniform vec3 cameraPosition;
uniform mat4 lightSpaceMatrix;

uniform float ambientStrength;
uniform float sunStrength;
uniform float normalStrength;
uniform float skyIntensity;    // scales the HDR panorama used for ambient light
uniform float worldScale;      // WORLD_SCALE, used to read the village layout
uniform int shadowTaps;        // 4 (LOW), 12 (HIGH) or 24 (ULTRA)
uniform float shadowSoftness;  // filter radius in shadow-map texels
uniform bool detailTerrain;    // anti-tiling second texture sample

// Small dynamic point lights: muzzle flashes and fires.
uniform int pointLightCount;
uniform vec3 pointLightPosition[4];
uniform vec3 pointLightColor[4];

const float PI = 3.14159265359;

// =====================================================================
// DETERMINISTIC NOISE (identical on every computer -> same look in LAN)
// =====================================================================

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);

    return mix(
        mix(hash(i), hash(i + vec2(1, 0)), u.x),
        mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x),
        u.y);
}

float fbm(vec2 p)
{
    float sum = 0.0;
    float amplitude = 0.5;
    for (int i = 0; i < 4; ++i)
    {
        sum += amplitude * valueNoise(p);
        p = p * 2.03 + 17.1;
        amplitude *= 0.5;
    }
    return sum;
}

// =====================================================================
// HDR SKY LOOKUP (equirectangular panorama)
// =====================================================================

vec2 panoramaUV(vec3 direction)
{
    return vec2(
        atan(direction.z, direction.x) / (2.0 * PI) + 0.5,
        asin(clamp(direction.y, -1.0, 1.0)) / PI + 0.5);
}

// Blurry mip levels of the sky act as pre-filtered environment light.
vec3 sampleSky(vec3 direction, float blurLevel)
{
    direction.y = max(direction.y, 0.02);   // the panorama has no ground
    return textureLod(fogSkyTexture, panoramaUV(normalize(direction)), blurLevel).rgb
           * skyIntensity;
}

// =====================================================================
// NORMAL MAPPING
// The tangent frame is built per pixel from screen-space derivatives,
// so imported models do not need stored tangents.
// =====================================================================

vec3 perturbNormal(vec3 N, vec3 mapped)
{
    vec3 dpdx = dFdx(WorldPosition);
    vec3 dpdy = dFdy(WorldPosition);
    vec2 duvdx = dFdx(TexCoord);
    vec2 duvdy = dFdy(TexCoord);

    float determinant = duvdx.x * duvdy.y - duvdx.y * duvdy.x;
    if (abs(determinant) < 0.0000001)
        return N;

    vec3 T = (dpdx * duvdy.y - dpdy * duvdx.y) / determinant;
    vec3 B = (dpdy * duvdx.x - dpdx * duvdy.x) / determinant;

    T = T - N * dot(N, T);
    if (length(T) < 0.00001)
        return N;
    T = normalize(T);

    float handedness = dot(cross(N, T), B) < 0.0 ? -1.0 : 1.0;
    B = normalize(cross(N, T)) * handedness;

    mapped.xy *= normalStrength;
    return normalize(mat3(T, B, N) * mapped);
}

// =====================================================================
// SOFT SHADOWS
// A rotated Poisson disk of hardware-filtered (2x2 bilinear) lookups.
// The rotation changes per pixel, turning banding into fine noise.
// =====================================================================

const vec2 POISSON[24] = vec2[](
    vec2(-0.613, 0.617), vec2(0.170, -0.040), vec2(-0.299, -0.792), vec2(0.645, 0.493),
    vec2(-0.651, -0.172), vec2(0.421, -0.660), vec2(-0.081, 0.936), vec2(0.952, -0.152),
    vec2(-0.958, 0.229), vec2(0.271, 0.464), vec2(-0.361, 0.180), vec2(0.636, -0.981),
    vec2(-0.889, -0.615), vec2(0.075, -0.478), vec2(0.854, 0.876), vec2(-0.217, 0.538),
    vec2(0.463, 0.078), vec2(-0.517, -0.439), vec2(0.115, 0.664), vec2(-0.052, -0.977),
    vec2(0.788, -0.522), vec2(-0.764, 0.893), vec2(0.343, -0.322), vec2(-0.989, -0.170));

float calculateShadow(vec3 N, vec3 L)
{
    if (!shadowsEnabled)
        return 0.0;

    // Normal-offset: push the lookup point slightly off the surface.
    // This removes "shadow acne" without detaching shadows from objects.
    float slope = 1.0 - max(dot(N, L), 0.0);
    vec3 offsetPosition = WorldPosition + N * (0.02 + 0.06 * slope);
    vec4 lightSpace = lightSpaceMatrix * vec4(offsetPosition, 1.0);

    vec3 coords = lightSpace.xyz / lightSpace.w * 0.5 + 0.5;
    if (coords.x < 0.0 || coords.x > 1.0 ||
        coords.y < 0.0 || coords.y > 1.0 || coords.z > 1.0)
        return 0.0;

    float bias = 0.00025 + 0.0006 * slope;
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));

    float angle = 6.2831853 * fract(52.9829189 *
        fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    mat2 rotation = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));

    float lit = 0.0;
    for (int i = 0; i < shadowTaps; ++i)
    {
        vec2 offset = rotation * POISSON[i] * shadowSoftness * texel;
        lit += texture(shadowMap, vec3(coords.xy + offset, coords.z - bias));
    }
    return 1.0 - lit / float(shadowTaps);
}

// =====================================================================
// GGX / COOK-TORRANCE BRDF
// =====================================================================

float distributionGGX(float NdotH, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(PI * d * d, 0.00001);
}

float geometrySmith(float NdotV, float NdotL, float roughness)
{
    float r = roughness + 1.0;
    float k = r * r / 8.0;
    return (NdotV / max(NdotV * (1.0 - k) + k, 0.0001)) *
           (NdotL / max(NdotL * (1.0 - k) + k, 0.0001));
}

vec3 fresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Analytic approximation of the split-sum environment BRDF (Karis 2014).
vec3 environmentBRDF(vec3 F0, float roughness, float NdotV)
{
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
    vec4 r = roughness * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * NdotV)) * r.x + r.y;
    vec2 AB = vec2(-1.04, 1.04) * a004 + r.zw;
    return F0 * AB.x + AB.y;
}

// =====================================================================
// SURFACE DESCRIPTION
// =====================================================================

struct Surface
{
    vec3 albedo;     // linear base colour
    vec3 normal;     // world-space shading normal
    float roughness;
    float metallic;
    float occlusion; // baked/material ambient occlusion
};

vec3 toLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

// One terrain layer sampled with a second, rotated, larger copy to hide tiling.
void sampleLayer(sampler2D albedoMap, sampler2D normalMap, sampler2D armMap,
                 vec2 uv, float variation,
                 out vec3 albedo, out vec3 normal, out vec3 arm)
{
    albedo = texture(albedoMap, uv).rgb;
    normal = texture(normalMap, uv).xyz * 2.0 - 1.0;
    arm = texture(armMap, uv).rgb;

    if (detailTerrain)
    {
        vec2 uv2 = mat2(0.8, -0.6, 0.6, 0.8) * uv * 0.47 + vec2(0.31, 0.77);
        albedo = mix(albedo, texture(albedoMap, uv2).rgb, variation);
        normal = mix(normal, texture(normalMap, uv2).xyz * 2.0 - 1.0, variation);
        arm = mix(arm, texture(armMap, uv2).rgb, variation);
    }
}

// Signed distance to an axis-aligned rectangle (negative inside).
float boxDistance(vec2 p, vec2 center, vec2 halfSize)
{
    vec2 d = abs(p - center) - halfSize;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

Surface terrainSurface(vec3 geometricNormal)
{
    // Layout coordinates are the unscaled village plan (fountain at 0,0).
    vec2 plan = WorldPosition.xz / worldScale;
    vec2 uvBase = vec2(WorldPosition.x, -WorldPosition.z);

    float macro = fbm(plan * 0.09);
    float detail = fbm(plan * 0.55 + 3.7);
    float variation = smoothstep(0.35, 0.65, fbm(plan * 0.21 + 9.0));

    // ---- Where each material goes (deliberate street plan) ----------
    float street = min(boxDistance(plan, vec2(0.0, 0.0), vec2(7.6, 7.6)) - 1.2,  // square
                   min(boxDistance(plan, vec2(0.0, 2.0), vec2(4.1, 25.0)),      // main street
                   min(boxDistance(plan, vec2(0.0, -19.0), vec2(6.5, 4.5)),     // church plaza
                       boxDistance(plan, vec2(0.0, 0.0), vec2(16.0, 3.2)))));   // cross street
    street += (macro - 0.5) * 2.4 + (detail - 0.5) * 0.8;                       // irregular edges
    float cobbleMask = 1.0 - smoothstep(-0.6, 0.4, street);

    float edge = max(abs(plan.x), abs(plan.y));
    float grassMask = smoothstep(25.5, 30.0, edge + (macro - 0.5) * 6.0);
    grassMask = max(grassMask,
        smoothstep(0.58, 0.72, fbm(plan * 0.13 + 41.0)) * (1.0 - cobbleMask));

    // Rubble and brick debris spill around the ruined quarter (north-east)
    // and in random patches elsewhere.
    float ruinDistance = length(plan - vec2(17.0, -20.0));
    float gravelMask = (1.0 - smoothstep(4.0, 10.0, ruinDistance + (detail - 0.5) * 5.0));
    gravelMask = max(gravelMask,
        smoothstep(0.62, 0.76, fbm(plan * 0.31 + 77.0)) * (1.0 - grassMask));

    // ---- Sample the four materials ---------------------------------
    vec3 cA, cN, cR;  sampleLayer(diffuseTexture, normalTexture, roughnessTexture,
                                  uvBase / 2.6, variation, cA, cN, cR);
    vec3 dA, dN, dR;  sampleLayer(dirtAlbedo, dirtNormal, dirtARM,
                                  uvBase / 4.5, variation, dA, dN, dR);
    vec3 gA, gN, gR;  sampleLayer(grassAlbedo, grassNormal, grassARM,
                                  uvBase / 3.5, variation, gA, gN, gR);
    vec3 rA, rN, rR;  sampleLayer(gravelAlbedo, gravelNormal, gravelARM,
                                  uvBase / 2.2, variation, rA, rN, rR);

    // Height-aware blend: cobbles poke through the dirt at the edges and
    // dirt collects in the gaps between stones.
    float stoneHeight = dot(cA, vec3(0.333));
    float cobble = smoothstep(0.0, 0.35,
        cobbleMask + (stoneHeight - 0.45) * 0.9 - 0.25 * (1.0 - cobbleMask));
    cobble *= 1.0 - 0.55 * smoothstep(0.55, 0.85, detail) * cobbleMask;  // worn patches

    // Start with dirt, then layer gravel, grass and cobbles on top.
    vec3 albedo = dA;  vec3 n = dN;  vec3 arm = dR;

    float gravel = gravelMask * (1.0 - cobble);
    albedo = mix(albedo, rA, gravel); n = mix(n, rN, gravel); arm = mix(arm, rR, gravel);

    float grass = grassMask * (1.0 - cobble);
    albedo = mix(albedo, gA, grass);  n = mix(n, gN, grass);  arm = mix(arm, gR, grass);

    albedo = mix(albedo, cA, cobble); n = mix(n, cN, cobble); arm = mix(arm, cR, cobble);

    Surface s;
    s.albedo = toLinear(albedo);

    // Large-scale colour variation breaks up repetition.
    s.albedo *= mix(0.82, 1.12, macro);

    // Wet ground: darker, smoother, flatter puddles in the low spots.
    float wet = smoothstep(0.66, 0.74, fbm(plan * 0.11 + 5.0)) * (1.0 - grass);
    s.albedo *= mix(1.0, 0.55, wet);
    n = mix(n, vec3(0.0, 0.0, 1.0), wet * 0.85);

    // Soot and dirt darkening near the burning wrecks / ruins.
    float scorch = 1.0 - smoothstep(1.5, 6.5, ruinDistance + (detail - 0.5) * 3.0);
    s.albedo *= mix(1.0, 0.35, scorch);

    s.normal = perturbNormal(geometricNormal, normalize(n));
    s.roughness = mix(clamp(arm.g, 0.45, 1.0), 0.12, wet);
    s.metallic = 0.0;
    s.occlusion = mix(1.0, arm.r, 0.85);
    return s;
}

Surface regularSurface(vec3 geometricNormal, vec4 sampleColor)
{
    Surface s;
    s.albedo = toLinear(sampleColor.rgb * tint);
    s.metallic = 0.0;
    s.occlusion = 1.0;
    s.roughness = 0.8;

    if (hasMaterialMaps)
    {
        vec3 packedMap = texture(roughnessTexture, TexCoord).rgb;
        if (packedARM)
        {
            s.occlusion = packedMap.r;
            s.roughness = packedMap.g;
            s.metallic = packedMap.b;
        }
        else
        {
            s.roughness = packedMap.r;
        }
        s.normal = perturbNormal(geometricNormal,
                                 texture(normalTexture, TexCoord).xyz * 2.0 - 1.0);
    }
    else
    {
        s.normal = geometricNormal;
    }
    s.roughness = clamp(s.roughness, 0.3, 1.0);

    // Grime: walls collect dirt and soot near the ground (rain splash, mud).
    float grime = 1.0 - smoothstep(0.0, 1.4, WorldPosition.y);
    float streaks = fbm(vec2(WorldPosition.x + WorldPosition.z, WorldPosition.y * 0.3) * 1.7);
    grime *= 0.6 + 0.4 * streaks;
    grime *= 1.0 - abs(geometricNormal.y);           // vertical surfaces only
    s.albedo *= mix(vec3(1.0), vec3(0.55, 0.50, 0.44), grime);
    s.roughness = mix(s.roughness, 1.0, grime * 0.5);

    // Cheap contact occlusion where objects meet the ground.
    s.occlusion *= mix(0.55, 1.0, smoothstep(0.0, 0.6, WorldPosition.y));
    return s;
}

// =====================================================================
// ATMOSPHERE
// Exponential height fog: thicker near the ground and in the distance.
// Looking towards the sun adds forward-scattered light (Mie scattering).
// =====================================================================

vec3 applyAtmosphere(vec3 color, vec3 worldPosition)
{
    vec3 toPoint = worldPosition - cameraPosition;
    float distanceToPoint = length(toPoint);
    vec3 direction = toPoint / max(distanceToPoint, 0.001);

    float heightFalloff = exp(-max(worldPosition.y, 0.0) * 0.035);
    float density = 0.0105 * heightFalloff;
    float fogAmount = 1.0 - exp(-max(distanceToPoint - 12.0, 0.0) * density);

    vec3 fogColor = sampleSky(vec3(direction.x, 0.05, direction.z), 5.0) * 0.9;
    float sunAmount = max(dot(direction, normalize(sunDirection)), 0.0);
    fogColor += sunColor * sunStrength * 0.6 * pow(sunAmount, 8.0);

    return mix(color, fogColor, clamp(fogAmount, 0.0, 0.92));
}

// =====================================================================
// WATER (fountain basin)
// =====================================================================

uniform bool waterSurface;
uniform float waterTime;

vec3 renderWater()
{
    vec2 p = WorldPosition.xz;
    float t = waterTime;

    float wave1 = p.x * 7.0 + p.y * 3.0 + t * 1.8;
    float wave2 = p.x * -4.0 + p.y * 9.0 - t * 2.2;
    float wave3 = p.x * 12.0 - p.y * 5.0 + t * 2.8;
    float radius = length(p);
    float ripple = radius * 12.0 - t * 3.4;
    vec2 radial = p / max(radius, 0.001);

    vec2 slope = 0.045 * cos(wave1) * vec2(0.9, 0.4) +
                 0.035 * cos(wave2) * vec2(-0.4, 0.9) +
                 0.018 * cos(wave3) * vec2(0.9, -0.4) +
                 0.04 * cos(ripple) * radial;

    vec3 N = normalize(vec3(-slope.x, 1.0, -slope.y));
    vec3 V = normalize(cameraPosition - WorldPosition);
    vec3 R = reflect(-V, N);

    float facing = clamp(dot(N, V), 0.0, 1.0);
    float fresnel = 0.02 + 0.98 * pow(1.0 - facing, 5.0);

    vec3 deepColor = vec3(0.010, 0.035, 0.030) * skyIntensity;
    vec3 color = mix(deepColor, sampleSky(R, 1.0), fresnel);

    vec3 L = normalize(sunDirection);
    float highlight = pow(max(dot(N, normalize(L + V)), 0.0), 220.0);
    float shadow = calculateShadow(vec3(0.0, 1.0, 0.0), L);
    color += highlight * sunColor * sunStrength * 6.0 * (1.0 - shadow);

    return applyAtmosphere(color, WorldPosition);
}

// =====================================================================
// MAIN
// =====================================================================

void main()
{
    if (waterSurface)
    {
        FragColor = vec4(renderWater(), 1.0);
        return;
    }

    vec4 sampleColor = vec4(1.0);
    if (useTexture)
        sampleColor = texture(diffuseTexture, TexCoord);

    // Alpha-tested foliage.
    if (surfaceType == 0 && sampleColor.a < 0.35)
        discard;
    if (whiteKeyCutout && min(sampleColor.r, min(sampleColor.g, sampleColor.b)) > 0.78)
        discard;

    vec3 faceNormal = normalize(cross(dFdx(WorldPosition), dFdy(WorldPosition)));
    vec3 geometricNormal = faceNormal;
    if (useVertexNormals && length(VertexNormal) > 0.001)
    {
        geometricNormal = normalize(VertexNormal);
        if (dot(geometricNormal, faceNormal) < 0.0)
            geometricNormal = -geometricNormal;
    }

    Surface s = surfaceType == 1 ? terrainSurface(geometricNormal)
                                 : regularSurface(geometricNormal, sampleColor);

    vec3 N = s.normal;
    vec3 V = normalize(cameraPosition - WorldPosition);
    vec3 L = normalize(sunDirection);
    vec3 H = normalize(V + L);

    float NdotL = max(dot(N, L), 0.0);
    float NdotV = max(dot(N, V), 0.0001);
    float NdotH = max(dot(N, H), 0.0);

    vec3 F0 = mix(vec3(0.04), s.albedo, s.metallic);

    // ---- Direct sunlight (Cook-Torrance) ----------------------------
    float D = distributionGGX(NdotH, s.roughness);
    float G = geometrySmith(NdotV, NdotL, s.roughness);
    vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 specular = D * G * F / max(4.0 * NdotV * NdotL, 0.001);
    vec3 kD = (1.0 - F) * (1.0 - s.metallic);
    vec3 diffuse = kD * s.albedo / PI;

    float shadow = calculateShadow(geometricNormal, L);
    vec3 radiance = sunColor * sunStrength * PI;
    vec3 direct = (diffuse + specular) * radiance * NdotL * (1.0 - shadow);

    // ---- Image-based ambient light from the HDR sky -----------------
    // Diffuse: very blurry sky in the normal direction, plus warm light
    // bounced from the sunlit ground for downward-facing surfaces.
    vec3 skyIrradiance = sampleSky(N, 7.5);
    vec3 groundBounce = vec3(0.55, 0.47, 0.38) * sunColor * sunStrength * 0.28;
    vec3 irradiance = mix(groundBounce, skyIrradiance, smoothstep(-0.6, 0.6, N.y));

    // Specular: sharper sky reflection, blurrier for rough surfaces.
    vec3 R = reflect(-V, N);
    vec3 reflection = sampleSky(R, s.roughness * 7.0);
    float horizon = smoothstep(-0.2, 0.25, R.y);        // ground blocks low reflections
    vec3 envSpecular = reflection * environmentBRDF(F0, s.roughness, NdotV) * horizon;

    // Ambient is partly shadowed too: sky light is blocked in sun shadow
    // corners, which keeps alleys from looking flat.
    float ambientShadow = mix(1.0, 0.72, shadow);
    vec3 ambient = (kD * s.albedo * irradiance + envSpecular)
                   * ambientStrength * s.occlusion * ambientShadow;

    // ---- Point lights (muzzle flash, fires) --------------------------
    vec3 local = vec3(0.0);
    for (int i = 0; i < pointLightCount; ++i)
    {
        vec3 toLight = pointLightPosition[i] - WorldPosition;
        float distanceSquared = max(dot(toLight, toLight), 0.04);
        vec3 Lp = toLight * inversesqrt(distanceSquared);
        float falloff = 1.0 / distanceSquared;
        falloff *= clamp(1.0 - distanceSquared / 196.0, 0.0, 1.0);   // 14 m range
        local += s.albedo / PI * pointLightColor[i] * max(dot(N, Lp), 0.0) * falloff;
    }

    vec3 color = ambient + direct + local;
    color = applyAtmosphere(color, WorldPosition);

    FragColor = vec4(max(color, vec3(0.0)), 1.0);
}
