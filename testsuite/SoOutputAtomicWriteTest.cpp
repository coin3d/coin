#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOutput.h>
#include <Inventor/nodes/SoNode.h>

#include <cstdio>
#include <cstring>
#include <string>

#define CHECK(condition) do {                                            \
  if (!(condition)) {                                                    \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);          \
    return false;                                                       \
  }                                                                     \
} while (false)

static bool
read_all(const char * path, std::string & out)
{
  FILE * fp = std::fopen(path, "rb");
  if (!fp) return false;
  out.clear();
  char buf[256];
  size_t n = 0;
  while ((n = std::fread(buf, 1, sizeof(buf), fp)) > 0) {
    out.append(buf, n);
  }
  return std::fclose(fp) == 0;
}

static bool
run_tests()
{
  const char path[] = "coin_atomic_output_test.iv";
  std::remove(path);

  // 1. New file created atomically on finish().
  {
    SoOutput out;
    CHECK(!out.isAtomicWriteEnabled());
    out.setAtomicWrite(TRUE);
    CHECK(out.isAtomicWriteEnabled());
    CHECK(out.openFile(path));
    out.write("Cube {}\n");
    // Before finish(), target must not exist yet.
    FILE * probe = std::fopen(path, "rb");
    CHECK(probe == NULL);
    CHECK(out.finish() && !out.hasWriteError());
  }
  std::string content;
  CHECK(read_all(path, content));
  CHECK(content.find("Cube {}") != std::string::npos);

  // 2. Destruction without finish() rolls back and keeps previous target intact.
  {
    SoOutput out;
    out.setAtomicWrite(TRUE);
    CHECK(out.openFile(path));
    out.write("Sphere {}\n");
    // Deliberately destroyed without finish()/closeFile().
  }
  std::string after_abort;
  CHECK(read_all(path, after_abort));
  CHECK(after_abort == content);

  // 3. Overwrite succeeds atomically on finish().
  {
    SoOutput out;
    out.setAtomicWrite(TRUE);
    CHECK(out.openFile(path));
    out.write("Cone {}\n");
    CHECK(out.finish() && !out.hasWriteError());
  }
  std::string after_replace;
  CHECK(read_all(path, after_replace));
  CHECK(after_replace.find("Cone {}") != std::string::npos);

  // 4. Special device files are rejected in atomic mode.
#ifdef __linux__
  {
    SoOutput out;
    out.setAtomicWrite(TRUE);
    CHECK(!out.openFile("/dev/full"));
  }
#endif

  // 5. Compressed atomic write round-trips through SoInput.
  {
    SoOutput out;
    out.setAtomicWrite(TRUE);
    if (out.setCompression("GZIP", 0.5f)) {
      CHECK(out.openFile(path));
      out.write("Cylinder {}\n");
      CHECK(out.finish() && !out.hasWriteError());
      SoInput in;
      CHECK(in.openFile(path) && in.isValidFile());
      SoNode * node = NULL;
      CHECK(SoDB::read(&in, node) && node);
      node->ref();
      node->unref();
    }
  }

  CHECK(std::remove(path) == 0);
  return true;
}

int
main(void)
{
  SoDB::init();
  const bool ok = run_tests();
  SoDB::finish();
  return ok ? 0 : 1;
}
