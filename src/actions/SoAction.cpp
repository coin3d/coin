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
  \class SoAction SoAction.h Inventor/actions/SoAction.h
  \brief The SoAction class is the base class for all traversal actions.

  \ingroup coin_actions

  Applying actions is the basic mechanism in Coin for executing
  various operations on scene graphs or paths within scene graphs,
  including search operations, rendering, interaction through picking,
  etc.

  The basic operation is to instantiate an action, set it up with
  miscellaneous parameters if necessary, then call its apply() method
  on the root node of the scene graph (or subgraph of a scene graph).
  The action then traverses the scene graph from the root node,
  depth-first and left-to-right, applying its specific processing at
  the nodes where it is applicable.

  (The SoAction and its derived classes in Coin is an implementation
  of the design pattern commonly known as the "Visitor" pattern.)

  Here's a simple example that shows how to use the SoWriteAction to
  dump a scene graph in the Inventor format to a file:

  \code
   int write_scenegraph(const char * filename, SoNode * root)
   {
     SoOutput output;
     if (!output.openFile(filename)) return 0;

     // This is where the action is.  ;-)
     SoWriteAction wa(&output);
     wa.apply(root);

     return 1;
   }
  \endcode

  After traversal, some action types have stored information about the
  (sub-)scene graph that was traversed, which you can then inquire
  about through methods like SoGetBoundingBoxAction::getBoundingBox(),
  SoRayPickAction::getPickedPoint(),
  SoGetPrimitiveCountAction::getTriangleCount(), etc.

  See the various built-in actions for further information (i.e. the
  subclasses of this class), or look at the example code applications
  of the Coin library to see how actions are generally used.

  \TOOLMAKER_REF

  The following example shows the basic outline on how to set up your
  own extension action class:

  \code
  // This is sample code on how you can get progress indication on Coin
  // export operations by extending the library with your own action
  // class. The new class inherits SoWriteAction. The code is presented
  // as a standalone example.
  //
  // The general technique is to inherit SoWriteAction and override its
  // "entry point" into each node of the scene graph. The granularity of
  // the progress callbacks is on a per node basis, which should usually
  // be good enough.

  #include <Inventor/SoDB.h>
  #include <Inventor/actions/SoWriteAction.h>
  #include <Inventor/nodes/SoSeparator.h>


  //// Definition of extension class "MyWriteAction" ///////////////

  class MyWriteAction : public SoWriteAction {
    SO_ACTION_HEADER(SoWriteAction);

  public:
    MyWriteAction(SoOutput * out);
    virtual ~MyWriteAction();

    static void initClass(void);

  protected:
    virtual void beginTraversal(SoNode * node);

  private:
    static void actionMethod(SoAction *, SoNode *);
    int nrnodes;
    int totalnrnodes;
  };

  //// Implementation of extension class "MyWriteAction" ///////////

  SO_ACTION_SOURCE(MyWriteAction);

  MyWriteAction::MyWriteAction(SoOutput * out)
    : SoWriteAction(out)
  {
    SO_ACTION_CONSTRUCTOR(MyWriteAction);
  }

  MyWriteAction::~MyWriteAction()
  {
  }

  void
  MyWriteAction::initClass(void)
  {
    SO_ACTION_INIT_CLASS(MyWriteAction, SoWriteAction);

    SO_ACTION_ADD_METHOD(SoNode, MyWriteAction::actionMethod);
  }

  void
  MyWriteAction::beginTraversal(SoNode * node)
  {
    this->nrnodes = 0;
    this->totalnrnodes = 0;
    SoWriteAction::beginTraversal(node);
  }

  void
  MyWriteAction::actionMethod(SoAction * a, SoNode * n)
  {
    // To abort the export process in mid-writing, we could just avoid
    // calling in to the SoNode::writeS() method.
    SoNode::writeS(a, n);

    MyWriteAction * mwa = (MyWriteAction *)a;
    SoOutput * out = mwa->getOutput();
    if (out->getStage() == SoOutput::COUNT_REFS) {
      mwa->totalnrnodes++;
    }
    else { //  (out->getStage() == SoOutput::WRITE)
      mwa->nrnodes++;
      SbString s;
      s.sprintf(" # wrote node %p (%d/%d) \n", n, mwa->nrnodes, mwa->totalnrnodes);
      out->write(s.getString());
    }
  }

  //// main ////////////////////////////////////////////////////////

  int
  main(int argc, char ** argv)
  {
    if (argc < 2) {
      (void)fprintf(stderr, "\n\nUsage: %s <filename>\n\n", argv[0]);
      exit(1);
    }

    SoDB::init();
    MyWriteAction::initClass();

    SoInput in;
    if (!in.openFile(argv[1])) { exit(1); }

    SoSeparator * root = SoDB::readAll(&in);
    if (!root) { exit(1); }

    root->ref();

    SoOutput out;
    MyWriteAction mwa(&out);
    mwa.apply(root);

    root->unref();

    return 0;
  }
  \endcode

*/

// *************************************************************************

#include <Inventor/actions/SoAction.h>

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif // HAVE_CONFIG_H

#include <cassert>
#include <cstdlib>
#include <memory>

#include <Inventor/actions/SoActions.h>

#include <Inventor/actions/SoHandleEventAction.h>
#include <Inventor/elements/SoOverrideElement.h>
#include <Inventor/misc/SoState.h>
#include <Inventor/lists/SbList.h>
#include <Inventor/SoDB.h>
#include <Inventor/system/gl.h>
#include <Inventor/errors/SoDebugError.h>

#include "tidbitsp.h"
#include "coindefs.h" // COIN_OBSOLETED
#include "actions/SoActionP.h"
#include "misc/SoDBP.h" // for global envvar COIN_PROFILER
#include "misc/SoCompactPathList.h"

