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

#include <Inventor/C/XML/document.h>
#include "documentp.h"

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif // HAVE_CONFIG_H

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <climits>
#include <inttypes.h>

#include <memory>

#include <coindefs.h>
#include <Inventor/C/base/string.h>
#include <Inventor/C/XML/element.h>
#include <Inventor/C/XML/attribute.h>
#include <Inventor/C/XML/path.h>
#include <Inventor/C/XML/parser.h>
#include <Inventor/lists/SbList.h>
#include <Inventor/SbString.h>

// Match the Expat declarations to the library selected by CMake.
#ifdef HAVE_EXPAT
#include <expat.h>
#else
#define XML_STATIC 1
#include "expat/expat.h"
#endif
#include "utils.h"
#include "elementp.h"

// #define DEV_DEBUG 1

/*!
  \page coin_xml_parsing XML Parsing with Coin

  For Coin 3.0, we added an XML parser to Coin.  This document describes
  how it can be used for generic purposes.

  Why another XML parser, you might ask?  First of all, the XML parser
  is actually a 3rd-party parser, Expat.  Coin needed one, and many
  Coin-dependent projects needed one as well.  We therefore needed to
  expose an API for it.  However, integrating a 3rd-party parser into
  Coin, we cannot expose its API directly, or other projects also
  using Expat would get conflicts.  We therefore needed to expose the
  XML API with a unique API, hence the API you see here.  It is based
  on a XML DOM API we use(d) in a couple of other projects, but it has
  been tweaked to fit into Coin and to be wrapped over Expat (the
  original implementation just used flex).

  The XML parser is both a streaming parser and a DOM parser.  Being a
  streaming parser means that documents can be read in without having
  to be fully contained in memory.  When used as a DOM parser, the
  whole document is fully parsed in first, and then inspected by
  client code by traversing the DOM.  The two modes can actually be
  mixed arbitrarily if ending up with a partial DOM sounds useful.

  The XML parser has both a C API and a C++ API.  The C++ API is just
  a wrapper around the C API, and only serves as convenience if you
  prefer to read/write C++ code (which is tighter) over more verbose
  C code.

  The C API naming convention may look a bit strange, unless you have
  written libraries to be wrapped for scheme/lisp-like languages
  before.  Then you might be familiar with the convention of suffixing
  your functions based on their behaviour/usage meaning.  Mutating
  functions are suffixed with "!", or "_x" for (eXclamation point),
  and predicates are suffixed with "?", or "_p" in C.

  The simplest way to use the XML parser is to just call
  cc_xml_read_file(filename) and then traverse the DOM model through
  using cc_xml_doc_get_root(), cc_xml_elt_get_child(), and
  cc_xml_elt_get_attr().

  \sa XML, cc_xml_doc, cc_xml_elt, cc_xml_attr
*/

// *************************************************************************

/*!
  \var typedef struct cc_xml_doc cc_xml_doc
  \brief opaque container object type for XML documents

  This type is an opaque container object type for an XML document structure,
  and also the interface for configuring the parsing and writing code.

  \ingroup coin_XML
*/

enum cc_xml_doc_parse_state {
  CC_XML_DOC_PARSE_IDLE,
  CC_XML_DOC_PARSE_ACTIVE
};

struct cc_xml_doc {
  XML_Parser parser;
  cc_xml_doc_parse_state parsestate;

  cc_xml_filter_cb * filtercb;
  void * filtercbdata;

  // document type

  char * xmlversion;
  char * xmlencoding;

  char * filename;
  // The public root remains committed while callbacks build parserroot.
  cc_xml_elt * root;
  cc_xml_elt * parserroot;
  // Restored if a callback changes current before the parse fails.
  cc_xml_elt * parserpreviouscurrent;
  cc_xml_elt * current;

  SbList<cc_xml_elt *> parsestack;
  cc_string pendingcdata;
  cc_xml_limits limits;
  cc_xml_limit_hit limithit;
  size_t inputbytes;
  size_t expandedbytes;
  size_t elements;
  size_t attributes;
};

// *************************************************************************
// internal functions

