#include "Label.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include <modules/config/config.hpp>
#include <modules/labels/variables.hpp>
#include <hacks/Global/SafeMode.hpp>
#include "LabelContainer.hpp"

namespace reverb::hacks::Labels {
    namespace {
        class RoundedImageSprite : public cocos2d::CCSprite {
        public:
            static RoundedImageSprite* create(std::string const& path, float radius) {
                auto* ret = new RoundedImageSprite();
                if (ret->initWithFile(path.c_str())) {
                    ret->m_radius = radius;
                    ret->autorelease();
                    ret->attachRoundedShader();
                    return ret;
                }
                delete ret;
                return nullptr;
            }

            void draw() override {
                if (m_radius > 0.f && m_uSizeLoc >= 0 && m_uRadiusLoc >= 0) {
                    if (auto* prog = getShaderProgram()) {
                        prog->use();
                        auto const size = getContentSize();
                        glUniform2f(m_uSizeLoc, size.width, size.height);
                        glUniform1f(m_uRadiusLoc, std::clamp(m_radius, 0.f, std::min(size.width, size.height) * 0.5f));
                    }
                }
                cocos2d::CCSprite::draw();
            }

        private:
            float m_radius = 0.f;
            GLint m_uSizeLoc = -1;
            GLint m_uRadiusLoc = -1;