#include "profiler/SoNodeProfiling.h"

// define this to debug path traversal
// #define DEBUG_PATH_TRAVERSAL

// *************************************************************************

SoEnabledElementsList * SoAction::enabledElements = NULL;
SoActionMethodList * SoAction::methods = NULL;
SoType SoAction::classTypeId STATIC_SOTYPE_INIT;

// *************************************************************************

// Note: the following documentation for getTypeId() will also be
// visible for subclasses, so keep it general.
/*!
  \fn SoType SoAction::getTypeId(void) const

  Returns the type identification of an action derived from a class
  inheriting SoAction.  This is used for runtime type checking and
  "downward" casting.

  Usage example:

  \code
  void bar(SoAction * action)
  {
    if (action->getTypeId() == SoGLRenderAction::getClassTypeId()) {
      // safe downward cast, know the type
      SoGLRenderAction * glrender = (SoGLRenderAction *)action;
      /// [then something] ///
    }
    return; // ignore if not render action
  }
  \endcode


  For application programmers wanting to extend the library with new
  actions: this method needs to be overridden in \e all
  subclasses. This is typically done as part of setting up the full
  type system for extension classes, which is usually accomplished by
  using the predefined macros available through
  Inventor/nodes/SoSubAction.h: SO_ACTION_SOURCE, SO_ACTION_INIT_CLASS
  and SO_ACTION_CONSTRUCTOR.

  For more information on writing Coin extensions, see the SoAction
  class documentation.
*/

/*!
  \fn SoType SoAction::getTypeId(void) const

  Returns the actual type id of an object derived from a class
  inheriting SoAction. Needs to be overridden in \e all subclasses.
*/

/*!
  \enum SoAction::AppliedCode
  Enumerated values for what the action was applied to.
*/

/*!
  \enum SoAction::PathCode
  Enumerated values for how the action is applied to a scene graph.
*/

/*!
  \var SoAction::state
  Pointer to the traversal state instance of the action.
*/

/*!
  \var SoAction::traversalMethods

  Stores the list of "nodetype to actionmethod" mappings for the
  particular action instance.
*/

/*!
  \var SoAction::methods

  Stores the list of default "nodetype to actionmethod" mappings for
  the action class.
*/

/*!
  \var SoAction::enabledElements

  The list of elements enabled during traversals with actions of this
  type.
*/

/*!
  \fn SoAction::PathCode SoAction::getCurPathCode(void) const
  Returns the current traversal path code.
*/


// *************************************************************************

#define PRIVATE(obj) ((obj)->pimpl)

namespace {
void
discardStaleState(SoActionP & action, SoState * & state)
{
  if (state && (action.stateinvalidated ||
                action.prevenabledelementscounter != SoEnabledElementsList::getCounter())) {
    delete state;
    state = nullptr;
  }
}

bool
hasTraversalHead(const SoPath * path)
{
  return path && path->getHead();
}

const SoPathList &
pathsWithHeads(const SoPathList & paths, SoPathList & filtered)
{
  const int length = paths.getLength();
  for (int i = 0; i < length; ++i) {
    if (!hasTraversalHead(paths[i])) {
      for (int j = 0; j < length; ++j) {
        if (hasTraversalHead(paths[j])) filtered.append(paths[j]);
      }
      return filtered;
    }
  }
  return paths;
}

class SoActionReadLock {
public:
  SoActionReadLock() { SoDB::readlock(); }
  ~SoActionReadLock() { SoDB::readunlock(); }
private:
  SoActionReadLock(const SoActionReadLock &);
  SoActionReadLock & operator=(const SoActionReadLock &);
};

void
deletePathCodes(SbList<SbList<int> *> & codes)
{
  for (int i = 0; i < codes.getLength(); ++i) delete codes[i];
}

class SoActionPathCodeScope {
public:
  SoActionPathCodeScope(SoActionP & action, bool isolate)
    : action(action), previous(action.activepathcodearray)
  {
    // A caller may still be traversing indices returned by getPathCode().
    if (isolate) this->action.activepathcodearray = &this->codes;
  }

  ~SoActionPathCodeScope()
  {
    this->action.activepathcodearray = this->previous;
    deletePathCodes(this->codes);
  }

private:
  SoActionPathCodeScope(const SoActionPathCodeScope &) = delete;
  SoActionPathCodeScope & operator=(const SoActionPathCodeScope &) = delete;

  SoActionP & action;
  SbList<SbList<int> *> * previous;
  SbList<SbList<int> *> codes;
};

class SoActionApplyScope {
public:
  SoActionApplyScope(SoActionP & action, SoTempPath & path)
    : action(action), path(path), pathcodes(action, action.applydepth > 0),
      savedpath(action.applydepth > 0 ? new SoTempPath(path) : NULL),
      savedterminated(action.terminated), savedfirsttraversal(action.firsttraversal)
  {
    ++this->action.applydepth;
    this->action.firsttraversal = true;
  }

  int prepareState(SoAction & owner, SoState * & state)
  {
    if (this->action.applydepth == 1) discardStaleState(this->action, state);
    return owner.getState()->getDepth();
  }

  ~SoActionApplyScope()
  {
    --this->action.applydepth;
    this->action.firsttraversal = this->savedfirsttraversal;
    if (this->savedpath) {
      this->path = *this->savedpath;
      this->action.terminated = this->savedterminated;
    }
  }

private:
  SoActionApplyScope(const SoActionApplyScope &) = delete;
  SoActionApplyScope & operator=(const SoActionApplyScope &) = delete;