namespace {

void cc_xml_doc_flush_character_data_x(cc_xml_doc * doc);

SbBool
cc_xml_doc_limit_take_x(cc_xml_doc * doc, size_t amount, size_t maximum,
                        size_t & used, cc_xml_limit_hit kind)
{
  if (amount > static_cast<size_t>(-1) - used ||
      (maximum != 0 && (used > maximum || amount > maximum - used))) {
    doc->limithit = kind;
    return FALSE;
  }
  used += amount;
  return TRUE;
}

SbBool
cc_xml_doc_limit_element_start_x(cc_xml_doc * doc, const XML_Char * elementtype,
                                 const XML_Char ** attributes)
{
  const size_t depth = static_cast<size_t>(doc->parsestack.getLength()) + 1;
  if (doc->limits.depth != 0 && depth > doc->limits.depth) {
    doc->limithit = CC_XML_LIMIT_DEPTH;
    return FALSE;
  }
  if (!cc_xml_doc_limit_take_x(doc, 1, doc->limits.elements,
                               doc->elements, CC_XML_LIMIT_ELEMENTS) ||
      !cc_xml_doc_limit_take_x(doc, strlen(elementtype), doc->limits.expanded_bytes,
                               doc->expandedbytes, CC_XML_LIMIT_EXPANDED_BYTES)) {
    return FALSE;
  }
  if (attributes) {
    for (size_t c = 0; attributes[c] != NULL; c += 2) {
      if (!cc_xml_doc_limit_take_x(doc, 1, doc->limits.attributes,
                                   doc->attributes, CC_XML_LIMIT_ATTRIBUTES) ||
          !cc_xml_doc_limit_take_x(doc, strlen(attributes[c]), doc->limits.expanded_bytes,
                                   doc->expandedbytes, CC_XML_LIMIT_EXPANDED_BYTES) ||
          !cc_xml_doc_limit_take_x(doc, strlen(attributes[c+1]), doc->limits.expanded_bytes,
                                   doc->expandedbytes, CC_XML_LIMIT_EXPANDED_BYTES)) {
        return FALSE;
      }
    }
  }
  return TRUE;
}

void
cc_xml_doc_expat_element_start_handler_cb(void * userdata, const XML_Char * elementtype, const XML_Char ** attributes)
{
  XML_Parser parser = static_cast<XML_Parser>(userdata);
  cc_xml_doc * doc = static_cast<cc_xml_doc *>(XML_GetUserData(parser));

  cc_xml_doc_flush_character_data_x(doc);
  if (!cc_xml_doc_limit_element_start_x(doc, elementtype, attributes)) {
    XML_StopParser(parser, XML_FALSE);
    return;
  }

  cc_xml_elt * elt = cc_xml_elt_new_from_data(elementtype, NULL);
  assert(elt);

  // FIXME: check if attribute values are automatically dequoted or not...
  // (dequote if not)
  if (attributes) {
    for (size_t c = 0; attributes[c] != NULL; c += 2) {
      cc_xml_attr * attr = cc_xml_attr_new_from_data(attributes[c], attributes[c+1]);
      cc_xml_elt_set_attribute_x(elt, attr);
    }
  }

  if (doc->parsestack.getLength() > 0) {
    cc_xml_elt * parent = doc->parsestack[doc->parsestack.getLength()-1];
    cc_xml_elt_add_child_x(parent, elt);
  }

  if ((doc->parsestack.getLength() == 0) && (doc->parserroot == NULL)) {
    doc->parserroot = elt;
  }

  doc->parsestack.push(elt);

  if (doc->filtercb) {
    doc->filtercb(doc->filtercbdata, doc, elt, TRUE);
  }
}

void
cc_xml_doc_expat_element_end_handler_cb(void * userdata, const XML_Char * element)
{
  XML_Parser parser = static_cast<XML_Parser>(userdata);
  cc_xml_doc * doc = static_cast<cc_xml_doc *>(XML_GetUserData(parser));

  cc_xml_doc_flush_character_data_x(doc);

  const int stackdepth = doc->parsestack.getLength();
  if (stackdepth == 0) {
    // flag error
    return;
  }

  cc_xml_elt * topelt = doc->parsestack.pop();
  if (strcmp(cc_xml_elt_get_type(topelt), element) != 0) {
    // this means XML input is closing a tag that was not the one opened at
    // this level. flag error
  }

  if (doc->filtercb) {
    switch (doc->filtercb(doc->filtercbdata, doc, topelt, FALSE)) {
    case DISCARD:
      {
        cc_xml_elt * parent = cc_xml_elt_get_parent(topelt);
        if (parent) {
          cc_xml_elt_remove_child_x(parent, topelt);
          cc_xml_elt_delete_x(topelt);
        } else {
          if (topelt == doc->parserroot) {
            doc->parserroot = NULL;
            cc_xml_elt_delete_x(topelt);
          } else {
            assert(!"invalid case - investigate");
          }
        }
      }
      break;
    case KEEP:
      break;
    default:
      assert(!"invalid filter choice returned from client code");
      break;
    }
  }
}

SbBool
cc_xml_is_all_whitespace_p(const char * strptr)
{
  while (*strptr) {
    switch (*strptr) {
    case ' ':
    case '\t':
    case '\n':
    case '\r':
      break;
    default:
      return FALSE;
    }
    ++strptr;
  }
  return TRUE;
}

void
cc_xml_doc_flush_character_data_x(cc_xml_doc * doc)
{
  assert(doc);

  if (!cc_string_is(&doc->pendingcdata)) return;

  const char * cdata = cc_string_get_text(&doc->pendingcdata);
  if (cc_xml_is_all_whitespace_p(cdata)) {
    cc_string_clear_no_free(&doc->pendingcdata);
    return;
  }

  cc_xml_elt * elt = cc_xml_elt_new();
  assert(elt);
  cc_xml_elt_set_type_x(elt, COIN_XML_CDATA_TYPE);
  cc_xml_elt_set_cdata_x(elt, cdata);
  cc_string_clear_no_free(&doc->pendingcdata);

  if (doc->parsestack.getLength() == 0) {
    cc_xml_elt_delete_x(elt);
    return;
  }

  cc_xml_elt * parent = doc->parsestack[doc->parsestack.getLength()-1];
  cc_xml_elt_add_child_x(parent, elt);

  if (doc->filtercb) {
    doc->filtercb(doc->filtercbdata, doc, elt, TRUE);
    switch (doc->filtercb(doc->filtercbdata, doc, elt, FALSE)) {
    case KEEP:
      break;
    case DISCARD:
      cc_xml_elt_remove_child_x(parent, elt);
      cc_xml_elt_delete_x(elt);
      break;
    default:
      assert(!"invalid filter choice returned from client code");
      break;
    }
  }
}

void
cc_xml_doc_expat_character_data_handler_cb(void * userdata, const XML_Char * cdata, int len)
{
#ifdef DEV_DEBUG
  fprintf(stdout, "cc_xml_doc_expat_character_data_handler_cb()\n");
#endif // DEV_DEBUG

  XML_Parser parser = static_cast<XML_Parser>(userdata);
  cc_xml_doc * doc = static_cast<cc_xml_doc *>(XML_GetUserData(parser));

  if (!cc_xml_doc_limit_take_x(doc, static_cast<size_t>(len),
                               doc->limits.expanded_bytes, doc->expandedbytes,
                               CC_XML_LIMIT_EXPANDED_BYTES)) {
    XML_StopParser(parser, XML_FALSE);
    return;
  }

  // Expat may report one logical text run through any number of callbacks,
  // including callbacks split at input-buffer and entity boundaries.
  std::unique_ptr<char[]> buffer(new char [len + 1]);
  memcpy(buffer.get(), cdata, len);
  buffer[len] = '\0';
  cc_string_append_text(&doc->pendingcdata, buffer.get());

#ifdef DEV_DEBUG
  fprintf(stdout, "\nCDATA: '%s'\n", buffer.get());
#endif // DEV_DEBUG
}

void
cc_xml_doc_expat_processing_instruction_handler_cb(void * userdata, const XML_Char * COIN_UNUSED_ARG(target), const XML_Char * COIN_UNUSED_ARG(pidata))
{
  XML_Parser parser = static_cast<XML_Parser>(userdata);
  cc_xml_doc * doc = static_cast<cc_xml_doc *>(XML_GetUserData(parser));
  cc_xml_doc_flush_character_data_x(doc);

#ifdef DEV_DEBUG
  fprintf(stdout, "received processing Instruction...\n");
#endif // DEV_DEBUG
}

void
cc_xml_doc_expat_comment_handler_cb(void * userdata, const XML_Char * COIN_UNUSED_ARG(data))
{
  XML_Parser parser = static_cast<XML_Parser>(userdata);
  cc_xml_doc * doc = static_cast<cc_xml_doc *>(XML_GetUserData(parser));
  cc_xml_doc_flush_character_data_x(doc);
}


void
cc_xml_doc_create_parser_x(cc_xml_doc * doc)
{
  assert(doc && !doc->parser);
  doc->parser = XML_ParserCreate(NULL);
  assert(doc->parser);
  XML_UseParserAsHandlerArg(doc->parser);
  XML_SetUserData(doc->parser, doc);
  XML_SetElementHandler(doc->parser,
                        cc_xml_doc_expat_element_start_handler_cb,
                        cc_xml_doc_expat_element_end_handler_cb);
  XML_SetCharacterDataHandler(doc->parser,
                              cc_xml_doc_expat_character_data_handler_cb);
  XML_SetProcessingInstructionHandler(doc->parser, cc_xml_doc_expat_processing_instruction_handler_cb);
  XML_SetCommentHandler(doc->parser, cc_xml_doc_expat_comment_handler_cb);
}

void
cc_xml_doc_delete_parser_x(cc_xml_doc * doc)
{
  assert(doc && doc->parser);
  XML_ParserFree(doc->parser);
  doc->parser = NULL;
  cc_string_clear_no_free(&doc->pendingcdata);
}

void
cc_xml_doc_parse_begin_x(cc_xml_doc * doc)
{
  assert(doc);
  assert(doc->parsestate == CC_XML_DOC_PARSE_IDLE);
  assert(doc->parser == NULL);
  assert(doc->parserroot == NULL);
  doc->parsestack.truncate(0);
  doc->limithit = CC_XML_LIMIT_NONE;
  doc->inputbytes = 0;
  doc->expandedbytes = 0;
  doc->elements = 0;
  doc->attributes = 0;
  doc->parserpreviouscurrent = doc->current;
  cc_xml_doc_create_parser_x(doc);
  doc->parsestate = CC_XML_DOC_PARSE_ACTIVE;
}

void
cc_xml_doc_parse_rollback_x(cc_xml_doc * doc)
{
  assert(doc);
  assert(doc->parsestate == CC_XML_DOC_PARSE_ACTIVE);
  if (doc->parser) cc_xml_doc_delete_parser_x(doc);
  doc->parsestack.truncate(0);
  if (doc->parserroot) {
    cc_xml_elt_delete_x(doc->parserroot);
    doc->parserroot = NULL;
  }
  doc->current = doc->parserpreviouscurrent;
  doc->parserpreviouscurrent = NULL;
  doc->parsestate = CC_XML_DOC_PARSE_IDLE;
}

void
cc_xml_doc_parse_commit_x(cc_xml_doc * doc)
{
  assert(doc);
  assert(doc->parsestate == CC_XML_DOC_PARSE_ACTIVE);
  if (doc->parser) cc_xml_doc_delete_parser_x(doc);
  doc->parsestack.truncate(0);

  cc_xml_elt * oldroot = doc->root;
  doc->root = doc->parserroot;
  doc->parserroot = NULL;
  doc->parserpreviouscurrent = NULL;
  doc->current = NULL;
  doc->parsestate = CC_XML_DOC_PARSE_IDLE;

  if (oldroot) cc_xml_elt_delete_x(oldroot);
}

void
cc_xml_doc_parse_abort_if_active_x(cc_xml_doc * doc)
{
  if (doc->parsestate == CC_XML_DOC_PARSE_ACTIVE) {
    cc_xml_doc_parse_rollback_x(doc);
  }
}

} // anonymous namespace

