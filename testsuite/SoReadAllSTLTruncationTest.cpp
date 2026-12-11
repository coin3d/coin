#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOutput.h>
#include <Inventor/nodes/SoSeparator.h>

#ifdef COIN_TEST_HAVE_NODEKITS
#include <Inventor/actions/SoGetPrimitiveCountAction.h>
#include <Inventor/annex/ForeignFiles/SoSTLFileKit.h>
#include <Inventor/nodekits/SoNodeKit.h>
#endif

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#define CHECK(condition) do {                                            \
  if (!(condition)) {                                                    \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);          \
    return false;                                                       \
  }                                                                     \
} while (false)

// Gzip-compressed Inventor scene with two named top-level nodes.
static const unsigned char gzipdata[] = {
  31, 139, 8, 0, 0, 0, 0, 0, 2, 3, 83, 246, 204, 43, 75, 205,
  43, 201, 47, 82, 8, 51, 210, 51, 84, 72, 44, 78, 206, 204, 228, 114,
  113, 117, 83, 40, 78, 44, 75, 77, 81, 8, 78, 45, 72, 44, 74, 4,
  73, 87, 215, 130, 133, 83, 50, 139, 147, 19, 139, 82, 208, 165, 0, 126,
  5, 235, 228, 71, 0, 0, 0,
};

#ifdef COIN_TEST_HAVE_NODEKITS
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
  SoGetPrimitiveCountAction count;
  if (ok) count.apply(kit);
  const bool correct_facets = !ok || count.getTriangleCount() == 1;
  kit->unref();
  std::remove(path.c_str());

  if (ok != expected_ok) {
    std::fprintf(stderr, "STL case '%s': expected %d, got %d\n",
                 name, expected_ok ? 1 : 0, ok ? 1 : 0);
    return false;
  }
  return correct_facets;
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
  const std::string valid_no_final_newline = std::string(complete_facet) + "endsolid test";
  const std::string valid_no_endsolid = complete_facet;
  const std::string valid_facet_at_eof(complete_facet, sizeof(complete_facet) - 2);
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
  ok &= check_stl_case(dir, "valid-no-final-newline", valid_no_final_newline.c_str(), true);
  ok &= check_stl_case(dir, "valid-no-endsolid", valid_no_endsolid.c_str(), true);
  ok &= check_stl_case(dir, "valid-facet-at-eof", valid_facet_at_eof.c_str(), true);
  ok &= check_stl_case(dir, "trunc-facet-header", trunc_facet_header.c_str(), false);
  ok &= check_stl_case(dir, "trunc-short-facet", trunc_short_facet.c_str(), false);
  ok &= check_stl_case(dir, "trunc-endsolid", trunc_endsolid.c_str(), false);
  ok &= check_stl_case(dir, "trunc-after-facet", trunc_after_facet.c_str(), false);
  ok &= check_stl_case(dir, "trunc-in-loop", trunc_in_loop.c_str(), false);
  ok &= check_stl_case(dir, "short-loop-endloop", short_loop_endloop.c_str(), false);
  ok &= check_stl_case(dir, "trunc-after-endloop", trunc_after_endloop.c_str(), false);
  return ok;
}
#endif

struct Unref {
  void operator()(SoSeparator * node) const { node->unref(); }
};

static int
check_readall()
{
  unsigned int method_count;
  const SbName * methods = SoOutput::getAvailableCompressionMethods(method_count);
  unsigned int method = 0;
  while (method < method_count && methods[method] != "GZIP") ++method;
  if (method == method_count) return 77;

  // Once the backend is available, the valid input must always succeed.
  {
    SoInput in;
    in.setBuffer(gzipdata, sizeof(gzipdata));
    SoSeparator * root = SoDB::readAll(&in);
    if (!root || in.hasReadError()) {
      if (root) { root->ref(); root->unref(); }
      std::fprintf(stderr, "valid gzip readAll failed (hasReadError=%d)\n",
                   in.hasReadError() ? 1 : 0);
      return 1;
    }
    root->ref();
    const bool complete = root->getNumChildren() == 2 &&
      in.findReference("saved") == root->getChild(0) &&
      in.findReference("discarded") == root->getChild(1);
    root->unref();
    if (!complete) return 1;
  }

  // Truncated gzip trailer: scene graph finishes, but stream integrity fails.
  {
    SoInput in;
    in.setBuffer(gzipdata, sizeof(gzipdata) - 4);
    std::unique_ptr<SoSeparator, Unref> saved(new SoSeparator);
    saved->ref();
    in.addReference("saved", saved.get(), FALSE);
    in.addReference("untouched", saved.get(), FALSE);
    SoSeparator * root = SoDB::readAll(&in);
    if (root != NULL || !in.hasReadError()) {
      if (root) { root->ref(); root->unref(); }
      std::fprintf(stderr, "truncated gzip trailer not rejected (root=%p, hasReadError=%d)\n",
                   static_cast<void *>(root), in.hasReadError() ? 1 : 0);
      return 1;
    }
    if (in.findReference("saved") != saved.get() ||
        in.findReference("untouched") != saved.get() ||
        in.findReference("discarded") != NULL) {
      std::fprintf(stderr, "failed gzip readAll did not restore the DEF table\n");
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
  if (std::strcmp(argv[1], "readall") == 0) {
    status = check_readall();
  }
#ifdef COIN_TEST_HAVE_NODEKITS
  else if (std::strcmp(argv[1], "stl") == 0 && argc == 3) {
    SoNodeKit::init();
    status = check_stl(argv[2]) ? 0 : 1;
  }
#endif
  SoDB::finish();
  return status;
}
