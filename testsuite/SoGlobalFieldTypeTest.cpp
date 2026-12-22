#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/fields/SoFieldContainer.h>
#include <Inventor/fields/SoSFBitMask.h>
#include <Inventor/fields/SoSFEnum.h>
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

  // 1. Mismatched duplicate global field (SFFloat vs SFInt32) must be rejected.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "GlobalField { type SFFloat duplicateType 1 }\n"
      "GlobalField { type SFInt32 duplicateType 2 }\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * original = NULL;
    CHECK(SoBase::read(&input, original,
                       SoFieldContainer::getClassTypeId()));
    CHECK(original != NULL);
    if (original) original->ref();

    SoBase * duplicate = NULL;
    CHECK(!SoBase::read(&input, duplicate,
                        SoFieldContainer::getClassTypeId()));
    CHECK(duplicate == NULL);

    SoField * field = SoDB::getGlobalField(SbName("duplicateType"));
    CHECK(field != NULL && field->getTypeId() == SoSFFloat::getClassTypeId());
    if (field && field->getTypeId() == SoSFFloat::getClassTypeId()) {
      CHECK(static_cast<SoSFFloat *>(field)->getValue() == 1.0f);
    }

    if (original) original->unref();
  }

  // 2. Asymmetric subtype duplicate (existing SFBitMask vs new SFEnum) must be rejected.
  {
    SoField * created = SoDB::createGlobalField(SbName("subtypeField"),
                                                SoSFBitMask::getClassTypeId());
    CHECK(created != NULL);
    SoFieldContainer * origcontainer = created ? created->getContainer() : NULL;
    if (origcontainer) origcontainer->ref();

    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "GlobalField { type SFEnum subtypeField 0 }\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * duplicate = NULL;
    CHECK(!SoBase::read(&input, duplicate,
                        SoFieldContainer::getClassTypeId()));
    CHECK(duplicate == NULL);

    SoField * field = SoDB::getGlobalField(SbName("subtypeField"));
    CHECK(field != NULL && field->getTypeId() == SoSFBitMask::getClassTypeId());

    if (origcontainer) origcontainer->unref();
  }

  // 3. Matching duplicate global field (SFFloat vs SFFloat) must reuse container and update value.
  {
    SoField * created = SoDB::createGlobalField(SbName("sameType"),
                                                SoSFFloat::getClassTypeId());
    CHECK(created != NULL);
    if (created && created->getTypeId() == SoSFFloat::getClassTypeId()) {
      static_cast<SoSFFloat *>(created)->setValue(1.0f);
    }
    SoFieldContainer * origcontainer = created ? created->getContainer() : NULL;
    if (origcontainer) origcontainer->ref();

    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "GlobalField { type SFFloat sameType 2.5 }\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * merged = NULL;
    CHECK(SoBase::read(&input, merged,
                       SoFieldContainer::getClassTypeId()));
    CHECK(merged == origcontainer);

    SoField * field = SoDB::getGlobalField(SbName("sameType"));
    CHECK(field != NULL && field->getTypeId() == SoSFFloat::getClassTypeId());
    if (field && field->getTypeId() == SoSFFloat::getClassTypeId()) {
      CHECK(static_cast<SoSFFloat *>(field)->getValue() == 2.5f);
    }

    if (origcontainer) origcontainer->unref();
  }

  // 4. DEF on a mismatched duplicate global field must clear its SoInput reference.
  {
    static const char scene[] =
      "#Inventor V2.1 ascii\n"
      "GlobalField { type SFFloat defMismatch 1 }\n"
      "DEF badgf GlobalField { type SFInt32 defMismatch 2 }\n";

    SoInput input;
    input.setBuffer(scene, std::strlen(scene));

    SoBase * original = NULL;
    CHECK(SoBase::read(&input, original,
                       SoFieldContainer::getClassTypeId()));
    CHECK(original != NULL);
    if (original) original->ref();

    SoBase * rejected = NULL;
    CHECK(!SoBase::read(&input, rejected,
                        SoFieldContainer::getClassTypeId()));
    CHECK(rejected == NULL);
    CHECK(input.findReference(SbName("badgf")) == NULL);

    if (original) original->unref();
  }

  SoDB::finish();
  return result;
}
