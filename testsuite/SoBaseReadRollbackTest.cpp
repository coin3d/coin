#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/engines/SoEngine.h>
#include <Inventor/nodes/SoNode.h>

#include <cstring>

int
main()
{
  SoDB::init();

  int result = 0;

  // 1. DEF rejected by expectedtype must clear output and SoInput reference.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "DEF stale Cube { }\n"
      "USE stale\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * rejected = NULL;
    if (SoBase::read(&input, rejected, SoEngine::getClassTypeId())) result = 1;
    if (rejected != NULL) result = 1;
    if (input.findReference(SbName("stale")) != NULL) result = 1;

    SoBase * reused = NULL;
    if (SoBase::read(&input, reused, SoNode::getClassTypeId())) result = 1;
    if (reused != NULL) result = 1;
  }

  // 2. DEF failing CLOSE_BRACE after readBaseInstance() must roll back cleanly.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "DEF truncated Cube {\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * rejected = NULL;
    if (SoBase::read(&input, rejected, SoNode::getClassTypeId())) result = 1;
    if (rejected != NULL) result = 1;
    if (input.findReference(SbName("truncated")) != NULL) result = 1;
  }

  // 3. USE rejected by expectedtype must return NULL without removing the valid DEF.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "DEF ok Cube { }\n"
      "USE ok\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * valid = NULL;
    if (!SoBase::read(&input, valid, SoNode::getClassTypeId()) || !valid) result = 1;
    if (valid) valid->ref();

    SoBase * wrongtype = NULL;
    if (SoBase::read(&input, wrongtype, SoEngine::getClassTypeId())) result = 1;
    if (wrongtype != NULL) result = 1;
    if (input.findReference(SbName("ok")) != valid) result = 1;

    if (valid) valid->unref();
  }

  // 4. Failed shadowing DEF must restore the earlier valid DEF in SoInput.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "DEF dup Cube { }\n"
      "DEF dup Sphere { }\n"
      "USE dup\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * first = NULL;
    if (!SoBase::read(&input, first, SoNode::getClassTypeId()) || !first) result = 1;
    if (first) first->ref();

    SoBase * rejected = NULL;
    if (SoBase::read(&input, rejected, SoEngine::getClassTypeId())) result = 1;
    if (rejected != NULL) result = 1;
    if (input.findReference(SbName("dup")) != first) result = 1;

    SoBase * reused = NULL;
    if (!SoBase::read(&input, reused, SoNode::getClassTypeId()) || reused != first) result = 1;

    if (first) first->unref();
  }

  // 5. Failed readInstance() on a shadowing DEF must also restore the earlier DEF.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "DEF dup2 Cube { }\n"
      "DEF dup2 Cube { invalidField 1 }\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * first = NULL;
    if (!SoBase::read(&input, first, SoNode::getClassTypeId()) || !first) result = 1;
    if (first) first->ref();

    SoBase * rejected = NULL;
    if (SoBase::read(&input, rejected, SoNode::getClassTypeId())) result = 1;
    if (rejected != NULL) result = 1;
    if (input.findReference(SbName("dup2")) != first) result = 1;

    if (first) first->unref();
  }

  SoDB::finish();
  return result;
}
