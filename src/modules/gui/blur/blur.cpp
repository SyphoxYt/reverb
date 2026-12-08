#include <modules/gui/namespace.hpp>
#include "blur.hpp"

#include <modules/config/config.hpp>
#include <modules/gui/theming/manager.hpp>

// Recreate the capture targets after context or display changes.

#ifdef GEODE_IS_DESKTOP

#include <Geode/loader/Setting.hpp>
#include <Geode/modify/CCEGLViewProtocol.hpp>
#include <Geode/modify/CCEGLView.hpp>

#include <imgui-cocos.hpp>
#include <cmath>
#include <memory>
#include <numbers>
#include <utils.hpp>
#include <modules/utils/VMTHooker.hpp>
#include <modules/gui/cocos/cocos.hpp>

namespace reverb::ui::blur {

    RenderTexture ppRt0;
    RenderTexture ppRt1;
    GLuint ppVao = 0;
    GLuint ppVbo = 0;
    Shader ppShader;
    GLint ppShaderFast = 0;
    GLint ppShaderFirst = 0;
    GLint ppShaderRadius = 0;
    GLsizei ppWidth = 0;
    GLsizei ppHeight = 0;

    float blurTimer = 0.f;
    float blurProgress = 0.f;
    bool externalBlurActive = false;
    float externalBlurMultiplier = 1.0f;

    geode::Result<std::string> Shader::compile(std::filesystem::path const& vertexPath, std::filesystem::path const& fragmentPath) {
        auto vertexSource = geode::utils::file::readString(vertexPath);

        if (!vertexSource)
            return geode::Err("failed to read vertex shader at path {}: {}", vertexPath, std::move(vertexSource).unwrapErr());

        auto fragmentSource = geode::utils::file::readString(fragmentPath);
        if (!fragmentSource)
            return geode::Err("failed to read fragment shader at path {}: {}", fragmentPath, std::move(fragmentSource).unwrapErr());

        auto getShaderLog = [](GLuint id) -> std::string {
            GLint length, written;
            glGetShaderiv(id, GL_INFO_LOG_LENGTH, &length);

            if (length <= 0)
                return "";

            auto stuff = std::make_unique<char[]>(length + 1);
            glGetShaderInfoLog(id, length, &written, stuff.get());
            std::string result(stuff.get());

            return result;
        };
        GLint res;

        vertex = glCreateShader(GL_VERTEX_SHADER);
        auto oglSucks = vertexSource.unwrap();
        auto oglSucksP = oglSucks.c_str();
        glShaderSource(vertex, 1, &oglSucksP, nullptr);
        glCompileShader(vertex);
        auto vertexLog = getShaderLog(vertex);

        glGetShaderiv(vertex, GL_COMPILE_STATUS, &res);
        if (!res) {
            glDeleteShader(vertex);
            vertex = 0;
            return geode::Err("vertex shader compilation failed:\n{}", vertexLog);
        }

        fragment = glCreateShader(GL_FRAGMENT_SHADER);
        oglSucks = fragmentSource.unwrap();
        oglSucksP = oglSucks.c_str();
        glShaderSource(fragment, 1, &oglSucksP, nullptr);
        glCompileShader(fragment);
        auto fragmentLog = getShaderLog(fragment);

        glGetShaderiv(fragment, GL_COMPILE_STATUS, &res);
        if (!res) {
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            vertex = 0;
            fragment = 0;
            return geode::Err("fragment shader compilation failed:\n{}", fragmentLog);
        }

        program = glCreateProgram();
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);

