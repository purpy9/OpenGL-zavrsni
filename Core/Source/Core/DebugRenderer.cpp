#include "DebugRenderer.h"
#include <gtc/constants.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <gtx/quaternion.hpp>

namespace Mango {
	glm::vec3 DebugRenderer::JoltToGLMColor(JPH::ColorArg color) {
		return glm::vec3(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f);
	}

	void DebugRenderer::DrawLine(JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor) {
		glm::vec3 color = JoltToGLMColor(inColor);

		m_LineVertices.push_back(DebugLineVertex(glm::vec3(inFrom.GetX(), inFrom.GetY(), inFrom.GetZ()), color));
		m_LineVertices.push_back(DebugLineVertex(glm::vec3(inTo.GetX(), inTo.GetY(), inTo.GetZ()), color));
	}

	void DebugRenderer::DrawTriangle(JPH::RVec3Arg inV1, JPH::RVec3Arg inV2, JPH::RVec3Arg inV3, JPH::ColorArg inColor, JPH::DebugRenderer::ECastShadow inCastShadow) {}

	void DebugRenderer::DrawText3D(JPH::RVec3Arg inPosition, const std::string_view& inString, JPH::ColorArg inColor, float inHeight) {
		// We can wire this up to ImGui later if you want text floating in the 3D world
	}

	void DebugRenderer::Clear() {
		m_LineVertices.clear();
		m_TriangleVertices.clear();
	}

    void DebugRenderer::DrawEngineLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color) {
        m_LineVertices.push_back(DebugLineVertex(from, color));
        m_LineVertices.push_back(DebugLineVertex(to, color));
    }

    void DebugRenderer::DrawWireSphere(const glm::vec3& center, float radius, const glm::vec3& color) {
        const int segments = 32;
        for (int i = 0; i < segments; i++) {
            float t1 = ((float)i / segments) * glm::two_pi<float>();
            float t2 = ((float)(i + 1) / segments) * glm::two_pi<float>();

            // Draw 3 rings (XY, XZ, and YZ planes) to form a wireframe sphere
            DrawEngineLine(center + glm::vec3(cos(t1) * radius, 0, sin(t1) * radius), center + glm::vec3(cos(t2) * radius, 0, sin(t2) * radius), color);
            DrawEngineLine(center + glm::vec3(cos(t1) * radius, sin(t1) * radius, 0), center + glm::vec3(cos(t2) * radius, sin(t2) * radius, 0), color);
            DrawEngineLine(center + glm::vec3(0, cos(t1) * radius, sin(t1) * radius), center + glm::vec3(0, cos(t2) * radius, sin(t2) * radius), color);
        }
    }

    void DebugRenderer::DrawSpotlightGizmo(const glm::vec3& pos, const glm::quat& rot, float length, float innerCutOffDeg, float outerCutOffDeg, const glm::vec3& color) {
        // 1. Get orientation vectors from the quaternion
        glm::vec3 right = rot * glm::vec3(1.0f, 0.0f, 0.0f);  // X is Right
        glm::vec3 forward = rot * glm::vec3(0.0f, 1.0f, 0.0f);  // Y is Forward
        glm::vec3 up = rot * glm::vec3(0.0f, 0.0f, 1.0f);  // Z is Up

        // 2. Calculate the base radii using trigonometry
        float outerBaseRadius = length * tan(glm::radians(outerCutOffDeg));
        float innerBaseRadius = length * tan(glm::radians(innerCutOffDeg));

        glm::vec3 centerBase = pos + forward * length;

        const int segments = 32;
        glm::vec3 prevOuter, prevInner;

        for (int i = 0; i <= segments; i++) {
            float angle = ((float)i / segments) * glm::two_pi<float>();
            glm::vec3 dir = (right * cos(angle)) + (up * sin(angle));

            glm::vec3 currentOuter = centerBase + dir * outerBaseRadius;
            glm::vec3 currentInner = centerBase + dir * innerBaseRadius;

            if (i > 0) {
                // Draw the circles at the end of the cone
                DrawEngineLine(prevOuter, currentOuter, color);
                // Draw inner cutoff ring slightly darker
                DrawEngineLine(prevInner, currentInner, color * 0.5f);
            }

            // Draw 4 connecting lines from the light source to the outer ring
            if (i % (segments / 4) == 0 && i != segments) {
                DrawEngineLine(pos, currentOuter, color);
            }

            prevOuter = currentOuter;
            prevInner = currentInner;
        }
    }
} // namespace Mango