#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOutput.h>
#include <Inventor/nodes/SoNode.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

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
  const bool ok = std::ferror(fp) == 0;
  return std::fclose(fp) == 0 && ok;
}

#ifndef _WIN32
class WorkingDirectory {
public:
  WorkingDirectory() : directory(open(".", O_RDONLY)) { }
  ~WorkingDirectory() {
    if (this->directory >= 0) {
      if (!this->restore()) std::perror("Restoring working directory");
      close(this->directory);
    }
  }
  bool restore() const {
    return this->directory >= 0 && fchdir(this->directory) == 0;
  }

private:
  int directory;
};

static bool
check_path_handling()
{
  WorkingDirectory start;
  CHECK(start.restore());
  char directory[] = "coin_atomic_paths_XXXXXX";
  CHECK(mkdtemp(directory));
  CHECK(chdir(directory) == 0);
  CHECK(mkdir("other", 0700) == 0);

  {
    SoOutput out;
    out.setAtomicWrite(TRUE);
    CHECK(out.openFile("scene.iv"));
    out.write("Cube {}\n");
    CHECK(chdir("other") == 0);
    CHECK(out.finish());
    CHECK(access("scene.iv", F_OK) != 0);
    CHECK(chdir("..") == 0);
  }
  std::string scene;
  CHECK(read_all("scene.iv", scene));
  CHECK(scene.find("Cube {}") != std::string::npos);

  {
    SoOutput out;
    out.setAtomicWrite(TRUE);
    CHECK(out.openFile("scene.iv"));
    out.write("Sphere {}\n");
    CHECK(chdir("other") == 0);
  }
  CHECK(chdir("..") == 0);
  std::string after_abort;
  CHECK(read_all("scene.iv", after_abort) && after_abort == scene);
  CHECK(std::remove("scene.iv") == 0);
  CHECK(rmdir("other") == 0);

  const long name_max = pathconf(".", _PC_NAME_MAX);
  if (name_max > 0) {
    const std::string basename(static_cast<size_t>(name_max), 'a');
    SoOutput out;
    out.setAtomicWrite(TRUE);
    CHECK(out.openFile(basename.c_str()));
    out.write("Cube {}\n");
    CHECK(out.finish());
    CHECK(read_all(basename.c_str(), scene));
    CHECK(scene.find("Cube {}") != std::string::npos);
    CHECK(std::remove(basename.c_str()) == 0);
  }

  CHECK(start.restore());
  CHECK(rmdir(directory) == 0); // A stale temporary file would prevent removal.
  return true;
}
#endif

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
  bool ok = run_tests();
#ifndef _WIN32
  ok = check_path_handling() && ok;
#endif
  SoDB::finish();
  return ok ? 0 : 1;
}
