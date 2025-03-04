//
// Copyright 2012 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#ifndef COMPILER_PREPROCESSOR_MACRO_H_
#define COMPILER_PREPROCESSOR_MACRO_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "absl/container/flat_hash_map.h"

namespace angle
{

namespace pp
{

struct Token;

struct Macro
{
    enum Type
    {
        kTypeObj,
        kTypeFunc
    };
    typedef std::vector<std::string_view> Parameters;
    typedef std::vector<Token> Replacements;

    Macro();
    ~Macro();
    bool equals(const Macro &other) const;

    bool predefined;
    mutable bool disabled;
    mutable int expansionCount;

    Type type;
    std::string_view name;
    Parameters parameters;
    Replacements replacements;
};

typedef absl::flat_hash_map<std::string_view, std::shared_ptr<Macro>> MacroSet;

void PredefineMacro(MacroSet *macroSet,
                    const std::string_view &name,
                    const std::string_view &value);

}  // namespace pp

}  // namespace angle

#endif  // COMPILER_PREPROCESSOR_MACRO_H_
