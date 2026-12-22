#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/nodes/SoSeparator.h>

#include "io/SoInput_Reader.h"
#include "glue/bzip2.h"
#include "glue/zlib.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#if defined(__linux__) || defined(__APPLE__)
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#if defined(__linux__)
#include <sys/resource.h>
#endif

static const char scene[] = "#Inventor V2.1 ascii\nSeparator { Cube {} }\n";

static int
open_fixture_descriptors(const std::string & path,
                         std::vector<int> * open_fds = NULL)
{
#if defined(__linux__) || defined(__APPLE__)
  struct stat target_st;
  if (stat(path.c_str(), &target_st) != 0) return -1;

#if defined(__linux__)
  const char * fddir = "/proc/self/fd";
#else
  const char * fddir = "/dev/fd";
#endif
  DIR * dir = opendir(fddir);
  if (!dir) return -1;
  const int self_fd = dirfd(dir);
  int count = 0;
  struct dirent * entry;
  while ((entry = readdir(dir))) {
    if (entry->d_name[0] == '.') continue;
    char * end = NULL;
    const long fd = std::strtol(entry->d_name, &end, 10);
    if (!end || *end != '\0' || fd < 0 || fd == self_fd) continue;
    struct stat fd_st;
    if (fstat(static_cast<int>(fd), &fd_st) == 0 &&
        fd_st.st_dev == target_st.st_dev &&
        fd_st.st_ino == target_st.st_ino) {
      ++count;
      if (open_fds) open_fds->push_back(static_cast<int>(fd));
    }
  }
  closedir(dir);
  return count;
#else
  (void)path;
  (void)open_fds;
  return -1;
#endif
}

static bool
check(bool condition, const char * what)
{
  if (!condition) std::fprintf(stderr, "%s\n", what);
  return condition;
}

static bool
check_no_descriptor_leak(const std::string & path, int before, const char * what)
{
  if (before < 0) return true;
  std::vector<int> open_fds;
  const int after = open_fixture_descriptors(path, &open_fds);
  if (after == before) return true;
  std::fprintf(stderr, "%s (before=%d, after=%d, open fds:", what, before, after);
  for (size_t i = 0; i < open_fds.size(); ++i) {
    std::fprintf(stderr, " %d", open_fds[i]);
  }
  std::fprintf(stderr, ")\n");
  return false;
}

static bool
check_reader(const std::string & path, SoInput_Reader::ReaderType type,
             const SbString & fullname, bool borrowed, bool valid)
{
  const int before = open_fixture_descriptors(path);
  FILE * file = std::fopen(path.c_str(), "rb");
  if (!check(file != NULL, "fixture open failed")) return false;

  SoInput_Reader * reader = SoInput_Reader::createReader(file, fullname);
  bool ok = check(reader->getType() == type, "wrong compressed reader");
  if (type != SoInput_Reader::REGULAR_FILE) {
    std::string decoded;
    char buffer[7];
    bool ended = false;
    for (int i = 0; i < 100; ++i) {
      const size_t count = reader->readBuffer(buffer, sizeof(buffer));
      if (count == 0) { ended = true; break; }
      decoded.append(buffer, count);
    }
    ok &= check(ended, "compressed reader did not terminate");
    if (valid) ok &= check(decoded == scene, "decompressed content differs");
    if (!valid && type == SoInput_Reader::BZ2FILE &&
        reader->getType() == SoInput_Reader::BZ2FILE) {
      SoInput_BZ2FileReader * bzreader =
        static_cast<SoInput_BZ2FileReader *>(reader);
      ok &= check(bzreader->bzfp == NULL, "truncated bzip2 was not rejected");
    }
  }
  delete reader;

  if (borrowed) {
    ok &= check(std::fseek(file, 0, SEEK_SET) == 0 &&
                std::fgetc(file) != EOF, "borrowed FILE was closed");
    std::fclose(file);
  }
  ok &= check_no_descriptor_leak(path, before,
                                 "compressed reader leaked a file descriptor");
  return ok;
}

static bool
check_input(const std::string & path, bool borrowed)
{
  const int before = open_fixture_descriptors(path);
  FILE * file = borrowed ? std::fopen(path.c_str(), "rb") : NULL;
  if (borrowed && !check(file != NULL, "fixture open failed")) return false;
  bool ok = true;
  {
    SoInput input;
    if (borrowed) input.setFilePointer(file);
    else ok &= check(input.openFile(path.c_str()), "SoInput::openFile failed");
    if (ok) {
      SoSeparator * root = SoDB::readAll(&input);
      ok &= check(root != NULL, "SoDB::readAll failed on compressed scene");
      if (root) { root->ref(); root->unref(); }
    }
    input.closeFile();
    if (borrowed) {
      ok &= check(std::fseek(file, 0, SEEK_SET) == 0 &&
                  std::fgetc(file) != EOF, "SoInput closed borrowed FILE");
    }
  }
  if (borrowed) std::fclose(file);
  ok &= check_no_descriptor_leak(path, before,
                                 "SoInput leaked a fixture descriptor");
  return ok;
}

