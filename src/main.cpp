#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shader.h"
#include "texture.h"
#include "ground.h"
#include "camera.h"
#include "first_person_weapon.h"
#include "combat_display.h"
#include "enemy_patrol.h"
#include "game_audio.h"
#include "field_hud.h"
#include "lan_match.h"
#include "game_menu.h"
#include <charconv>
#include "house.h"
#include "landmark.h"
#include "props.h"
#include "scenery.h"
#include "world_models.h"
#include "collision.h"
#include "world_scale.h"

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <string>
#include <vector>
#include <fstream>

const int WIDTH = 1280;
const int HEIGHT = 720;

const unsigned int SHADOW_WIDTH = 4096;
const unsigned int SHADOW_HEIGHT = 4096;

struct HousePlacement
{
    glm::vec3 position;
    float rotation;
    bool plaster;
};

void framebufferSizeCallback(
    GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

// =============================================
// MATERIAL LOADING
// =============================================

std::string resolveTexturePath(const std::string& base)
{
    const char* extensions[] = {
        ".jpg", ".png", ".jpeg",
        ".JPG", ".PNG", ".JPEG"
    };

    for (const char* ext : extensions)
    {
        std::string path = base + ext;
        std::ifstream file(path, std::ios::binary);

        if (file.good())
            return path;
    }

    throw std::runtime_error(
        "Texture file not found for base path: " + base
    );
}

MaterialMaps loadMaterial(const std::string& name)
{
    std::string base =
        "assets/textures/" + name;

    return {
        loadTexture(resolveTexturePath(base).c_str()),
        loadTexture(resolveTexturePath(base + "_normal").c_str()),
        loadTexture(resolveTexturePath(base + "_roughness").c_str())
    };
}

// =============================================
// SHADER HELPERS
// =============================================

void setMatrix(
    unsigned int id,
    const char* name,
    const glm::mat4& unscaledMatrix)
{
    const glm::mat4 value = scaleWorldUniform(name, unscaledMatrix);

    glUniformMatrix4fv(
        glGetUniformLocation(id, name),
        1, GL_FALSE, glm::value_ptr(value)
    );
}

void setVector(
    unsigned int id,
    const char* name,
    const glm::vec3& value)
{
    glUniform3fv(
        glGetUniformLocation(id, name),
        1, glm::value_ptr(value)
    );
}

void setFloat(
    unsigned int id,
    const char* name,
    float value)
{
    glUniform1f(
        glGetUniformLocation(id, name),
        value
    );
}

void setInt(
    unsigned int id,
    const char* name,
    int value)
{
    glUniform1i(
        glGetUniformLocation(id, name),
        value
    );
}

glm::mat4 getHouseModel(
    const HousePlacement& placement)
{
    glm::mat4 model = glm::translate(
        glm::mat4(1.0f),
        placement.position
    );

    return glm::rotate(
        model,
        glm::radians(placement.rotation),
        glm::vec3(0, 1, 0)
    );
}

int main(int argc,char** argv)
{
    int enemyCount=3;
    bool startHost=argc==2 && std::string(argv[1])=="--host";
    bool startJoin=argc==3 && std::string(argv[1])=="--join";
    std::string joinAddress=startJoin?argv[2]:"127.0.0.1";
    if(argc==3 && std::string(argv[1])=="--enemies"){
        const std::string value=argv[2];
        auto result=std::from_chars(value.data(),value.data()+value.size(),enemyCount);
        if(result.ec!=std::errc() || result.ptr!=value.data()+value.size() || enemyCount<1 || enemyCount>8){
            std::cerr<<"Use --enemies followed by a count from 1 to 8.\n";return 1;
        }
    }
    // =========================================
    // GLFW AND OPENGL INITIALIZATION
    // =========================================

    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MAJOR, 3
    );

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MINOR, 3
    );

    glfwWindowHint(
        GLFW_OPENGL_PROFILE,
        GLFW_OPENGL_CORE_PROFILE
    );

    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(
        WIDTH, HEIGHT,
        "Frontline 1944",
        nullptr, nullptr
    );

    if (!window)
    {
        std::cerr << "Failed to create window\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    if (!gladLoadGL(
        (GLADloadfunc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD\n";

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    std::cout << "OpenGL: "
              << glGetString(GL_VERSION) << '\n';

    std::cout << "GPU: "
              << glGetString(GL_RENDERER) << '\n';

    int width, height;

    glfwGetFramebufferSize(
        window, &width, &height
    );

    glViewport(0, 0, width, height);

    glfwSetFramebufferSizeCallback(
        window, framebufferSizeCallback
    );

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    glfwSwapInterval(1);

    try
    {
        // =====================================
        // SHADERS
        // =====================================

        Shader shader(
            "shaders/basic.vert",
            "shaders/basic.frag"
        );

        Shader skyShader(
            "shaders/sky.vert",
            "shaders/sky.frag"
        );

        Shader shadowShader(
            "shaders/shadow.vert",
            "shaders/shadow.frag"
        );

        // =====================================
        // MATERIALS
        // =====================================

        MaterialMaps groundMaterial =
            loadMaterial("ground");

        MaterialMaps wallMaterial =
            loadMaterial("wall");

        MaterialMaps roofMaterial =
            loadMaterial("roof");

        MaterialMaps plasterMaterial =
            loadMaterial("plaster");

        MaterialMaps woodMaterial =
            loadMaterial("wood");

        MaterialMaps grassMaterial =
            loadMaterial("grass");

        MaterialMaps barkMaterial =
            loadMaterial("maple_bark");

        MaterialMaps leafMaterial =
            loadMaterial("maple_leaf");

        const std::vector<MaterialMaps> materials = {
            groundMaterial,
            wallMaterial,
            roofMaterial,
            plasterMaterial,
            woodMaterial,
            grassMaterial,
            barkMaterial,
            leafMaterial
        };

        // =====================================
        // HDR SKY
        // =====================================

        unsigned int skyTexture =
            loadHDRTexture("assets/skybox/sky.hdr");

        unsigned int skyVAO;

        glGenVertexArrays(1, &skyVAO);

        skyShader.use();

        setInt(skyShader.ID, "skyTexture", 0);
        setFloat(skyShader.ID, "exposure", 1.0f);

        // =====================================
        // ENVIRONMENT GEOMETRY
        // =====================================

        Ground ground;

        House stoneHouse(
            wallMaterial.diffuse,
            roofMaterial.diffuse,
            woodMaterial.diffuse,
            plasterMaterial.diffuse
        );

        House plasterHouse(
            plasterMaterial.diffuse,
            roofMaterial.diffuse,
            woodMaterial.diffuse,
            wallMaterial.diffuse
        );

        Landmark church(
            LandmarkType::Church,
            wallMaterial.diffuse,
            roofMaterial.diffuse,
            woodMaterial.diffuse,
            plasterMaterial.diffuse
        );

        Landmark fountain(
            LandmarkType::Fountain,
            wallMaterial.diffuse,
            roofMaterial.diffuse,
            woodMaterial.diffuse,
            plasterMaterial.diffuse
        );

        // Environmental props
        WorldModels world;

        Props props(
            woodMaterial.diffuse,
            wallMaterial.diffuse,
            plasterMaterial.diffuse
        );

        Scenery scenery(
            groundMaterial.diffuse,
            grassMaterial.diffuse,
            barkMaterial.diffuse,
            leafMaterial.diffuse,
            wallMaterial.diffuse,
            plasterMaterial.diffuse
        );

        std::cout << "Village scenery initialized\n";

        // =====================================
        // VILLAGE LAYOUT
        // =====================================

        const HousePlacement village[] = {
            {{-12, 0, -10}, 90, false},
            {{-12, 0,   0}, 90, true},
            {{-12, 0,  10}, 90, false},

            {{12, 0, -10}, -90, true},
            {{12, 0,   0}, -90, false},
            {{12, 0,  10}, -90, true}
        };

        const glm::mat4 churchModel =
            glm::translate(
                glm::mat4(1.0f),
                glm::vec3(0, 0, -21.0f)
            );

        const glm::mat4 fountainModel =
            glm::mat4(1.0f);

        const glm::mat4 propsModel =
            glm::mat4(1.0f);

        // =====================================
        // SHADOW FRAMEBUFFER
        // =====================================

        unsigned int shadowFBO;
        unsigned int depthMap;

        glGenFramebuffers(1, &shadowFBO);
        glGenTextures(1, &depthMap);

        glBindTexture(GL_TEXTURE_2D, depthMap);

        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_DEPTH_COMPONENT24,
            SHADOW_WIDTH,
            SHADOW_HEIGHT,
            0,
            GL_DEPTH_COMPONENT,
            GL_FLOAT,
            nullptr
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MIN_FILTER,
            GL_NEAREST
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MAG_FILTER,
            GL_NEAREST
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            GL_CLAMP_TO_BORDER
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            GL_CLAMP_TO_BORDER
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_COMPARE_MODE,
            GL_NONE
        );

        float borderColor[] = {1, 1, 1, 1};

        glTexParameterfv(
            GL_TEXTURE_2D,
            GL_TEXTURE_BORDER_COLOR,
            borderColor
        );

        glBindFramebuffer(
            GL_FRAMEBUFFER, shadowFBO
        );

        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_TEXTURE_2D,
            depthMap, 0
        );

        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);

        if (glCheckFramebufferStatus(
                GL_FRAMEBUFFER)
            != GL_FRAMEBUFFER_COMPLETE)
        {
            throw std::runtime_error(
                "Shadow framebuffer is incomplete"
            );
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);

        // =====================================
        // SUNLIGHT
        // =====================================

        glm::vec3 sunDirection = glm::normalize(
            glm::vec3(-0.6f, 0.9f, 0.4f)
        );

        glm::vec3 sunColor(
            1.0f, 0.94f, 0.82f
        );

        float sunStrength = 0.9f;
        float ambientStrength = 0.45f;
        float normalStrength = 1.0f;

        glm::mat4 lightProjection =
            glm::ortho(-44.0f, 44.0f, -44.0f, 44.0f,
                1.0f, 110.0f
            );

        glm::mat4 lightView =
            glm::lookAt(
                sunDirection * 50.0f,
                glm::vec3(0),
                glm::vec3(0, 1, 0)
            );

        glm::mat4 lightSpaceMatrix =
            lightProjection * lightView;

        shader.use();

        setInt(shader.ID, "diffuseTexture", 0);
        setInt(shader.ID, "normalTexture", 1);
        setInt(shader.ID, "roughnessTexture", 2);
        setInt(shader.ID, "shadowMap", 3);

        // Share the existing HDR sky texture
        // with the atmospheric fog shader.
        setInt(shader.ID, "fogSkyTexture", 4);

        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, skyTexture);
        glActiveTexture(GL_TEXTURE0);


        setVector(
            shader.ID, "sunDirection", sunDirection
        );

        setVector(
            shader.ID, "sunColor", sunColor
        );

        setFloat(
            shader.ID, "sunStrength", sunStrength
        );

        setFloat(
            shader.ID,
            "ambientStrength",
            ambientStrength
        );

        setMatrix(
            shader.ID,
            "lightSpaceMatrix",
            lightSpaceMatrix
        );

        // =====================================
        // STATIC SHADOW PASS
        // =====================================

        glViewport(
            0, 0,
            SHADOW_WIDTH, SHADOW_HEIGHT
        );

        glBindFramebuffer(
            GL_FRAMEBUFFER, shadowFBO
        );

        glClear(GL_DEPTH_BUFFER_BIT);

        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.5f, 2.0f);

        shadowShader.use();

        setMatrix(
            shadowShader.ID,
            "lightSpaceMatrix",
            lightSpaceMatrix
        );

        // House shadows
        for (const auto& placement : village)
        {
            setMatrix(
                shadowShader.ID,
                "model",
                getHouseModel(placement)
            );

            if (placement.plaster)
                plasterHouse.drawDepth();
            else
                stoneHouse.drawDepth();
        }

        // Church shadow
        setMatrix(
            shadowShader.ID,
            "model",
            churchModel
        );

        if (!world.has("church")) church.drawDepth();

        // Fountain shadow
        setMatrix(
            shadowShader.ID,
            "model",
            fountainModel
        );

        if (!world.has("fountain")) fountain.drawDepth();

        // Environmental prop shadows
        setMatrix(
            shadowShader.ID,
            "model",
            propsModel
        );

        props.drawDepth();

        setMatrix(
            shadowShader.ID,
            "model",
            glm::mat4(1.0f)
        );

        scenery.drawDepth(
            shadowShader.ID,
            leafMaterial.diffuse
        );
        world.drawDepth(shadowShader.ID);

        glDisable(GL_POLYGON_OFFSET_FILL);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // =====================================
        // PLAYER CAMERA
        // =====================================

        Camera camera;
        FirstPersonWeapon firstPersonWeapon; // TASK_30_VIEWMODEL
        // TASK_33_COMBAT: persistent local gameplay state.
        combat::Weapon combatWeapon;
        WeaponPose weaponPose;
        // TASK_34_ENEMY: local opponent and player life state.
        combat::PlayerLife playerLife;
        glm::vec3 playerSpawn(0);
        float spawnProtection=2.f, hitMarker=0;
        int kills=0;
        CombatDisplay combatDisplay;
        FieldHud overlay;
        GameAudio audio;
        LanMatch lan;
        SoldierPose remotePose;
        int generation=-1,remoteShots=0,confirmedHits=0;
        float remoteFlash=0,remoteSpeed=0;
        bool multiplayer=startHost||startJoin;
        float volume=.65f,stepTravel=0;
        bool volumeKeyHeld=false,fireArmed=false;
        GameMenu menu;
        menu.attach(window);menu.address=joinAddress;menu.enemyCount=enemyCount;
        menu.screen=(startHost||startJoin)?Screen::Play:Screen::Main;

        camera.position = glm::vec3((0.0f) * WORLD_SCALE, 1.7f, (23.0f) * WORLD_SCALE);

        // TASK_28_COLLISION

        CollisionWorld collision(
            26.62500f * WORLD_SCALE
        );

        world.addColliders(collision);

        // Fallback houses, if imported assets
        // cannot be loaded.
        if (!world.has("houses"))
        {
            for (const auto& placement : village)
            {
                collision.addBox(
                    {-3.8f, 0.0f, -3.05f},
                    {3.8f, 7.0f, 3.05f},
                    scaleWorldModel(
                        getHouseModel(placement)
                    )
                );
            }
        }

        if (!world.has("church"))
        {
            collision.addBox(
                {-3.7f, 0.0f, -3.5f},
                {3.7f, 11.5f, 4.7f},
                scaleWorldModel(churchModel)
            );
        }

        if (!world.has("fountain"))
        {
            collision.addBox(
                {-2.35f, 0.0f, -2.35f},
                {2.35f, 2.3f, 2.35f},
                scaleWorldModel(fountainModel)
            );
        }

        // Procedural crates, barrels, sandbags
        // and street lamps.
        auto addLocalCollider =
            [&](glm::vec3 position,
                float halfX,
                float halfZ)
        {
            glm::mat4 model =
                glm::translate(
                    propsModel,
                    position
                );

            collision.addBox(
                {-halfX, 0.0f, -halfZ},
                {halfX, 2.0f, halfZ},
                scaleWorldModel(model)
            );
        };

        if (!world.has("crate")) addLocalCollider({-7.80000f, 0.00000f, 8.00000f}, 0.60500f, 0.60500f);
        if (!world.has("crate")) addLocalCollider({-6.60000f, 0.00000f, 8.00000f}, 0.49500f, 0.49500f);
        if (!world.has("crate")) addLocalCollider({-7.80000f, 1.15500f, 8.00000f}, 0.38500f, 0.38500f);
        if (!world.has("crate")) addLocalCollider({7.50000f, 0.00000f, -6.50000f}, 0.66000f, 0.66000f);
        if (!world.has("crate")) addLocalCollider({6.20000f, 0.00000f, -6.50000f}, 0.49500f, 0.49500f);
        if (!world.has("crate")) addLocalCollider({7.50000f, 1.26000f, -6.50000f}, 0.44000f, 0.44000f);
        if (!world.has("crate")) addLocalCollider({-4.80000f, 0.00000f, -13.00000f}, 0.60500f, 0.60500f);
        if (!world.has("crate")) addLocalCollider({-6.00000f, 0.00000f, -13.00000f}, 0.44000f, 0.44000f);
        if (!world.has("crate")) addLocalCollider({7.40000f, 0.00000f, 9.50000f}, 0.55000f, 0.55000f);
        if (!world.has("crate")) addLocalCollider({6.30000f, 0.00000f, 9.50000f}, 0.44000f, 0.44000f);
        if (!world.has("barrels")) addLocalCollider({-7.50000f, 0.00000f, -3.00000f}, 0.45000f, 0.45000f);
        if (!world.has("barrels")) addLocalCollider({-6.60000f, 0.00000f, -3.30000f}, 0.45000f, 0.45000f);
        if (!world.has("barrels")) addLocalCollider({7.50000f, 0.00000f, 2.50000f}, 0.45000f, 0.45000f);
        if (!world.has("barrels")) addLocalCollider({6.60000f, 0.00000f, 2.90000f}, 0.45000f, 0.45000f);
        if (!world.has("barrels")) addLocalCollider({4.80000f, 0.00000f, -12.00000f}, 0.45000f, 0.45000f);
        if (!world.has("barrels")) addLocalCollider({5.70000f, 0.00000f, -12.30000f}, 0.45000f, 0.45000f);
        if (!world.has("barrels")) addLocalCollider({-7.80000f, 0.00000f, 12.00000f}, 0.45000f, 0.45000f);
        if (!world.has("barrels")) addLocalCollider({-6.90000f, 0.00000f, 12.30000f}, 0.45000f, 0.45000f);
        if (!world.has("sandbag_cover")) addLocalCollider({-4.80000f, 0.00000f, -5.00000f}, 1.70000f, 0.38000f);
        if (!world.has("sandbag_cover")) addLocalCollider({4.80000f, 0.00000f, 5.00000f}, 1.70000f, 0.38000f);
        if (!world.has("sandbag_cover")) addLocalCollider({-3.00000f, 0.00000f, 11.00000f}, 1.30000f, 0.38000f);
        if (!world.has("sandbag_cover")) addLocalCollider({3.00000f, 0.00000f, -10.00000f}, 1.30000f, 0.38000f);
        addLocalCollider({-5.00000f, 0.00000f, -9.00000f}, 0.30000f, 0.30000f);
        addLocalCollider({5.00000f, 0.00000f, -9.00000f}, 0.30000f, 0.30000f);
        addLocalCollider({-5.00000f, 0.00000f, 21.00000f}, 0.30000f, 0.30000f);
        addLocalCollider({5.00000f, 0.00000f, 21.00000f}, 0.30000f, 0.30000f);

        camera.position =
            collision.safeSpawn(camera.position);
        playerSpawn=camera.position;
        if(startHost && !lan.host(collision,playerSpawn))throw std::runtime_error(lan.status);
        if(startJoin && !lan.join(joinAddress))throw std::runtime_error(lan.status);
        auto enemies=combat::spawnEnemies(collision,playerSpawn,enemyCount);
        std::cout<<"Combat: "<<enemies.size()<<" enemies ready.\n";
        std::cout << "LMB: Fire | R: Reload | Defeat the enemy; take cover and respawn.\n";

        std::cout
            << "Collision objects: "
            << collision.count()
            << '\n';


        glfwSetInputMode(
            window,
            GLFW_CURSOR,
            menu.screen==Screen::Play?GLFW_CURSOR_DISABLED:GLFW_CURSOR_NORMAL
        );

        double lastFrame = glfwGetTime();
        double lastFPSUpdate = glfwGetTime();

        // TASK_29_3_CROUCH
        const float standingEyeHeight = MeshCollisionGrid::EYE_HEIGHT;
        constexpr float crouchedEyeHeight = 1.05f;
        constexpr float crouchTransitionSpeed = 3.5f;
        constexpr float crouchSpeedMultiplier = 0.55f;
        const float normalCameraSpeed = camera.speed;
        float currentEyeHeight = standingEyeHeight;

        int frameCount = 0;

        bool normalMapping = true;
        bool shadowsEnabled = true;

        bool previousN = false;
        bool previousH = false;

        std::cout << "Village initialized\n";
        std::cout << "Houses: 6\n";
        std::cout << "Church initialized\n";
        std::cout << "Fountain initialized\n";
        std::cout << "Environmental props initialized\n";
        std::cout << "Village shadows generated\n";

        std::cout << "WASD: Move\n";
        std::cout << "Mouse: Look around\n";
        std::cout << "N: Toggle normal mapping\n";
        std::cout << "H: Toggle shadows\n";
        std::cout << "ESC: Menu\n";

        // =====================================
        // MAIN GAME LOOP
        // =====================================

        while (!glfwWindowShouldClose(window))
        {
            glfwPollEvents();

            double currentFrame = glfwGetTime();

            float deltaTime = std::min(
                static_cast<float>(
                    currentFrame - lastFrame
                ),
                0.05f
            );

            lastFrame = currentFrame;

            glfwGetFramebufferSize(
                window, &width, &height
            );

            if (width == 0 || height == 0)
            {
                if(multiplayer)lan.tick(collision,deltaTime);
                glfwWaitEventsTimeout(.05);
                continue;
            }

            // =================================
            // PLAYER INPUT
            // =================================

            overlay.begin(width,height);
            Screen previousScreen=menu.screen;
            auto command=menu.input(window,overlay);
            if(command==MenuCommand::Quit){glfwSetWindowShouldClose(window,true);continue;}
            if(command==MenuCommand::Leave){
                lan.close();multiplayer=false;menu.notice.clear();
            }
            if(command==MenuCommand::Solo || command==MenuCommand::Host || command==MenuCommand::Join){
                lan.close();multiplayer=command!=MenuCommand::Solo;
                bool ready=command==MenuCommand::Solo ||
                    (command==MenuCommand::Host && lan.host(collision,playerSpawn)) ||
                    (command==MenuCommand::Join && lan.join(menu.address));
                if(ready){
                    enemies=multiplayer?std::vector<combat::Enemy>{}:combat::spawnEnemies(collision,playerSpawn,menu.enemyCount);
                    camera.position=playerSpawn;camera.resetLook(-90,-8);currentEyeHeight=standingEyeHeight;
                    collision.resetPlayerMotion();playerLife={};combatWeapon={};weaponPose={};remotePose={};
                    kills=remoteShots=confirmedHits=0;generation=-1;remoteFlash=remoteSpeed=hitMarker=stepTravel=0;
                    spawnProtection=2;menu.screen=Screen::Play;menu.notice.clear();
                }else{multiplayer=false;menu.notice=lan.status;}
            }
            if(volume!=menu.volume){volume=menu.volume;audio.setVolume(volume);}
            bool wasConnected=lan.connected();
            glm::vec3 previousRemote=lan.remoteEye;
            int healthBefore=playerLife.health;
            lan.tick(collision,deltaTime);
            if(multiplayer && lan.role()==LanMatch::Role::Offline){
                multiplayer=false;menu.screen=Screen::Main;menu.notice=lan.status;
            }
            if(previousScreen!=menu.screen){
                glfwSetInputMode(window,GLFW_CURSOR,menu.screen==Screen::Play?GLFW_CURSOR_DISABLED:GLFW_CURSOR_NORMAL);
                camera.releaseMouse();fireArmed=false;
            }
            const bool playing=menu.screen==Screen::Play;
            const bool inputActive=playing && glfwGetWindowAttrib(window,GLFW_FOCUSED)==GLFW_TRUE;
            if(!inputActive){camera.releaseMouse();fireArmed=false;}
            else if(glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_RELEASE)fireArmed=true;
            const float gameDt=playing||multiplayer?deltaTime:0.f;
            const bool netSpawn=lan.connected() && (!wasConnected || lan.local().generation!=generation);
            if(multiplayer && lan.connected()){
                float oldFlash=playerLife.damageFlash;
                playerLife=lan.local().life;
                playerLife.damageFlash=playerLife.health<healthBefore?.25f:std::max(0.f,oldFlash-deltaTime);
                if(!netSpawn && lan.role()==LanMatch::Role::Client && glm::distance(lan.local().eye,camera.position)>1.8f){
                    camera.position=lan.local().eye;currentEyeHeight=lan.local().eyeHeight;
                    collision.resetPlayerMotion();
                }
                if(netSpawn){
                    camera.position=lan.local().eye;currentEyeHeight=lan.local().eyeHeight;
                    camera.resetLook(lan.local().yaw,lan.local().pitch);
                    collision.resetPlayerMotion();combatWeapon={};
                    generation=lan.local().generation;
                }
                if(!netSpawn)lan.syncWeapon(combatWeapon);
                kills=lan.local().kills;
                if(lan.local().hits>confirmedHits)hitMarker=.18f;
                confirmedHits=lan.local().hits;
                if(lan.remote().shots>remoteShots){audio.play(Cue::EnemyRifle,.6f);remoteFlash=.18f;}
                remoteShots=lan.remote().shots;remoteFlash=std::max(0.f,remoteFlash-deltaTime);
                auto displacement=lan.remoteEye-previousRemote;
                float travel=wasConnected?glm::length(glm::vec2(displacement.x,displacement.z)):0.f;
                // Average across ENet snapshots so a jogging player keeps one gait.
                float speed=deltaTime>0 && travel<1.f?travel/deltaTime:0.f;
                remoteSpeed=glm::mix(remoteSpeed,speed,1.f-std::exp(-8.f*deltaTime));
                remotePose.stride+=std::min(travel,.4f)*6;
                auto action=SoldierAction::Idle;
                if(!lan.remote().life.alive())action=SoldierAction::Dead;
                else if(remoteFlash>0)action=SoldierAction::Shoot;
                else if(remoteSpeed>.35f)action=remoteSpeed>4.3f?SoldierAction::Run:SoldierAction::Walk;
                else if(lan.remote().aiming)action=SoldierAction::Aim;
                remotePose.advance(action,deltaTime);remotePose.aimPitch=lan.remote().pitch;
            }
            glm::vec3 previousPosition =
                camera.position;

            const bool crouchRequested = inputActive && playerLife.alive() &&
                (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
                 glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS);

            float targetEyeHeight = crouchRequested
                ? crouchedEyeHeight
                : standingEyeHeight;

            // Do not stand up if the full standing body would hit a ceiling
            // or another collision surface.
            if (targetEyeHeight > currentEyeHeight + 0.0001f &&
                !collision.canOccupyAtEyeHeight(
                    camera.position,
                    currentEyeHeight,
                    targetEyeHeight))
            {
                targetEyeHeight = currentEyeHeight;
            }

            const float maxEyeChange =
                crouchTransitionSpeed * gameDt;

            const float nextEyeHeight =
                currentEyeHeight +
                std::clamp(
                    targetEyeHeight - currentEyeHeight,
                    -maxEyeChange,
                    maxEyeChange
                );

            // Move both endpoints by the same amount so the player's feet
            // remain fixed while the camera/body height changes.
            const float eyeHeightDelta =
                nextEyeHeight - currentEyeHeight;

            previousPosition.y += eyeHeightDelta;
            camera.position.y += eyeHeightDelta;
            currentEyeHeight = nextEyeHeight;

            camera.speed = currentEyeHeight < standingEyeHeight - 0.02f
                ? normalCameraSpeed * crouchSpeedMultiplier
                : normalCameraSpeed;

            if(inputActive && playerLife.alive())camera.update(window,deltaTime);

            const bool sprinting =
                inputActive && playerLife.alive() &&
                !crouchRequested &&
                currentEyeHeight >= standingEyeHeight - 0.02f &&
                (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                 glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
            if (sprinting)
            {
                constexpr float sprintMultiplier = 1.65f;
                camera.position.x = previousPosition.x +
                    (camera.position.x - previousPosition.x) * sprintMultiplier;
                camera.position.z = previousPosition.z +
                    (camera.position.z - previousPosition.z) * sprintMultiplier;
            }
            const bool jumpDown =
                inputActive && playerLife.alive() &&
                !crouchRequested &&
                currentEyeHeight >= standingEyeHeight - 0.02f &&
                glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;

            if(gameDt>0)camera.position = collision.resolve(
                previousPosition,
                camera.position,
                deltaTime,
                jumpDown,
                currentEyeHeight);
            // TASK_33_COMBAT: update once per frame, after the camera moves.
            const bool playerRespawned=playing && !multiplayer && playerLife.update(deltaTime);
            if(playerRespawned){
                camera.position=combat::playerRespawn(collision,playerSpawn,enemies);
                currentEyeHeight=standingEyeHeight;
                collision.resetPlayerMotion();
                combatWeapon=combat::Weapon{};
                spawnProtection=2.f;
            }
            spawnProtection=std::max(0.f,spawnProtection-gameDt);
            hitMarker=std::max(0.f,hitMarker-gameDt);
            if(playing && !multiplayer)for(auto& enemy:enemies){
                if(combat::updateEnemy(enemy,enemies,collision,camera.position,playerLife,deltaTime,spawnProtection))
                    audio.play(Cue::EnemyRifle,.55f);
            }
            if(playerLife.health<healthBefore)audio.play(playerLife.alive()?Cue::Damage:Cue::Death);
            const bool combatFocused = inputActive && (!multiplayer||lan.connected());
            bool wantsAim=inputActive && glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS;
            lan.move(camera.position,camera.yaw,camera.pitch,currentEyeHeight,wantsAim && !sprinting && combatWeapon.reloadLeft==0);
            const auto combatEvent = combatWeapon.update(gameDt,
                fireArmed && glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS,
                combatFocused && playerLife.alive() && glfwGetKey(window,GLFW_KEY_R)==GLFW_PRESS,
                combatFocused && !sprinting && playerLife.alive());
            if(multiplayer && (combatEvent==combat::Weapon::Event::Shot||combatEvent==combat::Weapon::Event::ReloadStart))
                lan.trigger(collision,combatEvent==combat::Weapon::Event::ReloadStart);
            if(combatEvent==combat::Weapon::Event::Shot)audio.play(Cue::Rifle);
            if(combatEvent==combat::Weapon::Event::ReloadStart)audio.play(Cue::Reload);
            if(combatEvent==combat::Weapon::Event::Empty)audio.play(Cue::Empty);
            if (combatEvent == combat::Weapon::Event::Shot)
            {
                if(!multiplayer && combat::shootNearest(enemies,collision,camera.position,camera.front)){
                    hitMarker=.18f;
                    kills=0;
                    for(const auto& enemy:enemies) kills+=enemy.target.destroyed;
                }
                std::cout << "Shot | Ammo: " << combatWeapon.ammo << '/' << combatWeapon.reserve << '\n';
            }
            else if (combatEvent == combat::Weapon::Event::Empty) std::cout << "Empty - press R to reload.\n";
            else if (combatEvent == combat::Weapon::Event::ReloadStart) std::cout << "Reloading...\n";
            else if (combatEvent == combat::Weapon::Event::ReloadComplete)
                std::cout << "Reloaded | Ammo: " << combatWeapon.ammo << '/' << combatWeapon.reserve << '\n';

            const bool aiming=combatFocused && playerLife.alive() && !sprinting && combatWeapon.reloadLeft<=0 &&
                glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS;
            const float playerTravel=playerRespawned ? 0.f : glm::length(glm::vec2(camera.position.x-previousPosition.x,camera.position.z-previousPosition.z));
            if(playerLife.alive() && std::abs(collision.getVerticalVelocity())<.01f){
                stepTravel+=playerTravel;
                if(stepTravel>(sprinting?1.45f:1.22f)){
                    audio.play(sprinting?Cue::Run:Cue::Walk,crouchRequested?.32f:.65f);
                    stepTravel=0;
                }
            }
            bool louder=glfwGetKey(window,GLFW_KEY_EQUAL)==GLFW_PRESS;
            bool quieter=glfwGetKey(window,GLFW_KEY_MINUS)==GLFW_PRESS;
            if(inputActive && (louder||quieter) && !volumeKeyHeld){
                volume=std::clamp(volume+(louder?.1f:-.1f),0.f,1.f);menu.volume=volume;audio.setVolume(volume);
            }
            volumeKeyHeld=louder||quieter;
            weaponPose.update(gameDt,playerTravel,sprinting,aiming);
            bool currentN =
                glfwGetKey(window, GLFW_KEY_N)
                == GLFW_PRESS;

            if (inputActive && currentN && !previousN)
                normalMapping = !normalMapping;

            previousN = currentN;

            bool currentH =
                glfwGetKey(window, GLFW_KEY_H)
                == GLFW_PRESS;

            if (inputActive && currentH && !previousH)
                shadowsEnabled = !shadowsEnabled;

            previousH = currentH;

            // =================================
            // FPS COUNTER
            // =================================

            frameCount++;

            double elapsed =
                currentFrame - lastFPSUpdate;

            if (elapsed >= 1.0)
            {
                int fps = static_cast<int>(
                    frameCount / elapsed
                );

                std::string title="Frontline 1944";
                if(multiplayer)title+=" | "+lan.status;
                else if(menu.screen==Screen::Main)title+=" | Main menu";
                else if(menu.screen==Screen::Play)title+=" | Single player";
                if(menu.screen==Screen::Pause)title+=" | Paused";
                if(menu.screen==Screen::Settings)title+=" | Settings";
                if(menu.screen==Screen::Join)title+=" | Join LAN";
                if(menu.screen==Screen::Scores)title+=" | Scoreboard";
                if(menu.debug){
                    title+=" | FPS "+std::to_string(fps);
                    title+=normalMapping?" | Normals on":" | Normals off";
                    title+=shadowsEnabled?" | Shadows on":" | Shadows off";
                }

                glfwSetWindowTitle(
                    window, title.c_str()
                );

                frameCount = 0;
                lastFPSUpdate = currentFrame;
            }

            // =================================
            // PREPARE FRAME
            // =================================

            glViewport(0, 0, width, height);

            glClearColor(
                0.48f, 0.65f, 0.82f, 1.0f
            );

            glClear(
                GL_COLOR_BUFFER_BIT |
                GL_DEPTH_BUFFER_BIT
            );

            glm::mat4 view =
                camera.getViewMatrix();

            glm::mat4 projection =
                glm::perspective(
                    glm::radians(70.0f-18.f*weaponPose.aim),
                    static_cast<float>(width) / height,
                    0.1f, (150.0f * WORLD_SCALE)
                );

            // =================================
            // RENDER HDR SKY
            // =================================

            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);

            skyShader.use();

            setMatrix(
                skyShader.ID,
                "inverseProjection",
                glm::inverse(projection)
            );

            glm::mat3 inverseViewRotation =
                glm::transpose(glm::mat3(view));

            glUniformMatrix3fv(
                glGetUniformLocation(
                    skyShader.ID,
                    "inverseViewRotation"
                ),
                1, GL_FALSE,
                glm::value_ptr(inverseViewRotation)
            );

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, skyTexture);

            glBindVertexArray(skyVAO);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);

            glDepthMask(GL_TRUE);
            glEnable(GL_DEPTH_TEST);

            // =================================
            // ENVIRONMENT SHADER
            // =================================

            shader.use();

            setMatrix(shader.ID, "view", view);

            setMatrix(
                shader.ID,
                "projection",
                projection
            );

            setVector(
                shader.ID,
                "cameraPosition",
                camera.position
            );

            setFloat(
                shader.ID,
                "normalStrength",
                normalMapping ? normalStrength : 0.0f
            );

            setInt(
                shader.ID,
                "shadowsEnabled",
                shadowsEnabled ? 1 : 0
            );

            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, depthMap);

            glActiveTexture(GL_TEXTURE0);

            // =================================
            // RENDER GROUND
            // =================================

            setMatrix(
                shader.ID,
                "model",
                glm::mat4(1.0f)
            );

            setVector(
                shader.ID, "tint", glm::vec3(1)
            );

            bindMaterialMaps(
                shader.ID,
                groundMaterial.diffuse,
                materials
            );

            ground.draw();

            // =================================
            // RENDER HOUSES
            // =================================

            for (const auto& placement : village)
            {
                setMatrix(
                    shader.ID,
                    "model",
                    getHouseModel(placement)
                );

                if (placement.plaster)
                    plasterHouse.draw(
                        shader.ID, materials
                    );
                else
                    stoneHouse.draw(
                        shader.ID, materials
                    );
            }

            // =================================
            // RENDER CHURCH
            // =================================

            setMatrix(
                shader.ID,
                "model",
                churchModel
            );

            if (!world.has("church")) church.draw(shader.ID, materials);

            // =================================
            // RENDER FOUNTAIN
            // =================================

            setMatrix(
                shader.ID,
                "model",
                fountainModel
            );

            if (!world.has("fountain")) fountain.draw(shader.ID, materials);

            // =================================
            // RENDER ENVIRONMENTAL PROPS
            // =================================

            setMatrix(
                shader.ID,
                "model",
                propsModel
            );

            props.draw(shader.ID, materials);

            setMatrix(
                shader.ID,
                "model",
                glm::mat4(1.0f)
            );

            scenery.draw(shader.ID, materials);
            world.draw(shader.ID);

            world.drawWater(
                shader.ID,
                static_cast<float>(glfwGetTime())
            );

            // Camera-space weapon pass, after the complete world scene.
            if(!multiplayer && menu.screen!=Screen::Main && menu.screen!=Screen::Join)for(const auto& enemy:enemies)
                combatDisplay.drawEnemy(projection*view,enemy.center,enemy.target,enemy.yaw,enemy.pose);
            if(lan.connected()){
                const auto& other=lan.remote();
                float height=other.eyeHeight+.1f;
                glm::vec3 center=lan.remoteEye+glm::vec3(0,height*.5f-other.eyeHeight,0);
                combat::Target body;body.health=other.life.health;
                combatDisplay.drawEnemy(projection*view,center,body,glm::radians(90.f-lan.remoteYaw),remotePose,height);
            }
            if(playing && playerLife.alive()){
                auto model=weaponPose.transform(combatWeapon.kick,combatWeapon.reloadPose());
                firstPersonWeapon.draw(width,height,model);
                combatDisplay.drawHands(width,height,model);
                combatDisplay.drawMuzzleFlash(width,height,model,combatWeapon.kick);
            }
            if(playing)overlay.combat(combatWeapon,playerLife,weaponPose,kills,hitMarker);
            if(!playing)menu.draw(overlay);
            if(menu.screen==Screen::Scores || (playing && glfwGetKey(window,GLFW_KEY_TAB)==GLFW_PRESS))
                menu.scores(overlay,lan,kills,playerLife.deaths,multiplayer);
            if(multiplayer && !lan.connected() && playing)overlay.centered(38,lan.status,2,glm::vec4(1,.86f,.55f,1));
            overlay.flush();
            glfwSwapBuffers(window);
        }

        // =====================================
        // RESOURCE CLEANUP
        // =====================================

        stoneHouse.destroy();
        plasterHouse.destroy();

        church.destroy();
        fountain.destroy();

        props.destroy();
        scenery.destroy();
        world.destroy();
        ground.destroy();

        glDeleteVertexArrays(1, &skyVAO);
        glDeleteFramebuffers(1, &shadowFBO);

        glDeleteTextures(1, &depthMap);
        glDeleteTextures(1, &skyTexture);

        for (const auto& material : materials)
        {
            unsigned int textures[] = {
                material.diffuse,
                material.normal,
                material.roughness
            };

            glDeleteTextures(3, textures);
        }

        shader.destroy();
        skyShader.destroy();
        shadowShader.destroy();
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: "
                  << error.what() << '\n';

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}