// *************************************************************************

/*!
  \fn cc_xml_doc * cc_xml_doc_new(void)

  Creates a new cc_xml_doc object that is totally blank.

  \ingroup coin_XML
  \relates cc_xml_doc
*/

cc_xml_doc *
cc_xml_doc_new(void)
{
  cc_xml_doc * doc = new cc_xml_doc;
  assert(doc);
  doc->parser = NULL;
  doc->parsestate = CC_XML_DOC_PARSE_IDLE;
  doc->xmlversion = NULL;
  doc->xmlencoding = NULL;
  doc->filtercb = NULL;
  doc->filtercbdata = NULL;
  doc->filename = NULL;
  doc->root = NULL;
  doc->parserroot = NULL;
  doc->parserpreviouscurrent = NULL;
  doc->current = NULL;
  cc_string_construct(&doc->pendingcdata);
  memset(&doc->limits, 0, sizeof(doc->limits));
  doc->limithit = CC_XML_LIMIT_NONE;
  doc->inputbytes = 0;
  doc->expandedbytes = 0;
  doc->elements = 0;
  doc->attributes = 0;
  return doc;
}

/*!
  \fn void cc_xml_doc_delete_x(cc_xml_doc * doc)

  Frees up a cc_xml_doc object and all its resources.

  \ingroup coin_XML
  \relates cc_xml_doc
*/

void
cc_xml_doc_delete_x(cc_xml_doc * doc)
{
  assert(doc);
  cc_xml_doc_parse_abort_if_active_x(doc);
  if (doc->parser) { cc_xml_doc_delete_parser_x(doc); }
  if (doc->parserroot) cc_xml_elt_delete_x(doc->parserroot);
  delete [] doc->xmlversion;
  delete [] doc->xmlencoding;
  delete [] doc->filename;
  if (doc->root) cc_xml_elt_delete_x(doc->root);
  cc_string_clean(&doc->pendingcdata);
  delete doc;
}

// *************************************************************************

/*!
  \fn void cc_xml_doc_set_filter_cb_x(cc_xml_doc * doc, cc_xml_filter_cb * cb, void * userdata)

  Sets the filter callback for document parsing.  This makes it
  possible to use the parser as a streaming parser, by making the
  parser discard all elements it has read in.

  Elements can only be discarded as they are popped - on push they will be
  kept regardless of what the filter callback returns.

  \ingroup coin_XML
  \relates cc_xml_doc
*/

void
cc_xml_doc_set_filter_cb_x(cc_xml_doc * doc, cc_xml_filter_cb * cb, void * userdata)
{
  doc->filtercb = cb;
  doc->filtercbdata = userdata;
}

/*!
  \fn void cc_xml_doc_get_filter_cb(const cc_xml_doc * doc, cc_xml_filter_cb ** cb, void ** userdata)

  Returns the set filter callback in the \a cb arg and \a userdata arg.

  \ingroup coin_XML
  \relates cc_xml_doc
*/

void
cc_xml_doc_get_filter_cb(const cc_xml_doc * doc, cc_xml_filter_cb ** cb, void ** userdata)
{
  if (cb) *cb = doc->filtercb;
  if (userdata) *userdata = doc->filtercbdata;
}

/*!
  \fn SbBool cc_xml_doc_set_limits_x(cc_xml_doc * doc, const cc_xml_limits * limits)

  Copies the opt-in parsing limits in \a limits to \a doc. Each zero-valued
  member disables that quota. Limits can only be changed while the document
  parser is idle; attempting to change them during a partial parsing session,
  or passing \c NULL for \a limits, returns \c FALSE without changing the
  current configuration.

  The configured values apply to subsequent file, buffer, and partial parsing
  sessions. They do not impose limits on serialization of an existing DOM.

  \sa cc_xml_doc_get_limits(), cc_xml_doc_get_limit_hit()
  \ingroup coin_XML
  \relates cc_xml_doc
*/
SbBool
cc_xml_doc_set_limits_x(cc_xml_doc * doc, const cc_xml_limits * limits)
{
  assert(doc);
  if (!limits || doc->parsestate != CC_XML_DOC_PARSE_IDLE) return FALSE;
  doc->limits = *limits;
  return TRUE;
}

/*!
  \fn void cc_xml_doc_get_limits(const cc_xml_doc * doc, cc_xml_limits * limits)

  Copies the parsing limits currently configured on \a doc into \a limits.
  The returned values are configuration, not the counters consumed by a parse.

  \sa cc_xml_doc_set_limits_x(), cc_xml_doc_get_limit_hit()
  \ingroup coin_XML
  \relates cc_xml_doc
*/
void
cc_xml_doc_get_limits(const cc_xml_doc * doc, cc_xml_limits * limits)
{
  assert(doc && limits);
  *limits = doc->limits;
}

/*!
  \fn cc_xml_limit_hit cc_xml_doc_get_limit_hit(const cc_xml_doc * doc)

  Returns the first configured parsing limit reached in the current or most
  recent parse session, or \c CC_XML_LIMIT_NONE if no limit was reached.
  Starting a new parse session resets the result to \c CC_XML_LIMIT_NONE.

  A limit failure makes the parsing operation return \c FALSE and leaves the
  previously committed DOM unchanged. A \c CC_XML_LIMIT_NONE result does not
  imply parsing success: syntax and I/O failures are reported separately by
  the parsing operation's return value.

  \sa cc_xml_doc_set_limits_x(), cc_xml_doc_get_limits()
  \ingroup coin_XML
  \relates cc_xml_doc
*/
cc_xml_limit_hit
cc_xml_doc_get_limit_hit(const cc_xml_doc * doc)
{
  assert(doc);
  return doc->limithit;
}

// *************************************************************************

/*!
  Creates an cc_xml_doc and reads a file into it.
  This is just a convenience function.
*/
cc_xml_doc *
cc_xml_read_file(const char * path) // parser.h convenience function
{
  cc_xml_doc * doc = cc_xml_doc_new();
  assert(doc);
  if (!cc_xml_doc_read_file_x(doc, path)) {
    cc_xml_doc_delete_x(doc);
    return NULL;
  }
  return doc;
}

/*!
  Reads a file into the cc_xml_doc object.

  Replaces the old XML DOM only after the complete file has been parsed.
  Read and parse failures leave the previous DOM and filename unchanged.
*/

