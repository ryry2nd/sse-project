#include "RenderTarget.hpp"

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <spdlog/spdlog.h>

#include "apis/internal/Scope.hpp"

using namespace Engine::Rendering;

extern "C" void hostShutDownAll();

extern "C" {
	void Init() {
		if (!SDL_Init(SDL_INIT_VIDEO))
		{
			spdlog::critical("SDL_Init Error: {}", SDL_GetError());
			std::exit(1);
		}
		spdlog::info("Initalized sdl");
	}

	void Update() {
		FRAMEMARK
		{
		SCOPE("Rendering::Core::pumpEvents");
		SDL_PumpEvents();
		}
	}

	void Shutdown() {
		hostShutDownAll();
		SDL_Quit();
		spdlog::info("Quit out of sdl");
	}
}

#include <chrono>

using Clock = std::chrono::steady_clock;

Uint64 toUint64(Clock::time_point time) {
    return static_cast<Uint64>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            time.time_since_epoch()
        ).count()
    );
}

void RenderTarget::update() {
    SCOPE("Rendering::Core::updateTarget");

    static Uint64 fpsStart = toUint64(Clock::now());
    static float frameCount = 0;
    static float fpsSum = 0;

    Uint64 currentCounter = toUint64(Clock::now());

    constexpr double NANOSECONDS_PER_SECOND = 1'000'000'000.0;

    deltaTime = (currentCounter - lastCounter) / NANOSECONDS_PER_SECOND;

    if (deltaTime > 0.0)
        fpsSum += 1.0f / deltaTime;

    frameCount++;

    double elapsed = (currentCounter - fpsStart) / NANOSECONDS_PER_SECOND;

    if (elapsed >= 0.1) {
        fps = fpsSum / frameCount;
        fpsSum = 0;
        frameCount = 0;
        fpsStart = currentCounter;
    }

    lastCounter = currentCounter;
}

const bool *RenderTarget::getKeystates(int &numKeys) {
    return SDL_GetKeyboardState(&numKeys);
}

void RenderTarget::startLastCounter() {
    lastCounter = toUint64(Clock::now());
}

Uint64 RenderTarget::getCurrTime() {
    return static_cast<Uint64>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now().time_since_epoch()
        ).count()
    );
}