  SoActionP & action;
  SoTempPath & path;
  SoActionPathCodeScope pathcodes;
  std::unique_ptr<SoTempPath> savedpath;
  SbBool savedterminated;
  bool savedfirsttraversal;
};

class SoActionSwitchScope {
public:
  SoActionSwitchScope(SoActionP & action, SoTempPath & path,
                      SoAction::PathCode & pathcode)
    : action(action), path(path), pathcode(pathcode), pathcodes(action, true),
      saveddata(action.applieddata), savedcode(action.appliedcode),
      savedpath(path), savedpathcode(pathcode)
  {
    ++this->action.applydepth;
  }

  ~SoActionSwitchScope()
  {
    --this->action.applydepth;
    this->path = this->savedpath;
    this->pathcode = this->savedpathcode;
    this->action.applieddata = this->saveddata;
    this->action.appliedcode = this->savedcode;
  }

  SoPath * getTraversalPath(SoPath * target)
  {
    // A caller can pass the action's current path back to the action.
    return target == &this->path ? &this->savedpath : target;
  }

  void traverse(SoAction & owner, SoNode * root, SoState * const & state)
  {
    const int depth = state ? state->getDepth() : 0;
    const SbBool terminated = this->action.terminated;
    try {
      owner.traverse(root);
    }
    catch (...) {
      while (state && state->getDepth() > depth) state->pop();
      this->action.terminated = terminated;
      throw;
    }
  }

private:
  SoActionSwitchScope(const SoActionSwitchScope &) = delete;
  SoActionSwitchScope & operator=(const SoActionSwitchScope &) = delete;

  SoActionP & action;
  SoTempPath & path;
  SoAction::PathCode & pathcode;
  SoActionPathCodeScope pathcodes;
  SoActionP::AppliedData saveddata;
  SoAction::AppliedCode savedcode;
  SoTempPath savedpath;
  SoAction::PathCode savedpathcode;
};

class SoActionProfilerPause {
public:
  SoActionProfilerPause() { SoProfiler::enable(FALSE); }
  ~SoActionProfilerPause() { SoProfiler::enable(TRUE); }
private:
  SoActionProfilerPause(const SoActionProfilerPause &);
  SoActionProfilerPause & operator=(const SoActionProfilerPause &);
};
}

/*!
  Default constructor, does all necessary top level initialization.
*/
SoAction::SoAction(void)
  : state(NULL),
    traversalMethods(NULL),
    currentpath(8),
    currentpathcode(NO_PATH)
{
  PRIVATE(this)->appliedcode = NODE;
  PRIVATE(this)->applieddata.node = NULL;
  PRIVATE(this)->terminated = FALSE;
  PRIVATE(this)->prevenabledelementscounter = 0;

  this->currentpath.ref(); // to avoid having a zero refcount instance
}

/*!
  Destructor, free resources.
*/
SoAction::~SoAction(void)
{
  deletePathCodes(PRIVATE(this)->pathcodearray);
  delete this->state;

  this->currentpath.unrefNoDelete(); // to match the ref() in the constructor
}

// *************************************************************************

/*!
  Initializes the runtime type system for this class, and sets up the
  enabled elements and action method list.
*/
void
SoAction::initClass(void)
{
  SoAction::classTypeId = SoType::createType(SoType::badType(), "SoAction");

  // Pass NULL pointers for the parent lists.
  SoAction::enabledElements = new SoEnabledElementsList(NULL);
  SoAction::methods = new SoActionMethodList(NULL);

  // Override element is used everywhere.
  SoAction::enabledElements->enable(SoOverrideElement::getClassTypeId(),
                                    SoOverrideElement::getClassStackIndex());

  // Profiler element may also be used from within all types of action
  // traversals.
  if (SoProfiler::isEnabled()) {
    SoAction::enabledElements->enable(SoProfilerElement::getClassTypeId(),
                                      SoProfilerElement::getClassStackIndex());
  }

  SoAction::initClasses();
  coin_atexit(reinterpret_cast<coin_atexit_f *>(SoAction::atexit_cleanup), CC_ATEXIT_NORMAL);
}

// private cleanup method
void
SoAction::atexit_cleanup(void)
{
  delete SoAction::enabledElements;
  SoAction::enabledElements = NULL;
  delete SoAction::methods;
  SoAction::methods = NULL;
  SoAction::classTypeId STATIC_SOTYPE_INIT;
}

/*!
  Initialize all the SoAction subclasses. Automatically called from
  SoAction::initClass().
*/
void
SoAction::initClasses(void)
{
  SoCallbackAction::initClass();
  SoGLRenderAction::initClass();
  SoBoxHighlightRenderAction::initClass();
  SoLineHighlightRenderAction::initClass();
  SoGetBoundingBoxAction::initClass();
  SoGetMatrixAction::initClass();
  SoGetPrimitiveCountAction::initClass();
  SoHandleEventAction::initClass();
  SoPickAction::initClass();
  SoRayPickAction::initClass();
  SoSearchAction::initClass();
  SoWriteAction::initClass();
  SoAudioRenderAction::initClass();
  SoIntersectionDetectionAction::initClass();

  SoSimplifyAction::initClass();
  SoReorganizeAction::initClass();
  SoToVRMLAction::initClass();
#ifdef HAVE_VRML97
  SoToVRML2Action::initClass();
#endif // HAVE_VRML97
}

/*!
  Returns the runtime type object associated with instances of this
  class.
*/
SoType
SoAction::getClassTypeId(void)
{
  return SoAction::classTypeId;
}

/*!
  Returns \c TRUE if the type of this object is either of the same
  type or a subclass of \a type.
*/
SbBool
SoAction::isOfType(SoType type) const
{
  return this->getTypeId().isDerivedFrom(type);
}

// *************************************************************************

