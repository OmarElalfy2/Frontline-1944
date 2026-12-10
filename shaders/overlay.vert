#version 330 core
layout(location=0) in vec2 position;
layout(location=1) in vec4 tint;
out vec4 ink;
uniform vec2 viewport;
void main(){
    vec2 clip=position/viewport*2.0-1.0;
    gl_Position=vec4(clip.x,-clip.y,0,1);
    ink=tint;
}
