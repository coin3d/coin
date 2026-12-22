// What one render cache leaves switched on or off in OpenGL must not leak
// into the next object. AMD's Windows driver drops a glEnable()/glDisable()
// that follows a display list which ended by setting the same switch the other
// way, so every second cached object was drawn without its lighting.
//
// Each scene is drawn with and without render caching; the images must match.

#include <Inventor/SoDB.h>
#include <Inventor/SoOffscreenRenderer.h>
#include <Inventor/nodes/SoBaseColor.h>
#include <Inventor/nodes/SoCone.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoDirectionalLight.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoMarkerSet.h>
#include <Inventor/nodes/SoOrthographicCamera.h>
#include <Inventor/nodes/SoPointSet.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoTranslation.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

static const int W = 128, OBJECTS = 6, FRAMES = 5;
enum Kind { LINES, POINTS, MARKERS, KINDS };
static const char * const KINDNAME[] = {
  "cone, then lines", "cone, then points", "cone, then markers"
};

static SoSeparator *
build(int kind, bool caching)
{
  SoSeparator * root = new SoSeparator;
  root->ref();
  root->renderCaching = SoSeparator::OFF;
  SoOrthographicCamera * camera = new SoOrthographicCamera;
  camera->height = 12.0f;
  camera->position.setValue(0.0f, 0.0f, 10.0f);
  camera->nearDistance = 1.0f;
  camera->farDistance = 20.0f;
  root->addChild(camera);
  root->addChild(new SoDirectionalLight);

  for (int i = 0; i < OBJECTS; i++) {
    SoSeparator * object = new SoSeparator;
    object->renderCaching = caching ? SoSeparator::ON : SoSeparator::OFF;
    SoTranslation * t = new SoTranslation;
    t->translation.setValue((i % 3) * 4.0f - 4.0f, (i / 3) * 5.0f - 2.5f, 0.0f);
    object->addChild(t);
    SoBaseColor * color = new SoBaseColor;
    color->rgb.setValue(0.3f + 0.1f * i, 0.6f, 0.9f - 0.1f * i);
    object->addChild(color);

    object->addChild(new SoCone);
    SoCoordinate3 * c = new SoCoordinate3;
    c->point.set1Value(0, 1.2f, 1.0f, 1.0f);
    c->point.set1Value(1, 1.2f, -1.0f, 1.0f);
    object->addChild(c);
    if (kind == LINES) object->addChild(new SoLineSet);
    else if (kind == POINTS) object->addChild(new SoPointSet);
    else object->addChild(new SoMarkerSet);
    root->addChild(object);
  }
  return root;
}

int
main(void)
{
  SoDB::init();
  int failures = 0;
  for (int kind = 0; kind < KINDS; kind++) {
    SoSeparator * cached = build(kind, true);
    SoSeparator * plain = build(kind, false);
    {
      SoOffscreenRenderer rc(SbViewportRegion(W, W)), rp(SbViewportRegion(W, W));
      // Frame 0 is traversed, frame 1 builds the caches, the rest replay them.
      for (int frame = 0; frame < FRAMES; frame++) {
        if (!rc.render(cached) || !rp.render(plain)) {
          std::printf("rendering is not available\n");
          std::exit(77);
        }
        const unsigned char * a = rc.getBuffer();
        const unsigned char * b = rp.getBuffer();
        long different = 0, drawn = 0;
        for (int i = 0; i < W * W; i++) {
          if (std::memcmp(a + 3 * i, b + 3 * i, 3)) different++;
          if (b[3 * i] || b[3 * i + 1] || b[3 * i + 2]) drawn++;
        }
        // A few edge pixels may round differently; one lost state changes a
        // whole object, hundreds of pixels.
        if (different > 8 || drawn == 0) {
          failures++;
          std::printf("FAIL %s, frame %d: %ld of %ld drawn pixels differ with render caching\n",
                      KINDNAME[kind], frame, different, drawn);
        }
      }
    }
    cached->unref();
    plain->unref();
  }
  std::printf("%d failures\n", failures);
  return failures ? 1 : 0;
}