/*!
  Applies the action to the scene graph rooted at \a root.

  Note that you should \e not apply an action to a node with a zero
  reference count. The behavior in that case is undefined.
*/
void
SoAction::apply(SoNode * root)
{
  SoActionReadLock readlock;
  SoActionApplyScope scope(PRIVATE(this).get(), this->currentpath);
  // need to store these in case action is re-applied
  AppliedCode storedcode = PRIVATE(this)->appliedcode;
  SoActionP::AppliedData storeddata = PRIVATE(this)->applieddata;
  PathCode storedcurr = this->currentpathcode;
  int storeddepth = this->state ? this->state->getDepth() : 0;
  bool rootreferenced = false;

  try {
  // This is a pretty good indicator on whether or not we remembered
  // to use the SO_ACTION_CONSTRUCTOR() macro in the constructor of
  // the SoAction subclass.
  assert(this->traversalMethods);
  this->traversalMethods->setUp();

  PRIVATE(this)->terminated = FALSE;

  this->currentpathcode = SoAction::NO_PATH;
  PRIVATE(this)->applieddata.node = root;
  PRIVATE(this)->appliedcode = SoAction::NODE;

  if (root) {
#if COIN_DEBUG
    static SbBool first = TRUE;
    if ((root->getRefCount() == 0) && first) {

      // This problem has turned out to be a FAQ, the reason probably
      // being that it "works" under SGI / TGS Inventor with no
      // warning that the client application code is actually buggy.
      //
      // We prefer to spit out a verbose warning to aid the
      // application programmer in finding the bug quickly instead of
      // her having to track down the bug due to some _really_ nasty
      // sideeffects later.

      SoDebugError::postWarning("SoAction::apply",

                                "The root node that the %s was applied to "
                                "has a reference count equal to zero. "

                                "This is a bug in your application code which "
                                "you should rectify: you need to ref() (and "
                                "later unref()) the top-level root node to "
                                "make sure you avoid memory leaks (bad) and "
                                "/ or premature memory destruction (*really* "
                                "bad) under certain conditions. "

                                "Coin has an internal workaround to avoid "
                                "just responding with mysterious crashes, "
                                "but as it is not possible to cover _all_ "
                                "cases of what can go wrong with this "
                                "workaround you are *strongly* advised to "
                                "fix the bug in your application code.",

                                this->getTypeId().getName().getString());
      first = FALSE;
    }
#endif // COIN_DEBUG
    // So the graph is not deallocated during traversal.
    root->ref();
    rootreferenced = true;
    this->currentpath.setHead(root);

    // make sure state is created before traversing
    storeddepth = scope.prepareState(*this, this->state);

    // send events to overlay graph first
    if (SoProfiler::isEnabled() &&
        SoProfiler::isOverlayActive() &&
        this->isOfType(SoHandleEventAction::getClassTypeId()))
    {
      // FIXME: also check that the scene graph view is actually enabled, or
      // else this is of no point - sending events to the overlay scene
      // graph.

      SoNode * profileroverlay = SoActionP::getProfilerOverlay();
      if (profileroverlay) {
        SoActionProfilerPause pause;
        this->beginTraversal(profileroverlay);
        this->endTraversal(profileroverlay);
      }

      // FIXME: if there was a hit on the overlay scene graph view and
      // the scene graph view is modified, then we should schedule a
      // redraw.  However, the isHandled() flag isn't affected by that
      // change for now, so there's no way to detect it.
      //if (static_cast<SoHandleEventAction *>(this)->isHandled()) {
      //  root->touch();
      //}

    }

    // start profiling
    if (SoProfiler::isEnabled() &&
        state->isElementEnabled(SoProfilerElement::getClassStackIndex())) {
      SoProfilerElement * elt = SoProfilerElement::get(state);
      assert(elt);
      SbProfilingData & data = elt->getProfilingData();
      data.reset();
      data.setActionType(this->getTypeId());
      data.setActionStartTime(SbTime::getTimeOfDay());
    }

    this->beginTraversal(root);
    this->endTraversal(root);

    if (SoProfiler::isEnabled() &&
        state->isElementEnabled(SoProfilerElement::getClassStackIndex())) {
      SoProfilerElement * elt = SoProfilerElement::get(state);
      assert(elt);
      SbProfilingData & data = elt->getProfilingData();
      data.setActionStopTime(SbTime::getTimeOfDay());
    }

    if (SoProfiler::isOverlayActive() &&
        !this->isOfType(SoGLRenderAction::getClassTypeId())) {
      // update profiler stats node with the profiling data from the traversal
      SoNode * profilerstats = SoActionP::getProfilerStatsNode();
      SoActionProfilerPause pause;
      this->traverse(profilerstats);
    }

    if (SoProfiler::isConsoleActive()) {
      if (this->isOfType(SoProfilerP::getActionType())) {
        SoProfilerElement * pelt = SoProfilerElement::get(state);
        if (pelt != NULL) {
          const SbProfilingData & pdata = pelt->getProfilingData();
          SoProfilerP::dumpToConsole(pdata);
        }
      }
    }

    PRIVATE(this)->applieddata.node = NULL;
    root->unrefNoDelete();
    rootreferenced = false;
  }
  PRIVATE(this)->appliedcode = storedcode;
  PRIVATE(this)->applieddata = storeddata;
  this->currentpathcode = storedcurr;
  }
  catch (...) {
    while (this->state && this->state->getDepth() > storeddepth) {
      this->state->pop();
    }
    if (rootreferenced) root->unrefNoDelete();
    PRIVATE(this)->appliedcode = storedcode;
    PRIVATE(this)->applieddata = storeddata;
    this->currentpathcode = storedcurr;
    throw;
  }
}

