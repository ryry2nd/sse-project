#include <spdlog/spdlog.h>
#include "Rendering/apis/internal/DlExport.hpp"
#include "Scripting/Scripting.hpp"

bool running = true;

extern "C" API_EXPORT
    void engineShutdown() {
        running = false;
    }


extern "C" API_EXPORT void gameLoop(const char* MODULE) {
    ScriptingCreate(MODULE);

    running = !ScriptingShouldStop();

    while (running) {
        ScriptingRunEvent();
        ScriptingRunLoop();

        if (ScriptingShouldStop())
            running = false;
    }
}
