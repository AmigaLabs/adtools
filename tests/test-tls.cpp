#include <thread>

#include <proto/dos.h>

#include <stdio.h>


static int destroyed;

class Test
{
  int testVar;
public:
  Test()
  {
    IDOS->Printf("Construct Test\n");
    testVar = 1;
  }

  ~Test()
  {
    destroyed = testVar;
    IDOS->Printf("Destruct Test\n");
  }

  void test(int value)
  {
    testVar = value;
    IDOS->Printf("test()\n");
  }
};

thread_local Test test;

static void call_from_thread()
{
  IDOS->Printf("Inside thread\n");
  test.test(42);
}

int main(void)
{
  IDOS->Printf("Inside main()\n");

  test.test(17);

  std::thread t1(call_from_thread);

  t1.join();

  // The worker destructor must see its own value before TLS is released.
  if (destroyed != 42)
    return 1;

  IDOS->Printf("Exit main()\n");

  return 0;
}
