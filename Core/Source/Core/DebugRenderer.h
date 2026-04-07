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

	private:
		std::vector<DebugLineVertex> m_LineVertices;
		std::vector<DebugLineVertex> m_TriangleVertices;

		glm::vec3 JoltToGLMColor(JPH::ColorArg color);
	};
} // namespace Mango

#endif // !MANGO_DEBUG_RENDERER_H