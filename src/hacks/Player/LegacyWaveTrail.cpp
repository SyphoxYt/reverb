#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include <modules/config/config.hpp>
#include <Geode/Geode.hpp>
#include <Geode/binding/PointNode.hpp>
#include <Geode/modify/HardStreak.hpp>

using namespace geode::prelude;

namespace reverb::hacks::Player::legacyTrail {
    constexpr float kPointEpsilonSq = 1e-4f;
    constexpr float kMiterLimit = 3.f;

    struct StrokePath {
        std::vector<CCPoint> points;
        std::vector<CCPoint> normals;
    };

    static StrokePath makeStrokePath(std::vector<CCPoint> points, float capExtension) {
        StrokePath result;
        result.points.reserve(points.size());
        for (auto const& point : points) {
            if (result.points.empty() || result.points.back().getDistanceSq(point) > kPointEpsilonSq)
                result.points.push_back(point);
        }
        if (result.points.size() < 2) return result;

        auto firstDirection = result.points[1] - result.points[0];
        if (!firstDirection.isZero())
            result.points.front() -= firstDirection.normalize() * std::max(capExtension, 0.f);

        result.normals.reserve(result.points.size() - 1);
        for (size_t i = 0; i + 1 < result.points.size(); ++i) {
            auto direction = result.points[i + 1] - result.points[i];
            if (direction.isZero()) continue;
            result.normals.push_back(direction.normalize().getPerp());
        }
        if (result.normals.size() + 1 != result.points.size()) {
            result.points.clear();
            result.normals.clear();
        }
        return result;
    }

    // Offset a polyline using a bounded miter join. At sharp turns an unlimited
    // miter creates long spikes; clamping it keeps the legacy ribbon stable.
    static std::vector<CCPoint> offsetBoundary(StrokePath const& path, float offset) {
        std::vector<CCPoint> result;
        if (path.points.size() < 2 || path.normals.size() + 1 != path.points.size()) return result;
        result.reserve(path.points.size());
        result.push_back(path.points.front() + path.normals.front() * offset);

        for (size_t i = 1; i + 1 < path.points.size(); ++i) {
            auto const before = path.normals[i - 1];
            auto const after = path.normals[i];
            auto miter = before + after;
            if (miter.isZero()) {
                result.push_back(path.points[i] + after * offset);
                continue;
            }

            miter.normalize();
            auto const denominator = miter.dot(after);
            if (std::fabs(denominator) < 0.2f) {
                result.push_back(path.points[i] + after * offset);
                continue;
            }

            auto const miterLength = std::clamp(offset / denominator,
                -std::fabs(offset) * kMiterLimit, std::fabs(offset) * kMiterLimit);
            result.push_back(path.points[i] + miter * miterLength);
        }

        result.push_back(path.points.back() + path.normals.back() * offset);
        return result;
    }

    static void appendTriangle(CCDrawNode* node, CCPoint a, CCPoint b, CCPoint c, ccColor4B color) {
        if (!node) return;
        constexpr unsigned int verticesPerTriangle = 3;
        auto const required = node->m_nBufferCount + verticesPerTriangle;
        if (required > node->m_uBufferCapacity) {
            auto const current = std::max(node->m_uBufferCapacity, 3u);
            auto const grown = std::max(current * 2u, required);
            auto* buffer = static_cast<ccV2F_C4B_T2F*>(
                std::realloc(node->m_pBuffer, static_cast<size_t>(grown) * sizeof(ccV2F_C4B_T2F))
            );
            if (!buffer) return;
            node->m_pBuffer = buffer;
            node->m_uBufferCapacity = grown;
        }

        node->m_pBuffer[node->m_nBufferCount++] = {{a.x, a.y}, color, {0.f, 0.f}};
        node->m_pBuffer[node->m_nBufferCount++] = {{b.x, b.y}, color, {0.f, 0.f}};
        node->m_pBuffer[node->m_nBufferCount++] = {{c.x, c.y}, color, {0.f, 0.f}};
        node->m_bDirty = true;
    }

    static void fillRibbon(CCDrawNode* node, std::vector<CCPoint> const& left,
                           std::vector<CCPoint> const& right, ccColor4B color) {
        if (left.size() != right.size() || left.size() < 2) return;
        for (size_t i = 0; i + 1 < left.size(); ++i) {
            appendTriangle(node, left[i], left[i + 1], right[i + 1], color);
            appendTriangle(node, right[i + 1], right[i], left[i], color);
        }
    }
}

namespace reverb::hacks::Player {
    class $modify(LegacyWaveTrailDrawHook, HardStreak) {
        static void onModify(auto& self) {
            // Apply after other HardStreak appearance hooks so color and size
            // changes made by the game or other enabled modules are respected.
            (void) self.setHookPriority("HardStreak::updateStroke", 99999998);
        }

        void updateStroke(float dt) {
            if (!reverb::config::get<bool>("player.legacywavetrail", false)) {
                HardStreak::updateStroke(dt);
                return;
            }

            clear();
            if (!m_drawStreak || !m_pointArray || m_pointArray->count() <= 0 || getOpacity() == 0)
                return;

            auto const nodePosition = getPosition();
            std::vector<CCPoint> samples;
            samples.reserve(static_cast<size_t>(m_pointArray->count()) + 1);
            for (unsigned int i = 0; i < static_cast<unsigned int>(m_pointArray->count()); ++i) {
                auto* point = static_cast<PointNode*>(m_pointArray->objectAtIndex(i));
                if (point) samples.push_back(point->m_point - nodePosition);
            }
            samples.push_back(m_currentPoint - nodePosition);

            auto const width = std::max(0.f, 3.f * m_waveSize * m_pulseSize);
            if (!std::isfinite(width) || width < 0.01f) return;

            auto path = legacyTrail::makeStrokePath(std::move(samples), width);
            if (path.points.size() < 2) return;

            auto const side = m_isFlipped ? -1.f : 1.f;
            auto left = legacyTrail::offsetBoundary(path, width * side);
            auto right = legacyTrail::offsetBoundary(path, -width * side);
            if (left.size() != right.size()) return;

            auto const fill = geode::cocos::to4B(getColor(), getOpacity());
            legacyTrail::fillRibbon(this, left, right, fill);

            // The classic nonsolid wave has a soft pale center ribbon. Keep it
            // as a separate narrow pass so solid mode remains a single fill.
            if (!m_isSolid) {
                auto innerLeft = legacyTrail::offsetBoundary(path, (width / 3.f) * side);
                auto innerRight = legacyTrail::offsetBoundary(path, -(width / 3.f) * side);
                auto const center = geode::cocos::to4B(ccColor3B{255, 255, 255},
                    static_cast<GLubyte>(static_cast<float>(getOpacity()) * 0.65f));
                legacyTrail::fillRibbon(this, innerLeft, innerRight, center);
            }
        }
    };
}