/*!
  Applies the action to the parts of the graph defined by \a path.

  Note that an SoPath will also contain all nodes that may influence
  e.g. geometry nodes in the path. So for instance applying an
  SoGLRenderAction on an SoPath will render that path as expected in
  the view, where geometry will get its materials, textures, and other
  appearance settings correctly.

  If the \a path ends in an SoGroup node, the action will also
  traverse the tail node's children. A null path or a path with no
  head node is ignored.
*/
void
SoAction::apply(SoPath * path)
{
  SoActionReadLock readlock;
  if (!hasTraversalHead(path)) return;

  SoActionApplyScope scope(PRIVATE(this).get(), this->currentpath);
  // need to store these in case action in reapplied
  AppliedCode storedcode = PRIVATE(this)->appliedcode;
  SoActionP::AppliedData storeddata = PRIVATE(this)->applieddata;
  PathCode storedcurr = this->currentpathcode;
  int storeddepth = this->state ? this->state->getDepth() : 0;
  bool pathreferenced = false;

  try {
  // This is a pretty good indicator on whether or not we remembered
  // to use the SO_ACTION_CONSTRUCTOR() macro in the constructor of
  // the SoAction subclass.
  assert(this->traversalMethods);
  this->traversalMethods->setUp();

  PRIVATE(this)->terminated = FALSE;

#if COIN_DEBUG
  if (path->getRefCount() == 0) {
    SoDebugError::postWarning("SoAction::apply",
                              "path has reference count equal to zero");
  }
#endif // COIN_DEBUG

  // So the path is not deallocated during traversal.
  path->ref();
  pathreferenced = true;

  this->currentpathcode =
    path->getFullLength() > 1 ? SoAction::IN_PATH : SoAction::BELOW_PATH;
  PRIVATE(this)->applieddata.path = path;
  PRIVATE(this)->appliedcode = SoAction::PATH;

  // make sure state is created before traversing
  storeddepth = scope.prepareState(*this, this->state);

  SoNode * root = path->getHead();
  this->currentpath.setHead(root);
  this->beginTraversal(root);
  this->endTraversal(root);

  path->unrefNoDelete();
  pathreferenced = false;
  PRIVATE(this)->appliedcode = storedcode;
  PRIVATE(this)->applieddata = storeddata;
  this->currentpathcode = storedcurr;
  }
  catch (...) {
    while (this->state && this->state->getDepth() > storeddepth) {
      this->state->pop();
    }
    if (pathreferenced) path->unrefNoDelete();
    PRIVATE(this)->appliedcode = storedcode;
    PRIVATE(this)->applieddata = storeddata;
    this->currentpathcode = storedcurr;
    throw;
  }
}

/*!
  Applies action to the graphs defined by \a pathlist.  If \a
  obeysrules is set to \c TRUE, \a pathlist must obey the following
  four conditions (which is the case for path lists returned from
  search actions for non-group nodes and path lists returned from
  picking actions):

  All paths must start at the same head node. All paths must be sorted
  in traversal order. The paths must be unique. No path can continue
  through the end point of another path.

  Null entries and paths without head nodes are ignored. A list with
  no remaining paths is ignored entirely.

  \sa SoAction::apply(SoPath * path)
*/
void
SoAction::apply(const SoPathList & pathlist, SbBool obeysrules)
{
  SoActionReadLock readlock;
  SoPathList filtered;
  const SoPathList & paths = pathsWithHeads(pathlist, filtered);
  if (paths.getLength() == 0) return;

  SoActionApplyScope scope(PRIVATE(this).get(), this->currentpath);
  // Save the outer invocation even when setup or state creation throws.
  AppliedCode storedcode = PRIVATE(this)->appliedcode;
  SoActionP::AppliedData storeddata = PRIVATE(this)->applieddata;
  PathCode storedcurr = this->currentpathcode;
  int storeddepth = this->state ? this->state->getDepth() : 0;
  bool listinitialized = false;

  try {
  // This is a pretty good indicator on whether or not we remembered
  // to use the SO_ACTION_CONSTRUCTOR() macro in the constructor of
  // the SoAction subclass.
  assert(this->traversalMethods);
  this->traversalMethods->setUp();
  PRIVATE(this)->terminated = FALSE;

  // make sure state is created before traversing
  storeddepth = scope.prepareState(*this, this->state);

  PRIVATE(this)->applieddata.pathlistdata.origpathlist = &pathlist;
  PRIVATE(this)->applieddata.pathlistdata.compactlist = NULL;
  listinitialized = true;
  PRIVATE(this)->appliedcode = PATH_LIST;

  const auto applyRoot = [this](const SoPathList & paths) {
    SoNode * root = paths[0]->getHead();
    PRIVATE(this)->applieddata.pathlistdata.pathlist = &paths;
    this->currentpathcode = paths[0]->getFullLength() > 1 ? IN_PATH : BELOW_PATH;
    this->currentpath.setHead(root);
    if (this->shouldCompactPathList()) {
      PRIVATE(this)->applieddata.pathlistdata.compactlist = new SoCompactPathList(paths);
    }

    this->beginTraversal(root);
    this->endTraversal(root);

    delete PRIVATE(this)->applieddata.pathlistdata.compactlist;
    PRIVATE(this)->applieddata.pathlistdata.compactlist = NULL;
    PRIVATE(this)->firsttraversal = false;
  };

  if (obeysrules) {
    applyRoot(paths);
  }
  else {
    SoPathList sortedlist(paths);
    sortedlist.sort();
    sortedlist.uniquify();
    const int length = sortedlist.getLength();
    if (sortedlist[0]->getHead() == sortedlist[length - 1]->getHead()) {
      applyRoot(sortedlist);
    }
    else {
      SoPathList rootsubset;
      int i = 0;
      while (i < length && !this->hasTerminated()) {
        SoNode * root = sortedlist[i]->getHead();
        do {
          rootsubset.append(sortedlist[i++]);
        } while (i < length && sortedlist[i]->getHead() == root);
        applyRoot(rootsubset);
        rootsubset.truncate(0);
      }
    }
  }
  PRIVATE(this)->appliedcode = storedcode;
  PRIVATE(this)->applieddata = storeddata;
  this->currentpathcode = storedcurr;
  }
  catch (...) {
    while (this->state && this->state->getDepth() > storeddepth) {
      this->state->pop();
    }
    if (listinitialized) delete PRIVATE(this)->applieddata.pathlistdata.compactlist;
    PRIVATE(this)->appliedcode = storedcode;
    PRIVATE(this)->applieddata = storeddata;
    this->currentpathcode = storedcurr;
    throw;
  }
}

