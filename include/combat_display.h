#pragma once
// TASK_33_COMBAT: minimal practice-target and HUD render pass.
#include "combat_core.h"
#include "enemy_core.h"
#include "soldier_model.h"
#include "weapon_pose.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <vector>

class CombatDisplay {
    SoldierModel soldier; // TASK_34_ENEMY
    GLuint program=0,vao=0,vbo=0;
    GLint mvpLoc=-1,colorLoc=-1;
    struct State {
        GLint prog=0,vao=0,buffer=0,depthFunc=0;
        GLboolean depth=GL_FALSE,cull=GL_FALSE,blend=GL_FALSE,mask=GL_TRUE;
        State(){glGetIntegerv(GL_CURRENT_PROGRAM,&prog);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&buffer);glGetIntegerv(GL_DEPTH_FUNC,&depthFunc);
            glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);depth=glIsEnabled(GL_DEPTH_TEST);
            cull=glIsEnabled(GL_CULL_FACE);blend=glIsEnabled(GL_BLEND);}
        ~State(){glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,buffer);glUseProgram(prog);
            glDepthMask(mask);glDepthFunc(depthFunc);
            if(depth)glEnable(GL_DEPTH_TEST);else glDisable(GL_DEPTH_TEST);
            if(cull)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);
            if(blend)glEnable(GL_BLEND);else glDisable(GL_BLEND);}
    };
    static GLuint compile(GLenum type,const char* src){
        GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);
        GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
        if(!ok){char log[1024]{};glGetShaderInfoLog(s,sizeof(log),nullptr,log);glDeleteShader(s);throw std::runtime_error(log);}return s;
    }
    void init(){
        if(program)return;
        const char* vs="#version 330 core\nlayout(location=0) in vec3 p;uniform mat4 mvp;void main(){gl_Position=mvp*vec4(p,1.0);}";
        const char* fs="#version 330 core\nuniform vec3 color;out vec4 frag;void main(){frag=vec4(color,1.0);}";
        GLuint a=compile(GL_VERTEX_SHADER,vs),b=0;
        try{b=compile(GL_FRAGMENT_SHADER,fs);}catch(...){glDeleteShader(a);throw;}
        program=glCreateProgram();glAttachShader(program,a);glAttachShader(program,b);glLinkProgram(program);glDeleteShader(a);glDeleteShader(b);
        GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok){glDeleteProgram(program);program=0;throw std::runtime_error("Combat HUD shader link failed");}
        mvpLoc=glGetUniformLocation(program,"mvp");colorLoc=glGetUniformLocation(program,"color");
        const float vertices[]={
            -.5f,-.5f,-.5f, .5f,-.5f,-.5f, .5f,.5f,-.5f, -.5f,-.5f,-.5f,.5f,.5f,-.5f,-.5f,.5f,-.5f,
            -.5f,-.5f,.5f, .5f,-.5f,.5f, .5f,.5f,.5f, -.5f,-.5f,.5f,.5f,.5f,.5f,-.5f,.5f,.5f,
            -.5f,-.5f,-.5f,-.5f,.5f,-.5f,-.5f,.5f,.5f,-.5f,-.5f,-.5f,-.5f,.5f,.5f,-.5f,-.5f,.5f,
            .5f,-.5f,-.5f,.5f,.5f,-.5f,.5f,.5f,.5f,.5f,-.5f,-.5f,.5f,.5f,.5f,.5f,-.5f,.5f,
            -.5f,-.5f,-.5f,.5f,-.5f,-.5f,.5f,-.5f,.5f,-.5f,-.5f,-.5f,.5f,-.5f,.5f,-.5f,-.5f,.5f,
            -.5f,.5f,-.5f,.5f,.5f,-.5f,.5f,.5f,.5f,-.5f,.5f,-.5f,.5f,.5f,.5f,-.5f,.5f,.5f};
        glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices,GL_STATIC_DRAW);glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,nullptr);
    }
    void box(const glm::mat4& vp,glm::vec3 center,glm::vec3 size,glm::vec3 color){
        auto mvp=vp*glm::scale(glm::translate(glm::mat4(1.0f),center),size);
        glUniformMatrix4fv(mvpLoc,1,GL_FALSE,glm::value_ptr(mvp));glUniform3fv(colorLoc,1,glm::value_ptr(color));glDrawArrays(GL_TRIANGLES,0,36);
    }
    void bind(){glUseProgram(program);glBindVertexArray(vao);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);}
