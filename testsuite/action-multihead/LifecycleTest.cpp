#include <Inventor/SoDB.h>
#include <Inventor/SoPath.h>
#include <Inventor/actions/SoCallbackAction.h>
#include <Inventor/lists/SoPathList.h>
#include <Inventor/nodes/SoGroup.h>

#include <cstring>
#include <iostream>
#include <utility>
#include <vector>

struct TraversalFailure { int code; };
enum class Mode { Normal, Prune, Abort, Throw };

struct Event {
  SoNode * root;
  bool begin;
};

class RecordingAction : public SoCallbackAction {
public:
  std::vector<Event> events;

protected:
  void beginTraversal(SoNode * node) override
  {
    events.push_back({node, true});
    SoCallbackAction::beginTraversal(node);
  }

  void endTraversal(SoNode * node) override
  {
    events.push_back({node, false});
    SoCallbackAction::endTraversal(node);
  }
};

struct RootContext {
  RecordingAction & action;
  SoGroup * left;
  SoGroup * right;
  Mode mode;
  int children;
};

static SoCallbackAction::Response rootCallback(void * data,
                                               SoCallbackAction *,
                                               const SoNode * node)
{
  auto & ctx = *static_cast<RootContext *>(data);
  if (node != ctx.left && node != ctx.right) {
    ++ctx.children;
  }
  if (node != ctx.action.events.front().root) return SoCallbackAction::CONTINUE;

  switch (ctx.mode) {
    case Mode::Prune: return SoCallbackAction::PRUNE;
    case Mode::Abort: return SoCallbackAction::ABORT;
    case Mode::Throw: throw TraversalFailure{17};
    case Mode::Normal: return SoCallbackAction::CONTINUE;
  }
  return SoCallbackAction::CONTINUE;
}

static bool pairs(const std::vector<Event> & events, std::size_t roots)
{
  if (events.size() != roots * 2) return false;
  for (std::size_t i = 0; i < events.size(); i += 2) {
    if (!events[i].begin || events[i + 1].begin ||
        events[i].root != events[i + 1].root) return false;
    if (i > 0 && events[i].root == events[i - 2].root) return false;
  }
  return true;
}

static int countBegins(const std::vector<Event> & events)
{
  int count = 0;
  for (const auto & event : events) if (event.begin) ++count;
  return count;
}

static bool runRoots(Mode mode, const char * name, bool single)
{
  SoGroup * left = new SoGroup;
  SoGroup * right = new SoGroup;
  left->ref();
  right->ref();
  left->addChild(new SoGroup);
  right->addChild(new SoGroup);

  RecordingAction action;
  RootContext context{action, left, right, mode, 0};
  action.addPreCallback(SoGroup::getClassTypeId(), rootCallback, &context);
  SoPathList paths;
  paths.append(new SoPath(left));
  if (!single) paths.append(new SoPath(right));
  bool originalCaught = false;
  try {
    action.apply(paths);
  }
  catch (const TraversalFailure & error) {
    originalCaught = error.code == 17;
  }

  bool ok = false;
  switch (mode) {
    case Mode::Normal:
      ok = pairs(action.events, single ? 1 : 2) &&
        context.children == (single ? 1 : 2) && !action.hasTerminated();
      break;
    case Mode::Prune:
      ok = pairs(action.events, 2) && context.children == 1 &&
        !action.hasTerminated();
      break;
    case Mode::Abort:
      ok = pairs(action.events, 1) && context.children == 0 &&
        action.hasTerminated();
      break;
    case Mode::Throw:
      ok = originalCaught && action.events.size() == 1 &&
        action.events[0].begin && context.children == 0;
      break;
  }
  const int begins = countBegins(action.events);
  std::cout << name << " begins=" << begins
            << " ends=" << action.events.size() - begins
            << " children=" << context.children << " original_exception=" << originalCaught;
  if (mode == Mode::Throw) {
    action.events.clear();
    context.mode = Mode::Normal;
    context.children = 0;
    action.apply(left);
    const bool reusable = pairs(action.events, 1) && context.children == 1;
    ok = reusable && ok;
    std::cout << " reusable=" << reusable;
  }
  std::cout << " status=" << (ok ? "PASS" : "FAIL") << '\n';

  right->unref();
  left->unref();
  return ok;
}

enum class Target { Node, Path, List };

