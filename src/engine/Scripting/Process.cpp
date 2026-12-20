#include <cstring>
#include <filesystem>
#include <queue>
#include <string>
#include <fstream>
#include <vector>

#include <SDL3/SDL_events.h>

#include <spdlog/spdlog.h>

#define LIBRARY_PATH "lib"
#define CONFIG_NAME "config.txt"
#define MODULES_PATH "modules"

namespace fs = std::filesystem;

#include "JIT/HeadJIT.hpp"

#include "../Rendering/apis/internal/Scope.hpp"

#include "Scripting.hpp"
#include "Scripting_internal.hpp"

using namespace Engine::Scripting::Internal::Useable;
using namespace Engine::Scripting::Internal;

static inline std::vector<std::string> split(const std::string& s, char delim)
{
	std::vector<std::string> out;
	std::stringstream ss(s);
	std::string item;

	while (std::getline(ss, item, delim))
		if (!item.empty())
			out.push_back(item);
	return out;
}

struct EnginePackage
{
	std::string name;
	std::string id;
	std::string version;
	std::string path;
	std::string fullpath;
	std::vector<std::string> deps;
	long llvmLocation;
};

std::vector<EnginePackage> pkgs;
std::unordered_map<std::string, EnginePackage*> idTopkg;
std::unordered_map<std::string, EnginePackage*> pathTopkg;
static std::string mainpkg;
static std::string currpkg;

static std::atomic<std::string *> mainpkgthread = &mainpkg;
static std::atomic<std::string *> currpkgthread = &currpkg;
static std::atomic<std::unordered_map<std::string, EnginePackage*> *> pathTopkgthread = &pathTopkg;


void topoSort() {
	SCOPE("Scripting::topoSort");
    std::unordered_map<std::string, int> index;
    std::unordered_map<std::string, int> indegree;
    std::unordered_map<std::string, std::vector<std::string>> graph;

    for (int i = 0; i < (int)pkgs.size(); ++i) {
        index[pkgs[i].id] = i;
        indegree[pkgs[i].id] = 0;
    }

    for (const auto& m : pkgs) {
        for (const auto& dep : m.deps) {
            if (!index.contains(dep)) {
                spdlog::error("missing dependency {} for module {}", dep, m.id);
                std::exit(1);
            }

            graph[dep].push_back(m.id);
            indegree[m.id]++;
        }
    }

    std::queue<std::string> q;

    for (const auto& [id, deg] : indegree) {
        if (deg == 0)
            q.push(id);
    }

    std::vector<EnginePackage> ordered;
    ordered.reserve(pkgs.size());

    while (!q.empty()) {
        std::string cur = q.front();
        q.pop();

        ordered.push_back(std::move(pkgs[index[cur]]));

        for (const auto& nxt : graph[cur]) {
            if (--indegree[nxt] == 0)
                q.push(nxt);
        }
    }

    if (ordered.size() != pkgs.size()) {
        spdlog::error("cyclic dependency detected");
        std::exit(1);
    }

    std::string mainId;

	mainId = mainpkg;

    pkgs = std::move(ordered);

    idTopkg.clear();
    pathTopkg.clear();

    for (auto& pkg : pkgs) {
        idTopkg[pkg.id] = &pkg;
        pathTopkg[pkg.path] = &pkg;

        if (pkg.id == mainId)
            mainpkg = pkg.id;
    }
}

#include <engine/Rendering/Event.hpp>

using namespace Engine::Input;

bool ConvertEvent(const SDL_Event& sdl, Event& event)
{
    switch (sdl.type)
    {
        case SDL_EVENT_QUIT:
            event.type = EventType::Quit;
            return true;

        case SDL_EVENT_KEY_DOWN:
            event.type = EventType::KeyDown;
            event.key = static_cast<std::uint32_t>(sdl.key.key);
            event.repeat = sdl.key.repeat;
            return true;

        case SDL_EVENT_KEY_UP:
            event.type = EventType::KeyUp;
            event.key = static_cast<std::uint32_t>(sdl.key.key);
            return true;

        case SDL_EVENT_MOUSE_MOTION:
            event.type = EventType::MouseMove;
            event.mouse.x = static_cast<int>(sdl.motion.x);
            event.mouse.y = static_cast<int>(sdl.motion.y);
			event.mouse.xrel = static_cast<int>(sdl.motion.xrel);
            event.mouse.yrel = static_cast<int>(sdl.motion.yrel);
            return true;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            event.type = EventType::MouseButtonDown;
            event.button = sdl.button.button;
            return true;

        case SDL_EVENT_MOUSE_BUTTON_UP:
            event.type = EventType::MouseButtonUp;
            event.button = sdl.button.button;
            return true;

        case SDL_EVENT_MOUSE_WHEEL:
            event.type = EventType::MouseWheel;
            event.mouse.x = static_cast<int>(sdl.wheel.x);
            event.mouse.y = static_cast<int>(sdl.wheel.y);
            return true;

        case SDL_EVENT_WINDOW_RESIZED:
            event.type = EventType::WindowResize;
            event.window.width = sdl.window.data1;
            event.window.height = sdl.window.data2;
            return true;

        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            event.type = EventType::WindowClose;
            return true;

        default:
            event = {};
            return false;
    }
}


static bool shouldShutDown = true;

