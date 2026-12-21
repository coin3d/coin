#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOutput.h>
#include <Inventor/actions/SoWriteAction.h>
#include <Inventor/fields/SoFieldContainer.h>
#include <Inventor/fields/SoSFFloat.h>
#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoSeparator.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::fprintf(stderr, "Check failed at line %d: %s\n",             \
                   __LINE__, #cond);                                    \
      result = 1;                                                       \
    }                                                                   \
  } while (0)

namespace {

static bool
writeBinarySceneWithGlobalField(const char * fieldname, float value,
                                void *& buffer, size_t & size)
{
  SoField * gf = SoDB::createGlobalField(SbName(fieldname),
                                         SoSFFloat::getClassTypeId());
  if (!gf) return false;
  SoFieldContainer * gfcontainer = gf->getContainer();
  gfcontainer->ref();

  static_cast<SoSFFloat *>(gf)->setValue(value);

  SoSeparator * root = new SoSeparator;
  root->ref();
  SoMaterial * mat = new SoMaterial;
  root->addChild(mat);
  const bool connected = mat->transparency.connectFrom(gf) != FALSE;

  const size_t initSize = 1024;
  buffer = std::malloc(initSize);
  size = 0;
  if (!buffer) {
    mat->transparency.disconnect();
    root->unref();
    gfcontainer->unref();
    return false;
  }

  SoOutput out;
  out.setBuffer(buffer, initSize, std::realloc);
  out.setBinary(TRUE);

  SoWriteAction wa(&out);
  wa.apply(root);

  const bool gotbuf = out.getBuffer(buffer, size) != FALSE;

  mat->transparency.disconnect();
  root->unref();
  gfcontainer->unref();

  return connected && gotbuf && buffer != NULL && size > 0;
}

} // namespace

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

  // 3. File-read GlobalField must merge into a pre-existing API-created global field.
  {
    SoField * created = SoDB::createGlobalField(SbName("apiMerged"),
                                                SoSFFloat::getClassTypeId());
    CHECK(created != NULL);
    if (created) {
      SoFieldContainer * container = created->getContainer();
      container->ref();
      static_cast<SoSFFloat *>(created)->setValue(3.0f);

      static const char scene[] =
        "#Inventor V2.1 ascii\n"
        "GlobalField { type SFFloat apiMerged 7.25 }\n";

      SoInput input;
      input.setBuffer(scene, std::strlen(scene));

      SoBase * readbase = NULL;
      CHECK(SoBase::read(&input, readbase, SoFieldContainer::getClassTypeId()));
      CHECK(readbase == container);
      CHECK(!created->isDefault());
      CHECK(static_cast<SoSFFloat *>(created)->getValue() == 7.25f);

      container->unref();
    }
  }

  // 4. Binary-format GlobalField round-trip and duplicate merge must preserve
  //    non-default state and copy the newer value.
  {
    void * buf1 = NULL;
    size_t size1 = 0;
    void * buf2 = NULL;
    size_t size2 = 0;

    CHECK(writeBinarySceneWithGlobalField("binMerged", 0.25f, buf1, size1));
    CHECK(writeBinarySceneWithGlobalField("binMerged", 0.75f, buf2, size2));
    CHECK(SoDB::getGlobalField(SbName("binMerged")) == NULL);

    SoSeparator * root1 = NULL;
    if (buf1) {
      SoInput in1;
      in1.setBuffer(buf1, size1);
      root1 = SoDB::readAll(&in1);
      CHECK(root1 != NULL);
      if (root1) root1->ref();
    }

    SoField * bf1 = SoDB::getGlobalField(SbName("binMerged"));
    CHECK(bf1 != NULL && bf1->getTypeId() == SoSFFloat::getClassTypeId());
    if (bf1 && bf1->getTypeId() == SoSFFloat::getClassTypeId()) {
      CHECK(!bf1->isDefault());
      CHECK(static_cast<SoSFFloat *>(bf1)->getValue() == 0.25f);
    }

    SoSeparator * root2 = NULL;
    if (buf2) {
      SoInput in2;
      in2.setBuffer(buf2, size2);
      root2 = SoDB::readAll(&in2);
      CHECK(root2 != NULL);
      if (root2) root2->ref();
    }

    SoField * bf2 = SoDB::getGlobalField(SbName("binMerged"));
    CHECK(bf2 != NULL && bf2 == bf1);
    if (bf2 && bf2->getTypeId() == SoSFFloat::getClassTypeId()) {
      CHECK(!bf2->isDefault());
      CHECK(static_cast<SoSFFloat *>(bf2)->getValue() == 0.75f);
    }

    if (root2) root2->unref();
    if (root1) root1->unref();
    std::free(buf2);
    std::free(buf1);
    CHECK(SoDB::getGlobalField(SbName("binMerged")) == NULL);
  }

  // 5. GlobalField read with a field-to-field connection must work cleanly,
  //    and a failing connection must leave no registered global field behind.
  {
    static const char validScene[] =
      "#Inventor V2.1 ascii\n"
      "DEF src Material { transparency 0.5 }\n"
      "GlobalField { type SFFloat connField 0.1 = USE src.transparency }\n";

    SoInput inValid;
    inValid.setBuffer(validScene, std::strlen(validScene));

    SoBase * srcBase = NULL;
    CHECK(SoBase::read(&inValid, srcBase, SoNode::getClassTypeId()));
    CHECK(srcBase != NULL);
    if (srcBase) srcBase->ref();

    SoBase * gfBase = NULL;
    CHECK(SoBase::read(&inValid, gfBase, SoFieldContainer::getClassTypeId()));
    CHECK(gfBase != NULL);
    if (gfBase) gfBase->ref();

    SoField * cf = SoDB::getGlobalField(SbName("connField"));
    CHECK(cf != NULL && cf->getTypeId() == SoSFFloat::getClassTypeId());
    if (cf && cf->getTypeId() == SoSFFloat::getClassTypeId()) {
      CHECK(!cf->isDefault());
      CHECK(cf->isConnectedFromField());
      // Explicit start value is kept until the master field changes.
      CHECK(static_cast<SoSFFloat *>(cf)->getValue() == 0.1f);
      if (srcBase && srcBase->isOfType(SoMaterial::getClassTypeId())) {
        static_cast<SoMaterial *>(srcBase)->transparency.setValue(0.75f);
        CHECK(static_cast<SoSFFloat *>(cf)->getValue() == 0.75f);
      }
      cf->disconnect();
    }

    if (gfBase) gfBase->unref();
    if (srcBase) srcBase->unref();
    CHECK(SoDB::getGlobalField(SbName("connField")) == NULL);

    static const char badConnScene[] =
      "#Inventor V2.1 ascii\n"
      "GlobalField { type SFFloat badConn = USE missingNode.transparency }\n";

    SoInput inBad;
    inBad.setBuffer(badConnScene, std::strlen(badConnScene));

    SoBase * badBase = NULL;
    CHECK(!SoBase::read(&inBad, badBase, SoFieldContainer::getClassTypeId()));
    CHECK(badBase == NULL);
    CHECK(SoDB::getGlobalField(SbName("badConn")) == NULL);
  }

  SoDB::finish();
  return result;
}
