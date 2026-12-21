#include <Inventor/SoDB.h>
#include <Inventor/SoPickedPoint.h>
#include <Inventor/actions/SoRayPickAction.h>
#include <Inventor/actions/SoGetBoundingBoxAction.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoMatrixTransform.h>
#include <Inventor/nodes/SoOrthographicCamera.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/SoPath.h>
#include <cstdio>
#include <cmath>
#include <initializer_list>

int main()
{
  SoDB::init();
  int errors = 0;
  // A single orthographic pixel spans one world unit. Pick near an
  // oblique segment, then repeat with the transform baked into its endpoints.
  SbMatrix m = SbMatrix::identity();
  m[0][0] = -2; m[0][2] = .5f; m[1][1] = .5f; m[2][1] = .25f;
  SbVec3f start(-3,-4,-2), end(7,4,6), a, b;
  m.multVecMatrix(start, a);
  m.multVecMatrix(end, b);
  const SbVec3f dir = b-a;
  const float len = std::sqrt(dir[0]*dir[0] + dir[1]*dir[1]);
  for (float dist : {0.0f, 0.8f, 1.2f, -1.6f}) {
    const float r = 1;
    const SbVec3f expected = a + dir*.7f;
    const float x = expected[0]-dist*dir[1]/len;
    const float y = expected[1]+dist*dir[0]/len;
    for(bool baked:{false,true})  {
      auto *root=new SoSeparator; root->ref(); root->boundingBoxCaching=SoSeparator::OFF; root->pickCulling=SoSeparator::OFF;
      auto *cam=new SoOrthographicCamera; cam->height=100; cam->position.setValue(x,y,40);
      cam->nearDistance=1; cam->farDistance=100; root->addChild(cam);
      if(!baked) { auto *tr=new SoMatrixTransform; tr->matrix=m; root->addChild(tr); }
      auto *group=new SoSeparator; root->addChild(group);
      group->boundingBoxCaching=SoSeparator::OFF;
      group->pickCulling=SoSeparator::OFF;
      auto *coords=new SoCoordinate3;
      coords->point.set1Value(0,baked?a:SbVec3f(-3,-4,-2));
      coords->point.set1Value(1,baked?b:SbVec3f(7,4,6)); group->addChild(coords);
      auto *line=new SoLineSet; line->numVertices=2; group->addChild(line);
      {
        SbViewportRegion vp(100,100);
        SoRayPickAction pick(vp); pick.setPoint(SbVec2s(50,50)); pick.setRadius(r); pick.apply(root);
        auto *p=pick.getPickedPoint();
        const bool hit = std::fabs(dist) <= r;
        if ((p != nullptr) != hit ||
            (p && (p->getPath()->getTail() != line || (p->getPoint()-expected).length() > 1e-4f))) ++errors;
        std::printf("baked=%d distance=%.2f expected=%d hit=%d\n", baked, dist, hit, p != nullptr);
      }
      root->unref();
    }
  }
  SoDB::finish();
  return errors ? 1 : 0;
}
