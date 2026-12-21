// An SoAnnotation inside the scene of an SoSceneTexture2 must be drawn into
// the texture for every transparency type. The framebuffer path (NONE,
// SCREEN_DOOR, BLEND, ADD) renders that scene with the outer action, so the
// annotation's delayed path used to be queued on the outer action and was
// lost. The pbuffer path (delayed transparency types) was always correct.

#include <Inventor/C/glue/gl.h>
#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/SoOffscreenRenderer.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/elements/SoGLCacheContextElement.h>
#include <Inventor/nodes/SoCallback.h>
#include <Inventor/nodes/SoSeparator.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <tuple>

namespace {

constexpr int size = 64;

// The texture scene: a green square in the middle and a cyan annotation
// sphere near its top right corner, on a black background.
#define TEXTURE_SCENE(annotation_color)                                       \
  "SceneTexture2 {\n"                                                         \
  "  size 128 128  backgroundColor 0 0 0 1  model REPLACE\n"                  \
  "  scene Separator {\n"                                                     \
  "    OrthographicCamera { position 0 0 5  height 4 }\n"                     \
  "    LightModel { model BASE_COLOR }\n"                                     \
  "    BaseColor { rgb 0 1 0 }\n"                                             \
  "    Cube { width 2 height 2 depth 2 }\n"                                   \
  "    Annotation {\n"                                                        \
  "      BaseColor { rgb " annotation_color " }\n"                            \
  "      Translation { translation 1.2 1.2 0 }\n"                             \
  "      Sphere { radius 0.6 }\n"                                             \
  "    }\n"                                                                   \
  "  }\n"                                                                     \
  "}\n"

// The textured quad covers only the lower left of the view, so an
// annotation from the texture scene that wrongly reaches the main view
// (drawn with the texture scene's camera, at its top right) is visible.
#define TEXTURED_QUAD                                                         \
  "Coordinate3 { point [ -1.9 -1.9 0, -0.1 -1.9 0, -0.1 -0.1 0, -1.9 -0.1 0 ] }\n" \
  "TextureCoordinate2 { point [ 0 0, 1 0, 1 1, 0 1 ] }\n"                     \
  "IndexedFaceSet { coordIndex [ 0, 1, 2, 3, -1 ]\n"                          \
  "                 textureCoordIndex [ 0, 1, 2, 3, -1 ] }\n"

#define OUTER_START                                                           \
  "#Inventor V2.1 ascii\n"                                                    \
  "Separator {\n"                                                             \
  "  OrthographicCamera { position 0 0 5  height 4 }\n"                       \
  "  LightModel { model BASE_COLOR }\n"                                       \
  "  BaseColor { rgb 1 1 1 }\n"

// An outer annotation (orange, top left of the view). In most scenes it is
// queued before the texture is rendered; it must still be drawn after the
// texture pass.
#define OUTER_ANNOTATION                                                      \
  "  Annotation {\n"                                                          \
  "    BaseColor { rgb 1 0.5 0 }\n"                                           \
  "    Translation { translation -1.3 1.3 1 }\n"                              \
  "    Sphere { radius 0.3 }\n"                                               \
  "  }\n"

const char * const plainScene =
  OUTER_START OUTER_ANNOTATION TEXTURE_SCENE("0 1 1") TEXTURED_QUAD "}\n";

// The texture is rendered before the outer annotation is queued, so any
// path the texture pass leaves behind comes first in the delayed list.
const char * const textureFirstScene =
  OUTER_START "  Separator {\n" TEXTURE_SCENE("0 1 1") TEXTURED_QUAD "  }\n"
  OUTER_ANNOTATION "}\n";

// The same texture used as the texture of a quad inside another texture.
const char * const nestedScene =
  OUTER_START OUTER_ANNOTATION
  "  SceneTexture2 {\n"
  "    size 128 128  backgroundColor 0 0 0 1  model REPLACE\n"
  "    scene Separator {\n"
  "      OrthographicCamera { position 0 0 5  height 4 }\n"
  "      LightModel { model BASE_COLOR }\n"
  "      BaseColor { rgb 1 1 1 }\n"
  TEXTURE_SCENE("0 1 1")
  "      Coordinate3 { point [ -2 -2 0, 2 -2 0, 2 2 0, -2 2 0 ] }\n"
  "      TextureCoordinate2 { point [ 0 0, 1 0, 1 1, 0 1 ] }\n"
  "      IndexedFaceSet { coordIndex [ 0, 1, 2, 3, -1 ]\n"
  "                       textureCoordIndex [ 0, 1, 2, 3, -1 ] }\n"
  "    }\n"
  "  }\n"
  TEXTURED_QUAD "}\n";

// The texture node itself sits below an annotation, so its pass runs while
// the outer action renders its delayed paths.
const char * const insideAnnotationScene =
  OUTER_START "  Annotation {\n" TEXTURE_SCENE("0 1 1") TEXTURED_QUAD "  }\n}\n";

struct Expect { int x, y; int r, g, b; const char * what; };

// Pixel positions in the 64x64 view (x,y in [-2,2] maps to pixels 0..64).
// The texture maps to the quad at x,y in [-1.9,-0.1].
#define TEXTURE_PIXELS(what)                                                  \
  {13, 13, 0, 255, 0, "green square in the " what},                           \
  {25, 25, 0, 255, 255, "cyan annotation inside the " what}
#define NOTHING_LEAKED                                                        \
  {51, 51, 77, 77, 128, "background where a leaked texture annotation would be"}
#define OUTER_ANNOTATION_PIXEL {11, 53, 255, 128, 0, "orange outer annotation"}

const Expect plainExpect[] = {
  TEXTURE_PIXELS("texture"), NOTHING_LEAKED, OUTER_ANNOTATION_PIXEL,
};
// Nested: the inner texture fills the outer texture scene, so the same
// texture coordinates map to the same view pixels.
const Expect nestedExpect[] = {
  TEXTURE_PIXELS("inner texture"), NOTHING_LEAKED, OUTER_ANNOTATION_PIXEL,
};
const Expect insideAnnotationExpect[] = {
  TEXTURE_PIXELS("texture"), NOTHING_LEAKED,
};

const struct { const char * name; SoGLRenderAction::TransparencyType type; } types[] = {
  {"NONE", SoGLRenderAction::NONE},
  {"SCREEN_DOOR", SoGLRenderAction::SCREEN_DOOR},
  {"BLEND", SoGLRenderAction::BLEND},
  {"ADD", SoGLRenderAction::ADD},
  {"DELAYED_BLEND", SoGLRenderAction::DELAYED_BLEND},
  {"DELAYED_ADD", SoGLRenderAction::DELAYED_ADD},
  {"SORTED_OBJECT_BLEND", SoGLRenderAction::SORTED_OBJECT_BLEND},
  {"SORTED_OBJECT_ADD", SoGLRenderAction::SORTED_OBJECT_ADD},
};

SoSeparator * readScene(const char * text) {
  SoInput in;
  in.setBuffer(text, std::strlen(text));
  SoSeparator * root = SoDB::readAll(&in);
  if (!root) {
    std::fprintf(stderr, "scenetexture_delayed_path: could not parse scene\n");
    std::exit(1);
  }
  root->ref();
  return root;
}

// Not "near": windows.h defines that as a macro.
bool closeTo(int a, int b) { return a > b - 40 && a < b + 40; }

// Returns 0 on pass, 1 on failure, 77 if no GL context is available.
const char * onlyType = nullptr;

int check(const char * label, const char * text, const Expect * expect, int n) {
  SoSeparator * root = readScene(text);
  int result = 0;
  for (const auto & t : types) {
    if (onlyType && std::strcmp(onlyType, t.name)) continue;
    SoOffscreenRenderer renderer{SbViewportRegion(size, size)};
    renderer.setComponents(SoOffscreenRenderer::RGB);
    renderer.setBackgroundColor(SbColor(0.3f, 0.3f, 0.5f));
    renderer.getGLRenderAction()->setTransparencyType(t.type);
    if (!renderer.render(root)) {
      std::fprintf(stderr, "scenetexture_delayed_path: GL context unavailable\n");
      root->unref();
      return 77;
    }
    const unsigned char * px = renderer.getBuffer();
    for (int i = 0; i < n; ++i) {
      const unsigned char * p = px + (expect[i].y * size + expect[i].x) * 3;
      if (!closeTo(p[0], expect[i].r) || !closeTo(p[1], expect[i].g) ||
          !closeTo(p[2], expect[i].b)) {
        std::fprintf(stderr,
                     "scenetexture_delayed_path FAIL %s %s: %s at (%d,%d) is "
                     "%d %d %d, expected %d %d %d\n",
                     label, t.name, expect[i].what, expect[i].x, expect[i].y,
                     p[0], p[1], p[2], expect[i].r, expect[i].g, expect[i].b);
        result = 1;
      }
    }
  }
  root->unref();
  return result;
}

// SoSceneTexture2 needs framebuffer objects to render its scene for the
// non-delayed transparency types. OpenGL 1.1 drivers, such as the Windows
// software driver on GPU-less CI machines, have none.
bool haveFramebufferObjects = false;

void probeGL(void *, SoAction * action) {
  if (!action->isOfType(SoGLRenderAction::getClassTypeId())) return;
  const cc_glglue * glue =
    cc_glglue_instance(SoGLCacheContextElement::get(action->getState()));
  haveFramebufferObjects = cc_glglue_has_framebuffer_objects(glue) != FALSE;
}

// Returns false if no GL context is available.
bool probe() {
  SoSeparator * root = new SoSeparator;
  root->ref();
  SoCallback * cb = new SoCallback;
  cb->setCallback(probeGL);
  root->addChild(cb);
  SoOffscreenRenderer renderer{SbViewportRegion(size, size)};
  const bool ok = renderer.render(root) != FALSE;
  root->unref();
  return ok;
}

} // namespace

