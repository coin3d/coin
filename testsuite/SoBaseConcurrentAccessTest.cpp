#include <Inventor/SoDB.h>
#include <Inventor/SbName.h>
#include <Inventor/nodes/SoSeparator.h>

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

int main()
{
  SoDB::init();
  SoSeparator * node = new SoSeparator;
  node->ref();
  std::atomic<bool> failed(false);
  std::vector<std::thread> threads;

  threads.emplace_back([&]() {
    for (int i = 0; i < 10000; ++i) {
      node->setName(i & 1 ? "first" : "second");
    }
  });
  threads.emplace_back([&]() {
    for (int i = 0; i < 10000; ++i) {
      SbName name = node->getName();
      const char * value = name.getString();
      if (std::strcmp(value, "") && std::strcmp(value, "first") &&
          std::strcmp(value, "second")) failed = true;
    }
  });
  for (int t = 0; t < 2; ++t) {
    threads.emplace_back([&]() {
      for (int i = 0; i < 10000; ++i) {
        node->ref();
        if (node->getRefCount() < 1) failed = true;
        node->unrefNoDelete();
      }
    });
  }
  for (size_t i = 0; i < threads.size(); ++i) threads[i].join();
  if (node->getRefCount() != 1) failed = true;
  node->unref();
  SoDB::finish();
  return failed ? 1 : 0;
}
