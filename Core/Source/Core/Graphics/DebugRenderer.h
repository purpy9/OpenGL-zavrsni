#ifndef MANGO_DEBUG_RENDERER_H
#define MANGO_DEBUG_RENDERER_H

#include <Jolt/Jolt.h>
#include <Jolt/Renderer/DebugRendererSimple.h>
#include <glm.hpp>
#include <vector>

namespace Mango {
	struct DebugLineVertex {
		glm::vec3 Position, Color;
	};

	class DebugRenderer final : public JPH::DebugRendererSimple {
	public:
		DebugRenderer() = default;
		~DebugRenderer() = default;

		// --- JOLT INTERFACE ---
		// Jolt automatically calls these whenever it needs to draw a shape
		virtual void DrawLine(JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor) override;
		virtual void DrawTriangle(JPH::RVec3Arg inV1, JPH::RVec3Arg inV2, JPH::RVec3Arg inV3,
			JPH::ColorArg inColor, JPH::DebugRenderer::ECastShadow inCastShadow) override;

		virtual void DrawText3D(JPH::RVec3Arg inPosition, const std::string_view& inString,
			JPH::ColorArg inColor = JPH::Color::sWhite, float inHeight = 0.5f) override;

		// --- ENGINE INTERFACE ---
		void Clear();
		const std::vector<DebugLineVertex>& GetLineVertices() const { return m_LineVertices; }
		const std::vector<DebugLineVertex>& GetTriangleVertices() const { return m_TriangleVertices; }

		// NEW: Standard GLM Line Drawing
		void DrawEngineLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);

		// NEW: Gizmo Math Generators
		void DrawWireSphere(const glm::vec3& center, float radius, const glm::vec3& color);
		void DrawSpotlightGizmo(const glm::vec3& pos, const glm::quat& rot, float length,
			float innerCutOffDeg, float outerCutOffDeg, const glm::vec3& color);

		void DrawFrustumGizmo(const glm::vec3& center, const glm::quat& rotation, float fovDeg, float aspect, float nearP, float farP, const glm::vec3& color);

	private:
		std::vector<DebugLineVertex> m_LineVertices;
		std::vector<DebugLineVertex> m_TriangleVertices;

		glm::vec3 JoltToGLMColor(JPH::ColorArg color);
	};
} // namespace Mango

#endif // !MANGO_DEBUG_RENDERER_H