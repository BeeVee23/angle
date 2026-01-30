// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// A helper to validate the rules of IR.  This is useful particularly to be run after
// transformations, to ensure they generate valid IR.
//
// TODO(http://anglebug.com/349994211): to validate:
//
//   - Every ID must be present in the respective map.
//   - Every variable must be defined somewhere, either in global block or in a block.
//   - Every accessed variable must be declared in an accessible block.
//   - Branches must have the appropriate targets set (merge, trueblock for if, etc).
//   - No branches inside a block, every block ends in branch. (i.e. no dead code)
//   - For merge blocks that have an input, the branch instruction of blocks that jump to it have an
//     output.
//   - No identical types with different IDs.
//   - If there's a cached "has side effect", that it's correct.
//   - Validate that ImageType fields are valid in combination with ImageDimension
//   - No operations should have entirely constant arguments, that should be folded (and
//     transformations shouldn't retintroduce it)
//   - Catch misuse of built-in names.
//   - Precision is not applied to types that don't are not applicable.  It _is_ applied to types
//     that are applicable (including uniforms and samplers for example).  Needs to work to make
//     sure precision is always assigned.
//   - Case values are always ConstantId (int/uint only too?)
//   - Variables are Pointers
//   - Pointers only valid in the right arg of load/store/access/call
//   - Loop blocks ends in the appropriate instructions.
//   - Do blocks end in DoLoop (unless already terminated by something else, like Return)
//   - If condition is a bool.
//   - Maximum one default case for Switch instructions.
//   - No pointer->pointer type.
//   - Interface variables with NameSource::Internal are unique.
//   - NameSource::Internal names don't start with the user and temporary name prefixes (_u, t and f
//     respectively).
//   - Interface variables with NameSource::ShaderInterface are unique.
//   - NameSource::ShaderInterface and NameSource::Internal are never found inside body
//   - blocks, those should always be Temporary.
//   - No identity swizzles.
//   - Type matches?
//   - Block inputs have MergeInput opcode, nothing else has that opcode.
//   - Block inputs are not pointers.  AST-ifier does not handle that.
//   - Whatever else is in the AST validation currently.
//   - Validate built-ins that accept an out or inout parameter, that the corresponding parameter is
//     passed a Pointer at the call site.  For that matter, do the same for user function calls too.
//   - Check for invalid texture* combinations, like non-shadow samplers with TextureCompare ops, or
//     is_proj is false for cubemaps.
//   - Check that function parameter variables don't have an initializer.
//   - Check that returned values from functions match the type of the function's return value.
//   - Validate that if there's a merge variable in an if block, both true and false blocks exist
//     and they both end in a Merge with an ID.  (Technically, we should be able to also support one
//     block being merge and the other discard/return/break/continue, but no such code can be
//     generated right now).
use crate::ir::*;
pub fn validate_ir(ir: &IR) {
    let mut validator = Validator::new(ir);
    validator.validate();
    if validator.get_validation_errors().len() > 0 {
        panic!("Internal error: IR validation errors!");
    }
}

// Validator takes a reference of IR object, and its' lifetime is the same as the lifetime of IR
// object
struct Validator<'a> {
    errors: Vec<String>,
    ir: &'a IR,
}

