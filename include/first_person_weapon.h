#pragma once

#include <glad/gl.h>
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <iostream>
#include <vector>
#include <cstddef>
#include "imported_weapon.h"

// TASK_30_VIEWMODEL: separate camera-space rendering pass.
class FirstPersonWeapon
{
public:
    FirstPersonWeapon() = default;
    FirstPersonWeapon(const FirstPersonWeapon&) = delete;
    FirstPersonWeapon& operator=(const FirstPersonWeapon&) = delete;
    ~FirstPersonWeapon()
    {
        if (!glfwGetCurrentContext()) return;
        if (vbo) glDeleteBuffers(1, &vbo);
        if (vao) glDeleteVertexArrays(1, &vao);
        if (program) glDeleteProgram(program);
    }

    void draw(int width, int height, const glm::mat4& model)
    {
        if (width <= 0 || height <= 0) return;
        if (importedWeapon.draw(width, height, model)) return;
        if (!initialized) initialize();
        if (!program || !vao) return;

        GLint oldProgram, oldVAO, oldDepthFunc;
        GLboolean oldDepthMask;
        glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldVAO);
        glGetIntegerv(GL_DEPTH_FUNC, &oldDepthFunc);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &oldDepthMask);
        const bool depth = glIsEnabled(GL_DEPTH_TEST) != 0;
        const bool cull = glIsEnabled(GL_CULL_FACE) != 0;
        const bool blend = glIsEnabled(GL_BLEND) != 0;

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        // Keep the world color buffer, but render the viewmodel on top.
        glClear(GL_DEPTH_BUFFER_BIT);

        const float aspect = static_cast<float>(width) / static_cast<float>(height);
        const glm::mat4 projection = glm::perspective(glm::radians(VIEWMODEL_FOV), aspect, 0.03f, 8.0f);
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(program, "model"), 1, GL_FALSE, glm::value_ptr(model));
        {   // Shared scene lighting (scene_lighting.h).
            const SceneLighting& light = sceneLighting();
            glm::vec3 sunDir = light.viewSunDirection(), sunLight = light.sunColor * light.sunStrength;
            glm::mat3 viewToWorld = glm::transpose(glm::mat3(light.view));
            glUniform3fv(glGetUniformLocation(program, "viewSunDirection"), 1, glm::value_ptr(sunDir));
            glUniform3fv(glGetUniformLocation(program, "sunLight"), 1, glm::value_ptr(sunLight));
            glUniformMatrix3fv(glGetUniformLocation(program, "viewToWorld"), 1, GL_FALSE, glm::value_ptr(viewToWorld));
            glUniform1f(glGetUniformLocation(program, "exposure"), light.exposure);
            glUniform1f(glGetUniformLocation(program, "ambientStrength"), light.ambientStrength);
            glUniform1f(glGetUniformLocation(program, "skyIntensity"), light.skyIntensity);
            glUniform1i(glGetUniformLocation(program, "skyMap"), 4);
            glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, light.skyTexture);
            glActiveTexture(GL_TEXTURE0);
        }
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, vertexCount);

        glBindVertexArray(static_cast<GLuint>(oldVAO));
        glUseProgram(static_cast<GLuint>(oldProgram));
        glDepthFunc(static_cast<GLenum>(oldDepthFunc));
        glDepthMask(oldDepthMask);
        if (!depth) glDisable(GL_DEPTH_TEST);
        if (cull) glEnable(GL_CULL_FACE);
        if (blend) glEnable(GL_BLEND);
    }

    // True when the textured rifle brought its own posed first-person arms;
    // the old low-poly soldier hands are then not drawn.
    bool hasArms() const { return importedWeapon.hasArms; }

