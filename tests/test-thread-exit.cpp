/**
 * Tests what happens with the thread-specific data of a thread that ends.
 * AmigaOS often gives the next thread the same task address, so nothing of the
 * old one must be found there.
 *
 * Runs all cases, or only the one given as argument. Without the fixes in
 * gthr-amigaos-native.c some of them can hang or crash.
 */
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <bits/gthr.h>

static const int THREADS = 40;
static std::atomic<int> bad;
static std::atomic<int> destroyed;

// One thread after another
template <typename F> static void each (F f)
{
  for (int i = 0; i < THREADS; i++)
    {
      std::thread t (f);
      t.join ();
    }
}

static void all_destroyed ()
{
  if (destroyed != THREADS)
    {
      std::printf ("destroyed %d of %d\n", (int) destroyed, THREADS);
      bad++;
    }
}

// 1. A plain value: each thread has to start with the initial one.
thread_local int plain = 1;
static void value () { each ([] { if (plain != 1) bad++; plain += 5; }); }

// 2. An object: its memory has to be there still when its destructor runs.
struct Object
{
  unsigned magic[4];
  Object () { for (unsigned &m : magic) m = 0x600DF00D; }
  bool good () const
  {
    for (unsigned m : magic)
      if (m != 0x600DF00D)
        return false;
    return true;
  }
  ~Object ()
  {
    destroyed++;
    // Takes the object's memory, if that has been freed already.
    void *p[8];
    for (void *&q : p)
      if ((q = std::malloc (sizeof (Object) + 4)))
        std::memset (q, 0xAA, sizeof (Object) + 4);
    if (!good ())
      bad++;
    for (void *q : p)
      std::free (q);
  }
};
// In a function, because for AmigaOS GCC doesn't register the destructor of one
// outside.
static Object &object () { static thread_local Object o; return o; }
static void objects ()
{
  each ([] { if (!object ().good ()) bad++; });
  all_destroyed ();
}

// 3. A key without a destructor: a new thread has to find nothing there.
static __gthread_key_t key;
static void keys ()
{
  __gthread_key_create (&key, 0);
  each ([] {
    if (__gthread_getspecific (key))
      bad++;
    __gthread_setspecific (key, &key);
  });
}

// 4. A destructor that uses a thread_local again: the next thread has to start
// afresh all the same.
struct Again { int n = 0; ~Again () { destroyed++; plain += 5; } };
static Again &local () { static thread_local Again a; return a; }
static void again ()
{
  each ([] { if (++local ().n != 1 || plain != 1) bad++; });
  all_destroyed ();
}

// 5. A destructor that is the first to use another object: that one has to be
// destroyed too, and before its memory is freed.
struct Late { bool used = false; ~Late () { if (!object ().good ()) bad++; } };
static Late &late () { static thread_local Late l; return l; }
static void nested ()
{
  each ([] { late ().used = true; });
  all_destroyed ();
}

// 6. Values and objects in several threads at the same time.
static void parallel ()
{
  for (int i = 0; i < THREADS / 4; i++)
    {
      std::thread t[4];
      for (std::thread &one : t)
        one = std::thread ([] {
          for (int n = 0; n < 100; n++)
            {
              if (plain != 1 + n || !object ().good ())
                {
                  bad++;
                  break;
                }
              plain++;
              std::this_thread::yield ();
            }
        });
      for (std::thread &one : t)
        one.join ();
    }
}

int main (int argc, char **argv)
{
  static const struct { const char *name; void (*run) (); } cases[] =
    {
      { "value", value }, { "object", objects }, { "key", keys },
      { "again", again }, { "nested", nested }, { "parallel", parallel }
    };
  bool failed = false;
  for (auto &c : cases)
    {
      if (argc > 1 && std::strcmp (argv[1], c.name))
        continue;
      bad = destroyed = 0;
      c.run ();
      std::printf ("%s: %s, %d wrong in %d threads\n", c.name,
                   bad ? "FAILED" : "passed", (int) bad, THREADS);
      std::fflush (stdout);
      failed |= bad != 0;
    }
  return failed ? 20 : 0;
}
