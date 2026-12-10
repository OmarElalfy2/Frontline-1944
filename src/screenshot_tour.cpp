#include "screenshot_tour.h"

#include <glad/gl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#if __has_include(<stb/stb_image_write.h>)
#include <stb/stb_image_write.h>
#else
#include <stb_image_write.h>
#endif

ScreenshotTour::ScreenshotTour(std::string outputFolder) : folder(std::move(outputFolder))
{
    if (folder.empty()) return;
    std::filesystem::create_directories(folder);
    shots = {
        {"01_main_menu",           {0, 1.75f, 23},   -90, -4, true},
        {"02_village_overview",    {0, 13.0f, 26},   -90, -22},
        {"03_fountain_square",     {-6, 1.75f, 9},   -56, -4},
        {"04_residential_street",  {15.6f, 1.75f, 21}, -90, -1},
        {"05_destroyed_district",  {9, 1.75f, -6},   -42, 2},
        {"06_ground_materials",    {2, 1.75f, 5},    -120, -48},
        {"07_soldier",             {0, 1.75f, 0},    0, 0, false, true},
        {"08_first_person_weapon", {-3, 1.75f, 15},  -100, -2},
        {"09_smoke_effects",       {4, 1.75f, -1},   -52, 9},
        {"10_church_plaza",        {0, 1.75f, -7},   -90, 6},
        {"11_outskirts",           {-22, 9.0f, 24},  -55, -14},
    };
    // Weapon close-ups: same viewpoint so the states can be compared.
    auto weapon = [&](std::string name, glm::vec3 position, float yaw, float pitch)
    {
        TourShot shot{name, position, yaw, pitch};
        shots.push_back(shot);
        return &shots.back();
    };
    weapon("12_weapon_idle", {4, 1.75f, -1}, -52, 2);
    weapon("13_weapon_aim", {4, 1.75f, -1}, -52, 2)->aim = true;
    weapon("14_weapon_move", {4, 1.75f, -1}, -52, 2)->move = true;
    weapon("15_weapon_sprint", {4, 1.75f, -1}, -52, 2)->sprint = true;
    weapon("16_weapon_reload", {4, 1.75f, -1}, -52, 2)->reload = true;
    weapon("17_weapon_fire", {4, 1.75f, -1}, -52, 2)->fire = true;
    weapon("18_weapon_shade", {18.5f, 1.75f, 9}, -100, 0);
    weapon("19_weapon_low_sun_side", {-6, 1.75f, 9}, 150, -6);
    TourShot third{"20_third_person_rifle", {0, 1.75f, 0}, 0, 0, false, true};
    shots.push_back(third);
}

bool ScreenshotTour::frameDone(int width, int height, float frameSeconds)
{
    if (!active()) return true;
    ++frame;
    const int warmup = index == 0 ? 240 : 90;   // let particles fill the air first
    if (frame > warmup - 40) { timeSum += frameSeconds; ++timedFrames; }
    if (frame < warmup) return false;

    // The window framebuffer is multisampled, so resolve it into a plain
    // framebuffer before reading the pixels.
    GLuint fbo = 0, color = 0;
    glGenFramebuffers(1, &fbo);
    glGenRenderbuffers(1, &color);
    glBindRenderbuffer(GL_RENDERBUFFER, color);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteRenderbuffers(1, &color);
    glDeleteFramebuffers(1, &fbo);

    stbi_flip_vertically_on_write(1);   // OpenGL rows start at the bottom
    std::string path = folder + "/" + shots[index].name + ".png";
    stbi_write_png(path.c_str(), width, height, 3, pixels.data(), width * 3);

    double milliseconds = timedFrames ? 1000.0 * timeSum / timedFrames : 0.0;
    std::string line = shots[index].name + "  " + std::to_string(milliseconds) + " ms/frame (" +
                       std::to_string(milliseconds > 0 ? 1000.0 / milliseconds : 0.0) + " FPS)";
    std::cout << "Screenshot: " << path << " | " << line << std::endl;
    report += line + "\n";

    ++index;
    frame = 0;
    timeSum = 0;
    timedFrames = 0;
    if (!active())
    {
        std::ofstream(folder + "/performance.txt") << report;
        return true;
    }
    return false;
}
