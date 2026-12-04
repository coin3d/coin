#include <Inventor/SoDB.h>
#include <Inventor/nodes/SoSeparator.h>

#ifdef COIN_THREADSAFE_TEST
#include <atomic>
#include <thread>
#include <vector>
#endif

int main()
{
  SoDB::init();
  int first = 1;
  bool failed = false;

  SoSeparator * original = new SoSeparator;
  original->ref();
  original->setUserData(&first);
  SoNode * copy = original->copy();
  copy->ref();
  if (copy->getUserData() != &first) failed = true;
  copy->setUserData(NULL);
  if (copy->getUserData() != NULL || original->getUserData() != &first) failed = true;
  copy->unref();
  original->unref();

#ifdef COIN_THREADSAFE_TEST
  int second = 2;
  SoSeparator * shared = new SoSeparator;
  shared->ref();
  std::atomic<bool> racefailed(false);
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([&, t]() {
      for (int i = 0; i < 1000; ++i) {
        shared->setUserData((i + t) & 1 ? &first : &second);
        void * value = shared->getUserData();
        if (value != &first && value != &second) racefailed = true;
        SoSeparator * local = new SoSeparator;
        local->ref();
        local->setUserData(&first);
        local->unref();
      }
    });
  }
  for (size_t i = 0; i < threads.size(); ++i) threads[i].join();
  if (racefailed) failed = true;
  shared->unref();
#endif

  SoDB::finish();
  return failed ? 1 : 0;
}
