//
// Copyright 2015 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// FindSymbolNode.h:
//     Utility for finding a symbol node inside an AST tree.

#ifndef COMPILER_TRANSLATOR_TREEUTIL_FINDSYMBOLNODE_H_
#define COMPILER_TRANSLATOR_TREEUTIL_FINDSYMBOLNODE_H_

#include "compiler/translator/BaseTypes.h"

namespace sh
{

class ImmutableString;
class TIntermNode;
class TIntermSymbol;

const TIntermSymbol *FindSymbolNode(TIntermNode *root, const ImmutableString &symbolName);

// Restricts the search to symbols whose storage qualifier matches |qualifier|.  This is needed when
// looking up a global variable by a user-defined name, since a function-local declaration may
// otherwise shadow it.
const TIntermSymbol *FindSymbolNode(TIntermNode *root,
                                    const ImmutableString &symbolName,
                                    TQualifier qualifier);

}  // namespace sh

#endif  // COMPILER_TRANSLATOR_TREEUTIL_FINDSYMBOLNODE_H_
