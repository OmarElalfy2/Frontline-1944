#pragma once
#include "field_hud.h"
#include "lan_match.h"
#include <GLFW/glfw3.h>
#include <array>
#include <string>
enum class Screen { Main, Play, Pause, Settings, Join, Scores };
enum class MenuCommand { None, Solo, Host, Join, Leave, Quit };
class GameMenu {
public:
    Screen screen=Screen::Main;
    std::string address="127.0.0.1",notice;
    int enemyCount=3;
    float volume=.65f;
    bool debug=false;
    int graphicsQuality=1;   // 0 LOW, 1 HIGH, 2 ULTRA (see graphics_settings.h)
    void attach(GLFWwindow* window);
    MenuCommand input(GLFWwindow* window,const FieldHud& hud);
    void draw(FieldHud& hud) const;
    void scores(FieldHud& hud,const LanMatch& lan,int kills,int deaths,bool online) const;
private:
    Screen parent=Screen::Main;
    int selected=0;
    bool replaceAddress=true,oldClick=false;
    std::array<bool,GLFW_KEY_LAST+1> held{};
    glm::vec2 lastMouse{-1,-1};
    void show(Screen next);
    bool pressed(GLFWwindow* window,int key);
    std::vector<std::string> rows() const;
};