// Optional arguments: a case name (plain, texture-first, nested,
// inside-annotation) and a transparency type name, to run one combination.
int main(int argc, char ** argv) {
  const char * onlyCase = argc > 1 ? argv[1] : nullptr;
  onlyType = argc > 2 ? argv[2] : nullptr;
  SoDB::init();
  if (!probe()) {
    std::fprintf(stderr, "scenetexture_delayed_path: GL context unavailable\n");
    return 77;
  }
  if (!haveFramebufferObjects) {
    std::fprintf(stderr, "scenetexture_delayed_path: no framebuffer objects\n");
    return 77;
  }
  int result = 0;
  for (const auto & c : {
         std::make_tuple("plain", plainScene, plainExpect, 4),
         std::make_tuple("texture-first", textureFirstScene, plainExpect, 4),
         std::make_tuple("nested", nestedScene, nestedExpect, 4),
         std::make_tuple("inside-annotation", insideAnnotationScene,
                         insideAnnotationExpect, 3)}) {
    if (onlyCase && std::strcmp(onlyCase, std::get<0>(c))) continue;
    const int r = check(std::get<0>(c), std::get<1>(c), std::get<2>(c), std::get<3>(c));
    if (r == 77) return 77;
    if (r) result = 1;
  }
  if (!result) std::printf("scenetexture_delayed_path: all cases pass\n");
  return result;
}
