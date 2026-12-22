/**************************************************************************\
 * Copyright (c) Kongsberg Oil & Gas Technologies AS
 * All rights reserved.
 * 
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 * 
 * Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 * 
 * Redistributions in binary form must reproduce the above copyright
 * notice, this list of conditions and the following disclaimer in the
 * documentation and/or other materials provided with the distribution.
 * 
 * Neither the name of the copyright holder nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
\**************************************************************************/

/*!
  \class SbLineProjector SbLineProjector.h Inventor/projectors/SbLineProjector.h
  \brief The SbLineProjector class projects 2D points to 3D points along a line.

  \ingroup coin_projectors

  The 3D projection of the 2D coordinates is for this projector class
  constrained to lie along a predefined line.

  Among other places, this is useful within the translation draggers,
  like for instance SoTranslate1Dragger, where we want to move
  "pieces" along one or more axes.
*/

#include <Inventor/projectors/SbLineProjector.h>
#include <Inventor/SbPlane.h>
#include <Inventor/SbVec2f.h>
#include <Inventor/SbVec2d.h>
#include <Inventor/SbDPLine.h>
#include <Inventor/SbDPMatrix.h>
#include <Inventor/SbDPViewVolume.h>
#include <cassert>
#include <cfloat>
#include <cmath>

// Where a world line meets the view plane 'dist' in front of the eye,
// in double. Like SbPlane::intersect(), it gives FALSE for a line
// within FLT_EPSILON of parallel to the plane.
static SbBool
sblineprojector_view_plane_hit(const SbDPViewVolume & vv, const double dist,
                               const SbDPLine & line, SbVec3d & hit)
{
  const SbVec3d & viewdir = vv.getProjectionDirection();
  const double denom = line.getDirection().dot(viewdir);
  if (fabs(denom) < FLT_EPSILON) return FALSE;
  const SbVec3d onplane = vv.getProjectionPoint() + viewdir * dist;
  const double t = (onplane - line.getPosition()).dot(viewdir) / denom;
  hit = line.getPosition() + line.getDirection() * t;
  return TRUE;
}

// SbProjector::verifyProjection() in double: for a perspective view,
// is the working-space point on the visible side of the eye plane?
static SbBool
sblineprojector_verify(const SbDPViewVolume & vv, const SbDPMatrix & toworld,
                       const SbVec3f & projpt)
{
  if (vv.getProjectionType() != SbDPViewVolume::PERSPECTIVE) return TRUE;
  SbVec3d wrld;
  toworld.multVecMatrix(SbVec3d(projpt), wrld);
  // signed distance to getPlane(0.0), whose normal points back from
  // the view direction: positive at or behind the eye
  const double behind =
    -(wrld - vv.getProjectionPoint()).dot(vv.getProjectionDirection());
  if (vv.getNearDist() > 0.0) return behind < 0.0;
  // the eye plane of a reverse perspective view lies behind the scene
  return behind >= 0.0;
}

/*!
  \var SbLineProjector::line

  The projection line. Projected 3D points will be constrained to be
  on this line.
*/
/*!
  \var SbLineProjector::lastPoint

  The last projected point.
*/


/*!
  Constructor. Initializes the projector instance to use a line from
  <0, 0, 0> to <0, 1, 0>.
 */
SbLineProjector::SbLineProjector(void)
  : line(SbVec3f(0.0f, 0.0f, 0.0f), SbVec3f(0.0f, 1.0f, 0.0f)),
    lastPoint(0.0f, 0.0f, 0.0f)
{
}

