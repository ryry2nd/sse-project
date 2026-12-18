#include <cstring>
#include <unordered_map>
#include <spdlog/spdlog.h>

#include "HeadJIT.hpp"
#include "HeadJITUnusable.hpp"
#include "LoadWorker.hpp"
#include "../../Rendering/apis/internal/Suffix.hpp"

using namespace Engine::Scripting::Internal::Unusable;
using namespace Engine::Scripting::Internal;

struct Module {
	std::unique_ptr<LoadWorker> thread;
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
	pkg.thread = std::make_unique<LoadWorker>();

	const char* ext = std::strrchr(path, '.');
	if (ext && std::strcmp(ext, LIBRARY_SUFFIX) == 0) {
		pkg.thread->execute([&] {
			ret = initModuleJITMin(path);
		});
		pkg.isMin = true;
	}
	else {
		pkg.thread->execute([&] {
			ret = initModuleJITMax(path);
		});
		pkg.isMin = false;
	}

	if (!ret) return -1;

	pkg.thread->execute([&] {

		if (pkg.isMin) {
			pkg.setup = getFunctionJITMin("setup");
			pkg.loop = getFunctionJITMin("loop");
			pkg.event = getFunctionJITMin("event");
			pkg.shutdown = getFunctionJITMin("shutdown");
		}
		else {
			pkg.setup = getFunctionJITMax("setup");
			pkg.loop = getFunctionJITMax("loop");
			pkg.event = getFunctionJITMax("event");
			pkg.shutdown = getFunctionJITMax("shutdown");
		}
	});

	mods[currID] = std::move(pkg);

	return currID++;
}
void Useable::setupJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.setup;
	it->second.thread->execute([&]{
		if (p) {
			FuncPointer func = reinterpret_cast<FuncPointer>(p);

			func();
		}
	});
}

void Useable::loopJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.loop;
	it->second.thread->execute([&]{
		if (p) {
			FuncPointer func = reinterpret_cast<FuncPointer>(p);

			func();
		}
	});
}

void Useable::eventJIT(long id, void *e) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.event;
	if (e && p) {
		it->second.thread->execute([&]{
			FuncPointerP func = reinterpret_cast<FuncPointerP>(p);

			func(e);
		});
	}
}

void Useable::shutdownJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	void *p = it->second.shutdown;
	it->second.thread->execute([&]{
		if (p) {
			FuncPointer func = reinterpret_cast<FuncPointer>(p);

			func();
		}
	});
}

void Useable::removeJIT(long id) {
	auto it = mods.find(id);
	if (it == mods.end()) return;

	auto &event = it->second;

	it->second.thread->execute([&]{
		if (event.isMin) {
			removeJITMin();
		}
		else {
			removeJITMax();
		}
	});
}

void *Useable::getFunctionJIT(long id, const char *funcname) {
	auto it = mods.find(id);
	if (it == mods.end()) return nullptr;

	void* ret;

	auto &pkg = it->second;

	it->second.thread->execute([&]{
		if (pkg.isMin) {
			ret = getFunctionJITMin(funcname);
		}
		else {
			ret = getFunctionJITMax(funcname);
		}
	});

	return ret;
}

void Useable::runFunctionJIT(long id, void* func) {
    auto it = mods.find(id);
    if (it == mods.end()) return;

    using Fn = void(*)();
    Fn fn = reinterpret_cast<Fn>(func);

    it->second.thread->execute([fn] {
        fn();
    });
}

bool Useable::JITRunnable(long id) {

	auto it = mods.find(id);
	if (it == mods.end()) return false;

	auto &mod = it->second;

	return !(mod.loop || mod.event);
}
