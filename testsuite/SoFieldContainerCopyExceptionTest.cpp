#include <Inventor/SoDB.h>
#include <Inventor/engines/SoEngine.h>
#include <Inventor/engines/SoSubEngine.h>
#include <Inventor/fields/SoSFInt32.h>
#include <Inventor/fields/SoSFNode.h>
#include <Inventor/nodes/SoCube.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoSubNode.h>

#include <cstdio>
#include <cstring>
#include <stdexcept>

class ThrowCopyNode : public SoSeparator {
  SO_NODE_HEADER(ThrowCopyNode);
public:
  SoSFNode self;
  static bool throwOnCopy;
  static bool throwOnGetAllFields;
  static bool throwOnDestroy;
  static ThrowCopyNode * failedDestroy;
  static int destroyed;
  static void initClass() { SO_NODE_INIT_CLASS(ThrowCopyNode, SoSeparator, "Separator"); }
  ThrowCopyNode() {
    SO_NODE_CONSTRUCTOR(ThrowCopyNode);
    SO_NODE_ADD_FIELD(self, (NULL));
  }
  int getAllFields(SoFieldList & list) const override {
    if (throwOnGetAllFields) throw std::runtime_error("getAllFields failure");
    return SoSeparator::getAllFields(list);
  }
  void copyContents(const SoFieldContainer * from, SbBool connections) override {
    SoSeparator::copyContents(from, connections);
    if (throwOnCopy) throw std::runtime_error("node copy failure");
  }
protected:
  void destroy(void) override {
    if (throwOnDestroy) {
      throwOnDestroy = false;
      failedDestroy = this;
      throw std::runtime_error("destroy failure");
    }
    SoSeparator::destroy();
  }
  ~ThrowCopyNode() override { ++destroyed; }
};
SO_NODE_SOURCE(ThrowCopyNode);
bool ThrowCopyNode::throwOnCopy = false;
bool ThrowCopyNode::throwOnGetAllFields = false;
bool ThrowCopyNode::throwOnDestroy = false;
ThrowCopyNode * ThrowCopyNode::failedDestroy = NULL;
int ThrowCopyNode::destroyed = 0;

class ThrowCopyEngine : public SoEngine {
  SO_ENGINE_HEADER(ThrowCopyEngine);
public:
  SoSFInt32 input;
  static bool throwOnCopy;
  static int destroyed;
  static void initClass() { SO_ENGINE_INIT_CLASS(ThrowCopyEngine, SoEngine, "Engine"); }
  ThrowCopyEngine() {
    SO_ENGINE_CONSTRUCTOR(ThrowCopyEngine);
    SO_ENGINE_ADD_INPUT(input, (0));
  }
  void copyContents(const SoFieldContainer * from, SbBool connections) override {
    SoEngine::copyContents(from, connections);
    if (throwOnCopy) throw std::runtime_error("engine copy failure");
  }
protected:
  ~ThrowCopyEngine() override { ++destroyed; }
  void evaluate() override {}
};
SO_ENGINE_SOURCE(ThrowCopyEngine);
bool ThrowCopyEngine::throwOnCopy = false;
int ThrowCopyEngine::destroyed = 0;

static bool check(bool condition, const char * message)
{
  if (!condition) std::fprintf(stderr, "FAIL: %s\n", message);
  return condition;
}