// Documented in superclass
SbBool 
SbLineProjector::tryProject(const SbVec2f & point, const float epsilon, SbVec3f & result)
{
  // first project the line into screen space to find the 2D point
  // closest to the projection line there. Then use that 2D point to
  // find the best projection point.
  //
  // This is done in double. When the working space lies far from the
  // origin, its matrix holds a large translation, and in float the
  // world positions round by more than the distances along the line.
  const SbDPViewVolume & dpvv = this->viewVol.getDPViewVolume();
  const SbDPMatrix toworld(this->workingToWorld);
  const SbDPMatrix toworking = toworld.inverse();

  SbDPLine line_d;
  line_d.setPosDir(SbVec3d(this->line.getPosition()),
                   SbVec3d(this->line.getDirection()));
  SbDPLine wrldline_d;
  toworld.multLineMatrix(line_d, wrldline_d);

  SbVec3d pt1 = wrldline_d.getPosition();
  SbVec3d pt2 = pt1 + wrldline_d.getDirection();

  dpvv.projectToScreen(pt1, pt1);
  dpvv.projectToScreen(pt2, pt2);

  // account for the view volume aspect ratio when creating the screen space line
  const double vvwidth  = (dpvv.getWidth()  == 0.0) ? 1.0 : dpvv.getWidth();
  const double vvheight = (dpvv.getHeight() == 0.0) ? 1.0 : dpvv.getHeight();

  pt1 = SbVec3d(pt1[0]*vvwidth, pt1[1]*vvheight, 0.0);
  pt2 = SbVec3d(pt2[0]*vvwidth, pt2[1]*vvheight, 0.0);
  SbVec2d newpt(point);

  if (pt1 == pt2) newpt = SbVec2d(pt1[0], pt1[1]);
  else {
    SbVec3d vppoint(point[0] * vvwidth, point[1] * vvheight, 0.0);
    SbDPLine scrline(pt1, pt2);
    SbVec3d closest = scrline.getClosestPoint(vppoint);
    newpt = SbVec2d(closest[0], closest[1]);
  }
  // move back from screen space to the normalized position
  newpt = SbVec2d(newpt[0]/vvwidth, newpt[1]/vvheight);

  SbDPLine projline_d;
  dpvv.projectPointToLine(newpt, projline_d);
  toworking.multLineMatrix(projline_d, projline_d);
  SbVec3f projpt;

  // check how parallel the lines are
  SbBool nonparallel = TRUE;  
  if (epsilon > 0.0f) {
    const SbVec3d & viewdir = dpvv.getProjectionDirection();
    double dot = fabs(wrldline_d.getDirection().dot(viewdir));
    nonparallel = fabs(1.0 - dot) > epsilon;
    // need to do some extra work to check angle for perspective projections
    if (!nonparallel && (dpvv.getProjectionType() == SbDPViewVolume::PERSPECTIVE)) {
      SbVec3d nearpt;
      if (sblineprojector_view_plane_hit(dpvv, dpvv.getNearDist(), wrldline_d, nearpt)) {
        SbVec3d dir = nearpt - dpvv.getProjectionPoint();
        (void)dir.normalize();
        dot = fabs(dir.dot(viewdir));
        nonparallel = fabs(1.0 - dot) > epsilon;
      }
      else nonparallel = TRUE;
    }
  }
  
  if (nonparallel) {
    // SbDPLine::getClosestPoints() calls lines parallel only within
    // 1e-8; keep SbLine's 1e-6, so a line seen almost end-on is
    // handled as before instead of giving a point far away.
    const double t = line_d.getDirection().dot(projline_d.getDirection());
    if (t < -1.0 + 1.0e-6 || t > 1.0 - 1.0e-6) nonparallel = FALSE;
  }
  if (nonparallel) {
    SbVec3d projpt_d, dummy_d;
    nonparallel = line_d.getClosestPoints(projline_d, projpt_d, dummy_d);
    if (nonparallel) projpt = SbVec3f(projpt_d);
  }
  // if lines are parallel, we will never get an intersection, and
  // we set projection point to the middle of the view volume
  if (!nonparallel) {
    const double depth = dpvv.getNearDist() + dpvv.getDepth() * 0.5;
    SbVec3d hit;
    if (!sblineprojector_view_plane_hit(dpvv, depth, wrldline_d, hit)) {
      assert(0 && "should never happen");
      projpt = SbVec3f(0.0f, 0.0f, 0.0f);
    }
    else {
      toworking.multVecMatrix(hit, hit);
      projpt = SbVec3f(hit);
    }
  }
  else if (!sblineprojector_verify(dpvv, toworld, projpt)) {
    const double depth = this->findVanishingDistance();
    SbVec3d hit;
    if (!sblineprojector_view_plane_hit(dpvv, depth, wrldline_d, hit)) {
      assert(0 && "should never happen");
      projpt = SbVec3f(0.0f, 0.0f, 0.0f);
    }
    else {
      toworking.multVecMatrix(hit, hit);
      projpt = SbVec3f(hit);
    }
  }

  result = projpt;
  if (nonparallel) {
    this->lastPoint = projpt;
  }
  return nonparallel;
}

// Documented in superclass.
SbVec3f
SbLineProjector::project(const SbVec2f & point)
{
  SbVec3f ret;
  (void) this->tryProject(point, 0.0f, ret);
  this->lastPoint = ret;
  return ret;
}

