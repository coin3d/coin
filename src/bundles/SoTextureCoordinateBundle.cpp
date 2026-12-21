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
  \class SoTextureCoordinateBundle SoTextureCoordinateBundle.h Inventor/bundles/SoTextureCoordinateBundle.h
  \brief The SoTextureCoordinateBundle class simplifies texture coordinate handling.

  \ingroup coin_bundles

  It is unlikely that application programmers should need to know how
  to use this class, as it is mostly intended for internal use.
  For a single default 2D texture during OpenGL rendering, the shape's
  bounding box is cached with its scene-state dependencies. Changes to the
  shape or those dependencies cause the default mapping to be recalculated.
  Default 2D arrays and scalar callbacks share the same normalization.
  Bulk generation converts homogeneous geometry to Cartesian coordinates
  before evaluating S and T.
*/
// FIXME: document class better.


#include <Inventor/bundles/SoTextureCoordinateBundle.h>

#include <Inventor/misc/SoState.h>
#include <Inventor/elements/SoCoordinateElement.h>
#include <Inventor/SbVec2f.h>
#include <Inventor/elements/SoMultiTextureImageElement.h>
#include <Inventor/elements/SoGLMultiTextureEnabledElement.h>
#include <Inventor/elements/SoGLMultiTextureCoordinateElement.h>
#include <Inventor/elements/SoBumpMapElement.h>
#include <Inventor/elements/SoBumpMapCoordinateElement.h>

#include <Inventor/nodes/SoShape.h>
#include <Inventor/nodes/SoVertexProperty.h>
#include <Inventor/actions/SoPickAction.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/caches/SoBoundingBoxCache.h>

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <Inventor/system/gl.h>

#include <cassert>
#include <cmath>
#include <cfloat>
#include <limits>
#include "SbBasicP.h"
#include "coindefs.h"
#include "shapenodes/SoVertexArrayTexCoordGuard.h"

#define FLAG_FUNCTION           0x01
#define FLAG_NEEDCOORDS         0x02
#define FLAG_DEFAULT            0x04
#define FLAG_DIDPUSH            0x08
#define FLAG_3DTEXTURES         0x10
#define FLAG_DIDINITDEFAULT     0x20
#define FLAG_NEEDINDICES        0x40
#define FLAG_FINITEBOX          0x80
#define FLAG_WIDESIZE           0x100

namespace {
// For an overflowing extent, store its original maximum in the existing
// size slot. Flags distinguish that representation without changing layout.
float coin_bundle_ratio(float point, float minimum, float size,
                        bool wide, bool finitebox)
{
  const float numerator = point - minimum;
  const float denominator = wide ? std::numeric_limits<float>::infinity() : size;
  const float legacy = numerator / denominator;
  if (finitebox && std::isfinite(point) &&
      (wide || !std::isfinite(numerator))) {
    const double divisor = wide ? double(size)-minimum : double(size);
    const double result = (double(point)-minimum)/divisor;
    if (std::isfinite(result) && std::fabs(result) <= FLT_MAX) return float(result);
  }
  return legacy;
}

SbVec2f coin_bundle_default2(const SbVec3f & point, const SbVec3f & origin,
                            const SbVec3f & size, int dim0, int dim1,
                            unsigned int flags)
{
  const bool finitebox = (flags & FLAG_FINITEBOX) != 0;
  return SbVec2f(coin_bundle_ratio(point[dim0], origin[0], size[0],
                                 (flags & FLAG_WIDESIZE) != 0, finitebox),
                coin_bundle_ratio(point[dim1], origin[1], size[1],
                                 (flags & (FLAG_WIDESIZE << 1)) != 0, finitebox));
}
}

