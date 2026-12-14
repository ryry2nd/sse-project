#include <condition_variable>
#include <functional>
#include <future>
#include <queue>
#include <thread>

class LoadWorker {
private:
    std::thread worker;

    std::mutex mutex;
    std::mutex joinMutex;
    std::condition_variable cv;

    std::queue<std::function<void()>> commands;

    std::thread::id workerId{};

    bool running = true;

    bool isWorkerThread();
    void run();

public:
    LoadWorker();
    void send(std::function<void()> command);

    template<typename F>
    auto execute(F&& fn) -> std::invoke_result_t<F> {
        using R = std::invoke_result_t<F>;

        if (isWorkerThread()) {
            return std::invoke(std::forward<F>(fn));
        }

        auto task = std::make_shared<std::packaged_task<R()>>(
            std::forward<F>(fn)
        );

        auto future = task->get_future();

        send([task] {
            (*task)();
        });

        if constexpr (std::is_void_v<R>) {
            future.get();
        }
        else {
            return future.get();
        }
    }

    void stop();

    ~LoadWorker() {
        stop();
    }
};