impl<'a> Validator<'a> {
    pub fn new(ir: &'a IR) -> Validator<'a> {
        Validator { errors: Vec::new(), ir }
    }

    // append validation error message
    fn on_error(&mut self, error: String) {
        self.errors.push(error);
    }

    // return a reference to all validation error messages
    fn get_validation_errors(&mut self) -> &Vec<String> {
        &self.errors
    }

    // validation entry point
    fn validate(&mut self) {
        self.validate_all_ids_are_present()
    }

    fn validate_all_ids_are_present(&mut self) {
        self.validate_all_ids_are_present_in_ir_meta();
        self.validate_all_ids_are_present_in_ir_function_entries();
    }

    fn validate_all_ids_are_present_in_ir_meta(&mut self) {
        // validate constants type_id
        let max_type_id = self.ir.meta.all_types().len() as u32;
        for (constant_index, constant) in self.ir.meta.all_constants().iter().enumerate() {
            if constant.type_id.id >= max_type_id {
                self.on_error(format!(
                    "constant {constant_index} uses invalid type {}",
                    constant.type_id.id
                ));
            }
        }
        // validate variables type_id
        for (variable_index, variable) in self.ir.meta.all_variables().iter().enumerate() {
            if variable.type_id.id >= max_type_id {
                self.on_error(format!(
                    "variable {variable_index} uses invalid type {}",
                    variable.type_id.id
                ));
            }
        }
        // validate function return type_id
        for (function_index, function) in self.ir.meta.all_functions().iter().enumerate() {
            if function.return_type_id.id >= max_type_id {
                self.on_error(format!(
                    "function {function_index} uses invalid return type {}",
                    function.return_type_id.id
                ));
            }
        }

        // Validate global_variables have valid variable_id
        let max_variable_id = self.ir.meta.all_variables().len() as u32;
        for (global_variable_index, global_variable) in
            self.ir.meta.all_global_variables().iter().enumerate()
        {
            if global_variable.id >= max_variable_id {
                self.on_error(format!(
                    "global_variable {global_variable_index} uses invalid variable id {}",
                    global_variable.id
                ));
            }
        }

        // validate variables_pending_zero_initialization have valid variable_id
        for (variable_pending_zero_initialization_index, variable_id) in
            self.ir.meta.get_variables_pending_zero_initialization().iter().enumerate()
        {
            if variable_id.id >= max_variable_id {
                self.on_error(format!("variable_pending_zero_initialization {variable_pending_zero_initialization_index} uses invalid variable id {}", variable_id.id));
            }
        }
    }

    fn validate_all_ids_are_present_in_ir_function_entries(&mut self) {
        for block in &self.ir.function_entries {
            if let Some(valid_block) = block {
                self.validate_all_ids_are_present_in_block(&valid_block);
            }
        }
    }

    // TODO
    // Write a helper function that walks through blocks and instructions in them once and
    // collect all information needed for validations

    fn validate_all_ids_are_present_in_block(&mut self, block: &Block) {
        // validate block variables
        let max_variable_id = self.ir.meta.all_variables().len() as u32;
        for variable in &block.variables {
            if variable.id >= max_variable_id {
                self.on_error(format!("invalid variable id {}", variable.id));
            }
        }
        // validate input
        if let Some(valid_input) = block.input {
            self.validate_typed_register_id(&valid_input);
        }
        // validate instructions
        for instruction in &block.instructions {
            let (opcode, result) = instruction.get_op_and_result(&self.ir.meta);
            self.validate_instruction_op_code_typed_id_parameters(opcode);
            if let Some(instruction_result) = result {
                self.validate_typed_register_id(&instruction_result);
            }
        }
        // validate merge_block
        if let Some(valid_merge_block) = &block.merge_block {
            self.validate_all_ids_are_present_in_block(valid_merge_block.as_ref());
        }
        // validate loop_condition
        if let Some(valid_loop_condition) = &block.loop_condition {
            self.validate_all_ids_are_present_in_block(valid_loop_condition.as_ref());
        }
        // validate block1
        if let Some(valid_block1) = &block.block1 {
            self.validate_all_ids_are_present_in_block(valid_block1.as_ref());
        }
        // validate block2
        if let Some(valid_block2) = &block.block2 {
            self.validate_all_ids_are_present_in_block(valid_block2.as_ref());
        }
        // validate case_blocks
        for case_block in &block.case_blocks {
            self.validate_all_ids_are_present_in_block(&case_block);
        }
    }

    // Validate TypedId OpCode parameters
    fn validate_instruction_op_code_typed_id_parameters(&mut self, op_code: &OpCode) {
        match op_code {
            // OpCode that does not take any parameters: do nothing
            OpCode::MergeInput
            | OpCode::Discard
            | OpCode::Break
            | OpCode::Continue
            | OpCode::Passthrough
            | OpCode::NextBlock
            | OpCode::Loop
            | OpCode::DoLoop
            | OpCode::Return(None)
            | OpCode::Merge(None) => (),
            // OpCode that takes in Vec<TypedId> params, verify Vec<TypedId> params
            OpCode::Call(_, params)
            | OpCode::ConstructVectorFromMultiple(params)
            | OpCode::ConstructMatrixFromMultiple(params)
            | OpCode::ConstructStruct(params)
            | OpCode::ConstructArray(params)
            | OpCode::BuiltIn(_, params) => {
                for param in params {
                    self.validate_typed_id(param);
                }
            }
            // OpCode that takes in TypedId params, verify TypedId
            OpCode::Return(Some(id))
            | OpCode::Merge(Some(id))
            | OpCode::If(id)
            | OpCode::LoopIf(id)
            | OpCode::Switch(id, _)
            | OpCode::ExtractVectorComponent(id, _)
            | OpCode::ExtractVectorComponentMulti(id, _)
            | OpCode::ExtractStructField(id, _)
            | OpCode::ConstructScalarFromScalar(id)
            | OpCode::ConstructVectorFromScalar(id)
            | OpCode::ConstructMatrixFromScalar(id)
            | OpCode::ConstructMatrixFromMatrix(id)
            | OpCode::AccessVectorComponent(id, _)
            | OpCode::AccessVectorComponentMulti(id, _)
            | OpCode::AccessStructField(id, _)
            | OpCode::Load(id)
            | OpCode::Alias(id)
            | OpCode::Unary(_, id) => {
                self.validate_typed_id(id);
            }
            // OpCode that takes two TypedId, verify both TypedId
            OpCode::ExtractVectorComponentDynamic(lhs, rhs)
            | OpCode::ExtractMatrixColumn(lhs, rhs)
            | OpCode::ExtractArrayElement(lhs, rhs)
            | OpCode::AccessVectorComponentDynamic(lhs, rhs)
            | OpCode::AccessMatrixColumn(lhs, rhs)
            | OpCode::AccessArrayElement(lhs, rhs)
            | OpCode::Store(lhs, rhs)
            | OpCode::Binary(_, lhs, rhs) => {
                self.validate_typed_id(lhs);
                self.validate_typed_id(rhs);
            }
            // OpCode that takes compound TypedId
            OpCode::Texture(texture_op, sampler, coord) => {
                self.validate_typed_id(sampler);
                self.validate_typed_id(coord);
                match texture_op {
                    TextureOpCode::Implicit { is_proj: _, offset }
                    | TextureOpCode::Gather { offset } => {
                        if let Some(valid_offset) = offset {
                            self.validate_typed_id(valid_offset);
                        }
                    }
                    TextureOpCode::Compare { compare } => {
                        self.validate_typed_id(compare);
                    }
                    TextureOpCode::Lod { is_proj: _, lod, offset } => {
                        self.validate_typed_id(lod);
                        if let Some(valid_offset) = offset {
                            self.validate_typed_id(valid_offset);
                        }
                    }
                    TextureOpCode::CompareLod { compare, lod } => {
                        self.validate_typed_id(compare);
                        self.validate_typed_id(lod);
                    }
                    TextureOpCode::Bias { is_proj: _, bias, offset } => {
                        self.validate_typed_id(bias);
                        if let Some(valid_offset) = offset {
                            self.validate_typed_id(valid_offset);
                        }
                    }
                    TextureOpCode::CompareBias { compare, bias } => {
                        self.validate_typed_id(compare);
                        self.validate_typed_id(bias);
                    }
                    TextureOpCode::Grad { is_proj: _, dx, dy, offset } => {
                        self.validate_typed_id(dx);
                        self.validate_typed_id(dy);
                        if let Some(valid_offset) = offset {
                            self.validate_typed_id(valid_offset);
                        }
                    }
                    TextureOpCode::GatherComponent { component, offset } => {
                        self.validate_typed_id(component);
                        if let Some(valid_offset) = offset {
                            self.validate_typed_id(valid_offset);
                        }
                    }
                    TextureOpCode::GatherRef { refz, offset } => {
                        self.validate_typed_id(refz);
                        if let Some(valid_offset) = offset {
                            self.validate_typed_id(valid_offset);
                        }
                    }
                }
            }
        };
    }

    fn validate_typed_register_id(&mut self, result: &TypedRegisterId) {
        let max_register_id = self.ir.meta.all_instruction_registers().len() as u32;
        let max_type_id = self.ir.meta.all_types().len() as u32;
        if result.id.id >= max_register_id {
            self.on_error(format!("instruction result has invalid RegisterId {}", result.id.id));
        }
        if result.type_id.id >= max_type_id {
            self.on_error(format!("instruction result has invalid TypeId {}", result.type_id.id));
        }
    }

    fn validate_typed_id(&mut self, typed_id: &TypedId) {
        let all_instruction_registers = self.ir.meta.all_instruction_registers().len() as u32;
        let max_constant_id = self.ir.meta.all_constants().len() as u32;
        let max_variable_id = self.ir.meta.all_variables().len() as u32;
        match typed_id.id {
            Id::Register(_) => {
                if typed_id.type_id.id >= all_instruction_registers {
                    self.on_error(format!("invalid register id {}", typed_id.type_id.id));
                }
            }
            Id::Constant(_) => {
                if typed_id.type_id.id >= max_constant_id {
                    self.on_error(format!("invalid constant id {}", typed_id.type_id.id));
                }
            }
            Id::Variable(_) => {
                if typed_id.type_id.id >= max_variable_id {
                    self.on_error(format!("invalid variable id {}", typed_id.type_id.id));
                }
            }
        }
    }
}
