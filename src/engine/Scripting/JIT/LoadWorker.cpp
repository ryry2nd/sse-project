
#include <condition_variable>
#include <functional>
#include <queue>
#include <thread>
#include "LoadWorker.hpp"


bool LoadWorker::isWorkerThread() {
	std::lock_guard<std::mutex> lock(mutex);
	return std::this_thread::get_id() == workerId;
}

void LoadWorker::run() {
	{
		std::lock_guard<std::mutex> lock(mutex);
		workerId = std::this_thread::get_id();
	}

	while (true) {
		std::function<void()> command;

		{
			std::unique_lock<std::mutex> lock(mutex);

			cv.wait(lock, [&] {
				return !commands.empty() || !running;
			});

			if (!running && commands.empty())
				return;

			command = std::move(commands.front());
			commands.pop();
		}

		command();
	}
}

LoadWorker::LoadWorker() {
	worker = std::thread(&LoadWorker::run, this);
}

void LoadWorker::send(std::function<void()> command) {
	{
		std::lock_guard<std::mutex> lock(mutex);

		if (!running)
			throw std::runtime_error("LoadWorker is stopped");

		commands.push(std::move(command));
	}

	cv.notify_one();
}

void LoadWorker::stop() {
	bool onWorker;

	{
		std::lock_guard<std::mutex> lock(mutex);
		running = false;
		onWorker = (std::this_thread::get_id() == workerId);
	}

	cv.notify_all();

	if (onWorker)
		return;

	std::lock_guard<std::mutex> lock(joinMutex);

	if (worker.joinable())
		worker.join();
}
