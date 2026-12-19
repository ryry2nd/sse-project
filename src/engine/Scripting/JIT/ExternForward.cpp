#include <spdlog/spdlog.h>

#include "HeadJIT.hpp"

#include "../../Rendering/apis/internal/DlExport.hpp"

extern "C" {
	API_EXPORT void hostLogInfo(const char* str) {
		spdlog::info("{}", str);
	}
	API_EXPORT void hostLogWarn(const char* str) {
		spdlog::warn("{}", str);
	}
	API_EXPORT void hostLogDebug(const char* str) {
		spdlog::debug("{}", str);
	}
	API_EXPORT void hostLogError(const char* str) {
		spdlog::error("{}", str);
	}
	API_EXPORT void hostLogCritical(const char* str) {
		spdlog::critical("{}", str);
	}

	API_EXPORT void *hostGetFunction(const char *libname, const char *funcname) {
		using namespace Engine::Scripting::Internal::Useable;
		auto func = getFunctionJIT(idTollvm(libname), funcname);
		return func;
	}
	API_EXPORT void hostRunFunction(const char *libname, void *func) {
		using namespace Engine::Scripting::Internal::Useable;
		runFunctionJIT(idTollvm(libname), func);
	}

	API_EXPORT const char *hostIdToPath(const char *id) {
		using namespace Engine::Scripting::Internal::Useable;
		auto ret = idToPath(id);
		return ret;
	}
}
