#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/annex/ForeignFiles/SoSTLFileKit.h>
#include <Inventor/nodekits/SoNodeKit.h>
#include <Inventor/nodes/SoSeparator.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#define CHECK(condition) do {                                            \
  if (!(condition)) {                                                    \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);          \
    return false;                                                       \
  }                                                                     \
} while (false)

// Gzip-compressed "#Inventor V2.1 ascii\nSeparator {}\n".
static const unsigned char gzipdata[] = {
  31, 139, 8, 0, 0, 0, 0, 0, 2, 3, 83, 246, 204, 43, 75, 205,
  43, 201, 47, 82, 8, 51, 210, 51, 84, 72, 44, 78, 206, 204, 228, 10,
  78, 45, 72, 44, 74, 4, 9, 86, 215, 114, 1, 0, 161, 8, 251, 40,
  34, 0, 0, 0
};

static bool
check_stl_case(const std::string & dir, const char * name,
               const char * content, bool expected_ok)
{
  const std::string path = dir + "/coin-stl-trunc-" + name + ".stl";
  FILE * fp = std::fopen(path.c_str(), "wb");
  CHECK(fp != NULL);
  const size_t len = std::strlen(content);
  const bool wrote = std::fwrite(content, 1, len, fp) == len;
  std::fclose(fp);
  if (!wrote) {
    std::remove(path.c_str());
    return false;
  }

  SoSTLFileKit * kit = new SoSTLFileKit;
  kit->ref();
  const bool ok = kit->readFile(path.c_str()) != FALSE;
  kit->unref();
  std::remove(path.c_str());

  if (ok != expected_ok) {
    std::fprintf(stderr, "STL case '%s': expected %d, got %d\n",
                 name, expected_ok ? 1 : 0, ok ? 1 : 0);
    return false;
  }
  return true;
}

static bool
check_stl(const std::string & dir)
{
  const char complete_facet[] =
    "solid test\n"
    "  facet normal 0 0 1\n"
    "    outer loop\n"
    "      vertex 0 0 0\n"
    "      vertex 1 0 0\n"
    "      vertex 0 1 0\n"
    "    endloop\n"
    "  endfacet\n";

  const std::string valid_complete = std::string(complete_facet) + "endsolid test\n";
  const std::string valid_no_endsolid = complete_facet;
  const std::string trunc_facet_header =
    std::string(complete_facet) + "  facet normal 0 0\n";
  const std::string trunc_short_facet =
    std::string(complete_facet) + "  fac";
  const std::string trunc_endsolid =
    std::string(complete_facet) + "endsol";
  const std::string trunc_after_facet =
    std::string(complete_facet) + "  facet normal 0 0 1\n";
  const std::string trunc_in_loop =
    std::string(complete_facet) +
    "  facet normal 0 0 1\n"
    "    outer loop\n"
    "      vertex 0 0 0\n"
    "      vertex 1 0 0\n";
  const std::string short_loop_endloop =
    std::string(complete_facet) +
    "  facet normal 0 0 1\n"
    "    outer loop\n"
    "      vertex 0 0 0\n"
    "      vertex 1 0 0\n"
    "    endloop\n"
    "  endfacet\n"
    "endsolid test\n";
  const std::string trunc_after_endloop =
    std::string(complete_facet) +
    "  facet normal 0 0 1\n"
    "    outer loop\n"
    "      vertex 0 0 0\n"
    "      vertex 1 0 0\n"
    "      vertex 0 1 0\n"
    "    endloop\n";

  bool ok = true;
  ok &= check_stl_case(dir, "valid-complete", valid_complete.c_str(), true);
  ok &= check_stl_case(dir, "valid-no-endsolid", valid_no_endsolid.c_str(), true);
  ok &= check_stl_case(dir, "trunc-facet-header", trunc_facet_header.c_str(), false);
  ok &= check_stl_case(dir, "trunc-short-facet", trunc_short_facet.c_str(), false);
  ok &= check_stl_case(dir, "trunc-endsolid", trunc_endsolid.c_str(), false);
  ok &= check_stl_case(dir, "trunc-after-facet", trunc_after_facet.c_str(), false);
  ok &= check_stl_case(dir, "trunc-in-loop", trunc_in_loop.c_str(), false);
  ok &= check_stl_case(dir, "short-loop-endloop", short_loop_endloop.c_str(), false);
  ok &= check_stl_case(dir, "trunc-after-endloop", trunc_after_endloop.c_str(), false);
  return ok;
}

static int
check_readall()
{
  // First verify gzip decoding is available in this runtime environment.
  {
    SoInput in;
    in.setBuffer(gzipdata, sizeof(gzipdata));
    SoSeparator * root = SoDB::readAll(&in);
    if (root == NULL && !in.hasReadError()) {
      return 77;
    }
    if (!root || in.hasReadError()) {
      if (root) { root->ref(); root->unref(); }
      std::fprintf(stderr, "valid gzip readAll failed (hasReadError=%d)\n",
                   in.hasReadError() ? 1 : 0);
      return 1;
    }
    root->ref();
    root->unref();
  }

  // Truncated gzip trailer: scene graph finishes, but stream integrity fails.
  {
    SoInput in;
    in.setBuffer(gzipdata, sizeof(gzipdata) - 4);
    SoSeparator * root = SoDB::readAll(&in);
    if (root != NULL || !in.hasReadError()) {
      if (root) { root->ref(); root->unref(); }
      std::fprintf(stderr, "truncated gzip trailer not rejected (root=%p, hasReadError=%d)\n",
                   static_cast<void *>(root), in.hasReadError() ? 1 : 0);
      return 1;
    }
  }

  // Truncated gzip body / header.
  {
    SoInput in;
    in.setBuffer(gzipdata, sizeof(gzipdata) / 2);
    SoSeparator * root = SoDB::readAll(&in);
    if (root != NULL || !in.hasReadError()) {
      if (root) { root->ref(); root->unref(); }
      std::fprintf(stderr, "truncated gzip body not rejected (root=%p, hasReadError=%d)\n",
                   static_cast<void *>(root), in.hasReadError() ? 1 : 0);
      return 1;
    }
  }

  // Corrupted gzip CRC.
  {
    std::vector<unsigned char> bad(gzipdata, gzipdata + sizeof(gzipdata));
    bad[bad.size() - 8] ^= 1;
    SoInput in;
    in.setBuffer(bad.data(), bad.size());
    SoSeparator * root = SoDB::readAll(&in);
    if (root != NULL || !in.hasReadError()) {
      if (root) { root->ref(); root->unref(); }
      std::fprintf(stderr, "corrupted gzip CRC not rejected (root=%p, hasReadError=%d)\n",
                   static_cast<void *>(root), in.hasReadError() ? 1 : 0);
      return 1;
    }
  }

  return 0;
}

int
main(int argc, char ** argv)
{
  if (argc < 2) return 1;
  SoDB::init();
  int status = 1;
  if (std::strcmp(argv[1], "stl") == 0 && argc == 3) {
    SoNodeKit::init();
    status = check_stl(argv[2]) ? 0 : 1;
  }
  else if (std::strcmp(argv[1], "readall") == 0) {
    status = check_readall();
  }
  SoDB::finish();
  return status;
}
