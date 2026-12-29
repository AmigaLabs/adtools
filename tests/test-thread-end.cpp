/**
 * Tests a program that ends while one of its threads is still alive, and a
 * thread that joins itself.  One case per run: test-thread-end <case>
 *
 *  1  main() returns while a detached thread sleeps for 2 s
 *  4  exit() in main() while a thread works for 1 s
 *  5  a thread joins itself: std::system_error is expected
 *  6  a thread is joined, then main() returns
 *  2  exit() called from a thread             (not handled: never ends)
 *  3  exit() while a thread waits for ever    (never ends: nothing can end a task from outside)
 *
 * Without the patch "Wait for the program's threads when it ends" the thread
 * of cases 1 and 4 crashes, and case 5 never returns.
 */
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <system_error>
#include <thread>
std::mutex m;
std::condition_variable cv;
struct Late { ~Late() { puts("static destructor ran"); fflush(stdout); } } late;
int main(int argc, char **argv)
{
  int n = argc > 1 ? atoi(argv[1]) : 1;
  if (n == 1) {                       // main returns while a detached thread sleeps 2 s
    std::thread t([] { std::this_thread::sleep_for(std::chrono::seconds(2)); puts("thread woke up and ends"); fflush(stdout); });
    t.detach();
    puts("main returns"); fflush(stdout);
    return 0;
  }
  if (n == 2) {                       // exit() called from a thread
    std::thread t([] { puts("exit from a thread"); fflush(stdout); exit(0); });
    t.join();
  }
  if (n == 3) {                       // exit() while a thread waits on a condition variable
    std::thread t([] { std::unique_lock<std::mutex> l(m); cv.wait(l, [] { return false; }); });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    puts("exit while a thread waits"); fflush(stdout);
    exit(0);
  }
  if (n == 4) {                       // exit() from main while a joinable thread works for 1 s
    new std::thread([] { std::this_thread::sleep_for(std::chrono::seconds(1)); puts("worker ends"); fflush(stdout); });   // never destroyed
    puts("exit while a worker runs"); fflush(stdout);
    exit(0);
  }
  if (n == 5) {                       // a thread joins itself: std::system_error expected
    static std::thread *self;
    std::mutex gate; gate.lock();
    std::thread t([&] { gate.lock(); try { self->join(); puts("WRONG: join returned"); } catch (const std::system_error &e) { printf("system_error: %s\n", e.what()); } fflush(stdout); gate.unlock(); });
    self = &t; gate.unlock();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    if (t.joinable()) t.join();
    puts("case 5 done");
  }
  if (n == 6) {                       // nothing special: thread joined, then return
    std::thread t([] { puts("thread"); fflush(stdout); });
    t.join();
    puts("case 6 done");
  }
  return 0;
}