/*!
  Constructor with \a action being the action applied to the node.
  The \a forRendering parameter must be \e TRUE if the bundle is to
  be used for sending texture coordinates to GL during rendering.
  The \a setUpDefault must be \e TRUE if default texture coordinates
  should be generated.
*/
SoTextureCoordinateBundle::
SoTextureCoordinateBundle(SoAction * const action,
                          const SbBool forRendering,
                          const SbBool setUpDefault)
  : SoBundle(action)
{
  this->flags = 0;
  //
  // return immediately if there is no texture
  //
  int lastenabled = -1;
  const SbBool * multienabled = 
    SoMultiTextureEnabledElement::getEnabledUnits(this->state, lastenabled);
  SbBool needinit = lastenabled >= 0;
  SbBool glrender = forRendering || action->isOfType(SoGLRenderAction::getClassTypeId());
  SbBool bumpenabled = glrender && (SoBumpMapElement::get(this->state) != NULL);

  if (!needinit && !multienabled && !bumpenabled) return;
  
  // It is safe to assume that shapenode is of type SoShape, so we
  // cast to SoShape before doing any operations on the node.
  this->shapenode = coin_assert_cast<SoShape *>(action->getCurPathTail());
  
  this->coordElt = SoMultiTextureCoordinateElement::getInstance(this->state);
  for (int i = 0; i <= lastenabled; i++) {
    if (multienabled[i]) {
      switch (this->coordElt->getType(i)) {
      case SoMultiTextureCoordinateElement::DEFAULT:
        this->initDefault(action, i);
        break;
      case SoMultiTextureCoordinateElement::EXPLICIT:
        this->flags |= FLAG_NEEDINDICES;
        if (this->coordElt->getNum(i) > 0) {
          this->flags |= FLAG_NEEDCOORDS;
        }
        else {
          this->initDefault(action, i);
        }
        break;
      case SoMultiTextureCoordinateElement::FUNCTION:
        this->flags |= FLAG_FUNCTION;
        this->flags |= FLAG_NEEDCOORDS; // not automatically generated
        break;
        
      case SoMultiTextureCoordinateElement::TEXGEN:
        // texcoord won't be needed. This will only happen during SoGLRenderAction,
        // when GL generates texture coordinates. Therefore, we will not set
        // the FLAG_NEEDCOORDS here.
        this->flags |= FLAG_FUNCTION;
        if (!forRendering) {
          this->flags |= FLAG_NEEDCOORDS;
        }
        break;
      default:
        assert(0 && "unknown CoordType");
        break;
      }
    }
  }
  // refetch element in case we pushed
  if (this->flags & FLAG_DIDPUSH) {
    this->coordElt = SoMultiTextureCoordinateElement::getInstance(this->state);
  }
  this->glElt = NULL;
  if (glrender) {
    SbBool needindices = FALSE;
    if (!needindices && this->isFunction()) {
      // check if bump mapping needs texture coordinate indices
      if (bumpenabled &&
          (SoBumpMapCoordinateElement::getInstance(state)->getNum())) {
        needindices = TRUE;
      }
    }
    if (needindices && this->isFunction()) this->flags |= FLAG_NEEDINDICES;
    this->glElt = static_cast<const SoGLMultiTextureCoordinateElement *>(this->coordElt);
    this->glElt->initMulti(action->getState());
  }
  if ((this->flags & FLAG_DEFAULT) && !setUpDefault) {
    // FIXME: I couldn't be bothered to support this yet. It is for picking
    // optimization only, I think. pederb, 20000218
  }
}

/*!
  Destructor.
*/
SoTextureCoordinateBundle::~SoTextureCoordinateBundle()
{
  if (this->flags & FLAG_DIDPUSH) this->state->pop();
}

/*!
  Returns \e TRUE if texture coordinates are needed during rendering.
*/
SbBool
SoTextureCoordinateBundle::needCoordinates() const
{
  return (this->flags & FLAG_NEEDCOORDS) != 0;
}

/*!
  Returns \e TRUE if a texture coordinate function should be used.
*/
SbBool
SoTextureCoordinateBundle::isFunction() const
{
  return (this->flags & FLAG_FUNCTION) != 0;
}

/*!

  Returns \e TRUE if isFunction() is \e TRUE, but the texture
  coordinate indices are needed either by bump mapping or by one of
  the other texture units.

  \since Coin 2.2
*/
SbBool
SoTextureCoordinateBundle::needIndices(void) const
{
  return (this->flags & FLAG_NEEDINDICES) != 0;
}


/*!
  Returns the texture coordinates based on \a point and \a normal.
  Should only be used if SoTextureCoordinateBundle::isFunction() is \a TRUE.
*/
const SbVec4f &
SoTextureCoordinateBundle::get(const SbVec3f &point, const SbVec3f &normal)
{
  assert(this->coordElt != NULL && (this->flags & FLAG_FUNCTION));
  if (this->flags & FLAG_DEFAULT) {
    return SoTextureCoordinateBundle::defaultCBMulti(this, point, normal);
  }
  else {
    return coordElt->get(point, normal);
  }
}

/*!
  Returns the texture coordinates at index \a index.
  Should only be used if SoTextureCoordinateBundle::isFunction() is \a FALSE.
*/
const SbVec4f &
SoTextureCoordinateBundle::get(const int index)
{
  assert(coordElt && !(this->flags & FLAG_FUNCTION));
  return coordElt->get4(index);
}

