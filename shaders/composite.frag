#version 330 core
// FINAL COMPOSITE: the only place where HDR becomes displayable colour.
//   scene * ambient occlusion + bloom  -> exposure -> ACES filmic tone map
//   -> subtle grade and vignette -> gamma 2.2 -> dither.
// Doing tone mapping and gamma exactly once avoids washed-out or
// double-corrected images.
in vec2 uv;
out vec4 FragColor;

uniform sampler2D sceneTexture;
uniform sampler2D ssaoTexture;
uniform sampler2D bloomTexture;
uniform bool aoEnabled;
uniform bool bloomEnabled;
uniform float bloomStrength;
uniform float exposure;
uniform float sharpen;
uniform float damageFlash;   // red screen edge when hurt

// ACES filmic curve (Krzysztof Narkowicz fit).
vec3 aces(vec3 x)
{
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main()
{
    vec3 color = texture(sceneTexture, uv).rgb;

    // Light contrast-adaptive sharpening keeps 4K textures crisp after MSAA.
    if (sharpen > 0.0)
    {
        vec2 texel = 1.0 / vec2(textureSize(sceneTexture, 0));
        vec3 neighbours = texture(sceneTexture, uv + vec2(texel.x, 0)).rgb +
                          texture(sceneTexture, uv - vec2(texel.x, 0)).rgb +
                          texture(sceneTexture, uv + vec2(0, texel.y)).rgb +
                          texture(sceneTexture, uv - vec2(0, texel.y)).rgb;
        vec3 sharpened = color + (color - neighbours * 0.25) * sharpen;
        color = max(mix(color, sharpened, 1.0 / (1.0 + dot(color, vec3(0.3)))), vec3(0.0));
    }

    if (aoEnabled)
        color *= texture(ssaoTexture, uv).r;

    if (bloomEnabled)
        color += texture(bloomTexture, uv).rgb * bloomStrength;

    color = aces(color * exposure);

    // Restrained wartime grade: slightly desaturated, warm highlights,
    // cool shadows (split toning), no heavy colour cast.
    float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = mix(vec3(luminance), color, 0.9);
    color *= mix(vec3(0.97, 0.99, 1.03), vec3(1.03, 1.0, 0.96), smoothstep(0.1, 0.8, luminance));

    // Vignette draws the eye to the centre of the screen.
    float vignette = smoothstep(1.15, 0.35, length((uv - 0.5) * vec2(1.25, 1.0)));
    color *= mix(0.72, 1.0, vignette);
    color = mix(color, vec3(0.55, 0.02, 0.0), damageFlash * (1.0 - vignette) * 0.8);

    color = pow(color, vec3(1.0 / 2.2));

    // Dither by +-0.5/255 to prevent banding in the sky.
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    color += (noise - 0.5) / 255.0;

    FragColor = vec4(color, 1.0);
}
