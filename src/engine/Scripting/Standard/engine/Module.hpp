#pragma once

#include <string>
#include <iostream>
#include <thread>

typedef void* JitFunction;

template<typename Ret, typename... Args>
struct Invocation {
	using Fn = std::conditional_t<
		sizeof...(Args) == 0,
		Ret(*)(),
		Ret(*)(Args...)
	>;
	using Result = std::conditional_t<std::is_void_v<Ret>, bool, Ret>;

	static inline Fn fn;
	static inline std::tuple<Args...> args;
	static inline Result result{};

	static void call() {
		if constexpr (std::is_void_v<Ret>) {
			if constexpr (sizeof...(Args) == 0) {
				fn();
			}
			else {
				std::apply(fn, args);
			}
		}
		else {
			if constexpr (sizeof...(Args) == 0) {
				result = fn();
			}
			else {
				result = std::apply(fn, args);
			}
		}
	}
};

namespace Engine::Module {
	extern "C" {
		const char *hostGetExe();
		const char *hostGetCurrentRunning();
		const char *hostGetID(const char *path);
		void *hostGetFunction(const char *libname, const char *funcname);
		void hostRunFunction(const char *libname, void *func);
		const char *hostIdToPath(const char *id);
	}

	inline const char *getExe() {
		return hostGetExe();
	}
	inline const char *getCurrentRunning() {
		return hostGetCurrentRunning();
	}

	inline const char *idToPath(const char *id) {
		return hostIdToPath(id);
	}

	inline const char *getID(std::string path) {
		return hostGetID(path.c_str());
	}

	inline JitFunction getFunction(const char *libname, const char *funcname) {
		return hostGetFunction(libname, funcname);
	}

	template<typename Ret, typename... Args>
	inline Ret runFunction(
		const char* libname,
		JitFunction func,
		Args... args
	) {
		using State = Invocation<Ret, Args...>;

		State::fn = reinterpret_cast<typename State::Fn>(func);
		State::args = std::make_tuple(args...);

		hostRunFunction(libname, reinterpret_cast<void*>(&State::call));

		if constexpr (!std::is_void_v<Ret>) {
			return State::result;
		}
	}
}
