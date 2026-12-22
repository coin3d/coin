// A textured shape must render when OpenGL has no multitexturing.
//
// SoGLMultiTextureImageElement::updateGL() selects texture unit 0 with
// cc_glglue_glActiveTexture() for every texture. On an OpenGL 1.1 driver
// without GL_ARB_multitexture the glActiveTexture pointer is NULL, so a
// plain SoTexture2 crashed. On Windows, CTest sets
// COIN_WGLGLUE_NO_PBUFFERS=1, which makes the offscreen renderer use the
// OpenGL 1.1 software driver (GDI Generic). Other drivers have
// multitexturing; there the test checks the same pixels.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include <Inventor/C/glue/gl.h>
#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOffscreenRenderer.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/elements/SoGLCacheContextElement.h>
#include <Inventor/nodes/SoCallback.h>
#include <Inventor/nodes/SoSeparator.h>
#include <cstdio>
#include <cstring>

namespace {

const int size = 32;

// Two-by-two texture over the whole view: red, green (bottom row),
// blue, white (top row). Explicit texture coordinates (s along x, t along
// y) send glMultiTexCoord2fv for unit 0 per vertex.
const char * scene =
  "#Inventor V2.1 ascii\n"
  "Separator {\n"
  "  OrthographicCamera { height 2 }\n"
  "  LightModel { model BASE_COLOR }\n"
  "  Texture2 { image 2 2 3 0xff0000 0x00ff00 0x0000ff 0xffffff\n"
  "             model REPLACE }\n"
  "  Coordinate3 { point [ -1 -1 0, 1 -1 0, 1 1 0, -1 1 0 ] }\n"
  "  TextureCoordinate2 { point [ 0 0, 1 0, 1 1, 0 1 ] }\n"
  "  FaceSet { numVertices 4 }\n"
  "}\n";

// Texel centres are at the quarter points of the view.
const struct { int x, y, r, g, b; const char * what; } expect[] = {
  { 8,  8, 255,   0,   0, "red texel"},
  {24,  8,   0, 255,   0, "green texel"},
  { 8, 24,   0,   0, 255, "blue texel"},
  {24, 24, 255, 255, 255, "white texel"},
};

void reportGL(void *, SoAction * action) {
  if (!action->isOfType(SoGLRenderAction::getClassTypeId())) return;
  const cc_glglue * glue =
    cc_glglue_instance(SoGLCacheContextElement::get(action->getState()));
  unsigned int major = 0, minor = 0, release = 0;
  cc_glglue_glversion(glue, &major, &minor, &release);
  std::printf("texture_without_multitexture: OpenGL %u.%u, multitexture %s\n",
              major, minor, cc_glglue_has_multitexture(glue) ? "yes" : "no");
}

// Not "near": windows.h defines that as a macro.
bool closeTo(int a, int b) { return a > b - 40 && a < b + 40; }

} // namespace

// Returns 0 on pass, 1 on failure, 77 if no GL context is available.
int main() {
  SoDB::init();
  SoSeparator * root = new SoSeparator;
  root->ref();
  SoCallback * info = new SoCallback;
  info->setCallback(reportGL);
  root->addChild(info);
  SoInput in;
  in.setBuffer(scene, std::strlen(scene));
  SoSeparator * shape = SoDB::readAll(&in);
  if (!shape) {
    std::fprintf(stderr, "texture_without_multitexture: could not parse scene\n");
    return 1;
  }
  root->addChild(shape);

  SoOffscreenRenderer renderer{SbViewportRegion(size, size)};
  renderer.setComponents(SoOffscreenRenderer::RGB);
  if (!renderer.render(root)) {
    std::fprintf(stderr, "texture_without_multitexture: GL context unavailable\n");
    root->unref();
    return 77;
  }
  const unsigned char * px = renderer.getBuffer();
  int result = 0;
  for (const auto & e : expect) {
    const unsigned char * p = px + (e.y * size + e.x) * 3;
    if (!closeTo(p[0], e.r) || !closeTo(p[1], e.g) || !closeTo(p[2], e.b)) {
      std::fprintf(stderr,
                   "texture_without_multitexture FAIL: %s at (%d,%d) is "
                   "%d %d %d, expected %d %d %d\n",
                   e.what, e.x, e.y, p[0], p[1], p[2], e.r, e.g, e.b);
      result = 1;
    }
  }
  root->unref();
  if (!result) std::printf("texture_without_multitexture: pass\n");
  return result;
}
