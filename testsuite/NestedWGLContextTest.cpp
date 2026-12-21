#include <Inventor/SoDB.h>
#include <Inventor/C/glue/gl.h>
#include <windows.h>
#include <psapi.h>
#include <cstdio>

static double privateMiB()
{
  PROCESS_MEMORY_COUNTERS_EX c = {};
  c.cb = sizeof(c);
  if (!GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&c, sizeof(c))) return -1;
  return c.PrivateUsage / 1048576.0;
}

static int exercise()
{
  void * outer = cc_glglue_context_create_offscreen(64, 64);
  if (!outer) return 77;
  if (!cc_glglue_context_make_current(outer)) {
    cc_glglue_context_destruct(outer);
    return 77;
  }
  HGLRC original = wglGetCurrentContext();
  int result = original ? 0 : 77;
  double base = 0;
  const int count = 20;
  for (int i = 0; i <= count && !result; ++i) {
    void * child = cc_glglue_context_create_offscreen(128, 128);
    if (!child) { result = 1; break; }
    if (cc_glglue_context_make_current(child)) cc_glglue_context_reinstate_previous(child);
    else result = 1;
    cc_glglue_context_destruct(child);
    if (wglGetCurrentContext() != original) result = 1;
    const double used = privateMiB();
    if (used < 0) result = 1;
    if (i == 0) base = used; // warm driver once
    if (i == count || used - base > 768.0) {
      std::printf("%d nested contexts, %.3f MiB per context\n", i, (used-base)/i);
      // Measured leak was over 24 MiB per cycle. Allow driver reuse and bookkeeping.
      if (used - base > 5.0*i) result = 1;
    }
  }
  cc_glglue_context_reinstate_previous(outer);
  cc_glglue_context_destruct(outer);
  return result;
}

int main()
{
  SoDB::init();
  const int status = exercise();
  SoDB::finish();
  return status;
}