SbBool
cc_xml_doc_read_file_x(cc_xml_doc * doc, const char * path)
{
  assert(doc);
  cc_xml_doc_parse_abort_if_active_x(doc);
  doc->limithit = CC_XML_LIMIT_NONE;

  FILE * fp = fopen(path, "rb");
  if (!fp) {
    return FALSE;
  }

  cc_xml_doc_parse_begin_x(doc);

  // read in file in 8K chunks, buffers kept by expat

  SbBool error = FALSE;
  SbBool final = FALSE;

  while (!final && !error) {
    void * buf = XML_GetBuffer(doc->parser, 8192);
    if (buf == NULL) {
      error = TRUE;
      break;
    }
    int bytes = static_cast<int>(fread(buf, 1, 8192, fp));
    if (ferror(fp)) {
      error = TRUE;
      break;
    }
    if (!cc_xml_doc_limit_take_x(doc, static_cast<size_t>(bytes),
                                 doc->limits.input_bytes, doc->inputbytes,
                                 CC_XML_LIMIT_INPUT_BYTES)) {
      error = TRUE;
      break;
    }
    final = feof(fp);
    XML_Status status = XML_ParseBuffer(doc->parser, bytes, final);
    if (status != XML_STATUS_OK) {
      if (doc->limithit == CC_XML_LIMIT_NONE) cc_xml_doc_handle_parse_error(doc);
      error = TRUE;
    }
    else if ((bytes == 0) && !final) {
      error = TRUE;
    }
  }

  fclose(fp);

  if (error) {
    cc_xml_doc_parse_rollback_x(doc);
    return FALSE;
  }

  cc_xml_doc_parse_commit_x(doc);
  cc_xml_doc_set_filename_x(doc, path);
  return TRUE;
}

cc_xml_doc *
cc_xml_read_buffer(const char * buffer) // parser.h convenience function
{
  cc_xml_doc * doc = cc_xml_doc_new();
  assert(doc);
  assert(buffer);
  size_t buflen = strlen(buffer);
  if (!cc_xml_doc_read_buffer_x(doc, buffer, buflen)) {
    cc_xml_doc_delete_x(doc);
    return NULL;
  }
  cc_xml_doc_set_filename_x(doc, "<memory buffer>");
  return doc;
}

namespace {
void cc_xml_doc_parse_buffer_partial_init_x(cc_xml_doc * doc);
}

SbBool
cc_xml_doc_read_buffer_x(cc_xml_doc * doc, const char * buffer, size_t buflen)
{
#ifdef DEV_DEBUG
  fprintf(stdout, "cc_xml_doc_read_buffer_x(%p, %zu, %p)\n", static_cast<void *>(doc), buflen, static_cast<const void *>(buffer));
#endif // DEV_DEBUG
  cc_xml_doc_parse_abort_if_active_x(doc);
  return cc_xml_doc_parse_buffer_partial_done_x(doc, buffer, buflen);
}

// xml_doc_parse_ vs xml_doc_read_

namespace {
void
cc_xml_doc_parse_buffer_partial_init_x(cc_xml_doc * doc) // maybe expose and require explicit?
{
#ifdef DEV_DEBUG
  fprintf(stdout, "cc_xml_doc_parse_buffer_partial_init_x()\n");
#endif // DEV_DEBUG
  cc_xml_doc_parse_begin_x(doc);
}
}

SbBool
cc_xml_doc_parse_buffer_partial_x(cc_xml_doc * doc, const char * buffer, size_t buflen)
{
  assert(doc);
#ifdef DEV_DEBUG
  fprintf(stdout, "cc_xml_doc_parse_buffer_partial_x()\n");
#endif // DEV_DEBUG
  // XML_Parse() takes an int; reject lengths that cannot be represented
  // before creating or advancing the parser.
  if (buflen > static_cast<size_t>(INT_MAX)) {
    cc_xml_doc_parse_abort_if_active_x(doc);
    return FALSE;
  }
  if (doc->parsestate == CC_XML_DOC_PARSE_IDLE) {
    cc_xml_doc_parse_buffer_partial_init_x(doc);
  }

  if (!cc_xml_doc_limit_take_x(doc, buflen, doc->limits.input_bytes,
                               doc->inputbytes, CC_XML_LIMIT_INPUT_BYTES)) {
    cc_xml_doc_parse_rollback_x(doc);
    return FALSE;
  }

  XML_Status status = XML_Parse(doc->parser, buffer, static_cast<int>(buflen), FALSE);
  if (status != XML_STATUS_OK) {
    if (doc->limithit == CC_XML_LIMIT_NONE) cc_xml_doc_handle_parse_error(doc);
    cc_xml_doc_parse_rollback_x(doc);
  }

  return (status == XML_STATUS_OK);
}

SbBool
cc_xml_doc_parse_buffer_partial_done_x(cc_xml_doc * doc, const char * buffer, size_t buflen)
{
#ifdef DEV_DEBUG
  fprintf(stdout, "cc_xml_doc_parse_buffer_partial_done_x()\n");
#endif // DEV_DEBUG
  assert(doc);
  if (buflen > static_cast<size_t>(INT_MAX)) {
    cc_xml_doc_parse_abort_if_active_x(doc);
    return FALSE;
  }
  if (doc->parsestate == CC_XML_DOC_PARSE_IDLE) {
    cc_xml_doc_parse_buffer_partial_init_x(doc);
  }
  if (!cc_xml_doc_limit_take_x(doc, buflen, doc->limits.input_bytes,
                               doc->inputbytes, CC_XML_LIMIT_INPUT_BYTES)) {
    cc_xml_doc_parse_rollback_x(doc);
    return FALSE;
  }
  XML_Status status = XML_Parse(doc->parser, buffer, static_cast<int>(buflen), TRUE);

  if (status != XML_STATUS_OK) {
    if (doc->limithit == CC_XML_LIMIT_NONE) cc_xml_doc_handle_parse_error(doc);
    cc_xml_doc_parse_rollback_x(doc);
    return FALSE;
  }

  cc_xml_doc_parse_commit_x(doc);
  return TRUE;
}

// *************************************************************************

/*!
  Sets the filename attribute.  Frees old filename data if any.
*/

void
cc_xml_doc_set_filename_x(cc_xml_doc * doc, const char * path)
{
  assert(doc);
  delete [] doc->filename;
  doc->filename = cc_xml_strdup(path);
}

/*!
  Returns the filename attribute.  If nothing has been set, NULL is returned.
  If document was read from memory, "<memory buffer>" was returned.
*/

const char *
cc_xml_doc_get_filename(const cc_xml_doc * doc)
{
  assert(doc && doc->filename);
  return doc->filename;
}

/*!
  Sets the current pointer.  Not in use for anything at the moment, and might
  get deprecated.
*/
void
cc_xml_doc_set_current_x(cc_xml_doc * doc, cc_xml_elt * elt)
{
  assert(doc);
  doc->current = elt;
}

/*!
  Returns the current pointer.  Might get deprecated.
*/

cc_xml_elt *
cc_xml_doc_get_current(const cc_xml_doc * doc)
{
  assert(doc);
  return doc->current;
}

/*!
  Sets the root element for the document and transfers its ownership to the
  document.  The root must not have a parent.

  If a different root was already set, it is deleted.  Call
  cc_xml_doc_release_root_x() first if the old tree must be retained.
*/

void
cc_xml_doc_set_root_x(cc_xml_doc * doc, cc_xml_elt * root)
{
  assert(doc);
  if (root && cc_xml_elt_get_parent(root)) return;
  if (doc->root == root) return;
  cc_xml_elt * oldroot = doc->root;
  doc->root = root;
  doc->current = NULL;
  if (oldroot) cc_xml_elt_delete_x(oldroot);
}

/*!
  Releases the document root and transfers its ownership to the caller.
  Returns NULL if the document has no root.  The document's non-owning current
  pointer is cleared as it may point into the released tree.
*/