private:
    ImportedWeapon importedWeapon;
    struct Vertex { glm::vec3 position, normal, color; float wood; };
    std::vector<Vertex> vertices;
    GLuint vao = 0, vbo = 0, program = 0;
    GLsizei vertexCount = 0;
    bool initialized = false;

    void tri(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 color, float wood)
    {
        glm::vec3 n = glm::normalize(glm::cross(b-a, c-a));
        vertices.push_back({a,n,color,wood});
        vertices.push_back({b,n,color,wood});
        vertices.push_back({c,n,color,wood});
    }
    void quad(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 color, float wood)
    {
        tri(a,b,c,color,wood); tri(a,c,d,color,wood);
    }
    // Beveled eight-sided prism, aligned along local Z.
    void prism(glm::vec3 nearCenter, glm::vec3 farCenter,
               glm::vec2 nearHalf, glm::vec2 farHalf, glm::vec3 color, float wood = 0.0f)
    {
        const glm::vec2 ring[8] = {{-0.72f,-1},{0.72f,-1},{1,-0.72f},{1,0.72f},
                                   {0.72f,1},{-0.72f,1},{-1,0.72f},{-1,-0.72f}};
        glm::vec3 a[8], b[8];
        for (int i=0;i<8;++i) {
            a[i]=nearCenter+glm::vec3(ring[i]*nearHalf,0.0f);
            b[i]=farCenter+glm::vec3(ring[i]*farHalf,0.0f);
        }
        for (int i=0;i<8;++i) {
            int j=(i+1)%8;
            quad(a[i],b[i],b[j],a[j],color,wood);
            tri(nearCenter,a[i],a[j],color,wood);
            tri(farCenter,b[j],b[i],color,wood);
        }
    }
    void box(glm::vec3 center, glm::vec3 size, glm::vec3 color, float wood=0.0f)
    {
        prism(center+glm::vec3(0,0,size.z*0.5f), center-glm::vec3(0,0,size.z*0.5f),
              glm::vec2(size.x,size.y)*0.5f, glm::vec2(size.x,size.y)*0.5f, color, wood);
    }
    void cylinder(float zNear, float zFar, float radius, float y, glm::vec3 color)
    {
        constexpr int segments=20;
        constexpr float pi=3.14159265358979323846f;
        for(int i=0;i<segments;++i) {
            float a=2*pi*float(i)/segments, b=2*pi*float(i+1)/segments;
            glm::vec3 p(radius*std::cos(a),y+radius*std::sin(a),zNear);
            glm::vec3 q(radius*std::cos(b),y+radius*std::sin(b),zNear);
            glm::vec3 r(q.x,q.y,zFar), s(p.x,p.y,zFar);
            quad(p,s,r,q,color,0);
            tri(glm::vec3(0,y,zNear),p,q,color,0);
            tri(glm::vec3(0,y,zFar),r,s,color,0);
        }
    }
    static GLuint compile(GLenum type, const char* source)
    {
        GLuint shader=glCreateShader(type);
        glShaderSource(shader,1,&source,nullptr); glCompileShader(shader);
        GLint ok=0; glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if (!ok) {
            char log[2048]{}; glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
            std::cerr << "Viewmodel shader error: " << log << '\n';
            glDeleteShader(shader); return 0;
        }
        return shader;
    }
    void initialize()
    {
        initialized=true;
        static const char* vs=R"GLSL(#version 330 core
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec3 aColor;
layout(location=3) in float aWood;
uniform mat4 projection, model;
out vec3 N, P, localP, base;
out float wood;
void main(){
    vec4 p=model*vec4(aPosition,1.0);
    P=p.xyz; localP=aPosition; N=mat3(model)*aNormal; base=aColor; wood=aWood;
    gl_Position=projection*p;
}
)GLSL";
        // HD remaster: physically based walnut (varnished wood) and
        // parkerized steel, lit by the real sun and the HDR sky, then tone
        // mapped with the same ACES curve and exposure as the world.
        static const char* fs=R"GLSL(#version 330 core
in vec3 N,P,localP,base;
in float wood;
out vec4 FragColor;
uniform vec3 viewSunDirection, sunLight;
uniform mat3 viewToWorld;
uniform float exposure, ambientStrength, skyIntensity;
uniform sampler2D skyMap;
float hash(vec3 p){p=fract(p*0.3183099+0.1);p*=17.0;return fract(p.x*p.y*p.z*(p.x+p.y+p.z));}
float noise(vec3 x){vec3 i=floor(x),f=fract(x);f=f*f*(3.0-2.0*f);
    return mix(mix(mix(hash(i),hash(i+vec3(1,0,0)),f.x),mix(hash(i+vec3(0,1,0)),hash(i+vec3(1,1,0)),f.x),f.y),
               mix(mix(hash(i+vec3(0,0,1)),hash(i+vec3(1,0,1)),f.x),mix(hash(i+vec3(0,1,1)),hash(i+vec3(1,1,1)),f.x),f.y),f.z);}
vec3 sky(vec3 d,float lod){d.y=max(d.y,0.02);d=normalize(d);
    vec2 uv=vec2(atan(d.z,d.x)/6.2831853+0.5,asin(d.y)/3.1415927+0.5);
    return textureLod(skyMap,uv,lod).rgb*skyIntensity;}