/*!
  Fills \a target with the default 2D mapping for every source coordinate.
  The mapping must already be initialized for a default 2D texture. The caller
  provides coords->getNum() writable entries and keeps the source and target alive.
  Homogeneous coordinates use the same Cartesian conversion as get3().
*/
void
SoTextureCoordinateBundle::generateDefault2(const SoCoordinateElement * coords,
                                            SbVec2f * target) const
{
  assert((this->flags & FLAG_DEFAULT) && !(this->flags & FLAG_3DTEXTURES));
  const int count = coords->getNum();
  if (coords->is3D()) {
    const SbVec3f * points = coords->getArrayPtr3();
    for (int i = 0; i < count; ++i) {
      target[i] = coin_bundle_default2(points[i], this->defaultorigo,
        this->defaultsize, this->defaultdim0, this->defaultdim1, this->flags);
    }
  }
  else {
    const SbVec4f * points = coords->getArrayPtr4();
    for (int i = 0; i < count; ++i) {
      SbVec3f point;
      points[i].getReal(point);
      target[i] = coin_bundle_default2(point, this->defaultorigo,
        this->defaultsize, this->defaultdim0, this->defaultdim1, this->flags);
    }
  }
}


/*!
  \fn void SoTextureCoordinateBundle::send(const int index) const
  Send texture coordinates to GL. Should only be used if
  SoTextureCoordinateBundle::isFunction() is \a FALSE.
*/

/*!
  \fn void SoTextureCoordinateBundle::send(const int index, const SbVec3f &point, const SbVec3f &normal) const
  Convenience function that will make it transparent to the rendering
  code if ordinary texture coordinates or function texture coordinates
  are used.
*/


//
// initialize default texture coordinates for unit
//
void
SoTextureCoordinateBundle::initDefault(SoAction * action, const int unit)
{
  this->flags |= FLAG_NEEDCOORDS;
  this->flags |= FLAG_DEFAULT;
  this->flags |= FLAG_FUNCTION;

  if (!(this->flags & FLAG_DIDPUSH)) {
    this->state->push();
    this->flags |= FLAG_DIDPUSH;
  }
  SoMultiTextureCoordinateElement::setFunction(this->state, this->shapenode, unit,
                                               SoTextureCoordinateBundle::defaultCBMulti,
                                               this);
  if (!(this->flags & FLAG_DIDINITDEFAULT)) {
    this->initDefaultCallback(action);
  }
}

//
// callback for default texture coordinates (for texture unit 0)
//
const SbVec4f &
SoTextureCoordinateBundle::defaultCB(void * userdata,
                                     const SbVec3f & point,
                                     const SbVec3f & normal)
{
  return static_cast<SoTextureCoordinateBundle *>(userdata)->get(point, normal);
}

//
// callback for default texture coordinates (for texture units > 0)
//
const SbVec4f &
SoTextureCoordinateBundle:: defaultCBMulti(void * userdata,
                                           const SbVec3f & point,
                                           const SbVec3f & COIN_UNUSED_ARG(normal))
{
  SoTextureCoordinateBundle * thisp = static_cast<SoTextureCoordinateBundle *>(userdata);

  if (thisp->flags & FLAG_3DTEXTURES) {
    const bool finitebox = (thisp->flags & FLAG_FINITEBOX) != 0;
    thisp->dummyInstance[2] = coin_bundle_ratio(point[2], thisp->defaultorigo[2],
      thisp->defaultsize[2], (thisp->flags & (FLAG_WIDESIZE << 2)) != 0, finitebox);
  }
  const SbVec2f uv = coin_bundle_default2(point, thisp->defaultorigo,
    thisp->defaultsize, thisp->defaultdim0, thisp->defaultdim1, thisp->flags);
  thisp->dummyInstance[0] = uv[0];
  thisp->dummyInstance[1] = uv[1];
  return thisp->dummyInstance;
}