cc_xml_elt *
cc_xml_doc_release_root_x(cc_xml_doc * doc)
{
  assert(doc);
  cc_xml_elt * root = doc->root;
  doc->root = NULL;
  doc->current = NULL;
  return root;
}

/*!
  Returns a borrowed pointer to the document root.
*/

cc_xml_elt *
cc_xml_doc_get_root(const cc_xml_doc * COIN_UNUSED_ARG(doc))
{
  assert(doc);
  return doc->root;
}

// *************************************************************************

void
cc_xml_doc_strip_whitespace_x(cc_xml_doc * COIN_UNUSED_ARG(doc))
{
  assert(doc);
  return;
#if 0 // FIXME
  cc_xml_path * path = cc_xml_path_new();
  cc_xml_path_set_x(path, CC_XML_CDATA_TYPE, NULL);
  cc_xml_elt * elt = cc_xml_doc_find_element(doc, path);
  while ( elt != NULL ) {
    cc_xml_elt * next = cc_xml_doc_find_next_element(doc, elt, path);
    if ( sc_whitespace_p(cc_xml_elt_get_data(elt)) )  {
      cc_xml_elt_remove_child_x(cc_xml_elt_get_parent(elt), elt);
      cc_xml_elt_delete_x(elt);
    } else {
      cc_xml_elt_strip_whitespace_x(elt);
    }
    elt = next;
  }
  cc_xml_path_delete_x(path);
#endif
}

// *************************************************************************

const cc_xml_elt *
cc_xml_doc_find_element(const cc_xml_doc * doc, cc_xml_path * path)
{
  assert(doc && path);
  return cc_xml_elt_find(doc->root, path);
} // cc_xml_doc_find_element()

const cc_xml_elt *
cc_xml_doc_find_next_element(const cc_xml_doc * doc, cc_xml_elt * prev, cc_xml_path * path)
{
  assert(doc && prev && path);
  return cc_xml_elt_find_next(doc->root, prev, path);
} // cc_xml_doc_find_next_element()

cc_xml_elt *
cc_xml_doc_create_element_x(cc_xml_doc * doc, cc_xml_path * path)
{
  assert(doc && path);
  cc_xml_elt * root = cc_xml_doc_get_root(doc);
  assert(root);
  return cc_xml_elt_create_x(root, path);
} // cc_xml_doc_create_element_x()

// *************************************************************************

SbBool
cc_xml_doc_write_to_buffer(const cc_xml_doc * doc, char ** buffer, size_t * bytes)
{
  assert(doc);
  if (buffer == NULL || bytes == NULL) return FALSE;
  *bytes = cc_xml_doc_calculate_size(doc);
  *buffer = new char [ *bytes + 1 ];

  size_t bytesleft = *bytes;
  char * hereptr = *buffer;

// macro to advance buffer pointer and decrement bytesleft count
#define ADVANCE_NUM_BYTES(len)          \
  do { const size_t length = (len);        \
       hereptr += length;               \
       bytesleft -= length; } while (0)

// macro to copy in a string literal and advance pointers
#define ADVANCE_STRING_LITERAL(str)                \
  do { const size_t strlength = (sizeof(str) - 1); \
       strcpy(hereptr, str);        \
       ADVANCE_NUM_BYTES(strlength); } while (0)

// macro to copy in a runtime string and advance pointers
#define ADVANCE_STRING(str)                      \
  do { const size_t strlength = strlen(str);        \
       strcpy(hereptr, str);         \
       ADVANCE_NUM_BYTES(strlength); } while (0)

  // duplicate block, see cc_xml_doc_calculate_size()
  ADVANCE_STRING_LITERAL("<?xml version=\"");
  if (doc->xmlversion) {
    ADVANCE_STRING(doc->xmlversion);
  } else {
    ADVANCE_STRING_LITERAL("1.0");
  }
  ADVANCE_STRING_LITERAL("\" encoding=\"");
  if (doc->xmlencoding) {
    ADVANCE_STRING(doc->xmlencoding);
  } else {
    ADVANCE_STRING_LITERAL("UTF-8");
  }
  ADVANCE_STRING_LITERAL("\"?>\n");

  if (doc->root) {
    ADVANCE_NUM_BYTES(cc_xml_elt_write_to_buffer(doc->root, hereptr, bytesleft, 0, 2));
  }

#undef ADVANCE_STRING
#undef ADVANCE_STRING_LITERAL
#undef ADVANCE_NUM_BYTES

  (*buffer)[*bytes] = '\0';

  return TRUE;
}

SbBool
cc_xml_doc_write_to_file(const cc_xml_doc * doc, const char * path)
{
  assert(doc);
  assert(path);;

  size_t bufsize = 0;
  std::unique_ptr<char[]> buffer;
  {
    char * bufptr = NULL;
    if (!cc_xml_doc_write_to_buffer(doc, bufptr, bufsize)) {
      return FALSE;
    }
    assert(bufptr);
    buffer.reset(bufptr);
  }

  if (bufsize != strlen(buffer.get())) assert(false);
  FILE * fp = NULL;
  if (strcmp(path, "-") == 0)
    fp = stdout;
  else
    fp = fopen(path, "wb");
  if (!fp) return FALSE;

  const size_t written = fwrite(buffer.get(), 1, bufsize, fp);
  const int writeerror = ferror(fp);
  const int closeerror = fp == stdout ? fflush(fp) : fclose(fp);

  return written == bufsize && !writeerror && closeerror == 0;
}

// *************************************************************************

/*!
  Compare document DOM against other document DOM, and return path to first
  difference.  Returns NULL if documents are equal.  To be used mostly for
  testing the XML I/O code.
*/

cc_xml_path *
cc_xml_doc_diff(const cc_xml_doc * COIN_UNUSED_ARG(doc), const cc_xml_doc * COIN_UNUSED_ARG(other))
{
#ifdef DEV_DEBUG
  COIN_STUB();
#endif // DEV_DEBUG
  // FIXME: implement
  return NULL;
}

// In documentp.h
size_t
cc_xml_doc_calculate_size(const cc_xml_doc * doc)
{
  size_t bytes = 0;

// macro to advance a given number of bytes
#define ADVANCE_NUM_BYTES(num) \
  do { bytes += (num); } while (0)

// macro to increment bytecount for string literal
#define ADVANCE_STRING_LITERAL(str) \
  do { bytes += (sizeof(str) - 1); } while (0)

// macro to increment bytecount for runtime string
#define ADVANCE_STRING(str) \
  do { bytes += strlen(str); } while (0)

  // duplicate block, see cc_xml_doc_write_to_buffer()
  ADVANCE_STRING_LITERAL("<?xml version=\"");
  if (doc->xmlversion) {
    ADVANCE_STRING(doc->xmlversion);
  } else {
    ADVANCE_STRING_LITERAL("1.0");
  }
  ADVANCE_STRING_LITERAL("\" encoding=\"");
  if (doc->xmlencoding) {
    ADVANCE_STRING(doc->xmlencoding);
  } else {
    ADVANCE_STRING_LITERAL("UTF-8");
  }
  ADVANCE_STRING_LITERAL("\"?>\n");

  if (doc->root) {
    ADVANCE_NUM_BYTES(cc_xml_elt_calculate_size(doc->root, 0, 2));
  }

#undef ADVANCE_STRING
#undef ADVANCE_STRING_LITERAL
#undef ADVANCE_NUM_BYTES

  return bytes;
}

/*
  Internal function for centralizing the error message generation.
*/