public:
    // When set, rifle sockets are collected here instead of drawing box rifles.
    std::vector<glm::mat4>* rifleSockets=nullptr;
    CombatDisplay()=default; CombatDisplay(const CombatDisplay&)=delete;
    ~CombatDisplay(){if(glfwGetCurrentContext()){if(flashProgram)glDeleteProgram(flashProgram);if(flashVAO)glDeleteVertexArrays(1,&flashVAO);if(program)glDeleteProgram(program);if(vao)glDeleteVertexArrays(1,&vao);if(vbo)glDeleteBuffers(1,&vbo);}}
    void drawEnemy(const glm::mat4& vp,glm::vec3 center,const combat::Target& target,float yaw,const SoldierPose& pose,float height=1.8f){
        State saved;init();bind();glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
        auto world=glm::rotate(glm::translate(glm::mat4(1),center),yaw,glm::vec3(0,1,0));
        world=glm::scale(world,glm::vec3(1,height/1.8f,1));
        glm::mat4 socket(1);
        if(!soldier.draw(vp,world,pose,target.hitLeft>0,socket)){
            bind();
            if(pose.action==SoldierAction::Dead){
                float fall=glm::smoothstep(0.f,.55f,pose.time);
                world=glm::rotate(glm::translate(world,{0,-.71f*fall,0}),-1.57f*fall,glm::vec3(1,0,0));
            }
            const auto m=vp*world;
            glm::vec3 olive(.36f,.39f,.24f);
            box(m,{0,.12f,0},{.49f,.72f,.29f},olive);
            box(m,{0,.65f,0},{.28f,.28f,.28f},{.67f,.54f,.41f});
            box(m,{0,.82f,0},{.34f,.16f,.34f},olive);
            for(float side:{-1.f,1.f}){
                float swing=(pose.action==SoldierAction::Walk||pose.action==SoldierAction::Run)
                    ? .45f*side*std::sin(pose.stride) : 0;
                auto leg=glm::rotate(glm::translate(m,{side*.13f,-.08f,0}),swing,glm::vec3(1,0,0));
                box(leg,{0,-.4f,0},{.20f,.8f,.23f},olive);
                box(m,{side*.25f,.24f,.10f},{.15f,.25f,.31f},olive);
            }
            socket=glm::translate(world,{-.17f,.25f,.18f});
        }
        // HD remaster: when the textured rifle model is available, main.cpp
        // draws it at this socket with the world shader instead of two boxes.
        if(rifleSockets){rifleSockets->push_back(socket);return;}
        bind();
        const auto rifle=vp*socket;
        box(rifle,{0,.025f,.12f},{.065f,.09f,.68f},{.36f,.20f,.10f});
        box(rifle,{0,.067f,.38f},{.034f,.036f,.48f},{.19f,.20f,.19f});
    }
    void drawHands(int width,int height,const glm::mat4& model){
        State saved;init();bind();glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
        glm::mat4 projection=glm::perspective(glm::radians(VIEWMODEL_FOV),float(width)/height,.03f,8.f);
        glm::mat4 socket(1);
        soldier.draw(projection,model,{SoldierAction::Aim},false,socket,true);
    }
    // HD remaster: muzzle flash as a procedural star-burst billboard.
    // The muzzle point is projected to the screen and a quad is drawn there
    // with additive blending (light adds to what is behind it).
    GLuint flashProgram=0,flashVAO=0;
    void initFlash(){
        if(flashProgram)return;
        const char* vs="#version 330 core\nuniform vec2 center,halfSize;out vec2 corner;\n"
            "void main(){vec2 c[6]=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));\n"
            "corner=c[gl_VertexID];gl_Position=vec4(center+corner*halfSize,0.0,1.0);}";
        const char* fs="#version 330 core\nin vec2 corner;uniform float seed,strength;out vec4 frag;\n"
            "void main(){float r=length(corner);float a=atan(corner.y,corner.x);\n"
            // Five uneven spikes plus a hot core, randomised every shot.
            "float spikes=pow(max(cos(a*2.5+seed*6.28),0.0),8.0)*(0.6+0.4*sin(a*7.0+seed*20.0));\n"
            "float shape=smoothstep(1.0,0.0,r/(0.35+0.65*spikes))+smoothstep(0.35,0.0,r);\n"
            "vec3 col=mix(vec3(1.0,0.42,0.10),vec3(1.0,0.92,0.70),smoothstep(0.5,0.0,r));\n"
            "frag=vec4(col*shape*strength,0.0);}";
        GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);
        flashProgram=glCreateProgram();glAttachShader(flashProgram,a);glAttachShader(flashProgram,b);glLinkProgram(flashProgram);
        glDeleteShader(a);glDeleteShader(b);glGenVertexArrays(1,&flashVAO);
    }
    void drawMuzzleFlash(int width,int height,const glm::mat4& model,float kick){
        if(kick<.76f || width<1 || height<1) return;
        State saved;initFlash();
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
        auto projection=glm::perspective(glm::radians(VIEWMODEL_FOV),float(width)/height,.03f,8.f);
        glm::vec4 clip=projection*model*glm::vec4(0,.081f,-.93f,1);
        if(clip.w<=0)return;
        glm::vec2 center(clip.x/clip.w,clip.y/clip.w);
        float size=.10f*glm::smoothstep(.76f,1.f,kick)+.03f;
        glUseProgram(flashProgram);
        glUniform2f(glGetUniformLocation(flashProgram,"center"),center.x,center.y);
        glUniform2f(glGetUniformLocation(flashProgram,"halfSize"),size*height/float(width),size);
        glUniform1f(glGetUniformLocation(flashProgram,"seed"),std::fmod(kick*137.f,1.f));
        glUniform1f(glGetUniformLocation(flashProgram,"strength"),1.2f);
        glBindVertexArray(flashVAO);glDrawArrays(GL_TRIANGLES,0,6);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }

};
