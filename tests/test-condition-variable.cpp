/**
 * Tests std::condition_variable in threads that __gthread_create() didn't start:
 * here the main thread, before and after the first std::thread exists.
 *
 * Runs all cases, or only the one given as argument (first, notify, main, timed).
 * Each case runs in a program of its own when all are asked for, because the
 * first two are about the very first use of threads in a program.
 *
 * Without the fix in gthr-amigaos-native.c "first" and "notify" crash.
 */
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

static std::mutex m;
static std::condition_variable cv;
static bool ready;

// 1. A timed wait is the first thing the program does with threads.
static int first ()
{
  std::unique_lock<std::mutex> l (m);
  std::cv_status s = cv.wait_for (l, std::chrono::milliseconds (50));
  return s == std::cv_status::timeout ? 0 : 1;
}

// 2. A notification is the first thing.
static int notify ()
{
  cv.notify_one ();
  cv.notify_all ();
  return 0;
}

// 3. The main thread waits and a std::thread wakes it. The condition must
// not be looked at over and over: a wait that returns at once would do that.
static int main_waits ()
{
  int looks = 0;
  std::thread t ([] {
    std::this_thread::sleep_for (std::chrono::milliseconds (100));
    { std::lock_guard<std::mutex> g (m); ready = true; }
    cv.notify_all ();
  });
  {
    std::unique_lock<std::mutex> l (m);
    cv.wait (l, [&] { looks++; return ready || looks > 1000; });
  }
  t.join ();
  if (looks > 3)
    std::printf ("the condition was looked at %d times\n", looks);
  return looks <= 3 ? 0 : 1;
}

// 4. Timed waits in the main thread, after a std::thread has run: each must
// end with a timeout, and not early.
static int timed ()
{
  int bad = 0;
  std::thread ([] {}).join ();
  for (int i = 0; i < 10; i++)
    {
      auto a = std::chrono::steady_clock::now ();
      std::unique_lock<std::mutex> l (m);
      std::cv_status s = cv.wait_until (l, a + std::chrono::milliseconds (50));
      auto d = std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now () - a).count ();
      if (s != std::cv_status::timeout || d < 45 || d > 1000)
        {
          std::printf ("wait %d: %s after %d ms\n", i, s == std::cv_status::timeout ? "timeout" : "no timeout", (int) d);
          bad++;
        }
    }
  return bad;
}

static const struct { const char *name; int (*run) (); } cases[] = {
  { "first", first }, { "notify", notify }, { "main", main_waits }, { "timed", timed },
};

int main (int argc, char **argv)
{
  if (argc > 1)
    {
      for (auto &c : cases)
        if (!std::strcmp (argv[1], c.name))
          {
            int r = c.run ();
            std::printf ("%s: %s\n", c.name, r ? "FAILED" : "passed");
            return r ? 5 : 0;
          }
      std::printf ("unknown case: %s\n", argv[1]);
      return 20;
    }

  int failed = 0;
  for (auto &c : cases)
    {
      std::string command = std::string (argv[0]) + " " + c.name;
      if (std::system (command.c_str ()) != 0)
        {
          std::printf ("%s: did not pass\n", c.name);
          failed++;
        }
    }
  std::printf ("%s\n", failed ? "FAILED" : "all passed");
  return failed ? 5 : 0;
}