int main()
{
  SoDB::init();
  ThrowCopyNode::initClass();
  ThrowCopyEngine::initClass();
  bool ok = true;

  ThrowCopyNode * node = new ThrowCopyNode;
  node->ref();
  node->addChild(new SoCube);
  for (int i = 0; i < 3; ++i) {
    ThrowCopyNode::throwOnCopy = true;
    bool threw = false;
    try { (void)node->copy(); }
    catch (const std::runtime_error &) { threw = true; }
    ok &= check(threw, "node copy did not throw");
    ok &= check(ThrowCopyNode::destroyed == 2 * i + 1,
                "failed node copy leaked its root");
    ThrowCopyNode::throwOnCopy = false;
    SoNode * copy = node->copy();
    copy->ref();
    ok &= check(copy != node, "node copy reused the source");
    ok &= check(static_cast<SoSeparator *>(copy)->getNumChildren() == 1,
                "node copy lost its child");
    copy->unref();
    ok &= check(ThrowCopyNode::destroyed == 2 * i + 2,
                "successful node copy did not release normally");
  }

  node->self.setValue(node);
  ThrowCopyNode * selfcopy = static_cast<ThrowCopyNode *>(node->copy());
  selfcopy->ref();
  ok &= check(selfcopy->self.getValue() == selfcopy,
              "self reference did not resolve to the copy");
  selfcopy->self.setValue(NULL);
  selfcopy->unref();

  // Aborted copy after forming a self-reference cycle must release the copy.
  {
    const int before = ThrowCopyNode::destroyed;
    ThrowCopyNode::throwOnCopy = true;
    bool threw = false;
    try { (void)node->copy(); }
    catch (const std::runtime_error &) { threw = true; }
    ok &= check(threw, "self-referencing node copy did not throw");
    ok &= check(ThrowCopyNode::destroyed == before + 1,
                "aborted self-referencing copy leaked its cycle");
    ThrowCopyNode::throwOnCopy = false;
  }

  // Aborted copy after forming a mutual two-node cycle must release both copies.
  {
    ThrowCopyNode * peer = new ThrowCopyNode;
    peer->ref();
    node->self.setValue(peer);
    peer->self.setValue(node);
    const int before = ThrowCopyNode::destroyed;
    ThrowCopyNode::throwOnCopy = true;
    bool threw = false;
    try { (void)node->copy(); }
    catch (const std::runtime_error &) { threw = true; }
    ok &= check(threw, "mutual-cycle node copy did not throw");
    ok &= check(ThrowCopyNode::destroyed == before + 2,
                "aborted mutual-cycle copy leaked its nodes");
    ThrowCopyNode::throwOnCopy = false;
    peer->self.setValue(NULL);
    node->self.setValue(NULL);
    peer->unref();
  }

  // Aborted copy must not call std::terminate when getAllFields() throws
  // during unwind, and must still break the cycle and restore the TLS stack.
  {
    node->self.setValue(node);
    const int before = ThrowCopyNode::destroyed;
    ThrowCopyNode::throwOnCopy = true;
    ThrowCopyNode::throwOnGetAllFields = true;
    bool threw = false;
    try { (void)node->copy(); }
    catch (const std::runtime_error &) { threw = true; }
    ThrowCopyNode::throwOnGetAllFields = false;
    ThrowCopyNode::throwOnCopy = false;
    ok &= check(threw, "throwing getAllFields node copy did not propagate original exception");
    ok &= check(ThrowCopyNode::destroyed == before + 1,
                "aborted copy leaked cycle when getAllFields() threw");
    ThrowCopyNode * recovered = static_cast<ThrowCopyNode *>(node->copy());
    recovered->ref();
    ok &= check(recovered != node && recovered->self.getValue() == recovered,
                "subsequent copy failed after getAllFields() threw during unwind");
    recovered->self.setValue(NULL);
    recovered->unref();
  }

  node->self.setValue(NULL);

  // A destroy() failure while releasing an aborted copy must not leave
  // the dictionary frame in TLS or replace the original copy exception.
  {
    const int before = ThrowCopyNode::destroyed;
    ThrowCopyNode::throwOnCopy = true;
    ThrowCopyNode::throwOnDestroy = true;
    bool originalexception = false;
    try { (void)node->copy(); }
    catch (const std::runtime_error & error) {
      originalexception = std::strcmp(error.what(), "node copy failure") == 0;
    }
    ThrowCopyNode::throwOnCopy = false;
    ok &= check(originalexception, "destroy failure replaced the copy exception");
    ok &= check(SoFieldContainer::findCopy(node, FALSE) == NULL,
                "destroy failure left a copy dictionary frame in TLS");
    ok &= check(ThrowCopyNode::failedDestroy != NULL,
                "destroy failure was not exercised");
    if (ThrowCopyNode::failedDestroy) {
      ThrowCopyNode::failedDestroy->ref();
      ThrowCopyNode::failedDestroy->unref();
      ThrowCopyNode::failedDestroy = NULL;
    }
    ok &= check(ThrowCopyNode::destroyed == before + 1,
                "failed copy could not be released after destroy recovered");
    SoNode * recovered = node->copy();
    recovered->ref();
    recovered->unref();
  }

  node->unref();

  ThrowCopyEngine * engine = new ThrowCopyEngine;
  engine->ref();
  engine->input.setValue(42);
  for (int i = 0; i < 3; ++i) {
    ThrowCopyEngine::throwOnCopy = true;
    bool threw = false;
    try { (void)engine->copy(); }
    catch (const std::runtime_error &) { threw = true; }
    ok &= check(threw, "engine copy did not throw");
    ok &= check(ThrowCopyEngine::destroyed == 2 * i + 1,
                "failed engine copy leaked its root");
    ThrowCopyEngine::throwOnCopy = false;
    ThrowCopyEngine * copy = static_cast<ThrowCopyEngine *>(engine->copy());
    copy->ref();
    ok &= check(copy->input.getValue() == 42, "engine copy lost its field");
    copy->unref();
    ok &= check(ThrowCopyEngine::destroyed == 2 * i + 2,
                "successful engine copy did not release normally");
  }
  engine->unref();

  SoDB::finish();
  return ok ? 0 : 1;
}
