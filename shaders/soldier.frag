#version 330 core
// Soldier shading.
//  hdrOutput = true : world soldiers -> linear HDR, same sun, sky and shadow
//                     map as the environment, so they sit inside the scene.
//  hdrOutput = false: first-person sleeves drawn after post-processing ->
//                     tone mapped and gamma corrected here.
in vec2 UV;
in vec3 N;
in vec3 WorldPosition;
uniform sampler2D atlas;
uniform sampler2DShadow shadowMap;   // unit 3
uniform sampler2D skyTexture;        // unit 4
uniform bool textured, hit, hdrOutput, shadowsEnabled;
uniform vec3 sunDirection, sunColor, cameraPosition, viewSunDirection;
uniform float sunStrength, skyIntensity, ambientStrength, exposure, muzzleFlash;
uniform mat3 viewToWorld;   // first-person: camera space -> world directions
uniform mat4 lightSpaceMatrix;
out vec4 color;

const float PI = 3.14159265359;

vec3 sky(vec3 d, float lod){
    d.y = max(d.y, 0.02); d = normalize(d);
    vec2 uv = vec2(atan(d.z,d.x)/(2.0*PI)+0.5, asin(d.y)/PI+0.5);
    return textureLod(skyTexture, uv, lod).rgb * skyIntensity;
}

float shadowFactor(vec3 worldPos, vec3 n){
    if(!shadowsEnabled) return 0.0;
    vec4 p = lightSpaceMatrix * vec4(worldPos + n*0.03, 1.0);
    vec3 c = p.xyz/p.w*0.5+0.5;
    if(any(lessThan(c.xy,vec2(0.0))) || any(greaterThan(c,vec3(1.0)))) return 0.0;
    vec2 texel = 1.0/vec2(textureSize(shadowMap,0));
    float lit = 0.0;
    for(int x=-1;x<=1;++x) for(int y=-1;y<=1;++y)
        lit += texture(shadowMap, vec3(c.xy+vec2(x,y)*texel*1.5, c.z-0.0006));
    return 1.0 - lit/9.0;
}

vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }

void main(){
    vec3 albedo = textured ? texture(atlas,UV).rgb : vec3(.45,.48,.30);
    albedo = pow(albedo, vec3(2.2));               // sRGB texture -> linear
    vec3 n = normalize(N);

    if(hdrOutput){
        // The atlas is flat colour: add a fine woven-fabric pattern and lift
        // near-black cloth slightly so folds and lighting stay readable.
        float weave = sin(UV.x*900.0)*sin(UV.y*900.0);
        albedo = max(albedo, vec3(0.028, 0.030, 0.026)) * (1.0 + 0.08*weave);
        vec3 l = normalize(sunDirection);
        vec3 v = normalize(cameraPosition - WorldPosition);
        float shadow = shadowFactor(WorldPosition, n);
        // Fabric: wrapped diffuse softens the terminator like cloth does.
        float wrap = max((dot(n,l)+0.25)/1.25, 0.0);
        vec3 direct = albedo/PI * sunColor*sunStrength*PI * wrap * (1.0-shadow);
        // Soft sheen at grazing angles (cloth/skin rim light).
        float rim = pow(1.0-max(dot(n,v),0.0), 3.0);
        direct += rim * 0.12 * sunColor * sunStrength * (1.0-shadow*0.7) * albedo;
        vec3 ambient = albedo * mix(vec3(0.30,0.26,0.20)*sunStrength, sky(n,7.5), smoothstep(-0.6,0.6,n.y));
        // Feet are darker where they touch the ground (contact occlusion).
        ambient *= mix(0.6, 1.0, smoothstep(0.0, 0.5, WorldPosition.y));
        vec3 lit = direct + ambient * ambientStrength * mix(1.0, 0.7, shadow);
        if(hit) lit = mix(lit, vec3(1.2,.25,.12), .45);
        color = vec4(lit, 1.0);
        return;
    }

    // Viewmodel near-clip: hide arm geometry closer than 22 cm to the eye, so
    // the open end of a sleeve never fills the screen.
    if (length(WorldPosition) < 0.22) discard;

    // First-person material fix-up: the low-poly atlas paints the hands flat
    // yellow and the sleeves black. The player is a US rifleman, so give the
    // hands a natural skin tone and the sleeves olive-drab wool with a weave.
    float luma = dot(albedo, vec3(0.2126, 0.7152, 0.0722));
    float weave = 0.5 + 0.5 * sin(UV.x * 4200.0) * sin(UV.y * 4200.0);
    if (albedo.r > albedo.b * 1.6 && luma > 0.08)
        albedo = vec3(0.46, 0.30, 0.22) * (0.92 + 0.08 * weave);      // skin
    else if (luma < 0.06)
        albedo = vec3(0.075, 0.068, 0.040) * (0.94 + 0.12 * weave);   // OD wool

    // First-person hands and sleeves (drawn after post-processing, in camera
    // space): the same sun, sky and shadow map as the world, plus the muzzle
    // flash, then the same ACES curve as composite.frag.
    vec3 worldN = normalize(viewToWorld * n);
    vec3 worldPos = cameraPosition + viewToWorld * WorldPosition;
    float visible = 1.0 - shadowFactor(worldPos, worldN);
    float wrap = max((dot(n, normalize(viewSunDirection)) + 0.3) / 1.3, 0.0);
    vec3 lit = albedo * sunColor * sunStrength * wrap * visible;
    lit += albedo * mix(vec3(0.30,0.26,0.20)*sunStrength, sky(worldN, 7.5), smoothstep(-0.6,0.6,worldN.y)) * ambientStrength;
    vec3 toFlash = vec3(0.0, 0.05, -1.0) - WorldPosition;
    lit += albedo * max(dot(n, normalize(toFlash)), 0.0) * vec3(5.0,2.6,1.0) * muzzleFlash / max(dot(toFlash,toFlash), 0.05) * 0.3;
    // Back faces are the inside of the sleeve seen through its open elbow
    // end: keep them almost black, like the shadowed inside of a cuff.
    if (!gl_FrontFacing) lit = albedo * 0.08;
    lit = aces(lit * exposure);
    color = vec4(pow(lit, vec3(1.0/2.2)), 1.0);
    if(hit) color.rgb = mix(color.rgb, vec3(1,.28,.16), .45);
}