void
cc_xml_doc_handle_parse_error(const cc_xml_doc * doc)
{
  assert(doc);
  assert(doc->parser);

  // Expat 2.9 deprecates the width-dependent accessors. Keep the system
  // Expat path compatible with older versions until its minimum is raised.
#ifdef HAVE_EXPAT
  const uint64_t line = XML_GetCurrentLineNumber(doc->parser);
  const uint64_t column = XML_GetCurrentColumnNumber(doc->parser);
#else
  const uint64_t line = XML_GetCurrentLineNumber64(doc->parser);
  const uint64_t column = XML_GetCurrentColumnNumber64(doc->parser);
#endif

  const char * errormsg = XML_ErrorString(XML_GetErrorCode(doc->parser));

  SbString errorstr;
  errorstr.sprintf("XML parse error, line %" PRIu64 ", column %" PRIu64 ": %s\n", line, column, errormsg);
  fprintf(stderr, "%s", errorstr.getString());
}

/*
*/

void
cc_xml_doc_handle_parse_warning(const cc_xml_doc * doc, const char * message)
{
  assert(doc);
  assert(doc->parser);
  assert(message);

#ifdef HAVE_EXPAT
  const uint64_t line = XML_GetCurrentLineNumber(doc->parser);
  const uint64_t column = XML_GetCurrentColumnNumber(doc->parser);
#else
  const uint64_t line = XML_GetCurrentLineNumber64(doc->parser);
  const uint64_t column = XML_GetCurrentColumnNumber64(doc->parser);
#endif

  SbString errorstr;
  errorstr.sprintf("XML parse warning, line %" PRIu64 ", column %" PRIu64 ": %s\n", line, column, message);
  fprintf(stderr, "%s", errorstr.getString());
}

// *************************************************************************

#ifdef COIN_TEST_SUITE

#include <cstring>
#include <memory>
#include <stdio.h>
#include <Inventor/C/XML/attribute.h>
#include <Inventor/C/XML/element.h>
#include <Inventor/C/XML/parser.h>
#include <Inventor/C/XML/path.h>

namespace {

struct cdata_filter_state {
  int pushes;
  int pops;
  const char * text;
};

cc_xml_filter_choice
cdata_filter_cb(void * userdata, cc_xml_doc *, cc_xml_elt * elt, int pushing)
{
  cdata_filter_state * state = static_cast<cdata_filter_state *>(userdata);
  if (strcmp(cc_xml_elt_get_type(elt), COIN_XML_CDATA_TYPE) == 0) {
    if (pushing) {
      ++state->pushes;
      state->text = cc_xml_elt_get_cdata(elt);
    } else {
      ++state->pops;
    }
  }
  return KEEP;
}

bool
xml_test_strings_equal(const char * lhs, const char * rhs)
{
  if (lhs == NULL || rhs == NULL) return lhs == rhs;
  return strcmp(lhs, rhs) == 0;
}

bool
xml_test_elements_equal(const cc_xml_elt * lhs, const cc_xml_elt * rhs)
{
  if (!xml_test_strings_equal(cc_xml_elt_get_type(lhs),
                              cc_xml_elt_get_type(rhs))) return false;
  if (!xml_test_strings_equal(cc_xml_elt_get_cdata(lhs),
                              cc_xml_elt_get_cdata(rhs))) return false;

  const int numattributes = cc_xml_elt_get_num_attributes(lhs);
  if (numattributes != cc_xml_elt_get_num_attributes(rhs)) return false;
  const cc_xml_attr ** attributes = cc_xml_elt_get_attributes(lhs);
  for (int i = 0; i < numattributes; ++i) {
    const char * name = cc_xml_attr_get_name(attributes[i]);
    const cc_xml_attr * other = cc_xml_elt_get_attribute(rhs, name);
    if (!other) return false;
    if (!xml_test_strings_equal(cc_xml_attr_get_value(attributes[i]),
                                cc_xml_attr_get_value(other))) return false;
  }

  const int numchildren = cc_xml_elt_get_num_children(lhs);
  if (numchildren != cc_xml_elt_get_num_children(rhs)) return false;
  for (int i = 0; i < numchildren; ++i) {
    if (!xml_test_elements_equal(cc_xml_elt_get_child(lhs, i),
                                 cc_xml_elt_get_child(rhs, i))) return false;
  }
  return true;
}

} // namespace

BOOST_AUTO_TEST_CASE(buffer_round_trip_compares_real_dom)
{
  const char * buffer =
"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n"
"<test value=\"one\" compact=\"\">\n"
"  <b>hei</b>\n"
"</test>\n";
  cc_xml_doc * doc1 = cc_xml_read_buffer(buffer);
  BOOST_CHECK_MESSAGE(doc1 != NULL, "cc_xml_doc_read_buffer() failed");

  std::unique_ptr<char[]> buffer2;
  size_t bytecount = 0;
  {
    char * bufptr = NULL;
    cc_xml_doc_write_to_buffer(doc1, bufptr, bytecount);
    buffer2.reset(bufptr);
  }
  BOOST_REQUIRE(buffer2.get() != NULL);
  const char * expected =
"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
"<test value=\"one\" compact=\"\">\n"
"  <b>hei</b>\n"
"</test>\n";
  BOOST_CHECK(bytecount == strlen(expected));
  BOOST_CHECK(strcmp(buffer2.get(), expected) == 0);

  cc_xml_doc * doc2 = cc_xml_read_buffer(buffer2.get());
  BOOST_REQUIRE(doc2 != NULL);
  BOOST_REQUIRE(cc_xml_doc_get_root(doc1) != NULL);
  BOOST_REQUIRE(cc_xml_doc_get_root(doc2) != NULL);
  BOOST_CHECK(xml_test_elements_equal(cc_xml_doc_get_root(doc1),
                                      cc_xml_doc_get_root(doc2)));

  // Negative control: prove that the comparator observes a real DOM change.
  cc_xml_elt_set_attribute_x(cc_xml_doc_get_root(doc2),
    cc_xml_attr_new_from_data("value", "different"));
  BOOST_CHECK(!xml_test_elements_equal(cc_xml_doc_get_root(doc1),
                                       cc_xml_doc_get_root(doc2)));

  // Child data and structure must also participate in the comparison.
  cc_xml_elt_set_attribute_x(cc_xml_doc_get_root(doc2),
    cc_xml_attr_new_from_data("value", "one"));
  BOOST_CHECK(xml_test_elements_equal(cc_xml_doc_get_root(doc1),
                                      cc_xml_doc_get_root(doc2)));
  cc_xml_elt_set_cdata_x(cc_xml_elt_get_child(cc_xml_doc_get_root(doc2), 0),
                         "changed");
  BOOST_CHECK(!xml_test_elements_equal(cc_xml_doc_get_root(doc1),
                                       cc_xml_doc_get_root(doc2)));

  cc_xml_doc_delete_x(doc1);
  cc_xml_doc_delete_x(doc2);
}