/*!
  Applies this action object to the same as \a beingApplied is being
  applied to. A null action, or an action with no current target,
  is ignored. If the target is a path list, the original list is used.

  \COIN_FUNCTION_EXTENSION

  \since Coin 2.1
*/
void
SoAction::apply(SoAction * beingApplied)
{
  if (!beingApplied) return;

  switch (beingApplied->getWhatAppliedTo()) {
  case NODE: {
    SoNode * node = beingApplied->getNodeAppliedTo();
    if (node) this->apply(node);
    break;
  }
  case PATH: {
    SoPath * path = beingApplied->getPathAppliedTo();
    if (path) this->apply(path);
    break;
  }
  case PATH_LIST: {
    const SoPathList * paths = beingApplied->getOriginalPathListAppliedTo();
    if (paths) this->apply(*paths, FALSE);
    break;
  }
  default:
    assert(0 && "unhandled appliedcode in beingApplied action");
    break;
  }
}


/*!
  Invalidates the state. During traversal, recreation is deferred
  until the next outermost apply() invocation.
*/
void
SoAction::invalidateState(void)
{
  if (PRIVATE(this)->applydepth > 0) {
    PRIVATE(this)->stateinvalidated = true;
    return;
  }
  delete this->state;
  this->state = nullptr;
}

// *************************************************************************

/*!
  This method is used for filling up the lookup tables with void
  methods.
*/
void
SoAction::nullAction(SoAction *, SoNode *)
{
}

/*!
  Returns a code indicating what (node, path, or path list) the action
  instance is being applied to.
*/
SoAction::AppliedCode
SoAction::getWhatAppliedTo(void) const
{
  return PRIVATE(this)->appliedcode;
}

/*!
  Returns a pointer to the node the action is being applied to.

  If action is not being applied to a node (but a path or a path list),
  the method returns \c NULL.
*/
SoNode *
SoAction::getNodeAppliedTo(void) const
{
  return PRIVATE(this)->appliedcode == SoAction::NODE ? PRIVATE(this)->applieddata.node : NULL;
}

/*!
  Returns the pointer to the path the action is being applied to.
  The path is managed by the action instance and should not be destroyed or
  modified by the caller.

  If action is not being applied to a path (but a node or a path list),
  the method returns \c NULL.
*/
SoPath *
SoAction::getPathAppliedTo(void) const
{
  return PRIVATE(this)->appliedcode == SoAction::PATH ? PRIVATE(this)->applieddata.path : NULL;
}

/*!
  Returns the pointer to the path list the action is currently being
  applied to.  The path list is managed by the action instance and
  should not be destroyed or modified by the caller.

  If action is not being applied to a path list (but a node or a
  path), the method returns \c NULL.

  The returned path list pointer need not be equal to the list apply()
  was called with, as the action may have reorganized the path list
  for efficiency reasons.

  \sa void SoAction::apply(const SoPathList &, SbBool)
*/
const SoPathList *
SoAction::getPathListAppliedTo(void) const
{
  return PRIVATE(this)->appliedcode == SoAction::PATH_LIST ?
    PRIVATE(this)->applieddata.pathlistdata.pathlist : NULL;
}

/*!
  Returns a pointer to the original path list the action is being
  applied to.

  If the action is not being applied to a path list (but a node or a
  path), the method returns \c NULL.
*/

const SoPathList *
SoAction::getOriginalPathListAppliedTo(void) const
{
  return PRIVATE(this)->appliedcode == SoAction::PATH_LIST ?
    PRIVATE(this)->applieddata.pathlistdata.origpathlist : NULL;
}

/*!
  This method is not supported in Coin. It should probably
  have been private in OIV.
*/
SbBool
SoAction::isLastPathListAppliedTo(void) const
{
  COIN_OBSOLETED();
  return TRUE;
}

/*!
  Returns a code that indicates where the current node lies with
  respect to the path(s) the action is being applied to.  The
  arguments \a indices and \a numindices are only set if the method
  returns \c IN_PATH.
*/
SoAction::PathCode
SoAction::getPathCode(int & numindices, const int * & indices)
{
  if (this->currentpathcode == SoAction::IN_PATH)
    this->usePathCode(numindices, indices);
  return this->currentpathcode;
}

/*!
  Traverses a scene graph rooted at \a node, invoking the action
  methods of the nodes in the graph.
*/
void
SoAction::traverse(SoNode * const node)
{
  SoType t = node->getTypeId();

  int idx = SoNode::getActionMethodIndex(t);
  SoActionMethod func = (*this->traversalMethods)[idx];

  SoNodeProfiling profiling;
  profiling.preTraversal(this);
  func(this, node);
  profiling.postTraversal(this);
}

