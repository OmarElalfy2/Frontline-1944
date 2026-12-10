#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in ivec4 bones;
layout(location=4) in vec4 weights;
uniform mat4 palette[60];
uniform mat4 world, vp;
out vec2 UV;
out vec3 N;
void main(){
    // Each inverse bind transform takes a mesh vertex into joint space.
    // The animated joint matrices bring it back to the posed model.
    mat4 skin = weights.x*palette[bones.x] + weights.y*palette[bones.y]
              + weights.z*palette[bones.z] + weights.w*palette[bones.w];
    UV=uv;
    N=mat3(world*skin)*normal;
    gl_Position=vp*world*skin*vec4(position,1);
}
