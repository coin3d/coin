#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/fields/SoFieldContainer.h>
#include <Inventor/fields/SoSFFloat.h>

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

  // 1. Sequential file-read GlobalField instances of the same name and type
  //    must mark the field non-default and copy the newer value on merge.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "GlobalField { type SFFloat fileMerged 1.0 }\n"
      "GlobalField { type SFFloat fileMerged 2.5 }\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * first = NULL;
    CHECK(SoBase::read(&input, first, SoFieldContainer::getClassTypeId()));
    CHECK(first != NULL);
    if (first) first->ref();

    SoField * f1 = SoDB::getGlobalField(SbName("fileMerged"));
    CHECK(f1 != NULL && f1->getTypeId() == SoSFFloat::getClassTypeId());
    if (f1 && f1->getTypeId() == SoSFFloat::getClassTypeId()) {
      CHECK(!f1->isDefault());
      CHECK(static_cast<SoSFFloat *>(f1)->getValue() == 1.0f);
    }

    SoBase * second = NULL;
    CHECK(SoBase::read(&input, second, SoFieldContainer::getClassTypeId()));
    CHECK(second == first);

    SoField * f2 = SoDB::getGlobalField(SbName("fileMerged"));
    CHECK(f2 != NULL && f2 == f1);
    if (f2 && f2->getTypeId() == SoSFFloat::getClassTypeId()) {
      CHECK(!f2->isDefault());
      CHECK(static_cast<SoSFFloat *>(f2)->getValue() == 2.5f);
    }

    if (first) first->unref();
  }

  // 2. Failed field read inside GlobalField must clean up without registering it.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "GlobalField { type SFFloat badValue not_a_float }\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * failed = NULL;
    CHECK(!SoBase::read(&input, failed, SoFieldContainer::getClassTypeId()));
    CHECK(failed == NULL);
    CHECK(SoDB::getGlobalField(SbName("badValue")) == NULL);
  }

  SoDB::finish();
  return result;
}
