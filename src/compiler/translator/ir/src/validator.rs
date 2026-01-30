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

pub use internal::*;

#[cfg(not(debug_assertions))]
mod internal {
    use crate::ir::*;
    pub fn validate_ir(_ir: &IR) {}
}

#[cfg(debug_assertions)]
mod internal {
    use crate::debug;
    use crate::ir::*;
    use std::fmt::Write;
    pub fn validate_ir(ir: &IR) {
        let mut validator = Validator::new(ir);
        validator.validate();
    }

    // Validator takes a reference of IR object, and its' lifetime is the same as the lifetime of IR
    // object
    struct Validator<'a> {
        ir: &'a IR,
        max_type_id: u32,
        max_variable_id: u32,
        max_constant_id: u32,
        max_register_id: u32,
    }

    impl<'a> Validator<'a> {
        // Validator constructor
        fn new(ir: &'a IR) -> Validator<'a> {
            Validator {
                ir: ir,
                max_type_id: ir.meta.all_types().len() as u32,
                max_variable_id: ir.meta.all_variables().len() as u32,
                max_constant_id: ir.meta.all_constants().len() as u32,
                max_register_id: ir.meta.all_instruction_registers().len() as u32,
            }
        }

        // ANGLE IR validation entry point
        fn validate(&mut self) {
            self.validate_all_ids_are_present();
        }

        fn validate_all_ids_are_present(&mut self) {
            self.validate_all_ids_are_present_in_ir_meta();
            self.validate_all_ids_are_present_in_ir_function_entries();
        }

        fn validate_all_ids_are_present_in_ir_meta(&mut self) {
            // validate IRMeta.constants
            for (constant_index, constant) in self.ir.meta.all_constants().iter().enumerate() {
                if let Some(constant_member_id_validation_error) =
                    self.validate_all_ids_in_a_constant_are_present(constant)
                {
                    println!(
                        "invalid constant {constant_index} found in IRMeta: {constant_member_id_validation_error}"
                    );
                    self.dump_invalid_ir_and_panic();
                }
            }
            // validate IRMeta.variables
            for (variable_index, variable) in self.ir.meta.all_variables().iter().enumerate() {
                if let Some(variable_members_id_validation_error) =
                    self.validate_all_ids_in_a_variable_are_present(variable)
                {
                    println!(
                        "invalid variable {variable_index} found in IRMeta: {variable_members_id_validation_error}"
                    );
                    self.dump_invalid_ir_and_panic();
                }
            }
            // validate IRMeta.functions
            for (function_index, function) in self.ir.meta.all_functions().iter().enumerate() {
                if let Some(function_members_id_validation_error) =
                    self.validate_all_ids_in_a_function_are_present(function)
                {
                    println!(
                        "invalid function {function_index} found in IRMeta: {function_members_id_validation_error}"
                    );
                    self.dump_invalid_ir_and_panic();
                }
            }

            // Validate IRMeta.global_variables
            for (global_variable_index, global_variable) in
                self.ir.meta.all_global_variables().iter().enumerate()
            {
                if global_variable.id >= self.max_variable_id {
                    println!(
                        "invalid IRMeta: global_variable {global_variable_index} uses invalid variable id {}",
                        global_variable.id
                    );
                    self.dump_invalid_ir_and_panic();
                }
            }

            // validate IRMeta.variables_pending_zero_initialization
            for (variable_pending_zero_initialization_index, variable_id) in
                self.ir.meta.get_variables_pending_zero_initialization().iter().enumerate()
            {
                if variable_id.id >= self.max_variable_id {
                    println!(
                        "invalid IRMeta: variable_pending_zero_initialization {variable_pending_zero_initialization_index} uses invalid variable id {}",
                        variable_id.id
                    );
                    self.dump_invalid_ir_and_panic();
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

        // Helper function to check Constant member type_id is valid
        // If type_id is invalid, return the error message
        // If type_id is valid, return None
        fn validate_all_ids_in_a_constant_are_present(
            &self,
            constant: &Constant,
        ) -> Option<String> {
            let mut constant_member_id_validation_result: Option<String> = None;
            if constant.type_id.id >= self.max_type_id {
                let constant_member_id_validation_result_ref =
                    constant_member_id_validation_result.get_or_insert_with(String::new);
                let _ = write!(
                    constant_member_id_validation_result_ref,
                    " constant type_id is invalid: {}",
                    constant.type_id.id
                );
            }
            constant_member_id_validation_result
        }

        // Helper function to check Variable members type_id, initializer are valid
        // If either type_id or initializer is invalid, append the error message to the returned
        // result If both type_id and initializer are valid, return None
        fn validate_all_ids_in_a_variable_are_present(
            &self,
            variable: &Variable,
        ) -> Option<String> {
            let mut variable_member_id_validation_result: Option<String> = None;
            // Check type_id
            if variable.type_id.id >= self.max_type_id {
                let variable_member_id_validation_result_ref =
                    variable_member_id_validation_result.get_or_insert_with(String::new);
                let _ = write!(
                    variable_member_id_validation_result_ref,
                    " variable type_id is invalid: {}",
                    variable.type_id.id
                );
            }
            // Check initializer
            if let Some(valid_initializer) = variable.initializer {
                if valid_initializer.id >= self.max_constant_id {
                    let variable_member_id_validation_result_ref =
                        variable_member_id_validation_result.get_or_insert_with(String::new);
                    let _ = write!(
                        variable_member_id_validation_result_ref,
                        " variable constant initializer is invalid: {}",
                        valid_initializer.id
                    );
                }
            }
            variable_member_id_validation_result
        }

        // Helper function to check Function members return_type_id, params are valid
        // If either return_type_id or params is invalid, append the error messages to the returned
        // result If both return_type_id and params is valid, return None
        fn validate_all_ids_in_a_function_are_present(
            &self,
            function: &Function,
        ) -> Option<String> {
            let mut function_member_id_validation_result: Option<String> = None;
            // Check return type
            if function.return_type_id.id >= self.max_type_id {
                let function_member_id_validation_result_ref =
                    function_member_id_validation_result.get_or_insert_with(String::new);
                let _ = write!(
                    function_member_id_validation_result_ref,
                    " invalid function return type: {}",
                    function.return_type_id.id
                );
            }

            // Check function parameters
            for param in &function.params {
                if param.variable_id.id >= self.max_variable_id {
                    let function_member_id_validation_result_ref =
                        function_member_id_validation_result.get_or_insert_with(String::new);
                    let _ = write!(
                        function_member_id_validation_result_ref,
                        " invalid function parameter: {}",
                        param.variable_id.id
                    );
                }
            }
            function_member_id_validation_result
        }

        // TODO yuxinhu@google.com
        // Write a helper function that walks through a block once and collect all information
        // needed for validations

        fn validate_all_ids_are_present_in_block(&mut self, block: &Block) {
            // validate block variables
            for variable in &block.variables {
                if variable.id >= self.max_variable_id {
                    println!("invalid variable id {} found in block variabls", variable.id);
                    self.dump_invalid_ir_and_panic();
                }
            }
            // validate input
            if let Some(valid_input) = block.input {
                if let Some(block_input_validate_error) =
                    self.validate_typed_register_id(&valid_input)
                {
                    println!("invalid block input found: {block_input_validate_error}");
                    self.dump_invalid_ir_and_panic();
                }
            }
            // validate instructions
            for instruction in &block.instructions {
                let (opcode, result) = instruction.get_op_and_result(&self.ir.meta);
                self.validate_instruction_op_code_typed_id_parameters(opcode);
                if let Some(instruction_result) = result {
                    if let Some(instruction_result_validation_error) =
                        self.validate_typed_register_id(&instruction_result)
                    {
                        println!(
                            "invalid block {:?} instruction result: {instruction_result_validation_error}",
                            opcode
                        );
                        self.dump_invalid_ir_and_panic();
                    }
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

        // Validate OpCode parameters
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
                        let param_validate_result = self.validate_typed_id(param);
                        if let Some(param_validate_error) = param_validate_result {
                            println!("invalid {:?} instruction: {param_validate_error}", op_code);
                            self.dump_invalid_ir_and_panic();
                        }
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
                    let id_validate_result = self.validate_typed_id(id);
                    if let Some(id_validate_error) = id_validate_result {
                        println!("invalid {:?} instruction: {id_validate_error}", op_code);
                        self.dump_invalid_ir_and_panic();
                    }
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
                    let lhs_validate_result = self.validate_typed_id(lhs);
                    let rhs_validate_result = self.validate_typed_id(rhs);
                    if let Some(lhs_validate_error) = lhs_validate_result {
                        println!("invalid {:?} instruction: {lhs_validate_error}", op_code);
                        self.dump_invalid_ir_and_panic();
                    }
                    if let Some(rhs_validate_error) = rhs_validate_result {
                        println!("invalid {:?} instruction: {rhs_validate_error}", op_code);
                        self.dump_invalid_ir_and_panic();
                    }
                }
                // OpCode that takes Another OpCode (texture_op) as Parameter
                OpCode::Texture(texture_op, sampler, coord) => {
                    if let Some(sampler_validate_error) = self.validate_typed_id(sampler) {
                        println!("invalid {:?} instruction: {sampler_validate_error}", texture_op);
                        self.dump_invalid_ir_and_panic();
                    }
                    if let Some(coord_validate_error) = self.validate_typed_id(coord) {
                        println!("invalid {:?} instruction: {coord_validate_error}", texture_op);
                        self.dump_invalid_ir_and_panic();
                    }
                    match texture_op {
                        TextureOpCode::Implicit { is_proj: _, offset }
                        | TextureOpCode::Gather { offset } => {
                            if let Some(valid_offset) = offset {
                                if let Some(offset_validate_error) =
                                    self.validate_typed_id(valid_offset)
                                {
                                    println!(
                                        "invalid {:?} instruction: {offset_validate_error}",
                                        texture_op
                                    );
                                    self.dump_invalid_ir_and_panic();
                                }
                            }
                        }
                        TextureOpCode::Compare { compare } => {
                            if let Some(compare_validate_error) = self.validate_typed_id(compare) {
                                println!(
                                    "invalid {:?} instruction: {compare_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                        }
                        TextureOpCode::Lod { is_proj: _, lod, offset } => {
                            if let Some(lod_validate_error) = self.validate_typed_id(lod) {
                                println!(
                                    "invalid {:?} instruction: {lod_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }

                            if let Some(valid_offset) = offset {
                                if let Some(offset_validate_error) =
                                    self.validate_typed_id(valid_offset)
                                {
                                    println!(
                                        "invalid {:?} instruction: {offset_validate_error}",
                                        texture_op
                                    );
                                    self.dump_invalid_ir_and_panic();
                                }
                            }
                        }
                        TextureOpCode::CompareLod { compare, lod } => {
                            if let Some(compare_validate_error) = self.validate_typed_id(compare) {
                                println!(
                                    "invalid {:?} instruction: {compare_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                            if let Some(lod_validate_error) = self.validate_typed_id(lod) {
                                println!(
                                    "invalid {:?} instruction: {lod_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                        }
                        TextureOpCode::Bias { is_proj: _, bias, offset } => {
                            if let Some(bias_validate_error) = self.validate_typed_id(bias) {
                                println!(
                                    "invalid {:?} instruction: {bias_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                            if let Some(valid_offset) = offset {
                                if let Some(offset_validate_error) =
                                    self.validate_typed_id(valid_offset)
                                {
                                    println!(
                                        "invalid {:?} instruction: {offset_validate_error}",
                                        texture_op
                                    );
                                    self.dump_invalid_ir_and_panic();
                                }
                            }
                        }
                        TextureOpCode::CompareBias { compare, bias } => {
                            if let Some(compare_validate_error) = self.validate_typed_id(compare) {
                                println!(
                                    "invalid {:?} instruction: {compare_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                            if let Some(bias_validate_error) = self.validate_typed_id(bias) {
                                println!(
                                    "invalid {:?} instruction: {bias_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                        }
                        TextureOpCode::Grad { is_proj: _, dx, dy, offset } => {
                            if let Some(dx_validate_error) = self.validate_typed_id(dx) {
                                println!(
                                    "invalid {:?} instruction: {dx_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                            if let Some(dy_validation_error) = self.validate_typed_id(dy) {
                                println!(
                                    "invalid {:?} instruction: {dy_validation_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                            if let Some(valid_offset) = offset {
                                if let Some(offset_validate_error) =
                                    self.validate_typed_id(valid_offset)
                                {
                                    println!(
                                        "invalid {:?} instruction: {offset_validate_error}",
                                        texture_op
                                    );
                                    self.dump_invalid_ir_and_panic();
                                }
                            }
                        }
                        TextureOpCode::GatherComponent { component, offset } => {
                            if let Some(component_validate_error) =
                                self.validate_typed_id(component)
                            {
                                println!(
                                    "invalid {:?} instruction: {component_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                            if let Some(valid_offset) = offset {
                                if let Some(offset_validate_error) =
                                    self.validate_typed_id(valid_offset)
                                {
                                    println!(
                                        "invalid {:?} instruction: {offset_validate_error}",
                                        texture_op
                                    );
                                    self.dump_invalid_ir_and_panic();
                                }
                            }
                        }
                        TextureOpCode::GatherRef { refz, offset } => {
                            if let Some(refz_validate_error) = self.validate_typed_id(refz) {
                                println!(
                                    "invalid {:?} instruction: {refz_validate_error}",
                                    texture_op
                                );
                                self.dump_invalid_ir_and_panic();
                            }
                            if let Some(valid_offset) = offset {
                                if let Some(offset_validate_error) =
                                    self.validate_typed_id(valid_offset)
                                {
                                    println!(
                                        "invalid {:?} instruction: {offset_validate_error}",
                                        texture_op
                                    );
                                    self.dump_invalid_ir_and_panic();
                                }
                            }
                        }
                    }
                }
            };
        }

        // Helper function to check the TypedRegisterId contains valid RegisterId and TypeId members
        // If either member is invalid, append the error message to the returned result
        // If both members are valid, return None
        fn validate_typed_register_id(&mut self, result: &TypedRegisterId) -> Option<String> {
            let mut typed_register_id_validation_result: Option<String> = None;
            if result.id.id >= self.max_register_id {
                let typed_register_id_validation_result_ref =
                    typed_register_id_validation_result.get_or_insert_with(String::new);
                let _ = write!(
                    typed_register_id_validation_result_ref,
                    "instruction result has invalid RegisterId {}",
                    result.id.id
                );
            }
            if result.type_id.id >= self.max_type_id {
                let typed_register_id_validation_result_ref =
                    typed_register_id_validation_result.get_or_insert_with(String::new);
                let _ = write!(
                    typed_register_id_validation_result_ref,
                    "instruction result has invalid TypeId {}",
                    result.type_id.id
                );
            }
            typed_register_id_validation_result
        }

        // Helper function to check TypedId contains valid id and type_id members
        // If either member is invalid, append the error message to the returned result
        // If both members are valid, return None
        fn validate_typed_id(&mut self, typed_id: &TypedId) -> Option<String> {
            let mut typed_id_validation_result: Option<String> = None;
            // validate id
            match typed_id.id {
                Id::Register(register_id) => {
                    if register_id.id >= self.max_register_id {
                        let typed_id_validation_result_ref =
                            typed_id_validation_result.get_or_insert_with(String::new);
                        let _ = write!(
                            typed_id_validation_result_ref,
                            " invalid register id {}",
                            register_id.id
                        );
                    }
                }
                Id::Constant(constant_id) => {
                    if constant_id.id >= self.max_constant_id {
                        let typed_id_validation_result_ref =
                            typed_id_validation_result.get_or_insert_with(String::new);
                        let _ = write!(
                            typed_id_validation_result_ref,
                            " invalid constant id {}",
                            constant_id.id
                        );
                    }
                }
                Id::Variable(variable_id) => {
                    if variable_id.id >= self.max_variable_id {
                        let typed_id_validation_result_ref =
                            typed_id_validation_result.get_or_insert_with(String::new);
                        let _ = write!(
                            typed_id_validation_result_ref,
                            " invalid variable id {}",
                            variable_id.id
                        );
                    }
                }
            }
            // validate typed_id
            if typed_id.type_id.id >= self.max_type_id {
                let typed_id_validation_result_ref =
                    typed_id_validation_result.get_or_insert_with(String::new);
                let _ = write!(
                    typed_id_validation_result_ref,
                    " invalid type id {}",
                    typed_id.type_id.id
                );
            }
            typed_id_validation_result
        }

        // Helper Function to print the invalid IR and then panic!
        fn dump_invalid_ir_and_panic(&self) {
            debug::dump(&self.ir);
            panic!("Internal error: Invalid ANGLE IR!")
        }
    }
}
