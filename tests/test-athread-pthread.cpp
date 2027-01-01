/* The C++ thread library on top of the C library's pthreads: -mcrt=clib4 -athread=pthread */
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace std::chrono;

static int failures;

static void check(bool good, const char *what)
{
	std::cout << (good ? "ok     " : "FAILED ") << what << std::endl;
	if (!good)
		failures++;
}

/* Whether WAIT ends without a signal, and after about 100 ms */
template <class Wait> static bool times_out(Wait wait)
{
	const auto start = steady_clock::now();
	const bool signalled = wait();
	const auto took = duration_cast<milliseconds>(steady_clock::now() - start).count();
	return !signalled && took >= 90 && took < 2000;
}

static thread_local int counted;

static std::atomic<int> made, gone;
struct Object
{
	int value;
	Object() : value(0) { made++; }
	~Object() { gone++; }
};
static thread_local Object object;

int main()
{
	std::mutex m;
	std::condition_variable cv;
	{
		std::unique_lock<std::mutex> l(m);
		const auto never = [] { return false; };
		check(times_out([&] { return cv.wait_for(l, milliseconds(100), never); }), "condition_variable::wait_for");
		check(times_out([&] { return cv.wait_until(l, steady_clock::now() + milliseconds(100), never); }), "wait_until, steady_clock");
		check(times_out([&] { return cv.wait_until(l, system_clock::now() + milliseconds(100), never); }), "wait_until, system_clock");
	}
	{
		int turn = 0, lost = 0;
		std::vector<std::thread> threads;
		for (int i = 0; i < 8; i++)
			threads.emplace_back([&, i] {
				for (int k = 0; k < 50; k++) {
					std::unique_lock<std::mutex> l(m);
					if (!cv.wait_for(l, seconds(10), [&] { return turn % 8 == i; }))
						lost++;
					turn++;
					cv.notify_all();
				}
			});
		for (auto &t : threads)
			t.join();
		check(turn == 400 && lost == 0, "eight threads take turns, no signal is lost");
	}
	{
		std::recursive_mutex r;
		r.lock();
		r.lock();
		bool other = true;
		std::thread([&] { other = r.try_lock(); }).join();
		r.unlock();
		r.unlock();
		bool after = false;
		std::thread([&] { after = r.try_lock(); if (after) r.unlock(); }).join();
		check(!other && after, "recursive_mutex");
	}
	{
		std::timed_mutex t;
		t.lock();
		bool good = false;
		std::thread([&] { good = times_out([&] { return t.try_lock_for(milliseconds(100)); }); }).join();
		t.unlock();
		check(good && t.try_lock_for(milliseconds(100)), "timed_mutex");
		t.unlock();
	}
	{
		std::once_flag once;
		int calls = 0;
		bool caught = false;
		try {
			std::call_once(once, [&] { calls++; throw std::runtime_error("first"); });
		} catch (const std::runtime_error &) {
			caught = true;
		}
		std::vector<std::thread> threads;
		for (int i = 0; i < 4; i++)
			threads.emplace_back([&] { std::call_once(once, [&] { calls++; }); });
		for (auto &t : threads)
			t.join();
		check(caught && calls == 2, "call_once, the first time with an exception");
	}
	{
		std::atomic<int> sum(0);
		for (int round = 0; round < 20; round++) {
			std::vector<std::thread> threads;
			for (int i = 0; i < 16; i++)
				threads.emplace_back([&] { sum += ++counted; });
			for (auto &t : threads)
				t.join();
		}
		check(sum == 320, "320 threads, each with a thread_local of its own");
	}
	{
		for (int i = 0; i < 10; i++)
			std::thread([] { object.value++; }).join();
		check(made == 10 && gone == 10, "a thread_local object is destroyed with its thread");
	}
	std::cout << (failures ? "FAILED" : "OK") << std::endl;
	return failures ? 5 : 0;
}
