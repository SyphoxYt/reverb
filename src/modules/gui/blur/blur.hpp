#pragma once
#include <modules/gui/namespace.hpp>

#include <modules/gui/gui.hpp>

namespace reverb::ui::blur {
    struct Shader {
        GLuint vertex = 0;
        GLuint fragment = 0;
        GLuint program = 0;

        geode::Result<std::string> compile(std::filesystem::path const& vertexPath, std::filesystem::path const& fragmentPath);
        geode::Result<std::string> link();
        void cleanup();
    };

    struct RenderTexture {
        GLuint fbo = 0;
        GLuint tex = 0;
        GLuint rbo = 0;

        void setup(GLsizei width, GLsizei height);
        void resize(GLsizei width, GLsizei height) const;
        void cleanup();
    };

    void init();
    void update(float dt);
    void toggle(bool enabled);
    void setExternalBlur(bool active, float multiplier = 1.0f);
    void cleanup(); // cleans up the shader and framebuffer objects (useful when reloading opengl context)
}