/*!
  Set a new projection line. 3D points will be mapped to be on this
  line.
 */
void
SbLineProjector::setLine(const SbLine & lineref)
{
  this->line = lineref;
}

/*!
  Returns the currently set projection line.
 */
const SbLine&
SbLineProjector::getLine(void) const
{
  return this->line;
}

/*!
  Calculates and returns a vector between the projected 3D position of
  \a viewpos1 and \a viewpos2.
*/
SbVec3f
SbLineProjector::getVector(const SbVec2f & viewpos1, const SbVec2f & viewpos2)
{
  SbVec3f mp1 = this->project(viewpos1);
  SbVec3f mp2 = this->project(viewpos2);
  this->lastPoint = mp2;
  return mp2 - mp1;
}

/*!
  Returns the 3D vector between the last projection and the one
  calculated for \a viewpos.
*/
SbVec3f
SbLineProjector::getVector(const SbVec2f & viewpos)
{
  SbVec3f lp = this->lastPoint; // lastPoint is updated in project()
  return (this->project(viewpos) - lp);
}

/*!
  Explicitly set position of initial projection, so we get correct
  values for later calls to getVector() etc.
*/
void
SbLineProjector::setStartPosition(const SbVec2f & viewpos)
{
  this->lastPoint = this->project(viewpos);
}

/*!
  Explicitly set position of initial projection, so we get correct
  values for later calls to getVector() etc.
*/
void
SbLineProjector::setStartPosition(const SbVec3f & point)
{
  this->lastPoint = point;
}

// Documented in superclass.
SbProjector *
SbLineProjector::copy(void) const
{
  return new SbLineProjector(*this);
}

#ifdef COIN_TEST_SUITE

#include <Inventor/SbMatrix.h>
#include <Inventor/SbRotation.h>
#include <Inventor/SbVec2f.h>
#include <Inventor/SbViewVolume.h>
#include <sstream>

// A dragger far from the origin works in a local space whose matrix
// holds a large translation. The point picked on its line must still
// come out right in that local space.
BOOST_AUTO_TEST_CASE(project_far_from_origin)
{
  const double offsets[] = { 0.0, 1.024e6, 4.096e9 };
  const SbVec3f directions[] = { SbVec3f(0, 1, 0), SbVec3f(1, 0, 0) };
  const float along = 10.0f;

  for (int oblique = 0; oblique < 2; ++oblique)
  for (double offset : offsets) {
    SbViewVolume vv;
    vv.perspective(0.785398f, 1.0f, 1.0f, 1000.0f);
    if (oblique) {
      // looking at the line's origin from (-256, -256, 256) off it
      vv.rotateCamera(SbRotation(SbVec3f(0, 0, -1), SbVec3f(256, 256, -256)));
      vv.translateCamera(SbVec3f(float(offset) - 256.0f, -256.0f, 256.0f));
    }
    else {
      vv.translateCamera(SbVec3f(float(offset), 0.0f, 200.0f));
    }

    SbMatrix space;
    space.setTranslate(SbVec3f(float(offset), 0.0f, 0.0f));

    for (const SbVec3f & dir : directions) {
      // where the point 'along' units down the line shows on screen,
      // found in double from the exact world point
      SbVec3d world = SbVec3d(offset, 0.0, 0.0) + SbVec3d(dir) * double(along);
      SbVec3d screen;
      vv.getDPViewVolume().projectToScreen(world, screen);

      SbLineProjector projector;
      projector.setViewVolume(vv);
      projector.setWorkingSpace(space);
      projector.setLine(SbLine(SbVec3f(0, 0, 0), dir));
      SbVec3f hit = projector.project(SbVec2f(float(screen[0]), float(screen[1])));

      SbVec3f expected = dir * along;
      float error = (hit - expected).length();
      std::ostringstream msg;
      msg << (oblique ? "oblique" : "above") << " offset " << offset << " dir (" << dir[0] << "," << dir[1]
          << ") hit (" << hit[0] << "," << hit[1] << "," << hit[2]
          << ") error " << error;
      BOOST_CHECK_MESSAGE(error <= 1e-3f, msg.str());
    }
  }
}

