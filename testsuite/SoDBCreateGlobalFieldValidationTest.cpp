#include <Inventor/SoDB.h>
#include <Inventor/fields/SoField.h>
#include <Inventor/fields/SoSFFloat.h>
#include <Inventor/fields/SoSField.h>
#include <Inventor/nodes/SoCube.h>

#include <cstdio>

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

  // 1. Bad type must be rejected without registering a global field.
  CHECK(SoDB::createGlobalField(SbName("badTypeField"), SoType::badType()) == NULL);
  CHECK(SoDB::getGlobalField(SbName("badTypeField")) == NULL);

  // 2. Abstract field types (SoField, SoSField) must be rejected.
  CHECK(SoDB::createGlobalField(SbName("abstractField1"), SoField::getClassTypeId()) == NULL);
  CHECK(SoDB::getGlobalField(SbName("abstractField1")) == NULL);
  CHECK(SoDB::createGlobalField(SbName("abstractField2"), SoSField::getClassTypeId()) == NULL);
  CHECK(SoDB::getGlobalField(SbName("abstractField2")) == NULL);

  // 3. Instantiable non-SoField types (e.g. SoCube) must be rejected.
  CHECK(SoDB::createGlobalField(SbName("nonFieldType"), SoCube::getClassTypeId()) == NULL);
  CHECK(SoDB::getGlobalField(SbName("nonFieldType")) == NULL);

  // 4. Valid SoField type still succeeds and can be looked up and cleaned up.
  SoField * valid = SoDB::createGlobalField(SbName("validGlobalFloat"),
                                            SoSFFloat::getClassTypeId());
  CHECK(valid != NULL);
  CHECK(valid && valid->getTypeId() == SoSFFloat::getClassTypeId());
  CHECK(SoDB::getGlobalField(SbName("validGlobalFloat")) == valid);
  CHECK(SoDB::createGlobalField(SbName("validGlobalFloat"),
                                SoSFFloat::getClassTypeId()) == valid);
  CHECK(SoDB::createGlobalField(SbName("validGlobalFloat"),
                                SoCube::getClassTypeId()) == NULL);

  if (valid && valid->getContainer()) {
    valid->getContainer()->ref();
  }
  SoDB::renameGlobalField(SbName("validGlobalFloat"), SbName::empty());
  CHECK(SoDB::getGlobalField(SbName("validGlobalFloat")) == NULL);

  SoDB::finish();
  return result;
}
