#include <cstring>
#include <unordered_map>
#include <spdlog/spdlog.h>

#include "HeadJIT.hpp"
#include "HeadJITUnusable.hpp"
#include "../../Rendering/apis/internal/Suffix.hpp"

using namespace Engine::Scripting::Internal::Unusable;
using namespace Engine::Scripting::Internal;

struct Module {
	void *runtime;
	void *setup;
	void *loop;
	void *event;
	void *shutdown;
	bool isMin;
};

std::unordered_map<long, Module> mods;

using FuncPointer = void (*)();
using FuncPointerP = void (*)(void *);

long Useable::initModuleJIT(const char* path) {
	static long currID = 0;

	bool ret;

	Module pkg;

	void *runtime;

	const char* ext = std::strrchr(path, '.');
	if (ext && std::strcmp(ext, LIBRARY_SUFFIX) == 0) {
		ret = initModuleJITMin(path, runtime);
		pkg.isMin = true;
	}
	else {
		ret = initModuleJITMax(path, runtime);
		pkg.isMin = false;
	}

	pkg.runtime = runtime;

	if (!ret) return -1;

	if (pkg.isMin) {
		pkg.setup = getFunctionJITMin("setup", runtime);
		pkg.loop = getFunctionJITMin("loop", runtime);
		pkg.event = getFunctionJITMin("event", runtime);
		pkg.shutdown = getFunctionJITMin("shutdown", runtime);
	}
	else {
		pkg.setup = getFunctionJITMax("setup", runtime);
		pkg.loop = getFunctionJITMax("loop", runtime);
		pkg.event = getFunctionJITMax("event", runtime);
		pkg.shutdown = getFunctionJITMax("shutdown", runtime);
	}

	mods[currID] = std::move(pkg);

	return currID++;
}
void Useable::setupJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.setup;
	if (p) {
		FuncPointer func = reinterpret_cast<FuncPointer>(p);

		func();
	}
}

void Useable::loopJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.loop;
	if (p) {
		FuncPointer func = reinterpret_cast<FuncPointer>(p);

		func();
	}
}

void Useable::eventJIT(long id, void *e) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.event;
	if (e && p) {
		FuncPointerP func = reinterpret_cast<FuncPointerP>(p);

		func(e);
	}
}

void Useable::shutdownJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.shutdown;
	if (p) {
		FuncPointer func = reinterpret_cast<FuncPointer>(p);

		func();
	}
}

void Useable::removeJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	auto &event = it->second;

	if (event.isMin) {
		removeJITMin(event.runtime);
	}
	else {
		removeJITMax(event.runtime);
	}
}

void *Useable::getFunctionJIT(long id, const char *funcname) {
	auto it = mods.find(id);
	if (it == mods.end()) return nullptr;

	void* ret;

	auto &pkg = it->second;

	if (pkg.isMin) {
		ret = getFunctionJITMin(funcname, pkg.runtime);
	}
	else {
		ret = getFunctionJITMax(funcname, pkg.runtime);
	}

	return ret;
}

void Useable::runFunctionJIT(long id, void* func) {
    auto it = mods.find(id);
    if (it == mods.end()) return;

    using Fn = void(*)();
    Fn fn = reinterpret_cast<Fn>(func);

    fn();
}

bool Useable::JITRunnable(long id) {

	auto it = mods.find(id);
	if (it == mods.end()) return false;

	auto &mod = it->second;

	return !(mod.loop || mod.event);
}
