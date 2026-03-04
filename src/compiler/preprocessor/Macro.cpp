//
// Copyright 2011 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/preprocessor/Macro.h"

#include "common/angleutils.h"
#include "compiler/preprocessor/Token.h"

namespace angle
{

namespace pp
{

Macro::Macro() : predefined(false), disabled(false), expansionCount(0), type(kTypeObj) {}

Macro::~Macro() {}

bool Macro::equals(const Macro &other) const
{
    return (type == other.type) && (name == other.name) && (parameters == other.parameters) &&
           (replacements == other.replacements);
}

void PredefineMacro(MacroSet *macroSet, const char *name, int value)
{
    Token token;
    token.type = Token::CONST_INT;
    token.text = ToString(value);

    std::shared_ptr<Macro> macro = std::make_shared<Macro>();
    macro->predefined            = true;
    macro->type                  = Macro::kTypeObj;
    macro->replacements.push_back(token);

    // First try to find the macro and update it in-place.
    auto it = macroSet->find(name);
    if (it != macroSet->end())
    {
        // To avoid creating a temporary string for the macro name, use the string that's already
        // in the map as the key.
        macro->name = it->first;
        it->second  = macro;
    }
    else
    {
        // The macro was not found, so a new string for the name must be created.
        std::string nameStr(name);
        macro->name       = nameStr;
        (*macroSet)[nameStr] = macro;
    }
}

}  // namespace pp

}  // namespace angle
