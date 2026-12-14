#pragma once

namespace Engine::Scripting::Internal::Useable {
	long initModuleJIT(const char* path);
	void setupJIT(long id);
	void loopJIT(long id);
	void eventJIT(long id, void *e);
	void shutdownJIT(long id);
	void removeJIT(long id);
	bool JITRunnable(long id);
	void *getFunctionJIT(long id, const char *funcname);
	void runFunctionJIT(long id, void *func);

	long idTollvm(const char *);

	const char *idToPath(const char *);
}