//
// Set up stuff needed for default texture coordinate mapping callback
//
void
SoTextureCoordinateBundle::initDefaultCallback(SoAction * action)
{
  this->flags |= FLAG_DIDINITDEFAULT;
  //
  // calculate needed stuff for default mapping
  //
  SbBox3f box;
  SbVec3f center;
  SoShape * shape = coin_assert_cast<SoShape *>(this->shapenode);
  int lastenabled = -1;
  const SbBool * enabled =
    SoMultiTextureEnabledElement::getEnabledUnits(this->state, lastenabled);
  const SoBoundingBoxCache * bboxcache = shape->getBoundingBoxCache();
  if (action->isOfType(SoGLRenderAction::getClassTypeId()) &&
      lastenabled == 0 && enabled && enabled[0] &&
      SoMultiTextureEnabledElement::getMode(this->state, 0) ==
        SoMultiTextureEnabledElement::TEXTURE2D) {
    SoCachedVertexArrayTexCoordGuard::getDefaultBBox(action, shape, box, center);
  }
  else if (bboxcache && bboxcache->isValid(action->getState())) {
    box = bboxcache->getProjectedBox();
    if (bboxcache->isCenterSet()) center = bboxcache->getCenter();
    else center = box.getCenter();
  }
  else {
    shape->computeBBox(action, box, center);
  }

  // just use some default values if the shape bbox is empty
  SbVec3f size(1.0f, 1.0f, 1.0f);
  SbVec3f origo(0.f, 0.0f, 0.0f);
  if (!box.isEmpty()) {
    box.getSize(size[0], size[1], size[2]);
    origo = box.getMin();
  }

  this->flags &= ~(FLAG_FINITEBOX | FLAG_WIDESIZE |
                   (FLAG_WIDESIZE << 1) | (FLAG_WIDESIZE << 2));
  bool finitebox = !box.isEmpty();
  for (int i = 0; i < 3; ++i) {
    if (!std::isfinite(box.getMin()[i]) || !std::isfinite(box.getMax()[i]) ||
        box.getMax()[i] < box.getMin()[i]) finitebox = false;
  }
  if (finitebox) this->flags |= FLAG_FINITEBOX;
  // Finite extents keep their Float ordering, including rounded ties.
  double ordering[3];
  for (int i = 0; i < 3; ++i) {
    ordering[i] = size[i];
    if (finitebox && !std::isfinite(size[i]))
      ordering[i] = double(box.getMax()[i])-box.getMin()[i];
  }

  // Map S,T,R to X,Y,Z for 3D texturing
  if (SoMultiTextureEnabledElement::getMode(this->state, 0) == 
      SoMultiTextureEnabledElement::TEXTURE3D) {
    this->flags |= FLAG_3DTEXTURES;
    this->defaultdim0 = 0;
    this->defaultdim1 = 1;

    this->defaultorigo[2] = origo[2];
    this->defaultsize[2] = size[2];
  }
  else { // 2D textures
    this->defaultsize[2] = 1.0f;
    this->flags &= ~FLAG_3DTEXTURES;
    // find the two biggest dimensions
    int smallest = 0;
    double smallval = ordering[0];
    if (ordering[1] < smallval) {
      smallest = 1;
      smallval = ordering[1];
    }
    if (ordering[2] < smallval) {
      smallest = 2;
    }

    this->defaultdim0 = (smallest + 1) % 3;
    this->defaultdim1 = (smallest + 2) % 3;

    if (ordering[this->defaultdim0] == ordering[this->defaultdim1]) {
      // FIXME: this is probably an OIV bug. The OIV man pages are not
      // clear on this point (surprise), but the VRML specification states
      // that if the two dimensions are equal, the ordering X>Y>Z should
      // be used.
#if 0 // the correct way to do it
      if (this->defaultdim0 > this->defaultdim1) {
        SbSwap(this->defaultdim0, this->defaultdim1);
      }
#else // the OIV way to do it.
      if (this->defaultdim0 < this->defaultdim1) {
        SbSwap(this->defaultdim0, this->defaultdim1);
      }
#endif // OIV compatibility fix
    }
    else if (ordering[this->defaultdim0] < ordering[this->defaultdim1]) {
      SbSwap(this->defaultdim0, this->defaultdim1);
    }
  }

  this->defaultorigo[0] = origo[this->defaultdim0];
  this->defaultorigo[1] = origo[this->defaultdim1];
  this->defaultsize[0] = size[this->defaultdim0];
  this->defaultsize[1] = size[this->defaultdim1];

  const int dimensions[3] = { this->defaultdim0, this->defaultdim1, 2 };
  const int count = (this->flags & FLAG_3DTEXTURES) ? 3 : 2;
  for (int i = 0; i < count; ++i) {
    if (finitebox && !std::isfinite(this->defaultsize[i])) {
      this->defaultsize[i] = box.getMax()[dimensions[i]];
      this->flags |= FLAG_WIDESIZE << i;
    }
  }

  // if bbox is empty in one dimension we just want to set it to
  // 0.0. The size should be set to 1.0 to avoid division by zero.
  for (int i = 0; i < 3; i++) {
    if (!(this->flags & (FLAG_WIDESIZE << i)) && this->defaultsize[i] <= 0.0f) {
      this->defaultsize[i] = 1.0f;
    }
  }

  this->dummyInstance[2] = 0.0f;
  this->dummyInstance[3] = 1.0f;

  assert((this->flags & FLAG_WIDESIZE) || this->defaultsize[0] > 0.0f);
  assert((this->flags & (FLAG_WIDESIZE << 1)) || this->defaultsize[1] > 0.0f);
}

#undef FLAG_FINITEBOX
#undef FLAG_WIDESIZE
#undef FLAG_FUNCTION
#undef FLAG_NEEDCOORDS
#undef FLAG_DEFAULT
#undef FLAG_DIDPUSH
#undef FLAG_3DTEXTURES
#undef FLAG_DIDINITDEFAULT
#undef FLAG_NEEDINDICES
