#include <Inventor/SoDB.h>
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

int
main()
{
  SoDB::init();

  int result = 0;

  // 1. Built-in realTime global field must be non-default right after SoDB::init().
  {
    SoField * realtime = SoDB::getGlobalField(SbName("realTime"));
    CHECK(realtime != NULL);
    if (realtime) {
      CHECK(!realtime->isDefault());
      CHECK(realtime->shouldWrite());
      CHECK(realtime->getContainer() != NULL);
      if (realtime->getContainer()) {
        CHECK(!realtime->getContainer()->hasDefaultValues());
      }
    }
  }

  // 2. API-created global fields must start non-default, writable, and not
  //    report default container values.
  {
    SoField * created = SoDB::createGlobalField(SbName("ctorNonDefault"),
                                                SoSFFloat::getClassTypeId());
    CHECK(created != NULL);
    if (created) {
      SoFieldContainer * container = created->getContainer();
      CHECK(container != NULL);
      if (container) container->ref();

      CHECK(!created->isDefault());
      CHECK(created->shouldWrite());
      if (container) {
        CHECK(!container->hasDefaultValues());
      }

      if (container) container->unref();
    }
    CHECK(SoDB::getGlobalField(SbName("ctorNonDefault")) == NULL);
  }

  // 3. copyFieldValues() from a freshly created global field must copy its
  //    value and preserve the non-default state on the destination field.
  {
    SoField * src = SoDB::createGlobalField(SbName("copySrc"),
                                            SoSFFloat::getClassTypeId());
    SoField * dst = SoDB::createGlobalField(SbName("copyDst"),
                                            SoSFFloat::getClassTypeId());
    CHECK(src != NULL && dst != NULL);
    if (src && dst) {
      SoFieldContainer * srcContainer = src->getContainer();
      SoFieldContainer * dstContainer = dst->getContainer();
      srcContainer->ref();
      dstContainer->ref();

      static_cast<SoSFFloat *>(dst)->setValue(42.0f);
      CHECK(!dst->isDefault());
      CHECK(static_cast<SoSFFloat *>(dst)->getValue() == 42.0f);

      // SoFieldData::overlay() requires matching field names.
      dstContainer->setName(SbName("copySrc"));
      SoFieldContainer::initCopyDict();
      dstContainer->copyFieldValues(srcContainer, FALSE);
      SoFieldContainer::copyDone();
      dstContainer->setName(SbName("copyDst"));

      CHECK(!dst->isDefault());
      CHECK(static_cast<SoSFFloat *>(dst)->getValue() ==
            static_cast<SoSFFloat *>(src)->getValue());

      dstContainer->unref();
      srcContainer->unref();
    }
    CHECK(SoDB::getGlobalField(SbName("copySrc")) == NULL);
    CHECK(SoDB::getGlobalField(SbName("copyDst")) == NULL);
  }

  // 4. Writing a GlobalField still emits its field even if the caller manually
  //    marks it default before writing, and restores the caller's flag after.
  {
    SoField * gf = SoDB::createGlobalField(SbName("manualDefaultWrite"),
                                           SoSFFloat::getClassTypeId());
    CHECK(gf != NULL);
    if (gf) {
      SoFieldContainer * gfContainer = gf->getContainer();
      gfContainer->ref();
      static_cast<SoSFFloat *>(gf)->setValue(0.5f);
      gf->setDefault(TRUE);
      CHECK(gf->isDefault());

      SoSeparator * root = new SoSeparator;
      root->ref();
      SoMaterial * mat = new SoMaterial;
      root->addChild(mat);
      CHECK(mat->transparency.connectFrom(gf));

      const size_t initSize = 1024;
      void * buf = std::malloc(initSize);
      CHECK(buf != NULL);
      if (buf) {
        SoOutput out;
        out.setBuffer(buf, initSize, std::realloc);
        SoWriteAction wa(&out);
        wa.apply(root);

        void * outBuf = NULL;
        size_t outSize = 0;
        CHECK(out.getBuffer(outBuf, outSize));
        CHECK(outBuf != NULL && outSize > 0);
        if (outBuf && outSize > 0) {
          const char * text = static_cast<const char *>(outBuf);
          CHECK(std::strstr(text, "GlobalField") != NULL);
          CHECK(std::strstr(text, "manualDefaultWrite") != NULL);
          CHECK(std::strstr(text, "0.5") != NULL);
        }
        std::free(outBuf ? outBuf : buf);
      }

      CHECK(gf->isDefault());

      mat->transparency.disconnect();
      root->unref();
      gfContainer->unref();
    }
    CHECK(SoDB::getGlobalField(SbName("manualDefaultWrite")) == NULL);
  }

  SoDB::finish();
  return result;
}
