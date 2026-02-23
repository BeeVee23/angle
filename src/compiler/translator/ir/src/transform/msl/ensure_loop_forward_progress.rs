// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// This pass adds a function call to every loop that cannot be proven to be finite.  The function
// call is a pretend built-in that the MSL generator implements (with a volatile access) to
// work around a metal compiler crash in the presence of infinite loops.
use crate::ir::*;
use crate::*;

struct State<'a> {
    ir_meta: &'a mut IRMeta,
    // For each variable, records how many times it's used in a Store or some output operation.
    variable_store_count: Vec<u32>,
}

pub fn run(ir: &mut IR) {
    let variable_store_count = vec![0; ir.meta.all_variables().len()];
    let mut state = State { ir_meta: &mut ir.meta, variable_store_count };

    // To avoid going over the instructions multiple times in nested loops, in a first pass gather
    // how many times variables are written to.  Later, when a loop is encountered, we can tell if
    // the body of the loop is writing to its variable in some way or not.
    traverser::visitor::for_each_instruction(
        &mut state,
        &ir.function_entries,
        &mark_variable_writes,
    );

    // Try to detect loop patterns that are obviously finite, covering the most common cases.  It's
    // functionally ok to add the `OpCode::LoopForwardProgress` workaround to any loop, but it's
    // best to avoid it as much as possible.
    traverser::transformer::for_each_function(
        &mut state,
        &mut ir.function_entries,
        &|state, _, entry| {
            traverser::transformer::for_each_block(
                state,
                entry,
                &|state, block| {
                    add_forward_progress(state, block);
                    block
                },
                &|_, block| block,
            )
        },
    );
}

fn mark_variable_write(ir_meta: &IRMeta, variable_store_count: &mut Vec<u32>, pointer: TypedId) {
    util::trace_back(
        ir_meta,
        variable_store_count,
        pointer.id,
        &mut |_, _| None,
        &mut |variable_store_count, variable_id| {
            variable_store_count[variable_id.id as usize] += 1;
            None
        },
        &mut |_, _, opcode| {
            // Only interested in write access to loop variables and only scalar and vector types
            // are of interest.
            match *opcode {
                OpCode::AccessVectorComponent(base_id, _)
                | OpCode::AccessVectorComponentMulti(base_id, _)
                | OpCode::AccessVectorComponentDynamic(base_id, _) => Some(base_id.id),
                _ => None,
            }
        },
    );
}

fn mark_variable_writes(state: &mut State, instruction: &BlockInstruction) {
    let (opcode, _) = instruction.get_op_and_result(state.ir_meta);
    util::inspect_pointer_access(
        state.ir_meta,
        &mut state.variable_store_count,
        opcode,
        &|_, _| {
            // Not interested in reads
        },
        &|variable_store_count, pointer| {
            mark_variable_write(state.ir_meta, variable_store_count, pointer);
        },
        &|variable_store_count, pointer| {
            // Treat `inout` parameters as being written to.
            mark_variable_write(state.ir_meta, variable_store_count, pointer);
        },
    );
}

