#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOutput.h>
#include <Inventor/annex/ForeignFiles/SoForeignFileKit.h>
#include <Inventor/annex/ForeignFiles/SoSTLFileKit.h>
#include <Inventor/lists/SbStringList.h>
#include <Inventor/nodes/SoCube.h>
#include <Inventor/nodekits/SoNodeKit.h>

#include <cstdio>
#include <cstring>
#include <memory>

#ifdef __linux__
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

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
partial_set()
{
  std::unique_ptr<SoCube, Unref> cube(new SoCube);
  cube->ref();
  std::unique_ptr<SoCube, Unref> source(new SoCube);
  source->ref();

  CHECK(cube->set("width 1 height 2 depth 3"));
  CHECK(!cube->set("width 7 height 8 depth invalid"));
  CHECK(cube->width.getValue() == 7 && cube->height.getValue() == 8);

  SoInput input;
  input.setBuffer("", 0);
  input.addReference("source", source.get(), FALSE);
  CHECK(!cube->set("width 1 = USE source.width height invalid", &input));
  SoField * master = NULL;
  CHECK(cube->width.getConnectedField(master) && master == &source->width);
  source->width = 9;
  CHECK(cube->width.getValue() == 9);
  return true;
}

static bool
input_cleanup()
{
  const char path[] = "coin_io_cleanup_test.iv";
  FILE * fixture = std::fopen(path, "wb");
  CHECK(fixture);
  CHECK(std::fputs("#Inventor V2.1 ascii\nCube {}\n", fixture) >= 0);
  CHECK(std::fclose(fixture) == 0);

  std::unique_ptr<SoInput> original(new SoInput);
  std::unique_ptr<SoInput> spanning_restart(new SoInput);
  CHECK(original->openFile(path) && spanning_restart->openFile(path));
#ifdef __linux__
  const int fd = fileno(original->getCurFile());
#endif
  SoDB::cleanup();
  original.reset();
#ifdef __linux__
  CHECK(fcntl(fd, F_GETFD) == -1 && errno == EBADF);
#endif

  SoDB::init();
  {
    SoInput current;
    SoInput::addDirectoryFirst("coin_cleanup_test_directory");
    const int count = SoInput::getDirectories().getLength();
    spanning_restart.reset();
    CHECK(SoInput::getDirectories().getLength() == count);
    CHECK(*SoInput::getDirectories()[0] == SbString("coin_cleanup_test_directory"));
    CHECK(current.openFile(path) && current.isValidFile());
  }
  CHECK(std::remove(path) == 0);
  return true;
}

static bool
output_status()
{
  SoOutput output;
  char small[1];
  output.setBuffer(small, sizeof(small), NULL);
  output.write("payload");
  CHECK(output.hasWriteError() && !output.finish() && !output.finish());

  char buffer[256];
  output.setBuffer(buffer, sizeof(buffer), NULL);
  output.write("payload");
  CHECK(output.finish() && !output.hasWriteError() && output.finish());
  void * result = NULL;
  size_t length = 0;
  CHECK(output.getBuffer(result, length) && result == buffer && length > 7);
  CHECK(std::strstr(buffer, "payload"));
  output.reset();
  output.resetBuffer();
  output.write("again");
  CHECK(output.finish() && std::strstr(buffer, "again"));

  const char scene[] = "Cube {}\n";
  const char * methods[] = { "NONE", "GZIP", "BZIP2" };
  for (const char * method : methods) {
    if (!output.setCompression(method, 0.5f)) continue;
    const char path[] = "coin_io_finish_test.iv";
    CHECK(output.openFile(path));
    output.write(scene);
    CHECK(output.finish() && !output.hasWriteError());
    {
      SoInput input;
      CHECK(input.openFile(path) && input.isValidFile());
      SoNode * cube = NULL;
      CHECK(SoDB::read(&input, cube) && cube);
      cube->ref();
      cube->unref();
    }
    CHECK(std::remove(path) == 0);
#ifdef __linux__
    CHECK(output.openFile("/dev/full"));
    output.write(scene);
    CHECK(!output.finish() && output.hasWriteError() && !output.finish());

    FILE * borrowed = std::fopen("/dev/full", "wb");
    CHECK(borrowed);
    const int fd = fileno(borrowed);
    output.setFilePointer(borrowed);
    output.write(scene);
    CHECK(!output.finish() && fcntl(fd, F_GETFD) != -1);
    std::fclose(borrowed);
#endif
  }

#ifdef __linux__
  CHECK(output.setCompression("NONE", 0.0f));
  CHECK(output.openFile("/dev/full"));
  output.write(scene);
  output.closeFile();
  CHECK(output.hasWriteError());

  FILE * borrowed = std::fopen("/dev/full", "wb");
  CHECK(borrowed);
  CHECK(std::setvbuf(borrowed, NULL, _IONBF, 0) == 0);
  const int fd = fileno(borrowed);
  output.setFilePointer(borrowed);
  output.write(scene);
  CHECK(output.hasWriteError() && !output.finish());
  CHECK(fcntl(fd, F_GETFD) != -1);
  std::fclose(borrowed);
#endif
  return true;
}

