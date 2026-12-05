#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/nodes/SoPackedColor.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoShapeHints.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::fprintf(stderr, "Check failed at line %d: %s\n",             \
                   __LINE__, #cond);                                    \
      result = 1;                                                       \
    }                                                                   \
  } while (0)

int
main()
{
  SoDB::init();

  int result = 0;

  // 1. Inventor V2.0 DEF/USE on upgraded PackedColor must update SoInput reference and preserve name.
  {
    static const char scene[] =
      "#Inventor V2.0 ascii\n"
      "Separator {\n"
      "  DEF pc PackedColor { rgba [ 0xff112233 ] }\n"
      "  USE pc\n"
      "}\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoNode * node = NULL;
    CHECK(SoDB::read(&input, node) && node != NULL);
    if (node) {
      node->ref();
      CHECK(node->isOfType(SoSeparator::getClassTypeId()));
      SoSeparator * inner = static_cast<SoSeparator *>(node);
      CHECK(inner->getNumChildren() == 2);
      if (inner->getNumChildren() == 2) {
        SoNode * child0 = inner->getChild(0);
        SoNode * child1 = inner->getChild(1);
        CHECK(child0 != NULL);
        CHECK(child0 == child1);
        CHECK(child0 && child0->isOfType(SoPackedColor::getClassTypeId()));
        CHECK(child0 && child0->getName() == SbName("pc"));
        CHECK(SoBase::getNamedBase(SbName("pc"), SoPackedColor::getClassTypeId()) == child0);
        CHECK(input.findReference(SbName("pc")) == child0);
        if (child0 && child0->isOfType(SoPackedColor::getClassTypeId())) {
          SoPackedColor * pc = static_cast<SoPackedColor *>(child0);
          CHECK(pc->orderedRGBA.getNum() == 1);
          CHECK(pc->orderedRGBA.getNum() == 1 && pc->orderedRGBA[0] == 0x332211ffU);
        }
      }
      node->unref();
    }
  }

  // 2. Inventor V1.0 DEF/USE on upgraded ShapeHints must update SoInput reference and preserve name.
  {
    static const char scene[] =
      "#Inventor V1.0 ascii\n"
      "Separator {\n"
      "  DEF sh ShapeHints { hints SOLID creaseAngle 0.5 }\n"
      "  USE sh\n"
      "}\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoNode * node = NULL;
    CHECK(SoDB::read(&input, node) && node != NULL);
    if (node) {
      node->ref();
      CHECK(node->isOfType(SoSeparator::getClassTypeId()));
      SoSeparator * inner = static_cast<SoSeparator *>(node);
      CHECK(inner->getNumChildren() == 2);
      if (inner->getNumChildren() == 2) {
        SoNode * child0 = inner->getChild(0);
        SoNode * child1 = inner->getChild(1);
        CHECK(child0 != NULL);
        CHECK(child0 == child1);
        CHECK(child0 && child0->isOfType(SoShapeHints::getClassTypeId()));
        CHECK(child0 && child0->getName() == SbName("sh"));
        CHECK(SoBase::getNamedBase(SbName("sh"), SoShapeHints::getClassTypeId()) == child0);
        CHECK(input.findReference(SbName("sh")) == child0);
        if (child0 && child0->isOfType(SoShapeHints::getClassTypeId())) {
          SoShapeHints * sh = static_cast<SoShapeHints *>(child0);
          CHECK(sh->shapeType.getValue() == SoShapeHints::SOLID);
          CHECK(std::fabs(sh->creaseAngle.getValue() - 0.5f) <= 1e-5f);
        }
      }
      node->unref();
    }
  }

  // 3. Inventor V2.0 DEF/USE with reference-count suffix must preserve stripped instance name.
  {
    static const char scene[] =
      "#Inventor V2.0 ascii\n"
      "Separator {\n"
      "  DEF pc2+1 PackedColor { rgba [ 0x80402010 ] }\n"
      "  USE pc2+1\n"
      "}\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoNode * node = NULL;
    CHECK(SoDB::read(&input, node) && node != NULL);
    if (node) {
      node->ref();
      CHECK(node->isOfType(SoSeparator::getClassTypeId()));
      SoSeparator * inner = static_cast<SoSeparator *>(node);
      CHECK(inner->getNumChildren() == 2);
      if (inner->getNumChildren() == 2) {
        SoNode * child0 = inner->getChild(0);
        SoNode * child1 = inner->getChild(1);
        CHECK(child0 != NULL);
        CHECK(child0 == child1);
        CHECK(child0 && child0->isOfType(SoPackedColor::getClassTypeId()));
        CHECK(child0 && child0->getName() == SbName("pc2"));
        CHECK(SoBase::getNamedBase(SbName("pc2"), SoPackedColor::getClassTypeId()) == child0);
        CHECK(input.findReference(SbName("pc2+1")) == child0);
      }
      node->unref();
    }
  }

  SoDB::finish();
  return result;
}
