#pragma once

namespace Engine::Scripting::Internal::Unusable {
	bool initModuleJITMax(const char* path, void *& runtimeMax);
	void removeJITMax(void *& runtimeMax);
	void *getFunctionJITMax(const char *funcname, void *& runtimeMax);

	bool initModuleJITMin(const char* path, void *& runtimeMin);
	void removeJITMin(void *& runtimeMin);
	void *getFunctionJITMin(const char *funcname, void *& runtimeMin);
}