// Currently, only match loops in the following form:
//
//     for (...; variable op constant; expression)
//
// Where:
//
// * `op` can only be one of > >= < <= == or !=
// * `constant` can be a non-zero constant, or a read-only value such as shader inputs and uniforms.
// * `expression` can only be one of:
//   * variable++
//   * variable--
//   * variable += constant
//   * variable -= constant
fn matches_finite_loop_condition(ir_meta: &IRMeta, block: &Block) -> Option<VariableId> {
    // Match either:
    //
    //     r1 = Load v
    //     r2 = Op r1 c
    //     LoopIf r2
    //
    // Or:
    //
    //     r1 = Access* v1 ...
    //     r2 = Access* r1 ...
    //     ...
    //     rN-1 = Access* rN-2 ...
    //     rN = Load rN-1
    //     rM = Load v
    //     rO = Op rM rN
    //     LoopIf rO

    // If an access instruction follows, make sure the variable it's accessing is uniform or input.
    // Then skip any series of access instructions that form a chain.
    let mut instruction = block.instructions.iter();
    let mut variable_load_instruction = instruction.next().unwrap();
    let mut expect_access = None;
    let variable_load_instruction = loop {
        let (opcode, result) = variable_load_instruction.get_op_and_result(ir_meta);
        match (opcode, result) {
            (&OpCode::Load(pointer), Some(result))
            | (&OpCode::AccessVectorComponent(pointer, _), Some(result))
            | (&OpCode::AccessVectorComponentMulti(pointer, _), Some(result))
            | (&OpCode::AccessMatrixColumn(pointer, _), Some(result))
            | (&OpCode::AccessStructField(pointer, _), Some(result))
            | (&OpCode::AccessArrayElement(pointer, _), Some(result)) => {
                if let Some(expect_access) = expect_access {
                    // `pointer` must match the result of the previous access instruction, if any.
                    if pointer.id != expect_access {
                        return None;
                    }
                } else {
                    // `pointer` must be a read-only variable if no previous access instructions.
                    if !pointer.id.is_variable() {
                        return None;
                    }
                    let variable = ir_meta.get_variable(pointer.id.get_variable());
                    if !variable.decorations.has(Decoration::Uniform)
                        && !variable.decorations.has(Decoration::Input)
                    {
                        return None;
                    }
                };
                expect_access = Some(Id::new_register(result.id));
                variable_load_instruction = instruction.next().unwrap();

                if matches!(opcode, OpCode::Load(_)) {
                    break variable_load_instruction;
                }
            }
            _ => {
                break variable_load_instruction;
            }
        };
    };

    // Extract `rM` and `v` out of:
    //
    //     rM = Load v
    let (loop_variable, loop_variable_value) =
        if let (&OpCode::Load(expect_variable), Some(loop_variable_value)) =
            variable_load_instruction.get_op_and_result(ir_meta)
            && expect_variable.id.is_variable()
        {
            (expect_variable.id.get_variable(), loop_variable_value.id)
        } else {
            return None;
        };

    // After access instructions, if any, expect a comparison.
    let compare_result = if let (
        &OpCode::Binary(
            expect_compare_op,
            expect_loop_variable_value,
            expect_constant_or_loaded_value,
        ),
        Some(result),
    ) = instruction.next().unwrap().get_op_and_result(ir_meta)
        && expect_loop_variable_value.id == Id::new_register(loop_variable_value)
        && matches!(
            expect_compare_op,
            BinaryOpCode::Equal
                | BinaryOpCode::NotEqual
                | BinaryOpCode::LessThan
                | BinaryOpCode::GreaterThan
                | BinaryOpCode::LessThanEqual
                | BinaryOpCode::GreaterThanEqual
        ) {
        // If comparing with a non-constant, it must be the one that's loaded from a read-only
        // variable.  Otherwise comparing with any constant is fine.
        if expect_constant_or_loaded_value.id.is_register()
            && Some(expect_constant_or_loaded_value.id) != expect_access
        {
            return None;
        }
        result.id
    } else {
        return None;
    };

    // Finally, `LoopIf` must take the result of the comparison.
    if let BlockInstruction::Void(OpCode::LoopIf(expect_compare_result)) =
        instruction.next().unwrap()
        && expect_compare_result.id == Id::new_register(compare_result)
    {
        Some(loop_variable)
    } else {
        None
    }
}

fn constant_is_non_zero(ir_meta: &IRMeta, id: ConstantId) -> bool {
    let constant = ir_meta.get_constant(id);
    match constant.value {
        // Consider values too close to float 0 as effectively zero, avoiding denormalized values.
        ConstantValue::Float(f) => !(-1e-6..=1e-6).contains(&f),
        ConstantValue::Int(i) => i != 0,
        ConstantValue::Uint(u) => u != 0,
        ConstantValue::Composite(ref components) => {
            components.iter().all(|&component| constant_is_non_zero(ir_meta, component))
        }
        _ => false,
    }
}

