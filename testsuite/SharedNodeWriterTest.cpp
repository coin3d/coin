#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOutput.h>
#include <Inventor/actions/SoWriteAction.h>
#include <Inventor/nodes/SoShaderProgram.h>
#include <Inventor/nodes/SoVertexShader.h>
#include <cstdio>
#include <cstdlib>

static bool check(bool ok, const char * reason)
{
  if (!ok) std::fprintf(stderr, "%s\n", reason);
  return ok;
}

static void * resizeOutputBuffer(void * buf, size_t size)
{
  return std::realloc(buf, size);
}

static bool
exerciseCollidingNodeNames(const SbBool binary)
{
  SoShaderProgram * graph = new SoShaderProgram;
  graph->ref();
  SoVertexShader * first = new SoVertexShader;
  first->setName("layer");
  SoVertexShader * second = new SoVertexShader;
  second->setName("layer,");
  const SoNode * elements[] = { first, second, first, second, first };
  graph->shaderObject.setValues(0, 5, elements);

  void * buffer = std::malloc(1024);
  size_t bytes = 0;
  bool valid = check(buffer != NULL, "could not allocate output buffer");
  if (valid) {
    SoOutput output;
    output.setBuffer(buffer, 1024, resizeOutputBuffer);
    output.setBinary(binary);
    SoWriteAction writer(&output);
    writer.apply(graph);
    valid = check(output.getBuffer(buffer, bytes) && bytes > 0, "empty shader graph");
  }
  graph->unref();
  SoNode * result = NULL;
  if (valid) {
    SoInput input;
    input.setBuffer(buffer, bytes);
    valid = check(SoDB::read(&input, result) && result &&
                  result->isOfType(SoShaderProgram::getClassTypeId()), "shader graph read failed");
  }
  if (result) result->ref();
  if (valid) {
    const SoMFNode & members = static_cast<SoShaderProgram *>(result)->shaderObject;
    valid = check(members.getNum() == 5 && members[0] != members[1] &&
                  members[0] == members[2] && members[1] == members[3] &&
                  members[0] == members[4], "writer changed USE identity for colliding names");
  }
  if (result) result->unref();
  std::free(buffer);
  return valid;
}


int main()
{
  SoDB::init();
  const bool binary = exerciseCollidingNodeNames(TRUE);
  const bool ascii = exerciseCollidingNodeNames(FALSE);
  std::printf("binary identity %d, ASCII identity %d\n", binary, ascii);
  SoDB::finish();
  return binary && ascii ? 0 : 1;
}
