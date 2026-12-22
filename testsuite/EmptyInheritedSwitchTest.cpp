#include <Inventor/SoDB.h>
#include <Inventor/actions/SoGetBoundingBoxAction.h>
#include <Inventor/fields/SoSFInt32.h>
#include <Inventor/nodes/SoCube.h>
#include <Inventor/nodes/SoSwitch.h>
#include <cstring>
#include <cstdio>

static int exercise(bool vrml)
{
  SoType type = vrml ? SoType::fromName("VRMLSwitch") : SoSwitch::getClassTypeId();
  if (type == SoType::badType()) return 77;
  SoSwitch * outer = new SoSwitch;
  outer->ref();
  SoNode * inner = static_cast<SoNode *>(type.createInstance());
  outer->addChild(inner);
  outer->whichChild = 0;
  SoSFInt32 * field = static_cast<SoSFInt32 *>(inner->getField(vrml ? "whichChoice" : "whichChild"));
  if (!field) { outer->unref(); return 1; }
  field->setValue(SO_SWITCH_INHERIT);
  SoGetBoundingBoxAction action(SbViewportRegion(100, 100));
  action.apply(outer);
  bool ok = action.getBoundingBox().isEmpty();
  if (!vrml) {
    static_cast<SoSwitch *>(inner)->addChild(new SoCube);
    action.apply(outer);
    ok = ok && !action.getBoundingBox().isEmpty();
  }
  outer->unref();
  std::printf("empty inherited switch, VRML=%d, checks=%d\n", vrml, ok);
  return ok ? 0 : 1;
}

int main(int argc, char ** argv)
{
  SoDB::init();
  const int status = exercise(argc == 2 && !std::strcmp(argv[1], "vrml"));
  SoDB::finish();
  return status;
}
