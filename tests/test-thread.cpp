#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <thread>

#include <proto/dos.h>
#include <proto/exec.h>

void call_from_thread() {
	IDOS->Delay(100);
	std::cout << "Hello, World" << std::endl;
	IDOS->Delay(100);
	std::cout << "Thread is about to finish" << std::endl;
}

// An unrelated Exec signal must not leave the task on the condition's wait list.
static void test_spurious_wake(bool timed) {
	std::mutex mutex;
	std::condition_variable cv;
	auto *task = IExec->FindTask(nullptr);
	std::unique_lock<std::mutex> lock(mutex);
	std::thread sender([&] {
		// The main task queues its wait before releasing the mutex.
		std::lock_guard<std::mutex> guard(mutex);
		IExec->Signal(task, SIGF_SINGLE);
	});
	if (timed)
		cv.wait_for(lock, std::chrono::seconds(2));
	else
		cv.wait(lock);
	lock.unlock();
	sender.join();

	// With no waiters left, notify_one must not signal the main task.
	IExec->SetSignal(0, SIGF_SINGLE);
	cv.notify_one();
	if (IExec->SetSignal(0, SIGF_SINGLE) & SIGF_SINGLE)
		std::abort();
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

	test_spurious_wake(false);
	test_spurious_wake(true);

	std::thread t1(call_from_thread);
	std::cout << "Start join" << std::endl;
	t1.join();
	std::cout << "Join done" << std::endl;
	return 0;
}