struct NestedContext {
  SoGroup * outer;
  SoGroup * target;
  SoGroup * sibling;
  SoGroup * inner;
  SoPath * innerPath;
  Target mode;
  bool throwing;
  bool inside;
  bool restored;
  bool originalCaught;
  int siblingVisits;
};

static SoCallbackAction::Response nestedCallback(void * data,
                                                 SoCallbackAction * action,
                                                 const SoNode * node)
{
  auto & ctx = *static_cast<NestedContext *>(data);
  if (node == ctx.inner && ctx.inside) {
    if (ctx.throwing) {
      throw TraversalFailure{41};
    }
    return SoCallbackAction::ABORT;
  }
  if (node == ctx.sibling) ++ctx.siblingVisits;
  if (node != ctx.target || ctx.inside) return SoCallbackAction::CONTINUE;

  ctx.inside = true;
  try {
    switch (ctx.mode) {
      case Target::Node:
        action->apply(ctx.inner);
        break;
      case Target::Path:
        action->apply(ctx.innerPath);
        break;
      case Target::List: {
        SoPathList paths;
        paths.append(ctx.innerPath);
        action->apply(paths);
        break;
      }
    }
  }
  catch (const TraversalFailure & error) {
    ctx.originalCaught = error.code == 41;
  }
  ctx.inside = false;

  const SoPath * current = action->getCurPath();
  ctx.restored = action->getWhatAppliedTo() == SoAction::NODE &&
    action->getNodeAppliedTo() == ctx.outer && current->getLength() == 2 &&
    current->getHead() == ctx.outer && current->getTail() == ctx.target &&
    current->getIndex(1) == 0 && !action->hasTerminated();
  return SoCallbackAction::CONTINUE;
}

static bool runNested(Target mode, const char * name, bool throwing)
{
  SoGroup * outer = new SoGroup;
  SoGroup * target = new SoGroup;
  SoGroup * sibling = new SoGroup;
  SoGroup * inner = new SoGroup;
  outer->ref();
  inner->ref();
  outer->addChild(target);
  outer->addChild(sibling);
  SoPath * innerPath = new SoPath(inner);
  innerPath->ref();
  NestedContext context{outer, target, sibling, inner, innerPath, mode, throwing,
                        false, false, false, 0};
  SoCallbackAction action;
  action.addPreCallback(SoGroup::getClassTypeId(), nestedCallback, &context);
  action.apply(outer);

  const bool ok = context.restored && context.siblingVisits == 1 &&
    context.originalCaught == throwing;
  std::cout << "nested-" << name << (throwing ? "-throw" : "-abort")
            << " restored=" << context.restored << " sibling=" << context.siblingVisits
            << " original_exception=" << context.originalCaught
            << " status=" << (ok ? "PASS" : "FAIL") << '\n';
  innerPath->unref();
  inner->unref();
  outer->unref();
  return ok;
}

struct MultiRootNestedContext {
  SoGroup * first;
  SoGroup * firstTarget;
  SoGroup * firstSibling;
  SoGroup * second;
  SoGroup * secondTarget;
  SoGroup * secondSibling;
  SoGroup * inner;
  SoPath * innerPath;
  bool throwing;
  bool inside;
  bool firstRestored;
  bool secondRestored;
  int caughtCount;
  int firstSiblingVisits;
  int secondSiblingVisits;
};

static SoCallbackAction::Response multiRootNestedCallback(void * data,
                                                          SoCallbackAction * action,
                                                          const SoNode * node)
{
  auto & ctx = *static_cast<MultiRootNestedContext *>(data);
  if (node == ctx.inner && ctx.inside) {
    if (ctx.throwing) {
      throw TraversalFailure{41};
    }
    return SoCallbackAction::ABORT;
  }
  if (node == ctx.firstSibling) ++ctx.firstSiblingVisits;
  if (node == ctx.secondSibling) ++ctx.secondSiblingVisits;
  if (ctx.inside || (node != ctx.firstTarget && node != ctx.secondTarget)) {
    return SoCallbackAction::CONTINUE;
  }

  const bool isFirst = (node == ctx.firstTarget);
  ctx.inside = true;
  try {
    if (isFirst) {
      action->apply(ctx.inner);
    }
    else {
      action->apply(ctx.innerPath);
    }
  }
  catch (const TraversalFailure & error) {
    if (error.code == 41) ++ctx.caughtCount;
  }
  ctx.inside = false;

  const SoPath * current = action->getCurPath();
  SoGroup * expectedRoot = isFirst ? ctx.first : ctx.second;
  SoGroup * expectedTarget = isFirst ? ctx.firstTarget : ctx.secondTarget;
  const bool restored = action->getWhatAppliedTo() == SoAction::PATH_LIST &&
    current->getLength() == 2 && current->getHead() == expectedRoot &&
    current->getTail() == expectedTarget && current->getIndex(1) == 0 &&
    !action->hasTerminated();
  if (isFirst) ctx.firstRestored = restored;
  else ctx.secondRestored = restored;
  return SoCallbackAction::CONTINUE;
}