/*!
  Get ready to traverse the \a childindex'th child. Use this method
  if the path code might change as a result of this.

  This method is very internal. Do not use unless you know
  what you're doing.
*/
void
SoAction::pushCurPath(const int childindex, SoNode * node)
{
  if (node) this->currentpath.simpleAppend(node, childindex);
  else {
    this->currentpath.append(childindex);
  }
  int curlen = this->currentpath.getFullLength();

  if (this->currentpathcode == IN_PATH) {
    if (this->getWhatAppliedTo() == PATH) {
      assert(curlen <= PRIVATE(this)->applieddata.path->getFullLength());
      if (this->currentpath.getIndex(curlen-1) !=
          PRIVATE(this)->applieddata.path->getIndex(curlen-1)) {
#ifdef DEBUG_PATH_TRAVERSAL
        fprintf(stderr,"off path at: %d (%s), depth: %d\n",
                childindex, node->getName().getString(), curlen);
#endif // DEBUG_PATH_TRAVERSAL
        this->currentpathcode = OFF_PATH;
      }
      else if (curlen == PRIVATE(this)->applieddata.path->getFullLength()) {
        this->currentpathcode = BELOW_PATH;
#ifdef DEBUG_PATH_TRAVERSAL
        fprintf(stderr,"below path at: %d (%s), depth: %d\n",
                childindex, node->getName().getString(),curlen);
#endif // DEBUG_PATH_TRAVERSAL
      }
    }
    else {
      if (PRIVATE(this)->applieddata.pathlistdata.compactlist) {
        SbBool inpath = PRIVATE(this)->applieddata.pathlistdata.compactlist->push(childindex);
        assert(PRIVATE(this)->applieddata.pathlistdata.compactlist->getDepth() == this->currentpath.getFullLength());

        if (!inpath) {
          this->currentpathcode = OFF_PATH;
        }
        else {
          int numchildren;
          const int * dummy;
          PRIVATE(this)->applieddata.pathlistdata.compactlist->getChildren(numchildren, dummy);
          this->currentpathcode = numchildren == 0 ? BELOW_PATH : IN_PATH;
        }
      }
      else {
        // Use the first matching route. The path list is sorted and contains
        // no route below the tail of another route.
        const SoPathList & paths = *PRIVATE(this)->applieddata.pathlistdata.pathlist;
        this->currentpathcode = OFF_PATH;
        for (int i = 0; i < paths.getLength(); ++i) {
          const SoPath * path = paths[i];
          const int length = path->getFullLength();
          if (length >= curlen && path->containsPath(&this->currentpath)) {
            this->currentpathcode = length == curlen ? BELOW_PATH : IN_PATH;
            break;
          }
        }
      }
    }
  }
}

/*!
  \fn void SoAction::popCurPath(const PathCode prevpathcode)
  Pops the current path, and sets the path code to \a prevpathcode.

  This method is very internal. Do not use unless you know
  what you're doing.
*/
void
SoAction::popCurPath(const PathCode prevpathcode)
{
  this->currentpath.pop();
  this->currentpathcode = prevpathcode;

  // If we're traversing a path list, let it know where we are
  if ((PRIVATE(this)->appliedcode == PATH_LIST) && (prevpathcode == IN_PATH)) {
    if (PRIVATE(this)->applieddata.pathlistdata.compactlist) {
      PRIVATE(this)->applieddata.pathlistdata.compactlist->pop();
      assert(PRIVATE(this)->applieddata.pathlistdata.compactlist->getDepth() == this->currentpath.getFullLength());
    }
  }
}

/*!
  Returns \c TRUE if the action was prematurely terminated.

  Note that the termination flag will be \c FALSE if the action simply
  completed its run over the scene graph in the "ordinary" fashion,
  i.e. was not explicitly aborted from any of the nodes in the graph.

  \sa setTerminated()
*/
SbBool
SoAction::hasTerminated(void) const
{
  return PRIVATE(this)->terminated;
}

/*!
  Returns a pointer to the state of the action instance. The state
  contains the current set of elements used during traversal. Elements
  enabled during traversal are available on the next outermost apply().
*/
SoState *
SoAction::getState(void) const
{
  SoAction * owner = const_cast<SoAction *>(this);
  SoActionP & action = PRIVATE(this).get();
  if (action.applydepth == 0) discardStaleState(action, owner->state);
  if (!this->state) {
    const SoTypeList & elements = this->getEnabledElements().getElements();
    const int counter = SoEnabledElementsList::getCounter();
    owner->state = new SoState(owner, elements);
    action.prevenabledelementscounter = counter;
    action.stateinvalidated = false;
  }
  return this->state;
}

/*!
  Returns a pointer to the path generated during traversal, from the
  root of the traversed graph to the current node.
*/
const SoPath *
SoAction::getCurPath(void)
{
  return &this->currentpath;
}

/*!
  \COININTERNAL
*/
SoNode *
SoAction::getCurPathTail(void)
{
  return this->currentpath.getTail();
}

/*!
  \COININTERNAL
*/
void
SoAction::usePathCode(int & numindices, const int * & indices)
{
  const int length = this->currentpath.getFullLength();
  if (this->getWhatAppliedTo() == PATH_LIST) {
    SoCompactPathList * compact = PRIVATE(this)->applieddata.pathlistdata.compactlist;
    if (compact) {
      assert(compact->getDepth() == length);
      compact->getChildren(numindices, indices);
      return;
    }
  }

  SbList<SbList<int> *> & codes = *PRIVATE(this)->activepathcodearray;
  while (codes.getLength() < length) {
    auto entries = std::unique_ptr<SbList<int>>(new SbList<int>);
    codes.append(entries.get());
    entries.release();
  }
  SbList<int> & current = *codes[length - 1];
  current.truncate(0);

  if (this->getWhatAppliedTo() == PATH_LIST) {
    // In the fallback, collect the next child indices of all matching paths.
    const SoPathList & paths = *PRIVATE(this)->applieddata.pathlistdata.pathlist;
    int previous = -1;
    for (int i = 0; i < paths.getLength(); ++i) {
      const SoPath * path = paths[i];
      if (path->getFullLength() > length && path->containsPath(&this->currentpath)) {
        const int index = path->getIndex(length);
        if (index != previous) {
          current.append(index);
          previous = index;
        }
      }
    }
  }
  else {
    current.append(PRIVATE(this)->applieddata.path->getIndex(length));
  }
  numindices = current.getLength();
  indices = current.getArrayPtr();
}