void main(){
    vec3 n=normalize(N), v=normalize(-P), l=normalize(viewSunDirection), h=normalize(l+v);
    vec3 c=pow(base,vec3(2.2));
    float rough, metal;
    if(wood>0.5){
        // Long wood fibres along the stock plus darker growth rings.
        float rings=sin(localP.y*220.0+noise(localP*vec3(8.0,40.0,2.0))*9.0);
        float fibre=noise(localP*vec3(600.0,60.0,6.0));
        c*=0.82+0.18*rings*0.5+0.25*fibre;
        rough=0.42-0.12*fibre; metal=0.0;
    }else{
        // Parkerized steel: fine speckle, worn brighter edges.
        float speckle=noise(localP*900.0);
        c=mix(c,c*1.35,speckle*0.4);
        rough=0.38+0.25*speckle; metal=0.85;
    }
    float nl=max(dot(n,l),0.0), nv=max(dot(n,v),0.001), nh=max(dot(n,h),0.0);
    float a=rough*rough, a2=a*a, d=nh*nh*(a2-1.0)+1.0;
    float D=a2/max(3.141593*d*d,0.00001);
    float k=(rough+1.0)*(rough+1.0)/8.0;
    float G=(nv/(nv*(1.0-k)+k))*(nl/max(nl*(1.0-k)+k,0.001));
    vec3 f0=mix(vec3(0.04),c,metal);
    vec3 F=f0+(1.0-f0)*pow(1.0-max(dot(h,v),0.0),5.0);
    vec3 direct=((1.0-F)*(1.0-metal)*c/3.141593+D*G*F/max(4.0*nv*nl,0.001))*sunLight*3.141593*nl;
    vec3 wn=normalize(viewToWorld*n), wr=normalize(viewToWorld*reflect(-v,n));
    vec3 irradiance=mix(vec3(0.30,0.26,0.21)*sunLight, sky(wn,7.5), smoothstep(-0.6,0.6,wn.y));
    float fres=pow(1.0-nv,5.0);
    vec3 envSpec=sky(wr,rough*7.0)*(f0+(max(vec3(1.0-rough),f0)-f0)*fres)*(1.0-rough*0.5);
    vec3 lit=direct+((1.0-metal)*c*irradiance+envSpec)*ambientStrength;
    lit*=exposure;
    lit=clamp((lit*(2.51*lit+0.03))/(lit*(2.43*lit+0.59)+0.14),0.0,1.0);
    FragColor=vec4(pow(lit,vec3(1.0/2.2)),1.0);
}
)GLSL";
        GLuint a=compile(GL_VERTEX_SHADER,vs), b=compile(GL_FRAGMENT_SHADER,fs);
        if (!a || !b) { if(a) glDeleteShader(a); if(b) glDeleteShader(b); return; }
        program=glCreateProgram(); glAttachShader(program,a); glAttachShader(program,b);
        glLinkProgram(program); glDeleteShader(a); glDeleteShader(b);
        GLint ok=0; glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok) { char log[2048]{}; glGetProgramInfoLog(program,sizeof(log),nullptr,log);
                  std::cerr << "Viewmodel link error: " << log << '\n'; glDeleteProgram(program); program=0; return; }

        // Artistic game-only proportions, not a real weapon blueprint.
        const glm::vec3 walnut(0.40f,0.225f,0.115f), woodDark(0.30f,0.155f,0.075f);
        const glm::vec3 steel(0.18f,0.20f,0.21f), dark(0.10f,0.11f,0.12f), edge(0.26f,0.27f,0.27f);
        prism({0,-0.053f,0.36f},{0,-0.015f,0.02f},{0.047f,0.09f},{0.04f,0.053f},walnut,1);
        prism({0,-0.053f,0.374f},{0,-0.053f,0.358f},{0.048f,0.092f},{0.048f,0.092f},dark);
        prism({0,-0.015f,0.025f},{0,-0.013f,-0.55f},{0.042f,0.057f},{0.033f,0.044f},walnut,1);
        box({0,0.042f,-0.045f},{0.085f,0.067f,0.22f},steel);
        box({0,0.024f,-0.31f},{0.073f,0.049f,0.31f},woodDark,1);
        cylinder(-0.12f,-0.83f,0.018f,0.060f,dark);
        cylinder(-0.81f,-0.855f,0.022f,0.060f,steel);
        cylinder(-0.854f,-0.856f,0.010f,0.060f,glm::vec3(0.025f));
        box({0,0.011f,-0.47f},{0.079f,0.104f,0.034f},steel);
        box({0,0.011f,-0.22f},{0.085f,0.105f,0.029f},steel);
        box({0,0.081f,-0.10f},{0.058f,0.021f,0.065f},dark);
        box({-0.023f,0.103f,-0.10f},{0.012f,0.035f,0.028f},steel);
        box({0.023f,0.103f,-0.10f},{0.012f,0.035f,0.028f},steel);
        box({0,0.085f,-0.77f},{0.043f,0.024f,0.05f},steel);
        box({0,0.109f,-0.77f},{0.010f,0.032f,0.019f},dark);
        box({0.049f,0.046f,0.045f},{0.037f,0.019f,0.034f},edge);
        box({0,-0.095f,0.015f},{0.046f,0.028f,0.12f},dark);

        GLint oldVAO=0, oldBuffer=0;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&oldVAO); glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&oldBuffer);
        glGenVertexArrays(1,&vao); glGenBuffers(1,&vbo);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertices.size()*sizeof(Vertex)),vertices.data(),GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,position)));
        glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,normal)));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,color)));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,wood)));
        vertexCount=static_cast<GLsizei>(vertices.size());
        glBindVertexArray(static_cast<GLuint>(oldVAO)); glBindBuffer(GL_ARRAY_BUFFER,static_cast<GLuint>(oldBuffer));
        vertices.clear();
        std::cout << "First-person viewmodel ready: " << vertexCount/3 << " triangles\n";
    }
};
