#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOutput.h>
#include <Inventor/SbName.h>
#include <Inventor/nodes/SoInfo.h>
#include <windows.h>
#include <winioctl.h>
#include <process.h>
#include <cstdio>
#include <cstring>
#include <string>

static const char scene[] = "#Inventor V2.1 ascii\nInfo { string \"large-file\" }\n";
// A single bzip2 member containing the same scene; the test needs no libbz2 headers.
static const unsigned char bzip2Scene[] = {
  0x42,0x5a,0x68,0x39,0x31,0x41,0x59,0x26,0x53,0x59,0x76,0xe5,0x6f,0xb6,
  0x00,0x00,0x05,0x5f,0x80,0x00,0x10,0x58,0x03,0x30,0x00,0x00,0x20,0x01,
  0x00,0x2b,0xa5,0x9d,0x0a,0x20,0x00,0x48,0xa9,0xed,0x53,0x20,0xf5,0x0f,
  0x53,0xd3,0x53,0xd3,0x4d,0x42,0x80,0x01,0xa0,0x64,0xc8,0x95,0x57,0x39,
  0xc7,0x2c,0x66,0x11,0x16,0xa9,0xb3,0x94,0x04,0x96,0xcd,0x2e,0xd1,0x9d,
  0x6f,0x58,0x26,0x16,0x97,0x90,0x4b,0xd2,0x90,0xa7,0xc5,0xdc,0x91,0x4e,
  0x14,0x24,0x1d,0xb9,0x5b,0xed,0x80
};

static int winError(const char * operation, DWORD error)
{
  std::fprintf(stderr, "%s failed (Windows error %lu)\n", operation, error);
  return 1;
}

static int prepare(HANDLE file, const bool bzip2, const LONGLONG size)
{
  DWORD count = 0;
  if (!DeviceIoControl(file, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &count, NULL)) {
    const DWORD error = GetLastError();
    if (error == ERROR_INVALID_FUNCTION || error == ERROR_NOT_SUPPORTED) {
      std::fprintf(stderr, "Sparse files unavailable in the test directory\n");
      return 77;
    }
    return winError("FSCTL_SET_SPARSE", error);
  }
  const void * bytes = bzip2 ? static_cast<const void *>(bzip2Scene) : scene;
  const DWORD length = bzip2 ? sizeof(bzip2Scene) : sizeof(scene) - 1;
  if (!WriteFile(file, bytes, length, &count, NULL)) return winError("WriteFile", GetLastError());
  if (count != length) return 1;

  LARGE_INTEGER end;
  end.QuadPart = size ? size : length;
  if (!SetFilePointerEx(file, end, NULL, FILE_BEGIN) || !SetEndOfFile(file)) {
    return winError("set logical file length", GetLastError());
  }
  LARGE_INTEGER actual;
  if (!GetFileSizeEx(file, &actual)) return winError("GetFileSizeEx", GetLastError());
  if (actual.QuadPart != end.QuadPart) {
    std::fprintf(stderr, "Expected %lld bytes, got %lld\n", end.QuadPart, actual.QuadPart);
    return 1;
  }
  return 0;
}

static int readMarker(const char * path, bool bzip2)
{
  if (bzip2) {
    unsigned int count = 0;
    const SbName * methods = SoOutput::getAvailableCompressionMethods(count);
    unsigned int i = 0;
    while (i < count && methods[i] != "BZIP2") ++i;
    if (i == count) {
      std::fprintf(stderr, "Coin reports no bzip2 runtime\n");
      return 77;
    }
  }
  SoInput input;
  if (!input.openFile(path, TRUE)) {
    std::fprintf(stderr, "SoInput::openFile failed for %s\n", path);
    return 1;
  }
  SoNode * node = NULL;
  const bool parsed = SoDB::read(&input, node);
  if (node) node->ref();
  const bool match = parsed && node && node->isOfType(SoInfo::getClassTypeId()) &&
    static_cast<SoInfo *>(node)->string.getValue() == "large-file";
  if (node) node->unref();
  if (!match) std::fprintf(stderr, "Coin did not read the expected Info node\n");
  return match ? 0 : 1;
}

// Keep fixture ownership in the parent. Each reader starts with a fresh DLL
// and releases its Windows handles on exit, including on a baseline failure.
static int runFixture(const char * executable, const char * format)
{
  char path[MAX_PATH];
  if (!GetTempFileNameA(".", "siv", 0, path)) return winError("GetTempFileName", GetLastError());
  const std::string quotedPath = std::string("\"") + path + "\"";
  const LONGLONG boundary = 1LL << 31;
  const LONGLONG sizes[] = {0, boundary - 1, boundary, boundary + 1};
  int result = 0;
  for (const LONGLONG size : sizes) {
    HANDLE file = CreateFileA(path, GENERIC_WRITE | GENERIC_READ, 0, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
      result = winError("open fixture", GetLastError());
      break;
    }
    result = prepare(file, std::strcmp(format, "bzip2") == 0, size);
    if (!CloseHandle(file)) result = winError("close fixture", GetLastError());
    if (result) break;
    const intptr_t status = _spawnl(_P_WAIT, executable, "SoInputLargeFileTest",
                                    "--read", quotedPath.c_str(), format, static_cast<const char *>(NULL));
    if (status == -1) std::perror("_spawnl");
    if (status) {
      std::fprintf(stderr, "%s reader returned %lld at %lld requested bytes (0 = small control)\n",
                   format, static_cast<long long>(status), size);
      result = (status == 77 && size == 0) ? 77 : 1;
      break;
    }
  }
  if (!DeleteFileA(path)) return winError("remove fixture", GetLastError());
  return result;
}

int main(int argc, char ** argv)
{
  if (argc == 4 && std::strcmp(argv[1], "--read") == 0) {
    SoDB::init();
    const int result = readMarker(argv[2], std::strcmp(argv[3], "bzip2") == 0);
    SoDB::finish();
    return result;
  }
  if (argc != 2 || (std::strcmp(argv[1], "plain") && std::strcmp(argv[1], "bzip2"))) return 1;
  return runFixture(argv[0], argv[1]);
}
