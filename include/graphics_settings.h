#pragma once
// Graphics quality presets. Every value here changes real rendering work.
#include <string>

enum class GraphicsQuality { Low, High, Ultra };

struct GraphicsSettings
{
    GraphicsQuality quality = GraphicsQuality::High;

    int msaaSamples() const        { return quality == GraphicsQuality::Low ? 2 : (quality == GraphicsQuality::High ? 4 : 8); }
    int shadowMapSize() const      { return quality == GraphicsQuality::Low ? 2048 : 4096; }
    int shadowTaps() const         { return quality == GraphicsQuality::Low ? 4 : (quality == GraphicsQuality::High ? 12 : 24); }
    float shadowSoftness() const   { return quality == GraphicsQuality::Ultra ? 2.2f : 1.6f; }
    bool ssao() const              { return quality != GraphicsQuality::Low; }
    bool fullResolutionSSAO() const{ return quality == GraphicsQuality::Ultra; }
    bool bloom() const             { return quality != GraphicsQuality::Low; }
    bool dynamicShadows() const    { return quality != GraphicsQuality::Low; }
    bool detailTerrain() const     { return quality != GraphicsQuality::Low; }
    float sharpen() const          { return quality == GraphicsQuality::Ultra ? 0.35f : (quality == GraphicsQuality::High ? 0.2f : 0.0f); }
    int particleBudget() const     { return quality == GraphicsQuality::Low ? 250 : (quality == GraphicsQuality::High ? 900 : 1800); }

    std::string name() const
    {
        return quality == GraphicsQuality::Low ? "LOW" : (quality == GraphicsQuality::High ? "HIGH" : "ULTRA");
    }
};
