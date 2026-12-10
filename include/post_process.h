#pragma once
// HDR rendering and post-processing.
//
//  1. The 3D world is drawn into a multisampled floating-point framebuffer
//     (RGBA16F), so colours brighter than 1.0 are kept (HDR).
//  2. The MSAA image is resolved into normal textures (colour + depth).
//  3. SSAO, bloom and the final tone-mapping composite read those textures
//     and write the finished image to the window.
#include "graphics_settings.h"
#include "shader.h"
#include <glm/glm.hpp>
#include <memory>

class PostProcess
{
public:
    PostProcess();
    ~PostProcess();

    // (Re)creates every framebuffer when the window size or preset changes.
    void prepare(int width, int height, const GraphicsSettings& settings);

    void beginScene();          // bind the HDR framebuffer and clear it
    void resolveScene();        // MSAA -> textures; leaves the resolved buffer bound
    unsigned int depthCopy() const { return depthCopyTexture; }

    // SSAO + bloom + tone mapping into the default framebuffer (the window).
    void finish(const glm::mat4& projection, float exposure, float damageFlash);

private:
    int width = 0, height = 0, samples = 0;
    GraphicsSettings settings;

    unsigned int msaaFBO = 0, msaaColor = 0, msaaDepth = 0;
    unsigned int resolvedFBO = 0, resolvedColor = 0, resolvedDepth = 0;
    unsigned int depthCopyFBO = 0, depthCopyTexture = 0;
    unsigned int ssaoFBO = 0, ssaoTexture = 0, ssaoBlurFBO = 0, ssaoBlurTexture = 0;
    unsigned int bloomFBO[2] = {0, 0}, bloomTexture[2] = {0, 0};
    unsigned int emptyVAO = 0;
    int ssaoWidth = 0, ssaoHeight = 0, bloomWidth = 0, bloomHeight = 0;

    std::unique_ptr<Shader> ssaoShader, ssaoBlurShader, brightShader, blurShader, compositeShader;

    void release();
    void drawFullscreen();
};
