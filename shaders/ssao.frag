#version 330 core
// SCREEN-SPACE AMBIENT OCCLUSION (from the depth buffer only).
// For every pixel we rebuild its 3D view-space position, place 16 sample
// points in a hemisphere around its normal and count how many of them are
// hidden behind other geometry. Hidden samples = less ambient light reaches
// the pixel (corners, wall bases, under vehicles, between cobbles).
in vec2 uv;
out float occlusion;

uniform sampler2D depthTexture;
uniform mat4 projection;
uniform mat4 inverseProjection;
uniform float radius;      // metres
uniform float intensity;

vec3 viewPosition(vec2 coord)
{
    float depth = texture(depthTexture, coord).r;
    vec4 p = inverseProjection * vec4(coord * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

void main()
{
    float depth = texture(depthTexture, uv).r;
    if (depth >= 1.0) { occlusion = 1.0; return; }

    vec3 P = viewPosition(uv);
    vec2 texel = 1.0 / vec2(textureSize(depthTexture, 0));

    // Normal from neighbouring depth values; pick the closer neighbour on each
    // axis so silhouettes do not produce false normals.
    vec3 l = viewPosition(uv - vec2(texel.x, 0.0)), r = viewPosition(uv + vec2(texel.x, 0.0));
    vec3 d = viewPosition(uv - vec2(0.0, texel.y)), u = viewPosition(uv + vec2(0.0, texel.y));
    vec3 dx = abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l;
    vec3 dy = abs(u.z - P.z) < abs(P.z - d.z) ? u - P : P - d;
    vec3 N = normalize(cross(dx, dy));
    if (dot(N, -P) < 0.0) N = -N;

    // Per-pixel random rotation (interleaved gradient noise), removed by the blur.
    float angle = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec3 randomVector = vec3(cos(angle), sin(angle), 0.0);
    vec3 T = normalize(randomVector - N * dot(randomVector, N));
    vec3 B = cross(N, T);
    mat3 TBN = mat3(T, B, N);

    const int SAMPLES = 16;
    float occluded = 0.0;
    for (int i = 0; i < SAMPLES; ++i)
    {
        // Spiral of points in the hemisphere, denser near the centre.
        float t = (float(i) + 0.5) / float(SAMPLES);
        float phi = float(i) * 2.39996;              // golden angle
        float z = sqrt(1.0 - t);
        vec3 direction = vec3(cos(phi) * sqrt(t), sin(phi) * sqrt(t), z);
        float scale = mix(0.15, 1.0, t * t);

        vec3 samplePoint = P + TBN * direction * radius * scale;
        vec4 projected = projection * vec4(samplePoint, 1.0);
        vec2 sampleUV = projected.xy / projected.w * 0.5 + 0.5;
        if (any(lessThan(sampleUV, vec2(0.0))) || any(greaterThan(sampleUV, vec2(1.0))))
            continue;

        float sceneZ = viewPosition(sampleUV).z;
        float rangeCheck = smoothstep(0.0, 1.0, radius / max(abs(P.z - sceneZ), 0.0001));
        occluded += (sceneZ >= samplePoint.z + 0.03 ? 1.0 : 0.0) * rangeCheck;
    }

    float ao = 1.0 - occluded / float(SAMPLES);
    // Fade out far away where the depth buffer is too coarse.
    ao = mix(ao, 1.0, smoothstep(45.0, 90.0, -P.z));
    occlusion = pow(clamp(ao, 0.0, 1.0), intensity);
}
