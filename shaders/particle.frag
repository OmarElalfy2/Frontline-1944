#version 330 core
// Procedural soft particles. Output is PREMULTIPLIED alpha in linear HDR:
//   rgb = colour * opacity, a = opacity   (smoke: normal transparency)
//   rgb = bright colour,    a = 0          (fire/sparks: pure additive glow)
in vec2 corner;
in vec4 color;
flat in int kind;
in float seed;
in float age;
in float viewDepth;

out vec4 FragColor;

uniform sampler2D sceneDepth;
uniform vec2 screenSize;
uniform mat4 projection;
uniform vec3 sunDirection;
uniform vec3 sunColor;
uniform float time;

float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 4; ++i) { s += a * noise(p); p *= 2.1; a *= 0.5; } return s; }

// Convert a depth-buffer value back to distance from the camera.
float linearDepth(float depth)
{
    float ndc = depth * 2.0 - 1.0;
    return projection[3][2] / (ndc + projection[2][2]);
}

void main()
{
    float r = length(corner);
    if (r > 1.0) discard;

    // SOFT PARTICLES: fade where the quad cuts into walls or the ground,
    // which hides the hard line a flat billboard would otherwise show.
    float scene = linearDepth(texture(sceneDepth, gl_FragCoord.xy / screenSize).r);
    float soft = clamp((scene - viewDepth) / 0.8, 0.0, 1.0);
    // Also fade particles right in front of the camera.
    soft *= clamp((viewDepth - 0.3) / 1.2, 0.0, 1.0);

    if (kind == 0 || kind == 3 || kind == 4 || kind == 6)
    {
        // Smoke / dust: billowing noise shape, lit by sun and sky.
        float shape = 1.0;
        if (kind != 3)
        {
            float n = fbm(corner * 1.6 + vec2(seed, seed * 0.7) + vec2(0.0, -time * 0.15));
            shape = smoothstep(0.15, 0.75, n * (1.0 - r * r) * 1.6);
        }
        else
        {
            shape = smoothstep(1.0, 0.0, r);   // round motes
        }
        float opacity = color.a * shape * soft;
        // Fake volumetric lighting: the sun-facing (upper) side is brighter.
        float sunSide = 0.55 + 0.45 * clamp(dot(normalize(vec3(corner, 0.6)), normalize(vec3(0.3, 1.0, 0.2))), 0.0, 1.0);
        vec3 lit = color.rgb * (vec3(0.55, 0.62, 0.72) + sunColor * 1.8 * sunSide);
        if (kind == 3) lit = color.rgb * sunColor * 3.0;     // motes glint in the sun
        FragColor = vec4(lit * opacity, opacity);
        return;
    }

    // Fire, embers, sparks: emissive and additive (alpha = 0).
    float core = 1.0 - r;
    float intensity;
    if (kind == 1)
    {
        float n = fbm(corner * 2.5 + vec2(seed, -time * 2.5));
        intensity = smoothstep(0.0, 0.9, core * (0.6 + n)) * color.a;
        vec3 hot = mix(vec3(1.0, 0.25, 0.05), vec3(1.0, 0.8, 0.45), smoothstep(0.3, 0.9, core * n * 1.6));
        FragColor = vec4(hot * intensity * 9.0 * soft, 0.0);
        return;
    }
    intensity = pow(core, 2.0) * color.a;
    FragColor = vec4(color.rgb * intensity * 14.0 * soft, 0.0);
}
