#include <Inventor/SbViewportRegion.h>
#include <Inventor/SoDB.h>
#include <Inventor/SoInteraction.h>
#include <Inventor/SoPath.h>
#include <Inventor/SoPickedPoint.h>
#include <Inventor/actions/SoGetBoundingBoxAction.h>
#include <Inventor/actions/SoGetPrimitiveCountAction.h>
#include <Inventor/actions/SoRayPickAction.h>
#include <Inventor/actions/SoSearchAction.h>
#include <Inventor/collision/SoIntersectionDetectionAction.h>
#include <Inventor/lists/SoPathList.h>
#include <Inventor/lists/SoPickedPointList.h>
#include <Inventor/nodes/SoCube.h>
#include <Inventor/nodes/SoGroup.h>
#include <Inventor/nodes/SoResetTransform.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoTranslation.h>

#include <cstring>
#include <iostream>

namespace {
struct Scene {
  SoSeparator * parent;
  SoSeparator * first;
  SoSeparator * last;
  SoPathList separate;
  SoPathList common;

  Scene() : parent(new SoSeparator)
  {
    parent->ref();
    separate.append(new SoPath(new SoSeparator));
    separate.append(new SoPath(new SoSeparator));
    separate.sort();
    first = static_cast<SoSeparator *>(separate[0]->getHead());
    last = static_cast<SoSeparator *>(separate[1]->getHead());
    parent->addChild(first);
    parent->addChild(last);
    for (int i = 0; i < 2; ++i) {
      SoPath * path = new SoPath(parent);
      path->append(i);
      common.append(path);
    }
  }

