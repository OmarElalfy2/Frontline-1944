#version 330 core
in vec2 UV;
in vec3 N;
uniform sampler2D atlas;
uniform bool textured, hit;
out vec4 color;
void main(){
    vec3 albedo=textured ? texture(atlas,UV).rgb : vec3(.45,.48,.30);
    float sun=max(dot(normalize(N),normalize(vec3(-.45,.85,.4))),0.0);
    vec3 lit=pow(albedo,vec3(.73))*(.72+.38*sun)+vec3(.048,.052,.044)*(1.0-albedo);
    color=vec4(hit ? mix(lit,vec3(1,.28,.16),.45) : lit,1);
}
