#include "post_process.h"

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace
{
// Creates a 2D texture suitable for a framebuffer attachment.
unsigned int makeTexture(int width, int height, GLenum internalFormat, GLenum format, GLenum type)
{
    unsigned int id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return id;
}

unsigned int makeFramebuffer(unsigned int color, unsigned int depth)
{
    unsigned int fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    if (color)
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    else
    {
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
    }
    if (depth)
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Post-process framebuffer incomplete");
    return fbo;
}

void setTexture(unsigned int program, const char* name, int unit, unsigned int texture)
{
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(glGetUniformLocation(program, name), unit);
}
}

PostProcess::PostProcess()
{
    ssaoShader = std::make_unique<Shader>("shaders/fullscreen.vert", "shaders/ssao.frag");
    ssaoBlurShader = std::make_unique<Shader>("shaders/fullscreen.vert", "shaders/ssao_blur.frag");
    brightShader = std::make_unique<Shader>("shaders/fullscreen.vert", "shaders/bloom_bright.frag");
    blurShader = std::make_unique<Shader>("shaders/fullscreen.vert", "shaders/bloom_blur.frag");
    compositeShader = std::make_unique<Shader>("shaders/fullscreen.vert", "shaders/composite.frag");
    glGenVertexArrays(1, &emptyVAO);
}

PostProcess::~PostProcess()
{
    release();
    if (emptyVAO) glDeleteVertexArrays(1, &emptyVAO);
    for (auto* shader : {ssaoShader.get(), ssaoBlurShader.get(), brightShader.get(),
                         blurShader.get(), compositeShader.get()})
        if (shader) shader->destroy();
}

void PostProcess::release()
{
    unsigned int framebuffers[] = {msaaFBO, resolvedFBO, depthCopyFBO, ssaoFBO, ssaoBlurFBO, bloomFBO[0], bloomFBO[1]};
    unsigned int textures[] = {resolvedColor, resolvedDepth, depthCopyTexture, ssaoTexture,
                               ssaoBlurTexture, bloomTexture[0], bloomTexture[1]};
    unsigned int renderbuffers[] = {msaaColor, msaaDepth};
    glDeleteFramebuffers(7, framebuffers);
    glDeleteTextures(7, textures);
    glDeleteRenderbuffers(2, renderbuffers);
    msaaFBO = resolvedFBO = depthCopyFBO = ssaoFBO = ssaoBlurFBO = bloomFBO[0] = bloomFBO[1] = 0;
    resolvedColor = resolvedDepth = depthCopyTexture = ssaoTexture = ssaoBlurTexture = 0;
    bloomTexture[0] = bloomTexture[1] = msaaColor = msaaDepth = 0;
    width = height = 0;
}

