#include <Inventor/SbViewportRegion.h>
#include <Inventor/SoDB.h>
#include <Inventor/SoOffscreenRenderer.h>
#include <Inventor/nodes/SoSeparator.h>

#include <cstdio>

int
main()
{
  SoDB::init();
  SoSeparator * root = new SoSeparator;
  root->ref();
  bool rendered;
  bool renderedAgain;
  {
    SoOffscreenRenderer renderer(SbViewportRegion(32, 32));
    rendered = renderer.render(root);
    renderedAgain = renderer.render(root);
  }
  root->unref();
  SoDB::finish();

  if (rendered || renderedAgain) {
    std::fprintf(stderr, "GLX offscreen rendering succeeded without an X display\n");
    return 1;
  }
  return 0;
}