        return geode::Ok(fmt::format(
            "shader compilation successful. logs:\nvert:\n{}\nfrag:\n{}",
            vertexLog, fragmentLog
        ));
    }

    geode::Result<std::string> Shader::link() {
        if (!vertex)
            return geode::Err("vertex shader not compiled");
        if (!fragment)
            return geode::Err("fragment shader not compiled");

        auto getProgramLog = [](GLuint id) -> std::string {
            GLint length, written;
            glGetProgramiv(id, GL_INFO_LOG_LENGTH, &length);

            if (length <= 0)
                return "";

            auto stuff = std::make_unique<char[]>(length + 1);
            glGetProgramInfoLog(id, length, &written, stuff.get());
            std::string result(stuff.get());

            return result;
        };
        GLint res;

        glLinkProgram(program);
        auto programLog = getProgramLog(program);

        glDeleteShader(vertex);
        glDeleteShader(fragment);
        vertex = 0;
        fragment = 0;

        glGetProgramiv(program, GL_LINK_STATUS, &res);
        if (!res) {
            glDeleteProgram(program);
            program = 0;
            return geode::Err("shader link failed:\n{}", programLog);
        }

        return geode::Ok(fmt::format("shader link successful. log:\n{}", programLog));
    }

    void Shader::cleanup() {
        if (program)
            glDeleteProgram(program);

        program = 0;
    }

    void RenderTexture::setup(GLsizei width, GLsizei height) {
        GLint drawFbo = 0;
        GLint readFbo = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);

        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);

        glGenRenderbuffers(1, &rbo);
        glBindRenderbuffer(GL_RENDERBUFFER, rbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            geode::log::error("Blur framebuffer is incomplete; disabling the blur render target.");

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
    }

    void RenderTexture::resize(GLsizei width, GLsizei height) const {
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glBindTexture(GL_TEXTURE_2D, 0);

        glBindRenderbuffer(GL_RENDERBUFFER, rbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    }

    void RenderTexture::cleanup() {
        if (fbo) glDeleteFramebuffers(1, &fbo);
        if (tex) glDeleteTextures(1, &tex);
        if (rbo) glDeleteRenderbuffers(1, &rbo);
        fbo = 0;
        tex = 0;
        rbo = 0;
    }

    void setupPostProcess() {
        if (utils::shouldUseLegacyDraw()) return;

        auto* view = cocos2d::CCDirector::get()->getOpenGLView();
        if (!view) {
            geode::log::warn("Blur setup deferred: no OpenGL view is available yet");
            return;
        }
        auto const frameSize = view->getFrameSize();
        auto const displayFactor = geode::utils::getDisplayFactor();
        // A half-resolution target keeps the separable blur inexpensive while
        // still covering the full scene. The final pass is upsampled to the
        // saved game viewport, so this does not crop or move the image.
        auto const width = std::max<GLsizei>(1, static_cast<GLsizei>(std::lround(frameSize.width * displayFactor * 0.5f)));
        auto const height = std::max<GLsizei>(1, static_cast<GLsizei>(std::lround(frameSize.height * displayFactor * 0.5f)));
        if (width <= 0 || height <= 0) {
            geode::log::warn("Blur setup deferred: invalid render target size {}x{}", width, height);
            return;
        }

        auto size = cocos2d::CCSize{static_cast<float>(width), static_cast<float>(height)};
        ppWidth = width;
        ppHeight = height;
        ppRt0.setup((GLsizei)size.width, (GLsizei)size.height);
        ppRt1.setup((GLsizei)size.width, (GLsizei)size.height);

        GLfloat ppVertices[] = {
            // positions   // texCoords
            -1.0f,  1.0f,  0.0f, 1.0f,
            -1.0f, -1.0f,  0.0f, 0.0f,
             1.0f, -1.0f,  1.0f, 0.0f,

            -1.0f,  1.0f,  0.0f, 1.0f,
             1.0f, -1.0f,  1.0f, 0.0f,
             1.0f,  1.0f,  1.0f, 1.0f
        };
        glGenVertexArrays(1, &ppVao);
        glGenBuffers(1, &ppVbo);
        glBindVertexArray(ppVao);
        glBindBuffer(GL_ARRAY_BUFFER, ppVbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(ppVertices), &ppVertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)(2 * sizeof(GLfloat)));
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        auto vertexPath = geode::Mod::get()->getResourcesDir() / "pp-vert.glsl";
        auto fragmentPath = geode::Mod::get()->getResourcesDir() / "pp-frag.glsl";

        auto res = ppShader.compile(vertexPath, fragmentPath);
        if (!res) return geode::log::error("Failed to compile shader: {}", res.unwrapErr());
        // log::info("{}", res.unwrap());

        glBindAttribLocation(ppShader.program, 0, "aPosition");
        glBindAttribLocation(ppShader.program, 1, "aTexCoords");

        auto res2 = ppShader.link();
        if (!res2) return geode::log::error("Failed to link shader: {}", res2.unwrapErr());
        // log::info("{}", res.unwrap());

        cocos2d::ccGLUseProgram(ppShader.program);
        glUniform1i(glGetUniformLocation(ppShader.program, "screen"), 0);
        glUniform2f(glGetUniformLocation(ppShader.program, "screenSize"), size.width, size.height);
        ppShaderFast = glGetUniformLocation(ppShader.program, "fast");
        ppShaderFirst = glGetUniformLocation(ppShader.program, "first");
        ppShaderRadius = glGetUniformLocation(ppShader.program, "radius");
    }

    void cleanupPostProcess() {
        ppRt0.cleanup();
        ppRt1.cleanup();

        if (ppVao)
            glDeleteVertexArrays(1, &ppVao);
        if (ppVbo)
            glDeleteBuffers(1, &ppVbo);
        ppVao = 0;
        ppVbo = 0;

        ppShader.cleanup();
        ppShaderFast = 0;
        ppShaderFirst = 0;
        ppShaderRadius = 0;
        ppWidth = 0;
        ppHeight = 0;
    }

    // hook time yippee

    void CCSceneVisit(auto& original, cocos2d::CCScene* self) {
        if (ppShader.program == 0 || blurProgress == 0.f)
            return original(self);

        // Keep the existing easing and let the theme's radius control the final
        // blur strength (the setting used to be parsed but ignored).
        float blur = 0.05f * ThemeManager::get()->getBlurRadius() * externalBlurMultiplier *
            (1.f - std::cos(static_cast<float>(std::numbers::pi) * blurProgress)) * 0.5f;
        if (blur == 0.f)
            return original(self);

        GLint drawFbo = 0;
        GLint readFbo = 0;
        GLint viewport[4] = {};
        GLint previousProgram = 0;
        GLint previousVao = 0;
        GLint previousArrayBuffer = 0;
        GLint previousActiveTexture = 0;
        GLint previousTexture = 0;
        GLboolean previousColorMask[4] = {};
        GLint previousBlendSrcRgb = 0, previousBlendDstRgb = 0;
        GLint previousBlendSrcAlpha = 0, previousBlendDstAlpha = 0;
        GLint previousBlendEquationRgb = 0, previousBlendEquationAlpha = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousArrayBuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGetBooleanv(GL_COLOR_WRITEMASK, previousColorMask);
        glGetIntegerv(GL_BLEND_SRC_RGB, &previousBlendSrcRgb);
        glGetIntegerv(GL_BLEND_DST_RGB, &previousBlendDstRgb);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &previousBlendSrcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &previousBlendDstAlpha);
        glGetIntegerv(GL_BLEND_EQUATION_RGB, &previousBlendEquationRgb);
        glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &previousBlendEquationAlpha);
        bool const blendWasEnabled = glIsEnabled(GL_BLEND);
        bool const depthWasEnabled = glIsEnabled(GL_DEPTH_TEST);
        bool const stencilWasEnabled = glIsEnabled(GL_STENCIL_TEST);
        bool const scissorWasEnabled = glIsEnabled(GL_SCISSOR_TEST);

        auto restoreState = [&] {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
            glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
            glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
            glColorMask(previousColorMask[0], previousColorMask[1], previousColorMask[2], previousColorMask[3]);
            glBlendFuncSeparate(previousBlendSrcRgb, previousBlendDstRgb,
                                previousBlendSrcAlpha, previousBlendDstAlpha);
            glBlendEquationSeparate(previousBlendEquationRgb, previousBlendEquationAlpha);
            (blendWasEnabled ? glEnable : glDisable)(GL_BLEND);
            (depthWasEnabled ? glEnable : glDisable)(GL_DEPTH_TEST);
            (stencilWasEnabled ? glEnable : glDisable)(GL_STENCIL_TEST);
            (scissorWasEnabled ? glEnable : glDisable)(GL_SCISSOR_TEST);
            glBindVertexArray(static_cast<GLuint>(previousVao));
            glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousArrayBuffer));
            glActiveTexture(static_cast<GLenum>(previousActiveTexture));
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
            cocos2d::ccGLUseProgram(static_cast<GLuint>(previousProgram));
        };

        // The scene may have left scissor, depth testing, or an unusual viewport
        // active. Those states can clip the capture or make the full-screen quad
        // disappear, so render both filter passes with a known GL state and put
        // the game's state back exactly as it was afterward.
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        glBindFramebuffer(GL_FRAMEBUFFER, ppRt0.fbo);
        glViewport(0, 0, ppWidth, ppHeight);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        original(self);

        glBindVertexArray(ppVao);
        cocos2d::ccGLUseProgram(ppShader.program);
        glUniform1i(ppShaderFast, true);
        glUniform1f(ppShaderRadius, blur);

        glBindFramebuffer(GL_FRAMEBUFFER, ppRt1.fbo);
        glViewport(0, 0, ppWidth, ppHeight);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        glUniform1i(ppShaderFirst, GL_TRUE);
        glBindTexture(GL_TEXTURE_2D, ppRt0.tex);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

        glUniform1i(ppShaderFirst, GL_FALSE);
        glBindTexture(GL_TEXTURE_2D, ppRt1.tex);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        restoreState();
    }

    class $modify(BlurCCEGLVPHook, cocos2d::CCEGLViewProtocol) {
        void setFrameSize(float width, float height) override {
            CCEGLViewProtocol::setFrameSize(width, height);

            auto* view = cocos2d::CCDirector::get()->getOpenGLView();
            if (!view || ppRt0.fbo == 0 || ppRt1.fbo == 0)
                return;

            // The post-process targets are allocated in drawable pixels, not
            // logical window coordinates. Keep resize and initial allocation
            // on the same scale or the blur samples a cropped framebuffer.
            auto const frame = view->getFrameSize();
            auto const factor = geode::utils::getDisplayFactor();
            auto const pixelWidth = std::max<GLsizei>(1, static_cast<GLsizei>(std::lround(frame.width * factor * 0.5f)));
            auto const pixelHeight = std::max<GLsizei>(1, static_cast<GLsizei>(std::lround(frame.height * factor * 0.5f)));
            if (pixelWidth <= 0 || pixelHeight <= 0)
                return;

            ppRt0.resize(pixelWidth, pixelHeight);
            ppRt1.resize(pixelWidth, pixelHeight);
            ppWidth = pixelWidth;
            ppHeight = pixelHeight;
            if (ppShader.program != 0) {
                GLint previousProgram = 0;
                glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
                cocos2d::ccGLUseProgram(ppShader.program);
                glUniform2f(glGetUniformLocation(ppShader.program, "screenSize"),
                            static_cast<float>(pixelWidth), static_cast<float>(pixelHeight));
                cocos2d::ccGLUseProgram(static_cast<GLuint>(previousProgram));
            }
        }
    };

    #ifdef GEODE_IS_WINDOWS
    class $modify(BlurCCEGLVHook, cocos2d::CCEGLView) {
        void toggleFullScreen(bool value, bool borderless, bool fix) {
            cleanupPostProcess();
            CCEGLView::toggleFullScreen(value, borderless, fix);
            setupPostProcess();
        }
    };
    #endif

    void init() {
        geode::listenForSettingChanges<bool>("legacy-render", [](bool value) {
            geode::queueInMainThread(cleanup);
        });
        geode::queueInMainThread(cleanup);

        auto tm = ThemeManager::get();
        toggle(tm->getBlurEnabled());
    }

    void setExternalBlur(bool active, float multiplier) {
        externalBlurActive = active;
        externalBlurMultiplier = active ? std::clamp(multiplier, 0.f, 2.0f) : 1.0f;
    }

    void update(float) {
        auto tm = ThemeManager::get();
        bool allowExternalBlur = externalBlurActive && externalBlurMultiplier > 0.01f;
        if (!allowExternalBlur && (!tm->getBlurEnabled() || tm->getRenderer() == RendererType::Cocos2d)) {
            blurProgress = 0.f;
            blurTimer = 0.f;
            return;
        }
        auto duration = tm->getBlurSpeed();
        auto toggled = Engine::get().isToggled() || externalBlurActive;

        auto deltaTimeMod = utils::get<cocos2d::CCDirector>()->getActualDeltaTime();
        blurTimer += toggled ? deltaTimeMod : -deltaTimeMod;
        blurTimer = std::clamp(blurTimer, 0.f, duration);

        if (!allowExternalBlur && (!tm->getBlurEnabled() || tm->getRenderer() == RendererType::Cocos2d)) {
            blurProgress = 0.f;
            return;
        }
        if (allowExternalBlur && !tm->getBlurEnabled()) {
            toggle(true);
        }

        if (duration == 0.f) blurProgress = toggled ? 1.f : 0.f;
        else blurProgress = blurTimer / duration;
    }

    void toggle(bool enabled) {
        utils::VMTHooker<&cocos2d::CCNode::visit, cocos2d::CCScene>::get()
            .toggleHook(CCSceneVisit, enabled);
    }

    void cleanup() {
        cleanupPostProcess();
        setupPostProcess();
    }
}

#else

namespace reverb::ui::blur {

    void init() {}

    void update(float) {}

    void toggle(bool) {}

    void cleanup() {}

}

#endif
