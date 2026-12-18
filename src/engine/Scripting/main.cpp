#include <queue>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <future>
#include <memory>

std::atomic<bool> running = true;
std::atomic<bool> threadFinished = false;
std::thread::id mainThreadId;

struct MainThreadCommand {
    void (*function)();
    std::promise<void> completion;
};

std::queue<std::shared_ptr<MainThreadCommand>> commands;
std::mutex commandMutex;
std::condition_variable commandCV;

extern "C" {
    void engineShutdown() {
        running = false;
        commandCV.notify_all();
    }

    void Init();
    void Update();
    void Shutdown();
    void loginit();

    bool ScriptingShouldStop();
    void ScriptingCreate(const char* path);
    void ScriptingRunLoop();
    void ScriptingRunEvent();
    void ScriptingDestroy();

    void deinitAPI();
}

void threadLoop(const char* MODULE) {
    loginit();
    Init();
    ScriptingCreate(MODULE);

    running = !ScriptingShouldStop();

    while (running.load()) {
        Update();
        ScriptingRunEvent();
        ScriptingRunLoop();

        if (ScriptingShouldStop())
            running = false;
    }

    ScriptingDestroy();
    Shutdown();
    deinitAPI();

    threadFinished = true;
    commandCV.notify_all();
}

extern "C" void gameLoop(const char* MODULE) {
	mainThreadId = std::this_thread::get_id();
    threadFinished = false;
    running = true;

    std::thread t(threadLoop, MODULE);

    while (true) {
        std::shared_ptr<MainThreadCommand> command;

        {
            std::unique_lock<std::mutex> lock(commandMutex);

            commandCV.wait(lock, [] {
                return !commands.empty() || threadFinished.load();
            });

            if (commands.empty() && threadFinished.load())
                break;

            command = commands.front();
            commands.pop();
        }

        try {
            command->function();
            command->completion.set_value();
        }
        catch (...) {
            command->completion.set_exception(std::current_exception());
        }
    }

    t.join();
}

extern "C" void runOnMainThread(void* function) {
    if (!function)
        return;

    using Func = void(*)();
    auto fn = reinterpret_cast<Func>(function);

    // Already on main thread: execute directly.
    if (std::this_thread::get_id() == mainThreadId) {
        fn();
        return;
    }

    auto command = std::make_shared<MainThreadCommand>();
    command->function = fn;

    auto future = command->completion.get_future();

    {
        std::lock_guard<std::mutex> lock(commandMutex);

        if (threadFinished.load())
            return;

        commands.push(command);
    }

    commandCV.notify_one();

    future.get();
}