BOOST_AUTO_TEST_CASE(write_to_file_reports_io_errors)
{
  cc_xml_doc * doc = cc_xml_doc_new();
  BOOST_REQUIRE(doc != NULL);

  const char * output = "coin_xml_doc_write_file_fixture.xml";
  BOOST_CHECK(cc_xml_doc_write_to_file(doc, output) == TRUE);
  remove(output);

  BOOST_CHECK(cc_xml_doc_write_to_file(doc, ".") == FALSE);
#if defined(__linux__)
  BOOST_CHECK(cc_xml_doc_write_to_file(doc, "/dev/full") == FALSE);
#endif

  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(character_data_is_independent_of_input_chunks)
{
  const char * xml = "<root>  alpha &amp; beta  </root>";
  const char * expected = "  alpha & beta  ";
  const size_t xmllength = strlen(xml);

  cc_xml_doc * whole = cc_xml_read_buffer(xml);
  BOOST_REQUIRE(whole != NULL);
  cc_xml_elt * wholeroot = cc_xml_doc_get_root(whole);
  BOOST_REQUIRE(wholeroot != NULL);
  BOOST_CHECK(cc_xml_elt_get_num_children(wholeroot) == 1);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(wholeroot), expected) == 0);

  cc_xml_doc * chunked = cc_xml_doc_new();
  for (size_t i = 0; i + 1 < xmllength; ++i) {
    BOOST_REQUIRE(cc_xml_doc_parse_buffer_partial_x(chunked, xml + i, 1));
  }
  BOOST_REQUIRE(cc_xml_doc_parse_buffer_partial_done_x(
    chunked, xml + xmllength - 1, 1));

  cc_xml_elt * chunkedroot = cc_xml_doc_get_root(chunked);
  BOOST_REQUIRE(chunkedroot != NULL);
  BOOST_CHECK(cc_xml_elt_get_num_children(chunkedroot) == 1);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(chunkedroot), expected) == 0);

  cc_xml_doc_delete_x(chunked);
  cc_xml_doc_delete_x(whole);
}