/*!
  Pushes a NULL node onto the current path. Use this before
  traversing all children when you know that the path code will not
  change while traversing children.

  This method is very internal. Do not use unless you know
  what you're doing.
*/
void
SoAction::pushCurPath(void)
{
  this->currentpath.simpleAppend(static_cast<SoNode*>( NULL), -1);
}

/*!
  Get ready to traverse the \a childindex'th child. Use this method
  if you know the path code will not change as a result of this.

  This method is very internal. Do not use unless you know
  what you're doing.
*/
void
SoAction::popPushCurPath(const int childindex, SoNode * node)
{
  if (node == NULL) {
    this->currentpath.pop(); // pop off previous or NULL node
    this->currentpath.append(childindex);
  }
  else {
    this->currentpath.replaceTail(node, childindex);
  }
}

/*!
  Pops of the last child in the current path. Use this if
  you know the path code hasn't changed since the current
  path was pushed.

  This method is very internal. Do not use unless you know
  what you're doing.
*/
void
SoAction::popCurPath(void)
{
  this->currentpath.pop();
}

// *************************************************************************

/*!
  Returns a list of the elements used by action instances of this
  class upon traversal operations.
*/
const SoEnabledElementsList &
SoAction::getEnabledElements(void) const
{
  return *(this->enabledElements);
}

/*!
  \COININTERNAL

  This method not available in the original OIV API, see SoSubAction.h
  for explanation.
 */
SoEnabledElementsList *
SoAction::getClassEnabledElements(void)
{
  return SoAction::enabledElements;
}

/*!
  \COININTERNAL

  This method not available in the original OIV API, see SoSubAction.h
  for explanation.
 */
SoActionMethodList *
SoAction::getClassActionMethods(void)
{
  return SoAction::methods;
}

// This is common doc for SoAction and all SoAction-derived classes,
// so keep it general.
/*!
  This virtual method is called from SoAction::apply(), and is the
  entry point for the actual scene graph traversal.

  It can be overridden to initialize the action at traversal start,
  for specific initializations in the action subclasses inheriting
  SoAction.

  Default method just calls traverse(), which any overridden
  implementation of the method must do too (or call
  SoAction::beginTraversal()) to trigger the scene graph traversal.
*/
void
SoAction::beginTraversal(SoNode * node)
{
  this->traverse(node);
}

/*!
  This virtual method can be overridden to execute code after the
  scene graph traversal.  Default method does nothing.
*/
void
SoAction::endTraversal(SoNode * COIN_UNUSED_ARG(node))
{
}

/*!
  Set the termination flag.

  Typically set to TRUE from nodes upon special
  conditions being met during scene graph traversal -- like the
  correct node being found when doing SoSearchAction traversal or
  when grabbing the event from an SoHandleEventAction.

  \sa hasTerminated()
*/
void
SoAction::setTerminated(const SbBool flag)
{
  PRIVATE(this)->terminated = flag;
}

/*!
  \COININTERNAL
*/
SbBool
SoAction::shouldCompactPathList(void) const
{
  return TRUE;
}

/*!
  During an action traversal, visit the scene along the given \a path
  using the active action and its state elements. The path and its nodes
  must remain valid throughout the call. A null or empty path is ignored.

  The traversal starts at the path's head and visits the subgraph below
  its tail. The enclosing target and current path are restored when the
  call returns or throws. A normal abort also terminates the enclosing
  traversal. If traversal throws, the previous termination flag and state
  stack depth are restored before propagating the exception.

  \sa switchToNodeTraversal()
*/
void
SoAction::switchToPathTraversal(SoPath * path)
{
  SoNode * root = path ? path->getHead() : nullptr;
  if (!root) return;

  SoActionSwitchScope scope(PRIVATE(this).get(), this->currentpath,
                            this->currentpathcode);
  path = scope.getTraversalPath(path);
  PRIVATE(this)->appliedcode = SoAction::PATH;
  PRIVATE(this)->applieddata.path = path;
  this->currentpathcode = path->getFullLength() > 1 ? IN_PATH : BELOW_PATH;
  this->currentpath.setHead(root);
  scope.traverse(*this, root, this->state);
}

/*!
  During an action traversal, visit the subgraph rooted at \a node
  using the active action and its state elements. The node must remain
  valid throughout the call. A null node is ignored.

  The enclosing target and current path are restored when the call
  returns or throws. A normal abort also terminates the enclosing
  traversal. If traversal throws, the previous termination flag and state
  stack depth are restored before propagating the exception.

  \sa switchToPathTraversal()
*/
void
SoAction::switchToNodeTraversal(SoNode * node)
{
  if (!node) return;

  SoActionSwitchScope scope(PRIVATE(this).get(), this->currentpath,
                            this->currentpathcode);
  PRIVATE(this)->appliedcode = SoAction::NODE;
  PRIVATE(this)->applieddata.node = node;
  this->currentpathcode = NO_PATH;
  this->currentpath.setHead(node);
  scope.traverse(*this, node, this->state);
}

// *************************************************************************

#undef PRIVATE