fn matches_finite_loop_continue(
    ir_meta: &IRMeta,
    block: &Block,
    loop_variable: VariableId,
) -> bool {
    // The instructions in the continue block must match one of the following:
    //
    //     _ = IncDecOp v
    //         Continue
    //
    // Where `IncDecOp` is one of UnaryOpCode::{PostfixIncrement, PostfixDecrement,
    // PrefixIncrement, PrefixDecrement}, or:
    //
    //     r1 = Load v
    //     r2 = StepOp r1 c
    //          Store v r2
    //          Continue
    //
    // Where `StepOp` is one of BinaryOpCode::{Add, Sub}, and `c` is the non-zero increment step.
    match block.instructions[..] {
        [BlockInstruction::Register(expect_inc_dec), BlockInstruction::Void(OpCode::Continue)] => {
            let expect_inc_dec = ir_meta.get_instruction(expect_inc_dec);
            match expect_inc_dec.op {
                OpCode::Unary(expect_inc_dec_op, expect_loop_variable) => {
                    expect_loop_variable.id.is_variable()
                        && expect_loop_variable.id.get_variable() == loop_variable
                        && matches!(
                            expect_inc_dec_op,
                            UnaryOpCode::PrefixIncrement
                                | UnaryOpCode::PrefixDecrement
                                | UnaryOpCode::PostfixIncrement
                                | UnaryOpCode::PostfixDecrement
                        )
                }
                _ => false,
            }
        }
        [
            BlockInstruction::Register(expect_load),
            BlockInstruction::Register(expect_step),
            BlockInstruction::Void(OpCode::Store(expect_loop_variable_store, expect_op_result)),
            BlockInstruction::Void(OpCode::Continue),
        ] => {
            let expect_load = ir_meta.get_instruction(expect_load);
            let expect_step = ir_meta.get_instruction(expect_step);
            match (&expect_load.op, &expect_step.op) {
                (
                    &OpCode::Load(expect_loop_variable),
                    &OpCode::Binary(expect_step_op, expect_loaded_value, expect_step_constant),
                ) => {
                    expect_loop_variable.id.is_variable()
                        && expect_loop_variable_store.id.is_variable()
                        && expect_loop_variable.id.get_variable() == loop_variable
                        && expect_loop_variable_store.id.get_variable() == loop_variable
                        && expect_loaded_value.id == Id::new_register(expect_load.result.id)
                        && expect_op_result.id == Id::new_register(expect_step.result.id)
                        && expect_step_constant.id.is_constant()
                        && matches!(expect_step_op, BinaryOpCode::Add | BinaryOpCode::Sub)
                        && constant_is_non_zero(ir_meta, expect_step_constant.id.get_constant())
                }
                _ => false,
            }
        }
        _ => false,
    }
}

fn is_possibly_infinite_loop(state: &State, block: &Block) -> bool {
    // The block must end in a `Loop`.
    if !matches!(block.get_terminating_op(), OpCode::Loop) {
        return false;
    }
    // Without a continue block, it's considered a possibily infinite loop.
    if !block.has_loop_continue_block() {
        return true;
    }

    // Check if the condition matches the finite loop pattern, and if so get the loop variable.
    let loop_variable =
        matches_finite_loop_condition(state.ir_meta, block.get_loop_condition_block());
    if let Some(loop_variable) = loop_variable {
        // The variable is allowed to be written to exactly once in the continue block.  Otherwise
        // consider this a possibly infinite loop.
        if state.variable_store_count[loop_variable.id as usize] != 1 {
            return true;
        }

        // Check if the continue block matches the finite loop pattern.
        return !matches_finite_loop_continue(
            state.ir_meta,
            block.get_loop_continue_block(),
            loop_variable,
        );
    }

    // Any other loop is considered potentially infinite.
    true
}

fn add_forward_progress(state: &mut State, block: &mut Block) {
    if is_possibly_infinite_loop(state, block) {
        // Prepend the following to the body of the loop:
        //
        //     LoopForwardProgress
        block.get_loop_body_block_mut().prepend_instruction(instruction::built_in(
            state.ir_meta,
            BuiltInOpCode::LoopForwardProgress,
            vec![],
        ));
    }
}