            void attachRoundedShader() {
                if (m_radius <= 0.f) return;
                static constexpr char const* kShaderKey = "reverb.rounded-image";
                auto* cache = cocos2d::CCShaderCache::sharedShaderCache();
                auto* prog = cache->programForKey(kShaderKey);
                if (!prog) {
                    static constexpr char const* kRoundedVert = R"(
                        attribute vec4 a_position;
                        attribute vec2 a_texCoord;
                        attribute vec4 a_color;
                        varying vec4 v_fragmentColor;
                        varying vec2 v_texCoord;
                        void main() {
                            gl_Position = CC_MVPMatrix * a_position;
                            v_fragmentColor = a_color;
                            v_texCoord = a_texCoord;
                        }
                    )";
                    static constexpr char const* kRoundedFrag = R"(
                        #ifdef GL_ES
                        precision mediump float;
                        #endif
                        varying vec4 v_fragmentColor;
                        varying vec2 v_texCoord;
                        uniform sampler2D CC_Texture0;
                        uniform vec2 u_size;
                        uniform float u_radius;
                        void main() {
                            vec4 tex = texture2D(CC_Texture0, v_texCoord) * v_fragmentColor;
                            vec2 halfSize = u_size * 0.5;
                            vec2 p = v_texCoord * u_size - halfSize;
                            vec2 q = abs(p) - (halfSize - vec2(u_radius));
                            float dist = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - u_radius;
                            float alpha = 1.0 - smoothstep(-1.5, 1.5, dist);
                            gl_FragColor = tex * alpha;
                        }
                    )";
                    prog = new cocos2d::CCGLProgram();
                    if (prog->initWithVertexShaderByteArray(kRoundedVert, kRoundedFrag)) {
                        prog->addAttribute(kCCAttributeNamePosition, cocos2d::kCCVertexAttrib_Position);
                        prog->addAttribute(kCCAttributeNameColor, cocos2d::kCCVertexAttrib_Color);
                        prog->addAttribute(kCCAttributeNameTexCoord, cocos2d::kCCVertexAttrib_TexCoords);
                        if (prog->link()) {
                            prog->updateUniforms();
                            cache->addProgram(prog, kShaderKey);
                        } else {
                            prog->release();
                            return;
                        }
                    } else {
                        prog->release();
                        return;
                    }
                    prog->release();
                    prog = cache->programForKey(kShaderKey);
                }
                if (prog) {
                    setShaderProgram(prog);
                    m_uSizeLoc = glGetUniformLocation(prog->getProgram(), "u_size");
                    m_uRadiusLoc = glGetUniformLocation(prog->getProgram(), "u_radius");
                }
            }
        };
    }

    bool SmartLabel::init(std::string_view text, std::string const& font) {
        if (!EmojiLabel::init("", font))
            return false;

        auto res = rift::compile(text);
        if (res.isErr()) {
            m_error = res.unwrapErr().message();
            m_script = nullptr;
        } else {
            m_script = std::move(res.unwrap());
        }

        return true;
    }

    static void updateCheatIndicator(SmartLabel* label) {
        bool visible = config::get<"labels.cheat-indicator.visible">(false);

        if (!visible) {
            label->setVisible(false);
            return;
        }

        auto indicatorStatus = Global::getCheatIndicatorStatus();
        bool hasTripped = config::getTemp<"trippedSafeMode">(false);
        bool showOnlyCheating = config::get<"labels.cheat-indicator.only-cheating">(false);

        if (showOnlyCheating && indicatorStatus == 0 && !hasTripped) {
            label->setVisible(false);
            return;
        }

        label->setVisible(true);
        auto scale = static_cast<float>(config::get<"labels.cheat-indicator.scale", double>(1.0f));
        if (!std::isfinite(scale)) scale = 1.f;
        label->setScale(std::clamp(scale, 0.1f, 2.f));
        auto opacity = static_cast<float>(config::get<"labels.cheat-indicator.opacity", double>(0.35f));
        if (!std::isfinite(opacity)) opacity = 0.35f;
        label->setOpacity(static_cast<GLubyte>(std::clamp(opacity, 0.f, 1.f) * 255.f));

        // Cheating - Red, Tripped - Orange, Normal - Green
        auto color = indicatorStatus == 2 ? reverb::ui::Colors::RED : (indicatorStatus == 1 || hasTripped)
                                ? reverb::ui::Color{1.f, 0.48f, 0.08f}
                                : reverb::ui::Colors::GREEN;
        label->setColor(color.toCCColor3B());
    }

    void SmartLabel::update() {
        if (m_settings) {
            if (m_settings->hasEvents()) {
                auto [visible, scale, color, font] = m_settings->processEvents();
                if (!m_settings->imageLabel) {
                    this->setFont(font);
                }
                this->setScale(scale);
                this->setColor(color.toCCColor3B());
                this->setOpacity(color.getAlphaByte());
                this->setVisible(visible);
            }
        } else {
            updateCheatIndicator(this);
        }

        if (!isVisible()) {
            if (m_wasVisible) {
                m_wasVisible = false;
                if (m_parentContainer) m_parentContainer->invalidate();
            }
            return;
        }

        if (!m_wasVisible) {
            m_wasVisible = true;
            if (m_parentContainer) m_parentContainer->invalidate();
        }

        if (m_settings && m_settings->imageLabel && m_imageSprite) {
            // Text labels use the regular BMFont path; image labels keep their
            // sprite and mirror the same tint/alpha controls directly.
            m_imageSprite->setColor(getColor());
            m_imageSprite->setOpacity(getOpacity());
        }

        // Re-evaluate the script
        if (m_settings && m_settings->imageLabel) {
            // An empty script is expected for an image label.
        } else if (m_script) {
            auto res = m_script->run(labels::VariableManager::get().getVariables());
            if (res.isOk()) {
                auto text = res.unwrap();
                this->setString(text);
            } else {
                this->setString(res.unwrapErr().message());
            }
        } else {
            this->setString(m_error);
        }

        auto size = this->getContentSize();
        size.height *= m_fScaleY;

        // Scale changes affect the label's occupied space even when its text
        // dimensions stay constant. Invalidate the alignment layout when that
        // happens so a live Cheat Indicator edit cannot overlap or drift away.
        auto const currentScale = this->getScale();
        if (std::abs(currentScale - m_lastScale) > 0.001f) {
            m_lastScale = currentScale;
            if (m_parentContainer) m_parentContainer->invalidate();
        }

        // If the height has changed, update the container
        if (size.height != m_lastHeight) {
            if (m_heightMultiplier != 1.0f) {
                float const origUnscaledH = size.height / m_fScaleY;
                float const targetUnscaledH = origUnscaledH * m_heightMultiplier;
                size.height *= m_heightMultiplier;
                this->setContentSize({ size.width, targetUnscaledH });

                // Shift the '.' glyph down inside the tightened box so it never
                // clips above the top screen edge while keeping a minimal bottom gap.
                float const yShift = -(origUnscaledH * 0.12f);
                if (auto* children = this->getChildren()) {
                    for (unsigned int i = 0; i < children->count(); ++i) {
                        if (auto* child = static_cast<cocos2d::CCNode*>(children->objectAtIndex(i))) {
                            child->setPositionY(yShift);
                        }
                    }
                }
            }

            m_lastHeight = size.height;
            if (m_parentContainer) {
                m_parentContainer->invalidate();
            }
        }
    }

    bool SmartLabel::setImage(std::string const& path, float cornerRadius) {
        if (m_imageNode) {
            m_imageNode->removeFromParentAndCleanup(true);
            m_imageNode = nullptr;
            m_imageSprite = nullptr;
        }

        auto* sprite = RoundedImageSprite::create(path, cornerRadius);
        if (!sprite) {
            geode::log::warn("Could not load custom label image from '{}'.", path);
            return false;
        }

        auto const size = sprite->getContentSize();
        if (size.width <= 0.f || size.height <= 0.f) return false;
        sprite->setColor(getColor());
        sprite->setOpacity(getOpacity());
        sprite->setPosition({size.width * 0.5f, size.height * 0.5f});

        addChild(sprite);
        m_imageNode = sprite;
        setContentSize(size);
        m_imageSprite = sprite;
        return true;
    }
}