static bool
stl_status()
{
  std::unique_ptr<SoCube, Unref> scene(new SoCube);
  scene->ref();
  std::unique_ptr<SoSTLFileKit, Unref> kit(new SoSTLFileKit);
  kit->ref();
  CHECK(kit->readScene(scene.get()));
  SoForeignFileKit & writer = *kit;
  for (const SbBool binary : { FALSE, TRUE }) {
    kit->binary = binary;
    const char path[] = "coin_io_finish_test.stl";
    CHECK(writer.writeFile(path));
    std::unique_ptr<SoSTLFileKit, Unref> reader(new SoSTLFileKit);
    reader->ref();
    CHECK(reader->readFile(path));
    CHECK(std::remove(path) == 0);
    CHECK(!writer.writeFile("coin_missing_output_directory/scene.stl"));
#ifdef __linux__
    CHECK(!writer.writeFile("/dev/full"));
#endif
  }

  // Empty scene (0 facets) with an exact 80-byte info string must write a valid header/footer.
  std::unique_ptr<SoSTLFileKit, Unref> empty_kit(new SoSTLFileKit);
  empty_kit->ref();
  const char info80[] =
    "01234567890123456789012345678901234567890123456789012345678901234567890123456789";
  empty_kit->info = info80;
  for (const SbBool binary : { FALSE, TRUE }) {
    empty_kit->binary = binary;
    const char path[] = "coin_io_empty_test.stl";
    CHECK(empty_kit->writeFile(path));
    FILE * check = std::fopen(path, binary ? "rb" : "r");
    CHECK(check);
    char buf[128] = { 0 };
    const size_t n = std::fread(buf, 1, sizeof(buf), check);
    CHECK(std::fclose(check) == 0);
    if (binary) {
      CHECK(n == 84);
      CHECK(std::memcmp(buf, info80, 80) == 0);
      CHECK(buf[80] == 0 && buf[81] == 0 && buf[82] == 0 && buf[83] == 0);
    } else {
      const char expected[] =
        "solid 01234567890123456789012345678901234567890123456789012345678901234567890123456789\nendsolid\n";
      CHECK(n == sizeof(expected) - 1 && std::memcmp(buf, expected, n) == 0);
    }
    CHECK(std::remove(path) == 0);
  }
  return true;
}

int
main(int argc, char ** argv)
{
  if (argc != 2) return 1;
  SoDB::init();
  bool ok = false;
  if (std::strcmp(argv[1], "set") == 0) ok = partial_set();
  else if (std::strcmp(argv[1], "cleanup") == 0) ok = input_cleanup();
  else if (std::strcmp(argv[1], "output") == 0) ok = output_status();
  else if (std::strcmp(argv[1], "stl") == 0) {
    SoNodeKit::init();
    ok = stl_status();
  }
  if (SoDB::isInitialized()) SoDB::finish();
  return ok ? 0 : 1;
}