#if defined(__linux__) && defined(HAVE_GZDOPEN)
static bool
check_gzip_dup_failure(const std::string & path, bool borrowed)
{
  const int before = open_fixture_descriptors(path);
  FILE * file = std::fopen(path.c_str(), "rb");
  if (!check(file != NULL, "fixture open failed")) return false;

  struct rlimit original;
  if (getrlimit(RLIMIT_NOFILE, &original) != 0) {
    std::fclose(file);
    return false;
  }
  struct rlimit exhausted = original;
  exhausted.rlim_cur = 0;
  if (setrlimit(RLIMIT_NOFILE, &exhausted) != 0) {
    std::fclose(file);
    return true; // This environment cannot inject descriptor exhaustion.
  }
  SoInput_Reader * reader = SoInput_Reader::createReader(
    file, borrowed ? SbString("") : SbString(path.c_str()));
  const bool restored = setrlimit(RLIMIT_NOFILE, &original) == 0;
  bool ok = check(restored, "could not restore descriptor limit");
  ok &= check(reader->getType() == SoInput_Reader::REGULAR_FILE,
              "gzip dup failure did not fall back to FILE reader");
  delete reader;
  if (borrowed) {
    ok &= check(std::fseek(file, 0, SEEK_SET) == 0 &&
                std::fgetc(file) != EOF,
                "fallback closed borrowed FILE");
    std::fclose(file);
  }
  ok &= check_no_descriptor_leak(path, before,
                                 "gzip dup failure leaked a fixture descriptor");
  return ok;
}
#endif

int
main(int argc, char ** argv)
{
  if (argc != 2) return 1;
  SoDB::init();
  const bool gzip = cc_zlibglue_available() != 0;
  const bool bzip = cc_bzglue_available() != 0;
  if (!gzip && !bzip) { SoDB::finish(); return 77; }

  const std::string directory(argv[1]);
  bool ok = true;
  if (gzip) {
    const std::string valid = directory + "/scene.iv.gz";
    const std::string truncated = directory + "/truncated.iv.gz";
    ok &= check_reader(valid, SoInput_Reader::GZFILE, SbString(valid.c_str()), false, true);
    ok &= check_reader(truncated, SoInput_Reader::GZFILE, SbString(truncated.c_str()), false, false);
#ifdef HAVE_GZDOPEN
    ok &= check_reader(valid, SoInput_Reader::GZFILE, SbString(""), true, true);
    ok &= check_reader(valid, SoInput_Reader::GZFILE, SbString("<stdin>"), true, true);
    ok &= check_reader(truncated, SoInput_Reader::GZFILE, SbString(""), true, false);
    ok &= check_reader(truncated, SoInput_Reader::GZFILE, SbString("<stdin>"), true, false);
#else
    ok &= check_reader(valid, SoInput_Reader::REGULAR_FILE, SbString(""), true, false);
    ok &= check_reader(valid, SoInput_Reader::REGULAR_FILE, SbString("<stdin>"), true, false);
#endif
    ok &= check_input(valid, false);
#ifdef HAVE_GZDOPEN
    ok &= check_input(valid, true);
#endif
#if defined(__linux__) && defined(HAVE_GZDOPEN)
    ok &= check_gzip_dup_failure(valid, false);
    ok &= check_gzip_dup_failure(valid, true);
#endif
  }
  if (bzip) {
    const std::string valid = directory + "/scene.iv.bz2";
    const std::string truncated = directory + "/truncated.iv.bz2";
    ok &= check_reader(valid, SoInput_Reader::BZ2FILE, SbString(valid.c_str()), false, true);
    ok &= check_reader(valid, SoInput_Reader::BZ2FILE, SbString(""), true, true);
    ok &= check_reader(valid, SoInput_Reader::BZ2FILE, SbString("<stdin>"), true, true);
    ok &= check_reader(truncated, SoInput_Reader::BZ2FILE, SbString(truncated.c_str()), false, false);
    ok &= check_reader(truncated, SoInput_Reader::BZ2FILE, SbString(""), true, false);
    ok &= check_reader(truncated, SoInput_Reader::BZ2FILE, SbString("<stdin>"), true, false);
    ok &= check_input(valid, false);
    ok &= check_input(valid, true);
  }
  SoDB::finish();
  return ok ? 0 : 1;
}
