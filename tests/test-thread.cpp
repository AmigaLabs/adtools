#include <bits/gthr.h>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <system_error>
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

// The main task and each worker need a non-empty ID.
static void test_thread_ids() {
	const auto parent = std::this_thread::get_id();
	if (parent == std::thread::id())
		std::abort();

	for (int i = 0; i < 40; ++i) {
		std::thread::id observed;
		std::thread worker([&] { observed = std::this_thread::get_id(); });
		const auto expected = worker.get_id();
		worker.join();
		if (observed != expected || observed == parent ||
		    observed == std::thread::id() || worker.joinable() ||
		    std::this_thread::get_id() != parent)
			std::abort();
	}
}

// Deleting a key removes every task's value without calling its destructor.
static void test_key_delete() {
	__gthread_key_t keep, key;
	if (__gthread_key_create(&keep, nullptr) ||
	    __gthread_setspecific(keep, &keep) ||
	    __gthread_key_create(&key, [](void *) { std::abort(); }) ||
	    __gthread_setspecific(key, &key))
		std::abort();

	std::thread worker([&] {
		__gthread_key_t next;
		if (__gthread_getspecific(key) ||
		    __gthread_setspecific(key, &key) ||
		    __gthread_key_delete(key) ||
		    __gthread_key_create(&next, nullptr) ||
		    next.id != key.id || __gthread_getspecific(next))
			std::abort();
		key = next;
	});
	worker.join();

	if (__gthread_getspecific(key) || __gthread_getspecific(keep) != &keep ||
	    __gthread_key_delete(key) || __gthread_key_delete(keep))
		std::abort();
}

// A failed self-join must leave the worker joinable by its parent.
static void test_self_join() {
	std::mutex mutex;
	std::condition_variable done;
	bool checked = false;
	std::unique_lock<std::mutex> lock(mutex);
	std::thread worker([&] {
		// Wait until the parent has finished constructing worker.
		std::lock_guard<std::mutex> guard(mutex);
		try {
			worker.join();
			std::abort();
		} catch (const std::system_error& e) {
			if (e.code() != std::errc::resource_deadlock_would_occur)
				std::abort();
		}
		checked = true;
		done.notify_one();
	});
	done.wait(lock, [&] { return checked; });
	lock.unlock();
	worker.join();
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
	test_self_join();
	test_thread_ids();
	test_key_delete();

	std::thread t1(call_from_thread);
	std::cout << "Start join" << std::endl;
	t1.join();
	std::cout << "Join done" << std::endl;
	return 0;
}