extern "C" {
	void Init();
	void Update();
	void Shutdown();
	void deinitAPI();

	const char *hostGetExe() {
		auto &mainpkg = *mainpkgthread.load();
		return mainpkg.c_str();
	}

	const char *hostGetCurrentRunning() {
		auto &currpkg = *currpkgthread.load();

		return currpkg.c_str();
	}

	const char *hostGetID(const char *path) {
		auto &pathTopkg = *pathTopkgthread.load();
		auto ret = pathTopkg.find(std::string(path));
		if (ret == pathTopkg.end()) {
			spdlog::error("error: id not found");
			return "";
		}

		return ret->second->id.c_str();
	}

	void engineShutdown() {
		shouldShutDown = true;
	}
}

bool ScriptingShouldStop() {
	if (shouldShutDown) {
		spdlog::info("No loop or event functions implemented. Shutting down");
		return true;
	}
	return false;
}

void ScriptingCreate(const char *path)
{
	SCOPE("Scripting::create");
	loginit();
	Init();
	for (const auto& entry : fs::directory_iterator(MODULES_PATH)) {
		if (entry.is_directory()) {
			std::string mod_path = entry.path().string();
			std::filesystem::path confPath = std::filesystem::path(mod_path) / CONFIG_NAME;

			if (!std::filesystem::exists(confPath)) {
				continue;
			}

			std::ifstream ifs(confPath);

			if (!ifs.is_open()) {
				spdlog::error("Module, {} could not open {}", mod_path, CONFIG_NAME);
				continue;
			}

			auto pkg = EnginePackage();

			std::string line;
			while (std::getline(ifs, line))
			{
				if (line.empty() || line[0] == '#')
					continue;

				auto eq = line.find('=');
				if (eq == std::string::npos)
					continue;

				std::string key = line.substr(0, eq);
				std::string value = line.substr(eq + 1);

				if (key == "ID")
					pkg.id = value;
				else if (key == "SHORT_NAME")
					pkg.name = value;
				else if (key == "VERSION")
					pkg.version = value;
				else if (key == "DEPS")
					pkg.deps = split(value, ',');
			}
			pkg.path = mod_path;

			std::string codeFile;
			bool hasCode = false;
			for (const auto &entry : std::filesystem::directory_iterator(mod_path)) {
				std::string ext = entry.path().extension().string();
				if (ext == ".bc" || ext == ".ll" || ext == ".o" || ext == ".obj" || ext == ".so" || ext == ".dll") {
					hasCode = true;
					pkg.fullpath = entry.path().string();
					break;
				}
			}

			if (!hasCode) {
				spdlog::warn("Skipping module {}: no compiled code found", mod_path);
				continue;
			}

			pkgs.push_back(std::move(pkg));

			auto pk = pkgs.data() + pkgs.size() - 1;

			idTopkg[pk->id] = pk;
			pathTopkg[pk->path] = pk;

			if (strcmp(path, mod_path.c_str()) == 0) {
				mainpkg = pkgs.back().id;
			}
		}
	}

	topoSort();

	for (int i = 0; i < pkgs.size(); i++) {
		auto &pkg = pkgs[i];

		long llvmLocation = initModuleJIT(pkg.fullpath.c_str());
		pkg.llvmLocation = llvmLocation;

		if (llvmLocation < 0) {
			spdlog::error("Skipping module {}: JIT initialization failed", pkg.id);
			continue;
		}

		if (!JITRunnable(llvmLocation)) {
			shouldShutDown = false;
		}
	}

	for (int i = 0; i < pkgs.size(); i++) {
		auto &pkg = pkgs[i];
		try {
			SCOPE("Scripting::Modules::Setup");
			currpkg = pkg.id;
			setupJIT(pkg.llvmLocation);

			spdlog::info("Successfully started {}", pkg.id);
		}
		catch (const std::exception& e) {
			spdlog::error(e.what());
			#ifdef DEBUG
			throw e;
			#endif
		}
	}
}

void ScriptingRunLoop() {
	Update();
	for (auto &pkg : pkgs) {
		try {
			SCOPE("Scripting::Modules::Loop");
			currpkg = pkg.id;
			loopJIT(pkg.llvmLocation);
		}
		catch (const std::exception& e) {
			spdlog::error(e.what());
			#ifdef DEBUG
			throw e;
			#endif
		}
	}
}

void ScriptingRunEvent() {
	SDL_Event e;
	while (SDL_PollEvent(&e)) {
		Event rete;
		ConvertEvent(e, rete);

		for (auto &pkg : pkgs) {
			try {
				SCOPE("Scripting::Modules::Event");
				currpkg = pkg.id;
				eventJIT(pkg.llvmLocation, &rete);
			}
			catch (const std::exception& e) {
				spdlog::error(e.what());
				#ifdef DEBUG
				throw e;
				#endif
			}
		}
	}
}

void ScriptingDestroy() {
	for (int i = pkgs.size() - 1; i >= 0; i--) {
		auto& pkg = pkgs[i];

		try {
			SCOPE("Scripting::Modules::Destroy");
			currpkg = pkg.id;
			shutdownJIT(pkg.llvmLocation);
		}
		catch (const std::exception& e) {
			spdlog::error(e.what());
			#ifdef DEBUG
			throw;
			#endif
		}

		removeJIT(pkg.llvmLocation);

		spdlog::info("Successfully shut down module: {}", pkg.id);
	}

	pkgs.clear();
	idTopkg.clear();
	pathTopkg.clear();

	Shutdown();
	deinitAPI();
}

long Useable::idTollvm(const char *idname) {
	auto ret = idTopkg.find(idname);
	if (ret == idTopkg.end()) {
		spdlog::error("Id Not found");
		return -1;
	}
	return ret->second->llvmLocation;
}

const char *Useable::idToPath(const char *idname) {
	auto ret = idTopkg.find(idname);
	if (ret == idTopkg.end()) {
		spdlog::error("Id Not found");
		return "";
	}
	return ret->second->path.c_str();
}
