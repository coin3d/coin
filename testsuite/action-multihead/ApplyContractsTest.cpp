#include <Inventor/SoDB.h>
#include <Inventor/SoPath.h>
#include <Inventor/actions/SoCallbackAction.h>
#include <Inventor/elements/SoPickRayElement.h>
#include <Inventor/elements/SoViewportRegionElement.h>
#include <Inventor/lists/SoPathList.h>
#include <Inventor/misc/SoRefPtr.h>
#include <Inventor/misc/SoState.h>
#include <Inventor/nodes/SoGroup.h>
#include <Inventor/nodes/SoSeparator.h>
#ifdef COIN_TEST_NODEKITS
#include <Inventor/SoInteraction.h>
#include <Inventor/SoNodeKitPath.h>
#include <Inventor/nodekits/SoShapeKit.h>
#include <Inventor/nodes/SoCube.h>
#endif

#include <algorithm>
#include <cstring>
#include <iostream>
#include <vector>

namespace {
using Nodes = std::vector<const SoNode *>;

SoCallbackAction::Response record(void * data, SoCallbackAction *, const SoNode * node)
{
  static_cast<Nodes *>(data)->push_back(node);
  return SoCallbackAction::CONTINUE;
}

void observe(SoCallbackAction & action, Nodes & nodes)
{
  action.addPreCallback(SoNode::getClassTypeId(), record, &nodes);
}

void appendPath(SoPathList & paths, SoGroup * root, int index)
{
  SoPath * path = new SoPath(root);
  path->append(index);
  paths.append(path);
}

struct StateProbe {
  bool enable;
  SoNode * nested;
  SoState * outerState;
  int visits;
  bool preserved;
  bool nestedPreserved;
  bool refreshed;
};

SoCallbackAction::Response lateState(void * data, SoCallbackAction * action, const SoNode * node)
{
  auto & probe = *static_cast<StateProbe *>(data);
  const int index = SoPickRayElement::getClassStackIndex();
  SoState * before = action->getState();
  if (node == probe.nested) {
    probe.nestedPreserved = before == probe.outerState && !before->isElementEnabled(index);
    return SoCallbackAction::CONTINUE;
  }
  if (probe.visits++ == 0) {
    SoViewportRegionElement::set(before, SbViewportRegion(123, 456));
    const int depth = before->getDepth();
    before->push();
    if (probe.enable) {
      SoCallbackAction::enableElement(SoPickRayElement::getClassTypeId(), index);
    }
    else {
      action->invalidateState();
    }
    SoState * after = action->getState();
    probe.preserved = before == after && after->getDepth() == depth + 1 &&
      !after->isElementEnabled(index);
    if (probe.preserved) {
      probe.outerState = before;
      action->apply(probe.nested);
      after = action->getState();
      probe.preserved = after == before && after->getDepth() == depth + 1;
      if (probe.preserved) after->pop();
    }
  }
  else {
    probe.refreshed = before->isElementEnabled(index) == probe.enable &&
      SoViewportRegionElement::get(before).getViewportSizePixels()[0] != 123;
  }
  return SoCallbackAction::CONTINUE;
}

bool stableState(bool enable)
{
  SoRefPtr<SoGroup> root(new SoGroup);
  SoRefPtr<SoGroup> nested(new SoGroup);
  SoCallbackAction action;
  StateProbe probe{enable, nested.get(), nullptr, 0, false, false, false};
  action.addPreCallback(SoGroup::getClassTypeId(), lateState, &probe);
  if (action.getState()->isElementEnabled(SoPickRayElement::getClassStackIndex())) return false;
  action.apply(root.get());
  action.apply(root.get());
  return probe.preserved && probe.nestedPreserved && probe.refreshed && probe.visits == 2;
}

bool emptyInputs()
{
  SoRefPtr<SoGroup> root(new SoGroup);
  SoRefPtr<SoPath> empty(new SoPath);
  SoCallbackAction action;
  Nodes nodes;
  observe(action, nodes);

  action.apply(static_cast<SoPath *>(nullptr));
  action.apply(empty.get());
  SoPathList paths;
  action.apply(paths);
  paths.append(nullptr);
  paths.append(empty.get());
  action.apply(paths);
  action.apply(paths, TRUE);
  if (!nodes.empty()) return false;

  paths.append(new SoPath(root.get()));
  action.apply(paths);
  action.apply(paths, TRUE);
  return nodes == Nodes{root.get(), root.get()} && paths.getLength() == 3 &&
    paths[0] == nullptr && paths[1] == empty.get();
}

struct ForwardProbe {
  SoCallbackAction & destination;
  SoAction::AppliedCode target;
  int firstSubset;
  bool forwarded;
};

SoCallbackAction::Response forward(void * data, SoCallbackAction * action, const SoNode *)
{
  auto & probe = *static_cast<ForwardProbe *>(data);
  if (!probe.forwarded && action->getWhatAppliedTo() == probe.target) {
    probe.forwarded = true;
    const SoPathList * paths = action->getPathListAppliedTo();
    probe.firstSubset = paths ? paths->getLength() : 0;
    probe.destination.apply(action);
  }
  return SoCallbackAction::CONTINUE;
}

bool forwarding()
{
  SoRefPtr<SoGroup> first(new SoGroup);
  SoRefPtr<SoGroup> second(new SoGroup);
  first->addChild(new SoSeparator);
  first->addChild(new SoSeparator);
  second->addChild(new SoSeparator);

  SoCallbackAction source;
  SoCallbackAction destination;
  Nodes nodes;
  observe(destination, nodes);
  destination.apply(static_cast<SoAction *>(nullptr));
  destination.apply(&source);
  if (!nodes.empty()) return false;

  ForwardProbe probe{destination, SoAction::NODE, 0, false};
  source.addPreCallback(SoNode::getClassTypeId(), forward, &probe);
  source.apply(first.get());
  if (!probe.forwarded || nodes != Nodes{first.get(), first->getChild(0), first->getChild(1)}) return false;

  nodes.clear();
  probe.target = SoAction::PATH;
  probe.forwarded = false;
  SoRefPtr<SoPath> path(new SoPath(first.get()));
  path->append(1);
  source.apply(path.get());
  if (!probe.forwarded || nodes != Nodes{first.get(), first->getChild(1)}) return false;

  nodes.clear();
  probe.target = SoAction::PATH_LIST;
  probe.forwarded = false;
  SoPathList paths;
  paths.append(path.get());
  appendPath(paths, second.get(), 0);
  source.apply(paths);
  return probe.forwarded && probe.firstSubset == 1 && nodes.size() == 4 &&
    std::count(nodes.begin(), nodes.end(), first->getChild(1)) == 1 &&
    std::count(nodes.begin(), nodes.end(), second->getChild(0)) == 1;
}

class UncompactedAction : public SoCallbackAction {
protected:
  SbBool shouldCompactPathList() const override { return FALSE; }
};

struct NestedList {
  SoPathList & paths;
  SoNode * trigger;
  bool applied;
};

SoCallbackAction::Response applyNested(void * data, SoCallbackAction * action, const SoNode * node)
{
  auto & probe = *static_cast<NestedList *>(data);
  if (!probe.applied && node == probe.trigger) {
    probe.applied = true;
    action->apply(probe.paths);
  }
  return SoCallbackAction::CONTINUE;
}

bool fallback()
{
  SoRefPtr<SoGroup> first(new SoGroup);
  SoRefPtr<SoGroup> second(new SoGroup);
  first->addChild(new SoGroup);
  first->addChild(new SoSeparator);
  first->addChild(new SoGroup);
  second->addChild(new SoGroup);
  auto * left = static_cast<SoGroup *>(first->getChild(0));
  auto * right = static_cast<SoGroup *>(first->getChild(2));
  auto * other = static_cast<SoGroup *>(second->getChild(0));
  left->addChild(new SoSeparator);
  right->addChild(new SoSeparator);
  other->addChild(new SoSeparator);

  SoPathList paths;
  appendPath(paths, first.get(), 0);
  appendPath(paths, first.get(), 2);

  UncompactedAction action;
  Nodes nodes;
  observe(action, nodes);
  action.apply(paths, TRUE);
  if (nodes != Nodes{first.get(), left, left->getChild(0), right, right->getChild(0)}) return false;

  appendPath(paths, second.get(), 0);
  SoRefPtr<SoGroup> nestedRoot(new SoGroup);
  SoPathList nestedPaths;
  for (int i = 0; i < 16; ++i) {
    nestedRoot->addChild(new SoSeparator);
    appendPath(nestedPaths, nestedRoot.get(), i);
  }
  NestedList probe{nestedPaths, left, false};
  action.addPreCallback(SoNode::getClassTypeId(), applyNested, &probe);
  nodes.clear();
  action.apply(paths);
  return probe.applied && nodes.size() == 25 &&
    std::count(nodes.begin(), nodes.end(), right->getChild(0)) == 1 &&
    std::count(nodes.begin(), nodes.end(), other->getChild(0)) == 1 &&
    std::count(nodes.begin(), nodes.end(), first->getChild(1)) == 0;
}

#ifdef COIN_TEST_NODEKITS
bool hiddenChildren()
{
  SoInteraction::init();
  SoRefPtr<SoShapeKit> first(new SoShapeKit);
  SoRefPtr<SoShapeKit> second(new SoShapeKit);
  if (!first->setPart("shape", new SoCube) ||
      !second->setPart("shape", new SoCube)) return false;
  SoNode * firstShape = first->getPart("shape", FALSE);
  SoNode * secondShape = second->getPart("shape", FALSE);
  SoPath * firstPath = first->createPathToPart("shape", TRUE);
  SoPath * secondPath = second->createPathToPart("shape", TRUE);
  if (!firstPath || !secondPath ||
      firstPath->fullPath().getLength() <= firstPath->getLength() ||
      secondPath->fullPath().getLength() <= secondPath->getLength()) return false;

  SoPathList paths;
  paths.append(secondPath);
  paths.append(firstPath);
  SoCallbackAction action;
  Nodes nodes;
  observe(action, nodes);
  action.apply(paths);
  return std::count(nodes.begin(), nodes.end(), firstShape) == 1 &&
    std::count(nodes.begin(), nodes.end(), secondShape) == 1;
}
#endif
}

int main(int argc, char ** argv)
{
  if (argc != 2) return 2;
  SoDB::init();
  bool ok = false;
  if (std::strcmp(argv[1], "LateElement") == 0) ok = stableState(true);
  else if (std::strcmp(argv[1], "InvalidateState") == 0) ok = stableState(false);
  else if (std::strcmp(argv[1], "EmptyInputs") == 0) ok = emptyInputs();
  else if (std::strcmp(argv[1], "Forward") == 0) ok = forwarding();
  else if (std::strcmp(argv[1], "Fallback") == 0) ok = fallback();
#ifdef COIN_TEST_NODEKITS
  else if (std::strcmp(argv[1], "HiddenChildren") == 0) ok = hiddenChildren();
#endif
  SoDB::finish();
  if (!ok) std::cerr << argv[1] << " action contract failed\n";
  return ok ? 0 : 1;
}