void PostProcess::prepare(int newWidth, int newHeight, const GraphicsSettings& newSettings)
{
    if (newWidth == width && newHeight == height && newSettings.quality == settings.quality)
        return;

    release();
    width = newWidth;
    height = newHeight;
    settings = newSettings;

    // Clamp MSAA to what the GPU supports.
    GLint maxSamples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    samples = std::min(settings.msaaSamples(), static_cast<int>(maxSamples));

    // Multisampled HDR scene buffer (renderbuffers: we never sample them directly).
    if (samples > 1)
    {
        glGenRenderbuffers(1, &msaaColor);
        glBindRenderbuffer(GL_RENDERBUFFER, msaaColor);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA16F, width, height);
        glGenRenderbuffers(1, &msaaDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, msaaDepth);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, width, height);
        glGenFramebuffers(1, &msaaFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, msaaFBO);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColor);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msaaDepth);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("MSAA HDR framebuffer incomplete");
    }

    // Resolved (single-sample) colour + depth that the post passes can read.
    resolvedColor = makeTexture(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
    resolvedDepth = makeTexture(width, height, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_FLOAT);
    glBindTexture(GL_TEXTURE_2D, resolvedDepth);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    resolvedFBO = makeFramebuffer(resolvedColor, resolvedDepth);

    // A copy of the depth buffer that particles and SSAO can sample while
    // the real depth buffer is still attached for depth testing.
    depthCopyTexture = makeTexture(width, height, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_FLOAT);
    glBindTexture(GL_TEXTURE_2D, depthCopyTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    depthCopyFBO = makeFramebuffer(0, depthCopyTexture);

    int ssaoDivisor = settings.fullResolutionSSAO() ? 1 : 2;
    ssaoWidth = std::max(1, width / ssaoDivisor);
    ssaoHeight = std::max(1, height / ssaoDivisor);
    ssaoTexture = makeTexture(ssaoWidth, ssaoHeight, GL_R8, GL_RED, GL_UNSIGNED_BYTE);
    ssaoFBO = makeFramebuffer(ssaoTexture, 0);
    ssaoBlurTexture = makeTexture(ssaoWidth, ssaoHeight, GL_R8, GL_RED, GL_UNSIGNED_BYTE);
    ssaoBlurFBO = makeFramebuffer(ssaoBlurTexture, 0);

    bloomWidth = std::max(1, width / 2);
    bloomHeight = std::max(1, height / 2);
    for (int i = 0; i < 2; ++i)
    {
        bloomTexture[i] = makeTexture(bloomWidth, bloomHeight, GL_RGBA16F, GL_RGBA, GL_FLOAT);
        bloomFBO[i] = makeFramebuffer(bloomTexture[i], 0);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    std::cout << "Post-process: " << width << "x" << height << " HDR, MSAA " << samples
              << "x, SSAO " << (settings.ssao() ? "on" : "off")
              << ", bloom " << (settings.bloom() ? "on" : "off")
              << " (" << settings.name() << ")\n";
}

void PostProcess::beginScene()
{
    glBindFramebuffer(GL_FRAMEBUFFER, samples > 1 ? msaaFBO : resolvedFBO);
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void PostProcess::resolveScene()
{
    // Average the MSAA samples into ordinary textures.
    if (samples > 1)
    {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msaaFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolvedFBO);
        glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, resolvedFBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, depthCopyFBO);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);

    // Particles are drawn next, into the resolved buffer.
    glBindFramebuffer(GL_FRAMEBUFFER, resolvedFBO);
    glViewport(0, 0, width, height);
}

void PostProcess::drawFullscreen()
{
    glBindVertexArray(emptyVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void PostProcess::finish(const glm::mat4& projection, float exposure, float damageFlash)
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDepthMask(GL_FALSE);

    // ---- SSAO -----------------------------------------------------------
    if (settings.ssao())
    {
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);
        glViewport(0, 0, ssaoWidth, ssaoHeight);
        ssaoShader->use();
        unsigned int id = ssaoShader->ID;
        setTexture(id, "depthTexture", 0, depthCopyTexture);
        glm::mat4 inverseProjection = glm::inverse(projection);
        glUniformMatrix4fv(glGetUniformLocation(id, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(id, "inverseProjection"), 1, GL_FALSE, glm::value_ptr(inverseProjection));
        glUniform1f(glGetUniformLocation(id, "radius"), 0.85f);
        glUniform1f(glGetUniformLocation(id, "intensity"), 1.6f);
        drawFullscreen();

        glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFBO);
        ssaoBlurShader->use();
        setTexture(ssaoBlurShader->ID, "ssaoTexture", 0, ssaoTexture);
        drawFullscreen();
    }

    // ---- Bloom ----------------------------------------------------------
    if (settings.bloom())
    {
        glViewport(0, 0, bloomWidth, bloomHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO[0]);
        brightShader->use();
        setTexture(brightShader->ID, "sceneTexture", 0, resolvedColor);
        glUniform1f(glGetUniformLocation(brightShader->ID, "threshold"), 2.2f);
        drawFullscreen();

        blurShader->use();
        for (int pass = 0; pass < 4; ++pass)
        {
            bool horizontal = pass % 2 == 0;
            glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO[horizontal ? 1 : 0]);
            setTexture(blurShader->ID, "image", 0, bloomTexture[horizontal ? 0 : 1]);
            glUniform2f(glGetUniformLocation(blurShader->ID, "direction"), horizontal ? 1.f : 0.f, horizontal ? 0.f : 1.f);
            drawFullscreen();
        }
    }

    // ---- Composite into the window ---------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    compositeShader->use();
    unsigned int id = compositeShader->ID;
    setTexture(id, "sceneTexture", 0, resolvedColor);
    setTexture(id, "ssaoTexture", 1, ssaoBlurTexture);
    setTexture(id, "bloomTexture", 2, bloomTexture[0]);
    glUniform1i(glGetUniformLocation(id, "aoEnabled"), settings.ssao());
    glUniform1i(glGetUniformLocation(id, "bloomEnabled"), settings.bloom());
    glUniform1f(glGetUniformLocation(id, "bloomStrength"), 0.07f);
    glUniform1f(glGetUniformLocation(id, "exposure"), exposure);
    glUniform1f(glGetUniformLocation(id, "sharpen"), settings.sharpen());
    glUniform1f(glGetUniformLocation(id, "damageFlash"), damageFlash);
    drawFullscreen();

    // Leave a clean state for the viewmodel and HUD passes.
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glClear(GL_DEPTH_BUFFER_BIT);
}
