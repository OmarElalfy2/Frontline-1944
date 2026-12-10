#include "field_hud.h"
#include "shader.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cctype>

namespace {
// Original five-column lettering. Each row uses five bits, one per pixel.
const unsigned char letters[][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {15,16,16,19,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,10,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14},{0,1,2,4,8,16,0},{0,0,0,31,0,0,0},
 {0,0,0,0,0,0,4},{0,4,0,0,4,0,0},{0,4,4,31,4,4,0}
};
const glm::vec4 paper(.94f,.91f,.78f,1), brass(.86f,.69f,.39f,1), ink(.077f,.095f,.076f,.92f);
}
FieldHud::~FieldHud(){
    glDeleteBuffers(1,&vbo);glDeleteVertexArrays(1,&vao);if(program)glDeleteProgram(program);
}
void FieldHud::begin(int w,int h){
    scale=std::min(w/960.f,h/540.f);
    width=w/scale;height=h/scale;vertices.clear();
}
void FieldHud::rect(float x,float y,float w,float h,glm::vec4 color){
    if(w<=0||h<=0)return;
    Vertex a{{x,y},color},b{{x+w,y},color},c{{x+w,y+h},color},d{{x,y+h},color};
    vertices.insert(vertices.end(),{a,b,c,a,c,d});
}
void FieldHud::text(float x,float y,const std::string& value,float pixel,glm::vec4 color){
    for(char ch:value){
        int index=-1;
        if(ch>='A'&&ch<='Z')index=ch-'A';
        if(ch>='0'&&ch<='9')index=26+ch-'0';
        const std::string marks="/-.:+";
        auto at=marks.find(ch);if(at!=std::string::npos)index=36+int(at);
        if(index>=0)for(int row=0;row<7;++row){
            int mask=letters[index][row];
            for(int col=0;col<5;){
                if(!(mask&(16>>col))){++col;continue;}
                int start=col++;
                while(col<5 && (mask&(16>>col)))++col;
                rect(x+pixel*start,y+pixel*row,pixel*(col-start),pixel,color);
            }
        }
        x+=6*pixel;
    }
}
void FieldHud::centered(float y,const std::string& value,float px,glm::vec4 color){
    text((width-(value.size()*6-1)*px)*.5f,y,value,px,color);
}
void FieldHud::flush(){
    if(vertices.empty())return;
    GLint previousProgram,previousVAO,previousBuffer,srcRGB,dstRGB,srcAlpha,dstAlpha;
    glGetIntegerv(GL_CURRENT_PROGRAM,&previousProgram);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&previousVAO);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&previousBuffer);
    glGetIntegerv(GL_BLEND_SRC_RGB,&srcRGB);glGetIntegerv(GL_BLEND_DST_RGB,&dstRGB);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcAlpha);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstAlpha);
    bool depth=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND);
    if(!program){
        Shader shader("shaders/overlay.vert","shaders/overlay.frag");program=shader.ID;
        glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);
        glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,position));
        glEnableVertexAttribArray(1);glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,color));
    }
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    // Stream all rectangles and glyphs as one triangle batch.
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STREAM_DRAW);
    glUniform2f(glGetUniformLocation(program,"viewport"),width,height);
    glDrawArrays(GL_TRIANGLES,0,GLsizei(vertices.size()));
    glBindVertexArray(previousVAO);glBindBuffer(GL_ARRAY_BUFFER,previousBuffer);glUseProgram(previousProgram);
    glBlendFuncSeparate(srcRGB,dstRGB,srcAlpha,dstAlpha);
    if(depth)glEnable(GL_DEPTH_TEST);if(cull)glEnable(GL_CULL_FACE);if(!blend)glDisable(GL_BLEND);
    vertices.clear();
}
void FieldHud::combat(const combat::Weapon& gun,const combat::PlayerLife& player,
                      const WeaponPose& pose,int kills,float hit){
    const float x=width*.5f,y=height*.5f,bottom=height-58;
    rect(16,bottom,156,42,ink);rect(16,bottom,3,42,brass);
    text(26,bottom+7,"HEALTH",1.5f,brass);text(113,bottom+6,std::to_string(player.health),2,paper);
    rect(26,bottom+28,132,5,{.29f,.29f,.23f,1});
    rect(26,bottom+28,132*player.health/100.f,5,player.health>30?glm::vec4(.62f,.67f,.41f,1):glm::vec4(.9f,.31f,.21f,1));
    rect(width-198,bottom,182,42,ink);rect(width-19,bottom,3,42,brass);
    text(width-188,bottom+7,"M1 GARAND",1.3f,brass);
    text(width-188,bottom+22,std::to_string(gun.ammo)+" / "+std::to_string(gun.reserve),2,paper);
    for(int i=0;i<gun.ammo;++i)rect(width-86+i*7,bottom+18,4,15,brass);
    rect(16,16,177,25,ink);
    text(25,24,"K "+std::to_string(kills)+"    D "+std::to_string(player.deaths),1.4f,paper);
    if(player.alive() && pose.aim<.8f && gun.reloadLeft<=0){
        float gap=4+pose.movement*4+gun.kick*8+pose.sprint*5;
        rect(x-gap-6,y-1,6,2,paper);rect(x+gap,y-1,6,2,paper);
        rect(x-1,y-gap-6,2,6,paper);rect(x-1,y+gap,2,6,paper);
    }
    if(hit>0)for(float a:{-1.f,1.f})for(float b:{-1.f,1.f})
        for(int i=5;i<10;i+=2)rect(x+a*i-1,y+b*i-1,2,2,brass);
    if(gun.reloadLeft>0 && player.alive()){
        centered(y+35,"RELOADING",1.5f,paper);
        rect(x-45,y+52,90,3,ink);rect(x-45,y+52,90*(1-gun.reloadLeft/combat::Weapon::reloadDuration),3,brass);
    }
    if(player.damageFlash>0){
        glm::vec4 red(.71f,.13f,.08f,player.damageFlash*2.7f);
        rect(0,0,width,9,red);rect(0,height-9,width,9,red);rect(0,0,9,height,red);rect(width-9,0,9,height,red);
    }
    if(!player.alive()){
        rect(0,y-46,width,92,ink);centered(y-29,"KILLED IN ACTION",3,paper);
        centered(y+12,"RESPAWN IN "+std::to_string(int(std::ceil(player.respawnLeft))),1.7f,brass);
    }
}