static bool runNestedMultiRoot(bool throwing)
{
  SoPathList paths;
  paths.append(new SoPath(new SoGroup));
  paths.append(new SoPath(new SoGroup));
  paths.sort();
  SoGroup * first = static_cast<SoGroup *>(paths[0]->getHead());
  SoGroup * second = static_cast<SoGroup *>(paths[1]->getHead());
  SoGroup * firstTarget = new SoGroup;
  SoGroup * firstSibling = new SoGroup;
  SoGroup * secondTarget = new SoGroup;
  SoGroup * secondSibling = new SoGroup;
  SoGroup * inner = new SoGroup;
  first->ref();
  second->ref();
  inner->ref();
  first->addChild(firstTarget);
  first->addChild(firstSibling);
  second->addChild(secondTarget);
  second->addChild(secondSibling);
  SoPath * innerPath = new SoPath(inner);
  innerPath->ref();

  MultiRootNestedContext context{
    first, firstTarget, firstSibling,
    second, secondTarget, secondSibling,
    inner, innerPath, throwing, false, false, false, 0, 0, 0
  };
  RecordingAction action;
  action.addPreCallback(SoGroup::getClassTypeId(), multiRootNestedCallback, &context);
  action.apply(paths);

  std::vector<Event> expected;
  expected.push_back({first, true});
  expected.push_back({inner, true});
  if (!throwing) expected.push_back({inner, false});
  expected.push_back({first, false});
  expected.push_back({second, true});
  expected.push_back({inner, true});
  if (!throwing) expected.push_back({inner, false});
  expected.push_back({second, false});

  bool eventsMatch = action.events.size() == expected.size();
  for (std::size_t i = 0; eventsMatch && i < expected.size(); ++i) {
    eventsMatch = action.events[i].root == expected[i].root &&
      action.events[i].begin == expected[i].begin;
  }

  const bool ok = context.firstRestored && context.secondRestored &&
    context.firstSiblingVisits == 1 && context.secondSiblingVisits == 1 &&
    context.caughtCount == (throwing ? 2 : 0) && eventsMatch &&
    !action.hasTerminated();
  std::cout << "nested-multiroot" << (throwing ? "-throw" : "-abort")
            << " first_restored=" << context.firstRestored
            << " second_restored=" << context.secondRestored
            << " siblings=" << context.firstSiblingVisits << ',' << context.secondSiblingVisits
            << " events_match=" << eventsMatch
            << " status=" << (ok ? "PASS" : "FAIL") << '\n';

  innerPath->unref();
  inner->unref();
  second->unref();
  first->unref();
  return ok;
}

int main(int argc, char ** argv)
{
  if (argc != 2) return 2;
  SoDB::init();
  bool ok = true;
  if (std::strcmp(argv[1], "Hooks") == 0) {
    ok = runRoots(Mode::Normal, "one-root", true) && ok;
    ok = runRoots(Mode::Normal, "two-roots", false) && ok;
    ok = runRoots(Mode::Prune, "prune-first-root", false) && ok;
    ok = runRoots(Mode::Abort, "abort-first-root", false) && ok;
    ok = runRoots(Mode::Throw, "throw-first-root", false) && ok;
  }
  else if (std::strcmp(argv[1], "Nested") == 0) {
    for (const auto & test : {std::pair<Target, const char *>{Target::Node, "node"},
                             {Target::Path, "path"}, {Target::List, "list"}}) {
      ok = runNested(test.first, test.second, false) && ok;
      ok = runNested(test.first, test.second, true) && ok;
    }
    ok = runNestedMultiRoot(false) && ok;
    ok = runNestedMultiRoot(true) && ok;
  }
  else {
    ok = false;
  }
  SoDB::finish();
  return ok ? 0 : 1;
}