// A line seen almost end-on counts as parallel, as it did in float: a
// line along the view axis, 10 to the side, clicked 0.04 degrees off
// its vanishing point. SbLine's 1e-6 calls that parallel, SbDPLine's
// 1e-8 does not and puts the point about 15,000 away along the line.
BOOST_AUTO_TEST_CASE(project_line_almost_end_on)
{
  SbViewVolume vv;
  vv.perspective(0.785398f, 1.0f, 1.0f, 1000.0f);
  vv.translateCamera(SbVec3f(0.0f, 0.0f, 200.0f));

  SbLineProjector projector;
  projector.setViewVolume(vv);
  projector.setLine(SbLine(SbVec3f(10.0f, 0.0f, 0.0f), SbVec3f(10.0f, 0.0f, -1.0f)));
  SbVec3f hit = projector.project(SbVec2f(0.5008f, 0.5f));

  std::ostringstream msg;
  msg << "hit (" << hit[0] << "," << hit[1] << "," << hit[2] << ") distance " << hit.length();
  BOOST_CHECK_MESSAGE(hit.length() <= 1500.0f, msg.str());
}

// The checks that pick a path through tryProject() must also give the
// same answer far from the origin as at it. Each case is one view of a
// line in a working space moved by 'offset'; tryProject() must return
// the same flag and the same local point at every offset.
namespace {
  struct TryCase {
    const char * name;
    SbVec3f eye;      // camera position, relative to the working space
    SbVec3f lookat;   // camera target, relative to the working space
    SbLine line;      // the projector line, in working space
    SbVec2f click;    // normalized screen position
    float epsilon;
  };

  SbBool try_at(const TryCase & c, double offset, SbVec3f & hit)
  {
    SbViewVolume vv;
    vv.perspective(0.785398f, 1.0f, 1.0f, 1000.0f);
    vv.rotateCamera(SbRotation(SbVec3f(0, 0, -1), c.lookat - c.eye));
    vv.translateCamera(SbVec3f(float(offset), 0.0f, 0.0f) + c.eye);

    SbMatrix space;
    space.setTranslate(SbVec3f(float(offset), 0.0f, 0.0f));

    SbLineProjector projector;
    projector.setViewVolume(vv);
    projector.setWorkingSpace(space);
    projector.setLine(c.line);
    return projector.tryProject(c.click, c.epsilon, hit);
  }
}

BOOST_AUTO_TEST_CASE(try_project_far_from_origin)
{
  const TryCase cases[] = {
    // a hit about 35 units in front of the eye, in an oblique view:
    // the eye-plane check must not reject it. The camera keeps x = 0
    // relative to the working space, as a float camera position at
    // 4.096e9 can only move in steps of 256 along x.
    { "near the eye", SbVec3f(0, -20, 20), SbVec3f(20, 0, 0),
      SbLine(SbVec3f(0, 0, 0), SbVec3f(1, 0, 0)), SbVec2f(0.55f, 0.5f), 0.0f },
    { "near the eye, epsilon", SbVec3f(0, -20, 20), SbVec3f(20, 0, 0),
      SbLine(SbVec3f(0, 0, 0), SbVec3f(1, 0, 0)), SbVec2f(0.55f, 0.5f), 0.01f },
    // a line along the view axis, 10 to the side: the end-on check
    // must see it at an angle from the eye
    { "along the view axis", SbVec3f(0, 0, 200), SbVec3f(0, 0, 0),
      SbLine(SbVec3f(10, 0, 0), SbVec3f(10, 0, -1)), SbVec2f(0.6f, 0.5f), 0.01f },
    // a line through the eye along the view axis counts as parallel:
    // the point then comes from the middle of the view volume, 11.5
    // from the working-space origin
    { "through the eye", SbVec3f(512, 0, 0), SbVec3f(0, 0, 0),
      SbLine(SbVec3f(0, 0, 0), SbVec3f(1, 0, 0)), SbVec2f(0.5f, 0.5f), 0.01f },
  };
  const double offsets[] = { 1.024e6, 4.096e9 };

  for (const TryCase & c : cases) {
    SbVec3f base;
    const SbBool baseok = try_at(c, 0.0, base);
    for (double offset : offsets) {
      SbVec3f hit;
      const SbBool ok = try_at(c, offset, hit);
      const float error = (hit - base).length();
      std::ostringstream msg;
      msg << c.name << " offset " << offset << ": flag " << int(ok)
          << " (origin " << int(baseok) << ") hit (" << hit[0] << "," << hit[1]
          << "," << hit[2] << ") origin (" << base[0] << "," << base[1] << ","
          << base[2] << ") error " << error;
      BOOST_CHECK_MESSAGE(ok == baseok && error <= 1e-3f, msg.str());
    }
  }
}

#endif // COIN_TEST_SUITE
