#ifndef COIN_SOGLRENDERACTIONP_H
#define COIN_SOGLRENDERACTIONP_H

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

#ifndef COIN_INTERNAL
#error this is a private header file
#endif /* !COIN_INTERNAL */

// Internal SoGLRenderAction helpers for nodes that render a subgraph with
// the current action into another target before the traversal continues
// (SoSceneTexture2's framebuffer path).
//
// Delayed paths queued while such a subgraph is traversed (for example by
// SoAnnotation) are rooted at the subgraph, not at the node the action was
// applied to. They must be rendered before the target is unbound and must
// not stay in the action's list, which is rendered as one path list with a
// common head after the main traversal.
//
// Usage:
//   const int first = SoGLRenderActionP_getNumDelayedPaths(action);
//   action->switchToNodeTraversal(subgraph);
//   SoGLRenderActionP_renderDelayedPathsFrom(action, first);

class SoGLRenderAction;

int SoGLRenderActionP_getNumDelayedPaths(const SoGLRenderAction * action);
void SoGLRenderActionP_renderDelayedPathsFrom(SoGLRenderAction * action, int first);

#endif // !COIN_SOGLRENDERACTIONP_H
