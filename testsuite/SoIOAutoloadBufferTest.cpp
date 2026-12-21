#include <Inventor/SoDB.h>
#include <Inventor/SoOutput.h>
#include <Inventor/annex/ForeignFiles/SoSTLFileKit.h>
#include <Inventor/nodekits/SoNodeKit.h>

#include <cstdio>
#include <cstring>
#include <limits>

#define CHECK(condition) do {                                            \
  if (!(condition)) {                                                    \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);          \
    return false;                                                       \
  }                                                                     \
} while (false)

class TestFileKit : public SoSTLFileKit {
public:
  using SoForeignFileKit::registerFileExtension;
  SbBool canReadFile(const char * filename) const override {
    return std::strcmp(filename, "fixture.CoInTeStIo") == 0;
  }
};

static void *
new_test_file_kit()
{
  return static_cast<SoForeignFileKit *>(new TestFileKit);
}

static bool
check_autoload()
{
  CHECK(SoType::fromName(SbName("SoCoinAutoloadTestUnregisteredType")).isBad());

  const SbName type_name("SoCOINTESTIOFileKit");
  const SoType type = SoType::createType(SoSTLFileKit::getClassTypeId(),
                                         type_name, new_test_file_kit);
  CHECK(SoType::fromName(type_name) == type);
  CHECK(!SoForeignFileKit::isFileSupported("fixture.CoInTeStIo"));
  CHECK(!SoForeignFileKit::isFileSupported("fixture.CoInTeStIo", TRUE));

  // Also cover the SoFBXFileKit fallback candidate when the type exists
  // without registering the queried extension.
  const SbName fbx_name("SoFBXFileKit");
  if (SoType::fromName(fbx_name).isBad()) {
    const SoType fbx_type = SoType::createType(SoSTLFileKit::getClassTypeId(),
                                               fbx_name, new_test_file_kit);
    CHECK(SoType::fromName(fbx_name) == fbx_type);
  }
  CHECK(!SoForeignFileKit::isFileSupported("fixture.unknownext"));
  CHECK(!SoForeignFileKit::isFileSupported("fixture.unknownext", TRUE));
  CHECK(!SoForeignFileKit::isFileSupported("fixture.fbx"));

  CHECK(TestFileKit::registerFileExtension(type, SbName("cointestio"), NULL));
  CHECK(SoForeignFileKit::isFileSupported("fixture.CoInTeStIo"));
  CHECK(!SoForeignFileKit::isFileSupported("different.cointestio"));
  return true;
}

class TestOutput : public SoOutput {
public:
  using SoOutput::makeRoomInBuf;
};

static char backing[256];
static unsigned calls = 0;
static bool allow_growth = false;

static void *
grow_buffer(void * old, size_t size)
{
  ++calls;
  if (!allow_growth || size > sizeof(backing)) return NULL;
  if (old != backing) std::memcpy(backing, old, 64);
  return backing;
}

static bool
check_buffer()
{
  char original[64] = "prefix";
  TestOutput out;
  out.setBuffer(original, sizeof(original), grow_buffer, 6);
  CHECK(!out.makeRoomInBuf((std::numeric_limits<size_t>::max)()));
  CHECK(calls == 0);
  CHECK(!out.makeRoomInBuf(100) && calls == 1);

  void * buffer = NULL;
  size_t used = 0;
  CHECK(out.getBuffer(buffer, used));
  CHECK(buffer == original && used == 6 && out.getBufferSize() == sizeof(original));
  CHECK(std::strcmp(original, "prefix") == 0);

  allow_growth = true;
  CHECK(out.makeRoomInBuf(100) && calls == 2);
  CHECK(out.getBuffer(buffer, used));
  CHECK(buffer == backing && used == 6 && out.getBufferSize() >= 106);
  CHECK(std::strcmp(backing, "prefix") == 0);

  allow_growth = false;
  char too_long[256];
  std::memset(too_long, 'x', sizeof(too_long) - 1);
  too_long[sizeof(too_long) - 1] = '\0';
  out.write(too_long);
  CHECK(calls == 3);
  CHECK(out.getBuffer(buffer, used) && buffer == backing);
  const size_t preserved_size = out.getBufferSize();
  CHECK(preserved_size >= 106 && preserved_size < sizeof(too_long));
  CHECK(std::memcmp(backing, "prefix", 6) == 0);

  // After a failed write disables further SoOutput writes, the preserved
  // buffer capacity must still satisfy small makeRoomInBuf() checks without
  // triggering another reallocation.
  CHECK(out.makeRoomInBuf(1));
  CHECK(calls == 3);
  CHECK(out.getBuffer(buffer, used) && buffer == backing);
  CHECK(out.getBufferSize() == preserved_size);
  return true;
}

int
main(int argc, char ** argv)
{
  if (argc != 2) return 1;
  SoDB::init();
  bool ok = false;
  if (std::strcmp(argv[1], "autoload") == 0) {
    SoNodeKit::init();
    ok = check_autoload();
  }
  else if (std::strcmp(argv[1], "buffer") == 0) ok = check_buffer();
  SoDB::finish();
  return ok ? 0 : 1;
}