BOOST_AUTO_TEST_CASE(character_data_does_not_cross_element_boundaries)
{
  cc_xml_doc * doc = cc_xml_read_buffer("<root>before<child/>after</root>");
  BOOST_REQUIRE(doc != NULL);
  cc_xml_elt * root = cc_xml_doc_get_root(doc);
  BOOST_REQUIRE(root != NULL);
  BOOST_REQUIRE(cc_xml_elt_get_num_children(root) == 3);

  cc_xml_elt * before = cc_xml_elt_get_child(root, 0);
  cc_xml_elt * child = cc_xml_elt_get_child(root, 1);
  cc_xml_elt * after = cc_xml_elt_get_child(root, 2);
  BOOST_CHECK(strcmp(cc_xml_elt_get_type(before), COIN_XML_CDATA_TYPE) == 0);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(before), "before") == 0);
  BOOST_CHECK(strcmp(cc_xml_elt_get_type(child), "child") == 0);
  BOOST_CHECK(strcmp(cc_xml_elt_get_type(after), COIN_XML_CDATA_TYPE) == 0);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(after), "after") == 0);

  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(formatting_whitespace_remains_ignored)
{
  cc_xml_doc * doc = cc_xml_read_buffer("<root>\n  <child/>\n</root>");
  BOOST_REQUIRE(doc != NULL);
  cc_xml_elt * root = cc_xml_doc_get_root(doc);
  BOOST_REQUIRE(root != NULL);
  BOOST_REQUIRE(cc_xml_elt_get_num_children(root) == 1);
  BOOST_CHECK(strcmp(cc_xml_elt_get_type(cc_xml_elt_get_child(root, 0)),
                     "child") == 0);

  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(character_data_filter_observes_coalesced_runs)
{
  const char * xml = "<root>a&amp;b</root>";
  const size_t xmllength = strlen(xml);
  cdata_filter_state state = { 0, 0, NULL };
  cc_xml_doc * doc = cc_xml_doc_new();
  cc_xml_doc_set_filter_cb_x(doc, cdata_filter_cb, &state);

  for (size_t i = 0; i + 1 < xmllength; ++i) {
    BOOST_REQUIRE(cc_xml_doc_parse_buffer_partial_x(doc, xml + i, 1));
  }
  BOOST_REQUIRE(cc_xml_doc_parse_buffer_partial_done_x(
    doc, xml + xmllength - 1, 1));

  BOOST_CHECK(state.pushes == 1);
  BOOST_CHECK(state.pops == 1);
  BOOST_REQUIRE(state.text != NULL);
  BOOST_CHECK(strcmp(state.text, "a&b") == 0);

  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(markup_remains_a_character_data_boundary)
{
  cc_xml_doc * doc = cc_xml_read_buffer(
    "<root>one<?coin test?>two<!-- separator -->three</root>");
  BOOST_REQUIRE(doc != NULL);
  cc_xml_elt * root = cc_xml_doc_get_root(doc);
  BOOST_REQUIRE(root != NULL);
  BOOST_REQUIRE(cc_xml_elt_get_num_children(root) == 3);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(cc_xml_elt_get_child(root, 0)),
                     "one") == 0);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(cc_xml_elt_get_child(root, 1)),
                     "two") == 0);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(cc_xml_elt_get_child(root, 2)),
                     "three") == 0);

  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(empty_cdata_child_serializes_without_null_dereference)
{
  cc_xml_doc * doc = cc_xml_doc_new();
  cc_xml_elt * root = cc_xml_elt_new();
  cc_xml_elt_set_type_x(root, "root");
  cc_xml_doc_set_root_x(doc, root);
  cc_xml_elt * child = cc_xml_elt_new();
  cc_xml_elt_set_type_x(child, COIN_XML_CDATA_TYPE);
  cc_xml_elt_add_child_x(root, child);

  char * buffer = NULL;
  size_t bytes = 0;
  BOOST_REQUIRE(cc_xml_doc_write_to_buffer(doc, &buffer, &bytes));
  BOOST_REQUIRE(buffer != NULL);
  BOOST_CHECK(strcmp(buffer,
                     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                     "<root>\n  <cdata/>\n</root>\n") == 0);
  delete [] buffer;
  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(dom_attribute_ownership)
{
  cc_xml_elt * elt = cc_xml_elt_new();
  cc_xml_attr * original = cc_xml_attr_new_from_data("key", "old");
  cc_xml_elt_set_attribute_x(elt, original);

  cc_xml_attr * replacement = cc_xml_attr_new_from_data("key", "new");
  cc_xml_elt_set_attribute_x(elt, replacement);

  BOOST_CHECK(cc_xml_elt_get_num_attributes(elt) == 1);
  BOOST_CHECK(cc_xml_elt_get_attribute(elt, "key") == original);
  BOOST_CHECK(strcmp(cc_xml_attr_get_value(original), "new") == 0);

  cc_xml_elt_remove_all_attributes_x(elt);
  BOOST_CHECK(cc_xml_elt_get_num_attributes(elt) == 0);
  BOOST_CHECK(cc_xml_elt_get_attribute(elt, "key") == NULL);
  cc_xml_elt_delete_x(elt);
}

BOOST_AUTO_TEST_CASE(dom_child_ownership)
{
  cc_xml_elt * parent = cc_xml_elt_new();
  cc_xml_elt * oldchild = cc_xml_elt_new();
  cc_xml_elt * otherparent = cc_xml_elt_new();
  cc_xml_elt * newchild = cc_xml_elt_new();

  cc_xml_elt_add_child_x(parent, oldchild);
  cc_xml_elt_add_child_x(otherparent, newchild);

  cc_xml_elt_set_parent_x(oldchild, otherparent);
  BOOST_CHECK(cc_xml_elt_get_num_children(parent) == 0);
  BOOST_CHECK(cc_xml_elt_get_parent(oldchild) == otherparent);
  cc_xml_elt_set_parent_x(oldchild, parent);
  BOOST_CHECK(cc_xml_elt_get_num_children(otherparent) == 1);
  BOOST_CHECK(cc_xml_elt_get_parent(oldchild) == parent);
  cc_xml_elt_set_parent_x(oldchild, NULL);
  BOOST_CHECK(cc_xml_elt_get_num_children(parent) == 0);
  BOOST_CHECK(cc_xml_elt_get_parent(oldchild) == NULL);
  cc_xml_elt_add_child_x(parent, oldchild);

  // Failure is transactional: neither child changes owners.
  BOOST_CHECK(!cc_xml_elt_replace_child_x(parent, oldchild, newchild));
  BOOST_CHECK(cc_xml_elt_get_parent(oldchild) == parent);
  BOOST_CHECK(cc_xml_elt_get_parent(newchild) == otherparent);
  BOOST_CHECK(cc_xml_elt_get_child(parent, 0) == oldchild);

  cc_xml_elt_remove_child_x(otherparent, newchild);
  BOOST_CHECK(cc_xml_elt_get_parent(newchild) == NULL);
  BOOST_REQUIRE(cc_xml_elt_replace_child_x(parent, oldchild, newchild));
  BOOST_CHECK(cc_xml_elt_get_parent(oldchild) == NULL);
  BOOST_CHECK(cc_xml_elt_get_parent(newchild) == parent);
  BOOST_CHECK(cc_xml_elt_get_child(parent, 0) == newchild);

  // Adopting an ancestor would create a recursively owned cycle.
  cc_xml_elt_add_child_x(newchild, parent);
  BOOST_CHECK(cc_xml_elt_get_parent(parent) == NULL);
  BOOST_CHECK(cc_xml_elt_get_num_children(newchild) == 0);

  cc_xml_elt_delete_x(oldchild);
  cc_xml_elt_delete_x(otherparent);
  cc_xml_elt_delete_x(parent);
}

BOOST_AUTO_TEST_CASE(dom_root_ownership)
{
  cc_xml_doc * doc = cc_xml_doc_new();
  cc_xml_elt * root = cc_xml_elt_new();
  cc_xml_doc_set_root_x(doc, root);
  cc_xml_doc_set_current_x(doc, root);
  BOOST_CHECK(cc_xml_doc_get_root(doc) == root);

  cc_xml_elt * released = cc_xml_doc_release_root_x(doc);
  BOOST_CHECK(released == root);
  BOOST_CHECK(cc_xml_doc_get_root(doc) == NULL);
  BOOST_CHECK(cc_xml_doc_get_current(doc) == NULL);
  BOOST_CHECK(cc_xml_doc_release_root_x(doc) == NULL);

  cc_xml_doc_delete_x(doc);
  cc_xml_elt_delete_x(released);

  // Replacing an attached root deletes the old tree; releasing preserves it.
  doc = cc_xml_doc_new();
  root = cc_xml_elt_new();
  cc_xml_doc_set_root_x(doc, root);
  cc_xml_doc_set_current_x(doc, root);
  cc_xml_elt * replacement = cc_xml_elt_new();
  cc_xml_doc_set_root_x(doc, replacement);
  BOOST_CHECK(cc_xml_doc_get_root(doc) == replacement);
  BOOST_CHECK(cc_xml_doc_get_current(doc) == NULL);
  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(write_escapes_character_data_and_attributes)
{
  const char * attributevalue = "a&b<c>d\"e'f\t\n\r";
  const char * characterdata = "x&y<z>q\"'";

  cc_xml_doc * doc = cc_xml_doc_new();
  cc_xml_elt * root = cc_xml_elt_new_from_data("root", NULL);
  cc_xml_elt_set_attribute_x(
    root, cc_xml_attr_new_from_data("value", attributevalue));
  cc_xml_elt_set_cdata_x(root, characterdata);
  cc_xml_doc_set_root_x(doc, root);

  char * buffer = NULL;
  size_t bytecount = 0;
  BOOST_REQUIRE(cc_xml_doc_write_to_buffer(doc, buffer, bytecount));

  const char * expected =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<root value=\"a&amp;b&lt;c&gt;d&quot;e&apos;f&#x9;&#xA;&#xD;\">"
    "x&amp;y&lt;z&gt;q\"'</root>\n";
  BOOST_CHECK(strcmp(buffer, expected) == 0);
  BOOST_CHECK(bytecount == strlen(expected));

  cc_xml_doc * parsed = cc_xml_read_buffer(buffer);
  BOOST_REQUIRE(parsed != NULL);
  cc_xml_elt * parsedroot = cc_xml_doc_get_root(parsed);
  cc_xml_attr * parsedattr = cc_xml_elt_get_attribute(parsedroot, "value");
  BOOST_REQUIRE(parsedattr != NULL);
  BOOST_CHECK(strcmp(cc_xml_attr_get_value(parsedattr), attributevalue) == 0);

  char parseddata[32];
  size_t parsedlength = 0;
  const int numchildren = cc_xml_elt_get_num_children(parsedroot);
  for (int i = 0; i < numchildren; ++i) {
    cc_xml_elt * child = cc_xml_elt_get_child(parsedroot, i);
    BOOST_REQUIRE(strcmp(cc_xml_elt_get_type(child),
                         COIN_XML_CDATA_TYPE) == 0);
    const char * childdata = cc_xml_elt_get_cdata(child);
    const size_t childlength = strlen(childdata);
    BOOST_REQUIRE(parsedlength + childlength < sizeof(parseddata));
    memcpy(parseddata + parsedlength, childdata, childlength);
    parsedlength += childlength;
  }
  parseddata[parsedlength] = '\0';
  BOOST_CHECK(strcmp(parseddata, characterdata) == 0);

  delete [] buffer;
  cc_xml_doc_delete_x(parsed);
  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(write_escapes_text_carriage_return)
{
  cc_xml_doc * doc = cc_xml_doc_new();
  cc_xml_elt * root = cc_xml_elt_new_from_data("root", NULL);
  cc_xml_elt_set_cdata_x(root, "a\rb");
  cc_xml_doc_set_root_x(doc, root);

  char * buffer = NULL;
  size_t bytecount = 0;
  BOOST_REQUIRE(cc_xml_doc_write_to_buffer(doc, buffer, bytecount));
  const char * expected =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<root>a&#xD;b</root>\n";
  BOOST_CHECK(strcmp(buffer, expected) == 0);
  BOOST_CHECK(bytecount == strlen(expected));

  delete [] buffer;
  cc_xml_doc_delete_x(doc);
}

BOOST_AUTO_TEST_CASE(integer_format_round_trip)
{
  cc_xml_elt * number = cc_xml_elt_new_from_data(COIN_XML_CDATA_TYPE, NULL);

  uint64_t uint64value = 0;
  cc_xml_elt_set_uint64_x(number, UINT64_MAX);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(number),
                     "18446744073709551615") == 0);
  BOOST_CHECK(cc_xml_elt_get_uint64(number, &uint64value));
  BOOST_CHECK(uint64value == UINT64_MAX);

  int64_t int64value = 0;
  cc_xml_elt_set_int64_x(number, INT64_MIN);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(number),
                     "-9223372036854775808") == 0);
  BOOST_CHECK(cc_xml_elt_get_int64(number, &int64value));
  BOOST_CHECK(int64value == INT64_MIN);

  uint32_t uint32value = 0;
  cc_xml_elt_set_uint32_x(number, UINT32_MAX);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(number), "4294967295") == 0);
  BOOST_CHECK(cc_xml_elt_get_uint32(number, &uint32value));
  BOOST_CHECK(uint32value == UINT32_MAX);

  int32_t int32value = 0;
  cc_xml_elt_set_int32_x(number, INT32_MIN);
  BOOST_CHECK(strcmp(cc_xml_elt_get_cdata(number), "-2147483648") == 0);
  BOOST_CHECK(cc_xml_elt_get_int32(number, &int32value));
  BOOST_CHECK(int32value == INT32_MIN);

  cc_xml_elt_delete_x(number);
}

#endif // !COIN_TEST_SUITE
