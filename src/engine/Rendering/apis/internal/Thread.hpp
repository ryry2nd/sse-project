#pragma once

#include <functional>

extern "C" void runOnMainThread(void* function);

namespace StaticThreadContext {
    inline std::function<void()> callback;

    inline void execute() {
        callback();
    }
}

#define RUN_IN_STATIC_THREAD \
    { \
        StaticThreadContext::callback = [&]() {

#define END_STATIC_THREAD \
        }; \
        runOnMainThread(reinterpret_cast<void*>( \
            static_cast<void(*)()>(&StaticThreadContext::execute) \
        )); \
        StaticThreadContext::callback = {}; \
    }