#version 330 core
// Bloom step 1: keep only the brightest parts of the HDR image
// (sun glints, fire, muzzle flashes). A soft knee avoids a hard cut-off.
in vec2 uv;
out vec4 color;
uniform sampler2D sceneTexture;
uniform float threshold;
void main()
{
    vec3 c = texture(sceneTexture, uv).rgb;
    float brightness = max(c.r, max(c.g, c.b));
    float knee = threshold * 0.5;
    float soft = clamp(brightness - threshold + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee + 0.0001);
    float contribution = max(soft, brightness - threshold) / max(brightness, 0.0001);
    color = vec4(min(c * contribution, vec3(40.0)), 1.0);
}
