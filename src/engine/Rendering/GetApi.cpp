#include <filesystem>
#include <unordered_map>
#include "apis/internal/dlopen.hpp"
#include <spdlog/spdlog.h>

#include "apis/internal/ApiFunction.hpp"


#define COMPILED_OUT_PATH "lib/Rendering"

using namespace Engine::Rendering;

using namespace NApiFunctions;

APIFunctions apiFunctions;

std::unordered_map<std::string, void *> libs;

void createLibs() {
	namespace fs = std::filesystem;

	for (const auto& entry : fs::directory_iterator(COMPILED_OUT_PATH)) {
		if (entry.path().extension() == LIBRARY_SUFFIX) {
			const char *err;
			void* handle = initruntime(entry.path().string().c_str(), err, false);

			if (!handle)
			{
				spdlog::warn("Failed to load: {}", err);
				continue;
			}

			auto getName = reinterpret_cast<GetNameFn>(getFunction(handle, "getName"));
			if (!getName) continue;

			libs[getName()] = handle;
		}
	}

	std::string deb = "";

	for (const auto& [key, value] : libs)
	{
		deb += key + " ";
	}

	if (deb == "") {
		spdlog::critical("No rendering APIs found");
	}
	else {
		spdlog::info("Lib choice(s): {}", deb);
	}
}

extern "C" {
	void initAPI(const char *apiName) {
		if (libs.empty()) createLibs();

		auto it = libs.find(apiName);
		if (it == libs.end()) {
			spdlog::critical("Library not found: {}", apiName);
			std::exit(1);
		}

		void *lib = it->second;

		apiFunctions.createShaderFunc = (CreateShaderFn)getFunction(lib, "_createShader");
		apiFunctions.createMeshFunc = (CreateMeshFn)getFunction(lib, "_createMesh");
		apiFunctions.createImageFromSurfaceFunc = (CreateImageFromSurfaceFn)getFunction(lib, "_createImageFromSurface");
		apiFunctions.createImageFromSizeFunc = (CreateImageFromSizeFn)getFunction(lib, "_createImageFromSize");
		apiFunctions.createWindowFunc = (CreateWindowFn)getFunction(lib, "_createWindow");
		apiFunctions.createBuffFunc = (CreateBuffFn)getFunction(lib, "_createBuff");
		apiFunctions.createDrawFunc = (CreateDrawFn)getFunction(lib, "_draw");
		apiFunctions.createDrawCompFunc = (CreateDrawCompFn)getFunction(lib, "_computeCall");
		apiFunctions.createFboFunc = (CreateFBOFn)getFunction(lib, "_createFrameBuffer");

		if (!apiFunctions.createShaderFunc ||
			!apiFunctions.createMeshFunc ||
			!apiFunctions.createWindowFunc ||
			!apiFunctions.createBuffFunc ||
			!apiFunctions.createDrawFunc ||
			!apiFunctions.createFboFunc ||
			!apiFunctions.createDrawCompFunc ||
			!apiFunctions.createImageFromSurfaceFunc ||
			!apiFunctions.createImageFromSizeFunc
		)
		{
			spdlog::warn("{}", fmt::format(
				"One or more of the creation functions in the is null {} api. If you call it you will segfault\n"
				"createShaderFunc:            0x{:X}\n"
				"createMeshFunc:              0x{:X}\n"
				"createWindowFunc:            0x{:X}\n"
				"createBuffFunc:              0x{:X}\n"
				"createDrawFunc:              0x{:X}\n"
				"createFboFunc:               0x{:X}\n"
				"createDrawCompFunc:          0x{:X}\n"
				"createImageFromSurfaceFunc:  0x{:X}\n"
				"createImageFromSizeFunc:     0x{:X}",
				apiName,
				reinterpret_cast<std::uintptr_t>(apiFunctions.createShaderFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createMeshFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createWindowFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createBuffFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createDrawFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createFboFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createDrawCompFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createImageFromSurfaceFunc),
				reinterpret_cast<std::uintptr_t>(apiFunctions.createImageFromSizeFunc)
			));
		}

		spdlog::info("Successfully set API to {}", apiName);
	}
	void deinitAPI() {
		for (auto &lib : libs) {
			rmruntime(lib.second);
		}
		libs.clear();
	}
}

APIFunctions *NApiFunctions::getApiFunctions() {
	return &apiFunctions;
}
