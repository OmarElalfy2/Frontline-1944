#pragma once
// TASK_33_COMBAT: minimal practice-target and HUD render pass.
#include "combat_core.h"
#include "enemy_core.h"
#include "soldier_model.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <stdexcept>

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
    CombatDisplay()=default; CombatDisplay(const CombatDisplay&)=delete;
    ~CombatDisplay(){if(glfwGetCurrentContext()){if(program)glDeleteProgram(program);if(vao)glDeleteVertexArrays(1,&vao);if(vbo)glDeleteBuffers(1,&vbo);}}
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
        bind();
        const auto rifle=vp*socket;
        box(rifle,{0,.025f,.12f},{.065f,.09f,.68f},{.36f,.20f,.10f});
        box(rifle,{0,.067f,.38f},{.034f,.036f,.48f},{.19f,.20f,.19f});
    }
    void drawHands(int width,int height,const glm::mat4& model){
        State saved;init();bind();glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
        glm::mat4 projection=glm::perspective(glm::radians(65.f),float(width)/height,.03f,8.f);
        glm::mat4 socket(1);
        soldier.draw(projection,model,{SoldierAction::Aim},false,socket,true);
    }
    void drawMuzzleFlash(int width,int height,const glm::mat4& model,float kick){
        if(kick<.76f || width<1 || height<1) return;
        State saved;init();bind();glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
        auto vp=glm::perspective(glm::radians(65.f),float(width)/height,.03f,8.f)*model;
        box(vp,{0,.081f,-.87f},{.039f,.045f,.10f},{1.f,.72f,.29f});
        box(vp,{0,.081f,-.91f},{.023f,.023f,.08f},{1.f,.90f,.61f});
    }

};