  ~Scene() { parent->unref(); }
};

void addCube(SoSeparator * root, float x, float y, float z)
{
  SoTranslation * position = new SoTranslation;
  position->translation.setValue(x, y, z);
  root->addChild(position);
  root->addChild(new SoCube);
}

bool primitiveCount()
{
  Scene scene;
  scene.first->addChild(new SoCube);
  scene.last->addChild(new SoSphere);
  SoGetPrimitiveCountAction action(SbViewportRegion(640, 480));
  action.apply(scene.first);
  const int first = action.getTriangleCount();
  action.apply(scene.last);
  const int last = action.getTriangleCount();
  action.apply(scene.separate);
  if (first <= 0 || last <= 0 || action.getTriangleCount() != first + last) return false;

  SoPathList duplicate(scene.common);
  duplicate.append(scene.common[0]);
  action.apply(duplicate);
  if (action.getTriangleCount() != first + last) return false;

  scene.last->removeAllChildren();
  action.apply(scene.separate);
  if (action.getTriangleCount() != first) return false;
  action.apply(scene.last);
  return action.getTriangleCount() == 0;
}

bool boundingBox()
{
  Scene scene;
  addCube(scene.first, 0, 0, 0);
  addCube(scene.last, 100, 0, 0);
  SoGetBoundingBoxAction action(SbViewportRegion(640, 480));
  action.apply(scene.common);
  const SbBox3f expected = action.getBoundingBox();
  const SbVec3f expectedcenter = action.getCenter();
  action.apply(scene.separate);
  const SbBox3f box = action.getBoundingBox();
  if (expected.isEmpty() || box.getMin() != expected.getMin() ||
      box.getMax() != expected.getMax() ||
      action.getCenter() != expectedcenter || expectedcenter[0] != 50.0f) return false;

  // A reset at the second root discards the previously accumulated box.
  action.setResetPath(scene.separate[1], TRUE, SoGetBoundingBoxAction::BBOX);
  action.apply(scene.separate);
  if (action.getBoundingBox().getMin()[0] != 99.0f ||
      action.getBoundingBox().getMax()[0] != 101.0f ||
      action.getCenter()[0] != 100.0f) return false;

  // A reset on a descendant inside the second SoSeparator root must not
  // recover the box accumulated from the first root.
  SoPath * descendantReset = new SoPath(scene.last);
  descendantReset->ref();
  descendantReset->append(0);
  action.setResetPath(descendantReset, TRUE, SoGetBoundingBoxAction::BBOX);
  action.apply(scene.separate);
  const bool descendantOk =
    action.getBoundingBox().getMin()[0] == 99.0f &&
    action.getBoundingBox().getMax()[0] == 101.0f &&
    action.getCenter()[0] == 100.0f;
  action.setResetPath(NULL);
  descendantReset->unref();
  if (!descendantOk) return false;

  // A reset after the first root discards its box and center before the second root.
  action.setResetPath(scene.separate[0], FALSE, SoGetBoundingBoxAction::BBOX);
  action.apply(scene.separate);
  if (action.getBoundingBox().getMin()[0] != 99.0f ||
      action.getBoundingBox().getMax()[0] != 101.0f ||
      action.getCenter()[0] != 100.0f) return false;

  // A reset after the last root leaves the result empty with no center.
  action.setResetPath(scene.separate[1], FALSE, SoGetBoundingBoxAction::BBOX);
  action.apply(scene.separate);
  if (!action.getBoundingBox().isEmpty() || action.isCenterSet()) return false;

  action.setResetPath(NULL);

  // SoResetTransform::BBOX in the last root clears both prior box and center.
  {
    SoPathList groupRoots;
    groupRoots.append(new SoPath(new SoGroup));
    groupRoots.append(new SoPath(new SoGroup));
    groupRoots.sort();
    SoGroup * firstGroup = static_cast<SoGroup *>(groupRoots[0]->getHead());
    SoGroup * secondGroup = static_cast<SoGroup *>(groupRoots[1]->getHead());
    SoSeparator * isolate = new SoSeparator;
    addCube(isolate, 25.0f, 0.0f, 0.0f);
    firstGroup->addChild(isolate);
    SoResetTransform * reset = new SoResetTransform;
    reset->whatToReset.setValue(SoResetTransform::BBOX);
    secondGroup->addChild(reset);

    action.apply(groupRoots);
    if (!action.getBoundingBox().isEmpty() || action.isCenterSet()) return false;

    // Geometry after SoResetTransform::BBOX in the second root keeps only its own box and center.
    SoSeparator * after = new SoSeparator;
    addCube(after, 100.0f, 0.0f, 0.0f);
    secondGroup->addChild(after);
    action.apply(groupRoots);
    if (action.getBoundingBox().getMin()[0] != 99.0f ||
        action.getBoundingBox().getMax()[0] != 101.0f ||
        !action.isCenterSet() || action.getCenter()[0] != 100.0f) return false;
  }
  scene.last->removeAllChildren();
  action.apply(scene.separate);
  if (action.getBoundingBox().getMin()[0] != -1.0f ||
      action.getBoundingBox().getMax()[0] != 1.0f ||
      action.getCenter()[0] != 0.0f) return false;
  action.apply(scene.last);
  return action.getBoundingBox().isEmpty() && !action.isCenterSet();
}

SoIntersectionDetectionAction::Resp recordCollision(
  void * data, const SoIntersectingPrimitive *, const SoIntersectingPrimitive *)
{
  ++*static_cast<int *>(data);
  return SoIntersectionDetectionAction::NEXT_SHAPE;
}

bool collision()
{
  SoInteraction::init();
  Scene scene;
  SoSeparator * left = new SoSeparator;
  SoSeparator * right = new SoSeparator;
  scene.first->addChild(left);
  scene.first->addChild(right);
  addCube(left, 0, 0, 0);
  addCube(right, 0.5f, 0.25f, 0.125f);
  addCube(scene.last, 100, 0, 0);

  SoIntersectionDetectionAction action;
  int hits = 0;
  action.addIntersectionCallback(recordCollision, &hits);
  action.apply(scene.parent);
  if (hits != 1) return false;
  hits = 0;
  action.apply(scene.separate);
  return hits == 1;
}

bool search()
{
  Scene scene;
  SoCube * first = new SoCube;
  SoCube * last = new SoCube;
  scene.first->addChild(first);
  scene.last->addChild(last);
  SoSearchAction action;
  action.setType(SoCube::getClassTypeId());
  action.setInterest(SoSearchAction::ALL);
  action.apply(scene.separate);
  const SoPathList & matches = action.getPaths();
  if (matches.getLength() != 2 ||
      matches[0]->getTail() != first || matches[1]->getTail() != last) return false;

  action.setInterest(SoSearchAction::FIRST);
  action.apply(scene.separate);
  if (!action.getPath() || action.getPath()->getTail() != first) return false;
  action.setInterest(SoSearchAction::LAST);
  action.apply(scene.separate);
  if (!action.getPath() || action.getPath()->getTail() != last) return false;

  scene.last->removeAllChildren();
  action.apply(scene.separate);
  if (!action.getPath() || action.getPath()->getTail() != first) return false;
  action.apply(scene.last);
  if (action.getPath()) return false;

  action.setInterest(SoSearchAction::ALL);
  action.apply(scene.first);
  if (matches.getLength() != 1 || matches[0]->getTail() != first) return false;
  action.apply(scene.last);
  return matches.getLength() == 0;
}

bool rayPick()
{
  Scene scene;
  addCube(scene.first, 0, 0, -5);
  addCube(scene.last, 0, 0, -12);

  SoRayPickAction action(SbViewportRegion(640, 480));
  action.setRay(SbVec3f(0, 0, 0), SbVec3f(0, 0, -1));
  action.setPickAll(TRUE);
  action.apply(scene.common);
  const int expected = action.getPickedPointList().getLength();
  action.apply(scene.separate);
  if (expected != 4 || action.getPickedPointList().getLength() != expected ||
      action.getPickedPoint()->getPoint()[2] != -4.0f ||
      action.getPickedPoint(expected - 1)->getPoint()[2] != -13.0f) return false;

  action.setPickAll(FALSE);
  action.apply(scene.separate);
  if (!action.getPickedPoint() || action.getPickedPoint()->getPoint()[2] != -4.0f) return false;
  scene.last->removeAllChildren();
  action.apply(scene.separate);
  if (!action.getPickedPoint() || action.getPickedPoint()->getPoint()[2] != -4.0f) return false;
  action.apply(scene.last);
  if (action.getPickedPoint() != NULL) return false;

  // Also verify reverse depth order: first root farther, last root closer.
  Scene reversed;
  addCube(reversed.first, 0, 0, -12);
  addCube(reversed.last, 0, 0, -5);
  action.setPickAll(TRUE);
  action.apply(reversed.separate);
  if (action.getPickedPointList().getLength() != expected ||
      action.getPickedPoint()->getPoint()[2] != -4.0f ||
      action.getPickedPoint(expected - 1)->getPoint()[2] != -13.0f) return false;

  action.setPickAll(FALSE);
  action.apply(reversed.separate);
  return action.getPickedPoint() && action.getPickedPoint()->getPoint()[2] == -4.0f;
}
}

int main(int argc, char ** argv)
{
  if (argc != 2) return 2;
  SoDB::init();
  bool ok = false;
  if (std::strcmp(argv[1], "PrimitiveCount") == 0) ok = primitiveCount();
  else if (std::strcmp(argv[1], "BoundingBox") == 0) ok = boundingBox();
  else if (std::strcmp(argv[1], "Collision") == 0) ok = collision();
  else if (std::strcmp(argv[1], "Search") == 0) ok = search();
  else if (std::strcmp(argv[1], "RayPick") == 0) ok = rayPick();
  SoDB::finish();
  if (!ok) std::cerr << argv[1] << " multi-root regression failed\n";
  return ok ? 0 : 1;
}
