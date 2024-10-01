# ANGLE IR

## Background

The ANGLE translator was originally based on an old fork of glslang.
While it has diverged significantly from that project, the core AST (Abstract Syntax Tree) design of
glslang has remained in the ANGLE translator.
In time, ANGLE has accumulated numerous AST transformations, which have gotten more complex over
time as more and more corner case bugs were discovered by users, security researchers and fuzzers.
The ANGLE IR was created to step away from this situation by providing a more easily malleable
intermediate representation of the input GLSL.

Currently, the ANGLE IR is experimental, and conditional to a build option.
It is created during parse, but is soon turned back into AST for the existing transformations to
use, although a dozen transformations are immediately made obsolete.
Over time, we intend to port the rest of the compilation steps to use the IR directly, leading to
generating the output directly from the IR.
Simultaneously, once the IR is no longer optional, the parse step can also be simplified not to
create an AST (which it currently does for validation purposes).

## Overview

The ANGLE IR is written in Rust and can be found in [src/compiler/translator/ir/src/](../src):

* [ir.rs](../src/ir.rs): The data structure of the IR can be found in this file, such as the various
  ids, type information, variable information, opcodes, control flow blocks, the IR metadata and
  finally the IR itself.
* [debug.rs](../src/debug.rs): Provides debug utils, mainly to dump the IR in a readable format.
* [validator.rs](../src/validator.rs): Provides internal validation.
* [instruction.rs](../src/instruction.rs): Provides helpers to create an instruction, including
  deriving precision from operands, constant folding etc.
* [builder.rs](../src/builder.rs): Used during parse to create the IR.
* [traverser.rs](../src/traverser.rs): Provides utilities to visit or transform the IR.
* [transform/](../src/transform/): The set of transformations that can be applied to the IR can be
  found here.
* [output/](../src/output/): Output generators are placed here.
* [ast.rs](../src/ast.rs): Helper to generate an AST out of the IR.  This is currently used to
  actually generate the legacy AST, but can also be used to generate GLSL, WGSL, etc that are
  text-based outputs.
* [compile.rs](../src/compile.rs): Final orchestrator of the compilation process, deciding which
  transformations to apply and what output to generate.

## IR Basics

TODO: what are ids, types, variables, constants and functions

## IR Control Flow

TODO: Show how different CF blocks work, show debug output and annotate

## Transformations

TODO: People will want to write transformations, so make this comprehensive
