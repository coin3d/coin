// Use the public header without any preceding includes.
#include <Inventor/misc/SoRefPtr.h>

struct CoinSoRefPtrCompileTestDummy {
  int count = 0;
  void ref(void) { ++this->count; }
  void unref(void) { --this->count; }
};

void coin_sorefptr_header_compile_test(void)
{
  CoinSoRefPtrCompileTestDummy first;
  CoinSoRefPtrCompileTestDummy second;

  SoRefPtr<CoinSoRefPtrCompileTestDummy> empty;
  SoRefPtr<CoinSoRefPtrCompileTestDummy> ptr(&first);
  SoRefPtr<CoinSoRefPtrCompileTestDummy> copy(ptr);
  SoRefPtr<CoinSoRefPtrCompileTestDummy> moved(
    static_cast<SoRefPtr<CoinSoRefPtrCompileTestDummy> &&>(copy));
  empty = moved;
  empty.swap(ptr);
  (void) empty.get();
  (void) (*empty).count;
  (void) empty->count;
  (void) static_cast<bool>(empty);
  empty.reset(&second);
  empty.reset();
}
