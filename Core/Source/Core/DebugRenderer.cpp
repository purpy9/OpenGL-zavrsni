#include "DebugRenderer.h"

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
} // namespace Mango