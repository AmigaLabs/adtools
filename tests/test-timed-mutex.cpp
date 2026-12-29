/**
 * Tests std::timed_mutex and std::recursive_timed_mutex: try_lock_for() and
 * try_lock_until() on a free mutex, on one that another thread holds, and on
 * one that is released while the caller waits.
 *
 * Prints one line per check, and "ALL OK" or "FAILED <n>" at the end.
 *
 * Without __gthread_mutex_timedlock() in gthr-amigaos-native.c it does not link.
 */
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
using namespace std::chrono;
static int failed;
static void check(const char *what, bool ok, long ms) { printf("%s %s (%ld ms)\n", ok ? "ok  " : "FAIL", what, ms); if (!ok) failed++; }
template <class F> static long timed(F f, bool &r) { auto t = steady_clock::now(); r = f(); return (long)duration_cast<milliseconds>(steady_clock::now() - t).count(); }

int main()
{
  bool r; long ms;
  std::timed_mutex m;
  ms = timed([&] { return m.try_lock_for(milliseconds(200)); }, r);
  check("free mutex: try_lock_for succeeds at once", r && ms < 100, ms);
  {
    std::thread t([&] { bool r2; long ms2 = timed([&] { return m.try_lock_for(milliseconds(300)); }, r2);
                        check("held by another thread: try_lock_for(300 ms) fails after about 300 ms", !r2 && ms2 >= 280 && ms2 < 600, ms2); });
    t.join();
  }
  {
    std::thread t([&] { bool r2; long ms2 = timed([&] { return m.try_lock_until(system_clock::now() + milliseconds(200)); }, r2);
                        check("held: try_lock_until(now + 200 ms) fails after about 200 ms", !r2 && ms2 >= 180 && ms2 < 500, ms2); });
    t.join();
  }
  {
    std::thread t([&] { bool r2; long ms2 = timed([&] { return m.try_lock_for(milliseconds(2000)); }, r2);
                        check("held, released after 250 ms: try_lock_for(2 s) succeeds after about 250 ms", r2 && ms2 >= 200 && ms2 < 700, ms2);
                        if (r2) m.unlock(); });
    std::this_thread::sleep_for(milliseconds(250));
    m.unlock();
    t.join();
  }
  ms = timed([&] { return m.try_lock_for(milliseconds(0)); }, r);
  check("free again: try_lock_for(0) succeeds", r, ms);
  if (r) m.unlock();
  m.lock();
  {
    std::thread t([&] { bool r2; long ms2 = timed([&] { return m.try_lock_for(milliseconds(-5)); }, r2);
                        check("held: a time in the past fails at once", !r2 && ms2 < 100, ms2); });
    t.join();
  }
  m.unlock();

  std::recursive_timed_mutex rm;
  ms = timed([&] { return rm.try_lock_for(milliseconds(100)) && rm.try_lock_for(milliseconds(100)); }, r);
  check("recursive: the owner locks it twice at once", r && ms < 100, ms);
  {
    std::thread t([&] { bool r2; long ms2 = timed([&] { return rm.try_lock_for(milliseconds(200)); }, r2);
                        check("recursive, held by another thread: fails after about 200 ms", !r2 && ms2 >= 180 && ms2 < 500, ms2); });
    t.join();
  }
  rm.unlock(); rm.unlock();
  {
    std::thread t([&] { bool r2; long ms2 = timed([&] { return rm.try_lock_until(steady_clock::now() + milliseconds(200)); }, r2);
                        check("recursive, free: another thread gets it at once", r2 && ms2 < 100, ms2); if (r2) rm.unlock(); });
    t.join();
  }
  // four threads count under the timed mutex
  int count = 0;
  std::thread th[4];
  for (auto &t : th) t = std::thread([&] { for (int i = 0; i < 200; i++) { if (m.try_lock_for(seconds(5))) { count++; m.unlock(); } } });
  for (auto &t : th) t.join();
  check("four threads, 200 locks each: all got it", count == 800, count);
  if (failed) printf("FAILED %d\n", failed); else puts("ALL OK");
  return failed ? 5 : 0;
}
