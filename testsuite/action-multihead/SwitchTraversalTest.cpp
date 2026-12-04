#include <Inventor/SoDB.h>
#include <Inventor/SoPath.h>
#include <Inventor/actions/SoCallbackAction.h>
#include <Inventor/lists/SoPathList.h>
#include <Inventor/misc/SoRefPtr.h>
#include <Inventor/misc/SoState.h>
#include <Inventor/nodes/SoGroup.h>
#include <Inventor/nodes/SoSeparator.h>

#include <iostream>

namespace {
enum class Target { Node, SingleNodePath, ChildPath };
enum class Exit { Normal, Abort, Exception };

struct SwitchFailure {};

class CallbackAction : public SoCallbackAction {
public:
  void terminate() { this->setTerminated(TRUE); }
};

struct Probe {
  Target target;
  Exit exit;
  SoGroup * outer;
  SoNode * trigger;
  SoNode * sibling;
  SoGroup * inner;
  SoNode * other;
  SoNode * selected;
  SoPath * innerPath;
  const SoPathList * outerPaths;
  int otherVisits;
  int selectedVisits;
  int siblingVisits;
  bool innerCorrect;
  bool childCorrect;
  bool restored;
  bool caught;
};

bool atPath(SoCallbackAction * action, SoNode * head, const SoNode * tail, int length)
{
  const SoPath * path = action->getCurPath();
  return path->getLength() == length && path->getHead() == head && path->getTail() == tail;
}

SoCallbackAction::Response observe(void * data, SoCallbackAction * action,
                                   const SoNode * node)
{
  auto & probe = *static_cast<Probe *>(data);
  if (node == probe.inner) {
    const auto code = probe.target == Target::ChildPath ? SoAction::IN_PATH :
      probe.target == Target::SingleNodePath ? SoAction::BELOW_PATH : SoAction::NO_PATH;
    int count = 0;
    const int * indices = nullptr;
    probe.innerCorrect = atPath(action, probe.inner, node, 1) &&
      action->getPathCode(count, indices) == code &&
      (code != SoAction::IN_PATH || (count == 1 && indices[0] == 1));
    if (probe.target == Target::Node) {
      probe.innerCorrect = probe.innerCorrect && action->getWhatAppliedTo() == SoAction::NODE &&
        action->getNodeAppliedTo() == probe.inner;
    }
    else {
      probe.innerCorrect = probe.innerCorrect && action->getWhatAppliedTo() == SoAction::PATH &&
        action->getPathAppliedTo() == probe.innerPath;
    }
  }
  else if (node == probe.other) {
    ++probe.otherVisits;
  }
  else if (node == probe.selected) {
    ++probe.selectedVisits;
    const auto code = probe.target == Target::Node ? SoAction::NO_PATH : SoAction::BELOW_PATH;
    probe.childCorrect = atPath(action, probe.inner, node, 2) &&
      action->getCurPathCode() == code && action->getCurPath()->getIndex(1) == 1;
    if (probe.exit == Exit::Abort) return SoCallbackAction::ABORT;
    if (probe.exit == Exit::Exception) {
      action->getState()->push();
      static_cast<CallbackAction *>(action)->terminate();
      throw SwitchFailure{};
    }
  }
  else if (node == probe.trigger) {
    const int depth = action->getState()->getDepth();
    try {
      if (probe.target == Target::Node) action->switchToNodeTraversal(probe.inner);
      else action->switchToPathTraversal(probe.innerPath);
    }
    catch (const SwitchFailure &) {
      probe.caught = true;
    }
    probe.restored = atPath(action, probe.outer, node, 2) &&
      action->getCurPath()->getIndex(1) == 0 &&
      action->getWhatAppliedTo() == SoAction::PATH_LIST &&
      action->getOriginalPathListAppliedTo() == probe.outerPaths &&
      action->getCurPathCode() == SoAction::BELOW_PATH &&
      action->getState()->getDepth() == depth &&
      bool(action->hasTerminated()) == (probe.exit == Exit::Abort);
  }
  else if (node == probe.sibling) {
    ++probe.siblingVisits;
  }
  return SoCallbackAction::CONTINUE;
}

bool run(Target target, Exit exit)
{
  SoRefPtr<SoGroup> outer(new SoGroup);
  outer->addChild(new SoGroup);
  outer->addChild(new SoGroup);
  SoRefPtr<SoGroup> inner(new SoGroup);
  inner->addChild(new SoSeparator);
  inner->addChild(new SoGroup);

  SoPathList outerPaths;
  for (int i = 0; i < 2; ++i) {
    SoPath * path = new SoPath(outer.get());
    path->append(i);
    outerPaths.append(path);
  }
  SoRefPtr<SoPath> innerPath(new SoPath(inner.get()));
  if (target == Target::ChildPath) innerPath->append(1);

  Probe probe{target, exit, outer.get(), outer->getChild(0), outer->getChild(1),
              inner.get(), inner->getChild(0), inner->getChild(1), innerPath.get(),
              &outerPaths, 0, 0, 0, false, false, false, false};
  CallbackAction action;
  action.addPreCallback(SoGroup::getClassTypeId(), observe, &probe);
  action.apply(outerPaths);

  const bool aborted = exit == Exit::Abort;
  const bool ok = probe.innerCorrect && probe.childCorrect && probe.restored &&
    probe.selectedVisits == 1 && probe.otherVisits == (target == Target::ChildPath ? 0 : 1) &&
    probe.siblingVisits == (aborted ? 0 : 1) && bool(action.hasTerminated()) == aborted &&
    probe.caught == (exit == Exit::Exception);
  if (!ok) {
    std::cerr << "Switch traversal failed for target " << static_cast<int>(target)
              << " and exit " << static_cast<int>(exit) << '\n';
  }
  return ok;
}
}

int main()
{
  SoDB::init();
  bool ok = true;
  for (Target target : {Target::Node, Target::SingleNodePath, Target::ChildPath}) {
    for (Exit exit : {Exit::Normal, Exit::Abort, Exit::Exception}) {
      ok = run(target, exit) && ok;
    }
  }
  SoDB::finish();
  return ok ? 0 : 1;
}
