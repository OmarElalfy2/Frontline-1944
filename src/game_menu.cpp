#include "game_menu.h"
#include <algorithm>
#include <cmath>

namespace {
const glm::vec4 paper(.96f,.93f,.82f,1),brass(.88f,.72f,.43f,1),panel(.08f,.105f,.088f,.97f);
constexpr float left=48, rowWidth=322, rowHeight=35;
float top(float height){return height*.5f-13;}
}
void GameMenu::attach(GLFWwindow* window){
    glfwSetWindowUserPointer(window,this);
    glfwSetCharCallback(window,[](GLFWwindow* w,unsigned ch){
        auto& menu=*static_cast<GameMenu*>(glfwGetWindowUserPointer(w));
        if(menu.screen!=Screen::Join || !((ch>='0'&&ch<='9')||ch=='.'))return;
        if(menu.replaceAddress){menu.address.clear();menu.replaceAddress=false;}
        if(menu.address.size()<15)menu.address+=char(ch);
    });
}
void GameMenu::show(Screen next){screen=next;selected=0;notice.clear();}
bool GameMenu::pressed(GLFWwindow* w,int key){
    bool down=glfwGetKey(w,key)==GLFW_PRESS,edge=down&&!held[key];held[key]=down;return edge;
}
std::vector<std::string> GameMenu::rows() const{
    switch(screen){
    case Screen::Main:return {"SINGLE PLAYER","HOST LAN GAME","JOIN LAN GAME","SETTINGS","EXIT GAME"};
    case Screen::Pause:return {"RESUME","SCOREBOARD","SETTINGS","MAIN MENU","EXIT GAME"};
    case Screen::Settings:return {"VOLUME   "+std::to_string(int(std::round(volume*100))),
        "ENEMIES   "+std::to_string(enemyCount),
        "GRAPHICS   "+std::string(graphicsQuality==0?"LOW":graphicsQuality==1?"HIGH":"ULTRA"),
        "GRAPHICS DEBUG   "+std::string(debug?"ON":"OFF"),"BACK"};
    case Screen::Join:return {"CONNECT","BACK"};
    case Screen::Scores:return {"BACK"};
    default:return {};
    }
}
MenuCommand GameMenu::input(GLFWwindow* w,const FieldHud& hud){
    bool esc=pressed(w,GLFW_KEY_ESCAPE),enter=pressed(w,GLFW_KEY_ENTER);
    bool up=pressed(w,GLFW_KEY_UP),down=pressed(w,GLFW_KEY_DOWN);
    bool less=pressed(w,GLFW_KEY_LEFT),more=pressed(w,GLFW_KEY_RIGHT);
    bool erase=pressed(w,GLFW_KEY_BACKSPACE);
    if(pressed(w,GLFW_KEY_F3))debug=!debug;
    bool click=glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
    bool clicked=click&&!oldClick;oldClick=click;
    if(esc){
        if(screen==Screen::Play)show(Screen::Pause);
        else if(screen==Screen::Pause)show(Screen::Play);
        else if(screen==Screen::Settings)show(parent);
        else if(screen==Screen::Scores)show(Screen::Pause);
        else if(screen==Screen::Join)show(Screen::Main);
        else return MenuCommand::Quit;
        return MenuCommand::None;
    }
    if(screen==Screen::Play)return MenuCommand::None;
    bool inJoin=screen==Screen::Join;
    if(inJoin && erase){
        if(replaceAddress)address.clear();else if(!address.empty())address.pop_back();
        replaceAddress=false;
    }
    auto options=rows();int n=int(options.size());
    if(up)selected=(selected+n-1)%n;if(down)selected=(selected+1)%n;
    double x,y;int winW,winH;glfwGetCursorPos(w,&x,&y);glfwGetWindowSize(w,&winW,&winH);
    glm::vec2 mouse(float(x)*hud.width/std::max(1,winW),float(y)*hud.height/std::max(1,winH));
    float rowY=screen==Screen::Scores?hud.height*.5f+70:top(hud.height);
    bool hover=mouse.x>=left&&mouse.x<left+rowWidth&&mouse.y>=rowY&&mouse.y<rowY+n*rowHeight;
    if(hover && (clicked || mouse!=lastMouse))selected=int((mouse.y-rowY)/rowHeight);
    lastMouse=mouse;
    bool activate=enter||(clicked&&hover);
    if(screen==Screen::Settings){
        int step=less?-1:1;
        if(clicked && hover && mouse.x<left+rowWidth*.5f)step=-1;
        if((less||more||activate) && selected==0)volume=std::clamp(volume+.1f*step,0.f,1.f);
        if((less||more||activate) && selected==1)enemyCount=std::clamp(enemyCount+step,1,8);
        if((less||more||activate) && selected==2)graphicsQuality=(graphicsQuality+(step<0?2:1))%3;
        if((less||more||activate) && selected==3)debug=!debug;
        if(activate && selected==4)show(parent);
        return MenuCommand::None;
    }
    if(!activate)return MenuCommand::None;
    if(screen==Screen::Main){
        if(selected==0)return MenuCommand::Solo;
        if(selected==1)return MenuCommand::Host;
        if(selected==2){show(Screen::Join);replaceAddress=true;return MenuCommand::None;}
        if(selected==3){parent=screen;show(Screen::Settings);return MenuCommand::None;}
        return MenuCommand::Quit;
    }
    if(screen==Screen::Join){if(selected==0)return MenuCommand::Join;show(Screen::Main);}
    else if(screen==Screen::Pause){
        if(selected==0)show(Screen::Play);
        else if(selected==1)show(Screen::Scores);
        else if(selected==2){parent=screen;show(Screen::Settings);}
        else if(selected==3){show(Screen::Main);return MenuCommand::Leave;}
        else return MenuCommand::Quit;
    }else if(screen==Screen::Scores)show(Screen::Pause);
    return MenuCommand::None;
}
void GameMenu::draw(FieldHud& h) const{
    h.rect(0,0,h.width,h.height,{.03f,.045f,.035f,.43f});
    h.rect(24,24,374,h.height-48,panel);
    h.rect(left,55,52,3,brass);
    std::string title="FRONTLINE";
    if(screen==Screen::Pause)title="PAUSED";
    if(screen==Screen::Settings)title="SETTINGS";
    if(screen==Screen::Join)title="JOIN LAN";
    if(screen==Screen::Scores)title="SCOREBOARD";
    h.text(left,78,title,4.6f,paper);
    if(screen==Screen::Main){h.text(left,124,"1944",4.6f,brass);h.text(left+150,138,"HD REMASTERED",1.45f,paper);}
    if(screen==Screen::Join){
        h.text(left,155,"HOST IPV4 ADDRESS",1.5f,brass);
        h.rect(left,178,rowWidth,38,{.21f,.25f,.20f,1});
        h.text(left+10,189,address+"-",2.1f,paper);
    }
    if(screen==Screen::Settings){
        h.text(left,153,"LEFT / RIGHT TO ADJUST",1.35f,brass);
        h.text(left,174,"ENEMY COUNT APPLIES TO NEXT SOLO GAME",1.25f,paper);
    }
    float y=screen==Screen::Scores?h.height*.5f+70:top(h.height);
    auto options=rows();
    for(int i=0;i<int(options.size());++i){
        if(i==selected){h.rect(left,y,rowWidth,rowHeight-3,{.29f,.32f,.23f,1});h.rect(left,y,3,rowHeight-3,brass);}
        h.text(left+12,y+10,options[i],1.8f,i==selected?paper:brass);y+=rowHeight;
    }
    if(!notice.empty())h.text(left,h.height-62,notice,1.35f,brass);
}
void GameMenu::scores(FieldHud& h,const LanMatch& lan,int kills,int deaths,bool online) const{
    float x=screen==Screen::Scores?left:h.width*.5f-161;
    float y=h.height*.5f-60;
    h.rect(x,y,322,112,panel);
    h.text(x+12,y+12,"PLAYER",1.5f,brass);h.text(x+197,y+12,"KILLS  DEATHS",1.3f,brass);
    auto row=[&](float dy,std::string name,int k,int d){
        h.text(x+12,y+dy,name,1.7f,paper);
        h.text(x+205,y+dy,std::to_string(k),1.7f,paper);h.text(x+265,y+dy,std::to_string(d),1.7f,paper);
    };
    row(42,online?(lan.role()==LanMatch::Role::Host?"HOST / YOU":"GUEST / YOU"):"YOU",kills,deaths);
    if(online && lan.connected())row(72,lan.role()==LanMatch::Role::Host?"GUEST":"HOST",lan.remote().kills,lan.remote().life.deaths);
}
