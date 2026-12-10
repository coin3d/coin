#include <Inventor/SoDB.h>
#include <Inventor/actions/SoCallbackAction.h>
#include <Inventor/annex/ForeignFiles/SoSTLFileKit.h>
#include <Inventor/nodekits/SoNodeKit.h>
#include <Inventor/nodes/SoNode.h>

#include <cstdio>
#include <cstring>
#include <memory>

#define CHECK(condition) do {                                            \
  if (!(condition)) {                                                    \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);          \
    return false;                                                       \
  }                                                                     \
} while (false)

struct Unref {
  void operator()(SoBase * object) const { object->unref(); }
};

static bool
write_bytes(const char * path, const void * data, size_t size)
{
  FILE * fp = std::fopen(path, "wb");
  if (!fp) return false;
  const bool ok = (std::fwrite(data, 1, size, fp) == size) && (std::fclose(fp) == 0);
  return ok;
}

static void
count_triangle_cb(void * userdata, SoCallbackAction *,
                  const SoPrimitiveVertex *,
                  const SoPrimitiveVertex *,
                  const SoPrimitiveVertex *)
{
  ++(*static_cast<int *>(userdata));
}

static bool
read_stl(const char * path, int expected_triangles)
{
  std::unique_ptr<SoSTLFileKit, Unref> kit(new SoSTLFileKit);
  kit->ref();
  CHECK(kit->readFile(path));
  int triangles = 0;
  SoCallbackAction cba;
  cba.addTriangleCallback(SoNode::getClassTypeId(), count_triangle_cb, &triangles);
  cba.apply(kit.get());
  CHECK(triangles == expected_triangles);
  return true;
}

static bool
run_tests()
{
  const char non_empty_path[] = "coin_stl_ascii_nonempty.stl";
  const char non_empty_ascii[] =
    "solid tri\n"
    "  facet normal 0 0 1\n"
    "    outer loop\n"
    "      vertex 0 0 0\n"
    "      vertex 1 0 0\n"
    "      vertex 0 1 0\n"
    "    endloop\n"
    "  endfacet\n"
    "endsolid tri\n";

  const char empty_bare_path[] = "coin_stl_ascii_empty_bare.stl";
  const char empty_bare_ascii[] = "solid\nendsolid\n";

  const char empty_named_path[] = "coin_stl_ascii_empty_named.stl";
  const char empty_named_ascii[] = "solid empty_mesh\nendsolid\n";

  const char empty_bin_path[] = "coin_stl_binary_empty.stl";
  unsigned char empty_bin[84] = { 0 };
  std::memcpy(empty_bin, "empty_bin", 9);

  CHECK(write_bytes(non_empty_path, non_empty_ascii, sizeof(non_empty_ascii) - 1));
  CHECK(write_bytes(empty_bare_path, empty_bare_ascii, sizeof(empty_bare_ascii) - 1));
  CHECK(write_bytes(empty_named_path, empty_named_ascii, sizeof(empty_named_ascii) - 1));
  CHECK(write_bytes(empty_bin_path, empty_bin, sizeof(empty_bin)));

  // Sequential ASCII reads in the same process must reset flex's buffer before probing.
  CHECK(read_stl(non_empty_path, 1));
  CHECK(read_stl(empty_bare_path, 0));
  CHECK(read_stl(empty_named_path, 0));
  CHECK(read_stl(non_empty_path, 1));
  CHECK(read_stl(empty_bin_path, 0));

  CHECK(std::remove(non_empty_path) == 0);
  CHECK(std::remove(empty_bare_path) == 0);
  CHECK(std::remove(empty_named_path) == 0);
  CHECK(std::remove(empty_bin_path) == 0);
  return true;
}

int
main(void)
{
  SoDB::init();
  SoNodeKit::init();
  const bool ok = run_tests();
  SoDB::finish();
  return ok ? 0 : 1;
}
