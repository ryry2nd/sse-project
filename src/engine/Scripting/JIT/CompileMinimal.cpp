#include <filesystem>
#include <spdlog/spdlog.h>

#include "../../Rendering/apis/internal/dlopen.hpp"


#include "HeadJITUnusable.hpp"

using namespace Engine::Scripting::Internal;

bool Unusable::initModuleJITMin(const char* path, void *& runtimeMin) {
	std::filesystem::path file = path;

	if (file.extension() != LIBRARY_SUFFIX) return false;

	const char *err;
	runtimeMin = initruntime(path, err);

	if (!runtimeMin)
	{
		spdlog::error("Failed to load: {}", err);
		return false;
	}

	return true;
}
void Unusable::removeJITMin(void *& runtimeMin) {
	if (runtimeMin) {
		rmruntime(runtimeMin);
		runtimeMin = nullptr;
	}
}

void *Unusable::getFunctionJITMin(const char *funcname, void *& runtimeMin) {
	if (runtimeMin)
		return getFunction(runtimeMin, funcname);
	return nullptr;
}
