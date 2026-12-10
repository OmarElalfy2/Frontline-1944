#pragma once
// Automatic screenshot tour (--screenshots <folder>).
// Moves the camera through fixed viewpoints, waits for effects to settle,
// saves a PNG of each view and records the average frame time. Used to
// verify the graphics and measure performance without manual play.
#include <glm/glm.hpp>
#include <string>
#include <vector>

struct TourShot
{
    std::string name;
    glm::vec3 position;     // unscaled village plan coordinates, y = eye height
    float yaw, pitch;
    bool menu = false;      // show the main menu instead of gameplay
    bool lookAtEnemy = false;
    // Forced first-person weapon states (visual only).
    bool aim = false, move = false, sprint = false, reload = false, fire = false;
};

class ScreenshotTour
{
public:
    explicit ScreenshotTour(std::string outputFolder);
    bool active() const { return !folder.empty() && index < static_cast<int>(shots.size()); }
    const TourShot& current() const { return shots[index]; }
    // Call once per rendered frame, after drawing and before swapping buffers.
    // Returns true when the tour has finished.
    bool frameDone(int width, int height, float frameSeconds);

private:
    std::string folder;
    std::vector<TourShot> shots;
    int index = 0, frame = 0;
    double timeSum = 0.0;
    int timedFrames = 0;
    std::string report;
};
