#ifndef COIN_SOFIELDCONTAINER_COPY_P_H
#define COIN_SOFIELDCONTAINER_COPY_P_H

#ifndef COIN_INTERNAL
#error this is a private header file
#endif

#include <Inventor/fields/SoFieldContainer.h>

void sofieldcontainer_abort_copydict(void);

// Keep a copy dictionary frame balanced when extension code throws.
class SoFieldContainerCopyDictScope {
public:
  SoFieldContainerCopyDictScope(void) : active(TRUE) {
    SoFieldContainer::initCopyDict();
  }
  ~SoFieldContainerCopyDictScope(void) {
    if (this->active) {
      try {
        sofieldcontainer_abort_copydict();
      }
      catch (...) {
      }
    }
  }
  void finish(void) {
    this->active = FALSE;
    SoFieldContainer::copyDone();
  }
private:
  SoFieldContainerCopyDictScope(const SoFieldContainerCopyDictScope &);
  SoFieldContainerCopyDictScope & operator=(const SoFieldContainerCopyDictScope &);
  SbBool active;
};

// The root copy needs one extra reference until copyDone releases its map.
class SoFieldContainerCopyRootRef {
public:
  explicit SoFieldContainerCopyRootRef(SoFieldContainer * copy) : copy(copy) {
    this->copy->ref();
  }
  ~SoFieldContainerCopyRootRef(void) {
    if (this->copy) this->copy->unref();
  }
  void releaseNoDelete(void) {
    this->copy->unrefNoDelete();
    this->copy = NULL;
  }
private:
  SoFieldContainerCopyRootRef(const SoFieldContainerCopyRootRef &);
  SoFieldContainerCopyRootRef & operator=(const SoFieldContainerCopyRootRef &);
  SoFieldContainer * copy;
};

#endif // COIN_SOFIELDCONTAINER_COPY_P_H
