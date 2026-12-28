#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>

#include <proto/dos.h>

void call_from_thread() {
	IDOS->Delay(100);
	std::cout << "Hello, World" << std::endl;
	IDOS->Delay(100);
	std::cout << "Thread is about to finish" << std::endl;
}

int main(int argc, char **) {
	// Exercise each operation before std::thread initializes the task list.
	// Run with an argument to test notify_one first.
	std::condition_variable cv;
	if (argc > 1) {
		cv.notify_one();
	} else {
		std::mutex mutex;
		std::unique_lock<std::mutex> lock(mutex);
		cv.wait_for(lock, std::chrono::milliseconds(50));
	}

	std::thread t1(call_from_thread);
	std::cout << "Start join" << std::endl;
	t1.join();
	std::cout << "Join done" << std::endl;
	return 0;
}
