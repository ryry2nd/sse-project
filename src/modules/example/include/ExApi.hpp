#pragma once

#include <glm/glm.hpp>
#include <engine/Engine.hpp>

namespace ExApi {
	inline constexpr glm::vec2 res(900.0f, 500.0f);
	inline constexpr float ratio = res.x / res.y;

	struct Loader {
		void *setup;
		void *loop;
		void *event;
		void *shutdown;
	};
}
