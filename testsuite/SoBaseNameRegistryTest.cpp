#include <Inventor/SoDB.h>
#include <Inventor/engines/SoElapsedTime.h>
#include <Inventor/lists/SoBaseList.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/sensors/SoNodeSensor.h>

#include <cstdlib>
#include <iostream>
#include <string>

#ifdef TEST_CONCURRENT_REGISTRY
#include <atomic>
#include <functional>
#include <thread>
#endif

static void
check(bool condition, const char * message)
{
  if (!condition) {
    std::cerr << message << '\n';
    std::exit(EXIT_FAILURE);
  }
}

static void
renameDyingNode(void *, SoSensor * sensor)
{
  static_cast<SoNodeSensor *>(sensor)->getAttachedNode()->setName("registryNew");
}

class NameReadingSeparator : public SoSeparator {
public:
  SoType getTypeId() const override
  {
    const SbName current = this->getName();
    if (current != SbName::empty()) {
      (void) SoBase::getNamedBase(current, SoEngine::getClassTypeId());
    }
    return SoSeparator::getTypeId();
  }
};

static void
testRegistry()
{
  const SbName shared("registryShared");
  const SoType nodeType = SoNode::getClassTypeId();
  const SoType engineType = SoEngine::getClassTypeId();

  SoSeparator * first = new SoSeparator;
  SoSeparator * second = new NameReadingSeparator;
  SoElapsedTime * engine = new SoElapsedTime;
  first->ref();
  second->ref();
  engine->ref();
  first->setName(shared);
  second->setName(shared);
  engine->setName(shared);

  check(SoBase::getNamedBase(shared, nodeType) == second, "Expected the newest matching node");
  check(SoBase::getNamedBase(shared, engineType) == engine, "Expected the engine");
  first->setName(shared);
  check(SoBase::getNamedBase(shared, nodeType) == first, "Registering again should refresh lookup order");
  SoBaseList matches;
  matches.addReferences(FALSE);
  check(SoBase::getNamedBases(shared, matches, nodeType) == 2 &&
        matches[0] == second && matches[1] == first, "Expected both nodes in registration order");

  const SbName temporary("registryTemporary");
  {
    std::string buffer(temporary.getString());
    SoBase::addName(first, buffer.c_str());
    buffer.assign(buffer.size(), 'x');
  }
  check(first->getName() == temporary, "The registry must own the key independently of the input");
  check(SoBase::getNamedBase(temporary, nodeType) == first, "Temporary key lookup failed");
  check(SoBase::getNamedBase(shared, nodeType) == second, "Replacing the name left a stale entry");
  {
    const std::string stale(shared.getString());
    SoBase::removeName(first, stale.c_str());
    check(first->getName() == temporary, "Removing a stale name cleared the current name");
    const std::string current(temporary.getString());
    SoBase::removeName(first, current.c_str());
    SoBase::removeName(first, current.c_str());
  }
  check(first->getName() == SbName::empty(), "The reverse mapping should be gone");
  check(SoBase::getNamedBase(temporary, nodeType) == NULL, "The forward mapping should be gone");
  first->setName(temporary);

  SoNodeSensor sensor;
  sensor.setDeleteCallback(renameDyingNode);
  sensor.attach(first);
  first->unref();
  check(SoBase::getNamedBase(temporary, nodeType) == NULL, "Destruction left the old name registered");
  check(SoBase::getNamedBase("registryNew", nodeType) == NULL, "Destruction left the callback's name registered");
  second->setName(SbName::empty());
  check(second->getName() == SbName::empty() &&
        SoBase::getNamedBase(shared, nodeType) == NULL, "An empty name should clear the registration");
  second->unref();
  engine->unref();
  check(SoBase::getNamedBase(shared, SoBase::getClassTypeId()) == NULL, "The shared name should be unregistered");
}

#ifdef TEST_CONCURRENT_REGISTRY
static void
testConcurrentRegistry()
{
  SoSeparator * node = new SoSeparator;
  node->ref();
  const SbName left("registryLeft");
  const SbName right("registryRight");
  const SoType type = SoNode::getClassTypeId();
  node->setName(left);

  std::atomic<int> ready(0);
  const auto write = [&](const SbName & name) {
    ++ready;
    while (ready.load() < 2) std::this_thread::yield();
    for (int i = 0; i < 20000; ++i) {
      node->setName(name);
      const SbName observed = node->getName();
      check(observed == left || observed == right, "A rename exposed an intermediate name");
    }
  };
  std::thread first(write, std::cref(left));
  std::thread second(write, std::cref(right));
  first.join();
  second.join();

  const SbName current = node->getName();
  const SbName stale = current == left ? right : left;
  SoBaseList matches;
  matches.addReferences(FALSE);
  check(SoBase::getNamedBases(current, matches, type) == 1 && matches[0] == node,
        "Expected exactly one entry for the final registration");
  check(SoBase::getNamedBase(stale, type) == NULL, "Concurrent renames left a stale entry");
  node->unref();
  check(SoBase::getNamedBase(current, type) == NULL, "Destruction left the final name registered");
}
#endif

int
main(int argc, char **)
{
  SoDB::init();
#ifdef TEST_CONCURRENT_REGISTRY
  if (argc > 1) testConcurrentRegistry();
  else
#else
  (void) argc;
#endif
  testRegistry();
  SoDB::finish();
  return EXIT_SUCCESS;
}
