// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

use crate::ir::*;
use std::collections::{HashMap, HashSet};
use std::fmt::Write;

pub struct WgslIOBlock {
    pub global_members: Vec<String>,
    pub annotated_members: Vec<String>,
    pub conversion_funcs: Vec<String>,
}

impl WgslIOBlock {
    fn new() -> Self {
        Self {
            global_members: Vec::new(),
            annotated_members: Vec::new(),
            conversion_funcs: Vec::new(),
        }
    }
}

pub struct RewritePipelineVarOutput {
    pub input_block: WgslIOBlock,
    pub output_block: WgslIOBlock,
    pub rewritten_input_vars: HashSet<VariableId>,
    pub rewritten_output_vars: HashSet<VariableId>,
    shader_type: ShaderType,
}

impl RewritePipelineVarOutput {
    pub fn new(ir_meta: &IRMeta, types: &HashMap<TypeId, super::WgslType>) -> Self {
        let mut out = Self {
            input_block: WgslIOBlock::new(),
            output_block: WgslIOBlock::new(),
            rewritten_input_vars: HashSet::new(),
            rewritten_output_vars: HashSet::new(),
            shader_type: ir_meta.get_shader_type(),
        };

        out.generate_main_function_and_io_structs(ir_meta, types);
        out
    }

    pub fn is_input(&self, id: VariableId) -> bool {
        self.rewritten_input_vars.contains(&id)
    }

    pub fn is_output(&self, id: VariableId) -> bool {
        self.rewritten_output_vars.contains(&id)
    }

    fn generate_main_function_and_io_structs(
        &mut self,
        ir_meta: &IRMeta,
        types: &HashMap<TypeId, super::WgslType>,
    ) {
        let mut has_position = false;

        // Iterate over all global variables
        for &var_id in ir_meta.all_global_variables() {
            let var = ir_meta.get_variable(var_id);

            // Determine if input or output
            let is_input = var.decorations.has(Decoration::Input);
            let is_output = var.decorations.has(Decoration::Output);

            // Check for built-ins
            if let Some(built_in) = var.built_in {
                if built_in == BuiltIn::Position && self.shader_type == ShaderType::Vertex {
                    has_position = true;
                }
                self.generate_for_builtin_var(
                    ir_meta, types, var_id, var, built_in, is_input, is_output,
                );
            } else if is_input || is_output {
                // User defined input/output
                self.generate_for_user_var(ir_meta, types, var_id, var, is_input, is_output);
            }
        }

        // Dawn requires @builtin(position) in vertex shader
        if self.shader_type == ShaderType::Vertex && !has_position {
            self.generate_fake_position_builtin();
        }
    }

    fn generate_for_builtin_var(
        &mut self,
        _ir_meta: &IRMeta,
        _types: &HashMap<TypeId, super::WgslType>,
        var_id: VariableId,
        var: &Variable,
        built_in: BuiltIn,
        is_input: bool,
        is_output: bool,
    ) {
        let (wgsl_name, type_str, annotation) = match built_in {
            // Vertex Inputs
            BuiltIn::VertexID => ("vertex_index", "u32", Some("@builtin(vertex_index)")),
            BuiltIn::InstanceID => ("instance_index", "u32", Some("@builtin(instance_index)")),
            // Vertex Outputs
            BuiltIn::Position => ("position", "vec4<f32>", Some("@builtin(position)")),
            BuiltIn::PointSize => ("point_size", "f32", None),
            // TODO(anglebug.com/42267100): might have to emulate clip_distances, see
            // Metal's
            // https://source.chromium.org/chromium/chromium/src/+/main:third_party/angle/src/compiler/translator/msl/TranslatorMSL.cpp?q=symbol%3A%5Cbsh%3A%3AEmulateClipDistanceVaryings%5Cb%20case%3Ayes
            BuiltIn::ClipDistance => ("clip_distances", "f32", None),
            // Fragment Inputs
            BuiltIn::FragCoord => ("position", "vec4<f32>", Some("@builtin(position)")),
            BuiltIn::FrontFacing => ("front_facing", "bool", Some("@builtin(front_facing)")),
            BuiltIn::SampleID => ("sample_index", "u32", Some("@builtin(sample_index)")),
            BuiltIn::SampleMaskIn => ("sample_mask", "u32", Some("@builtin(sample_mask)")),
            // Fragment Outputs
            BuiltIn::FragColor => ("frag_color", "vec4<f32>", Some("@location(0)")),
            BuiltIn::FragDepth => ("frag_depth", "f32", Some("@builtin(frag_depth)")),
            // TODO(anglebug.com/42267100): gl_SampleMask is GLSL 4.00 or ARB_sample_shading and
            // requires some special handling (see Metal).
            BuiltIn::SampleMask => ("sample_mask", "u32", Some("@builtin(sample_mask)")),
            _ => return, // Ignore other builtins or handle as needed
        };

        // Name used in global struct
        let member_name = format!("{}_", var.name.name);

        // We assume BuiltIn variables are always mapped to their canonical types in WGSL.
        // GLSL might have them as int, but WGSL expects u32 for indices. Conversion handled here.

        let (block, is_input_block) = if is_input
            || (self.shader_type == ShaderType::Fragment && built_in == BuiltIn::FragCoord)
        {
            // FragCoord is input in frag shader
            (&mut self.input_block, true)
        } else if is_output
            || (self.shader_type == ShaderType::Vertex && built_in == BuiltIn::Position)
        {
            (&mut self.output_block, false)
        } else {
            return;
        };

        if is_input_block {
            self.rewritten_input_vars.insert(var_id);
        } else {
            self.rewritten_output_vars.insert(var_id);
        }

        // Global struct member: `gl_VertexID_ : i32` (matches GLSL type roughly)
        // Actually, we should match the Variable type from IR for the global member.
        // But for builtins we often need specific types.
        // C++ uses `wgslTypeExpectedByShader` vs `wgslBuiltinType`.
        // Let's rely on C++ logic map.

        let glsl_type_str = match built_in {
            BuiltIn::VertexID
            | BuiltIn::InstanceID
            | BuiltIn::SampleID
            | BuiltIn::SampleMask
            | BuiltIn::SampleMaskIn => "i32",
            BuiltIn::FrontFacing => "bool",
            _ => type_str, // vec4<f32>, f32
        };

        block.global_members.push(format!("  {} : {},", member_name, glsl_type_str));

        if let Some(anno) = annotation {
            block.annotated_members.push(format!("  {} {} : {},", anno, member_name, type_str));

            // Conversion
            if is_input_block {
                // ANGLE_input_global.gl_VertexID_ = i32(ANGLE_input_annotated.gl_VertexID_);
                if glsl_type_str != type_str {
                    block.conversion_funcs.push(format!(
                        "  ANGLE_input_global.{} = {}(ANGLE_input_annotated.{});",
                        member_name, glsl_type_str, member_name
                    ));
                } else {
                    block.conversion_funcs.push(format!(
                        "  ANGLE_input_global.{} = ANGLE_input_annotated.{};",
                        member_name, member_name
                    ));
                }
            } else {
                // ANGLE_output_annotated.gl_Position_ = ANGLE_output_global.gl_Position_;
                if glsl_type_str != type_str {
                    block.conversion_funcs.push(format!(
                        "  ANGLE_output_annotated.{} = {}(ANGLE_output_global.{});",
                        member_name, type_str, member_name
                    ));
                } else {
                    block.conversion_funcs.push(format!(
                        "  ANGLE_output_annotated.{} = ANGLE_output_global.{};",
                        member_name, member_name
                    ));
                }
            }
        }
    }

    fn generate_for_user_var(
        &mut self,
        ir_meta: &IRMeta,
        types: &HashMap<TypeId, super::WgslType>,
        var_id: VariableId,
        var: &Variable,
        is_input: bool,
        is_output: bool,
    ) {
        let (block, is_in) =
            if is_input { (&mut self.input_block, true) } else { (&mut self.output_block, false) };

        if is_in {
            self.rewritten_input_vars.insert(var_id);
        } else {
            self.rewritten_output_vars.insert(var_id);
        }

        // Get location.
        // TODO: Handle absence of location? (Linker should provide?)
        let location = var.decorations.decorations.iter().find_map(|d| {
            if let Decoration::Location(l) = d {
                Some(l)
            } else {
                None
            }
        });
        let loc_idx = location.unwrap_or(&0); // Default to 0? Or error?

        // Handle Type.
        // IR TypeId points to Pointer(T). We need T.
        let val_type_id = ir_meta.get_pointee_type(var.type_id);
        let type_info = ir_meta.get_type(val_type_id);
        let type_str = &types[&val_type_id].text;

        let var_name = &var.name.name; // User vars usually have names
                                       // Prefix/mangle name if needed? C++ uses `WriteNameOf` which handles `_u` prefix.
        let name = if var.name.source == NameSource::ShaderInterface {
            format!("_u{}", var_name)
        } else {
            var_name.to_string()
        };

        block.global_members.push(format!("  {} : {},", name, type_str));

        // Matrices need splitting
        if let Type::Matrix(col_type_id, cols) = type_info {
            let col_type = ir_meta.get_type(*col_type_id);
            let col_type_str = if let Type::Vector(scalar_id, rows) = col_type {
                format!("vec{}<{}>", rows, types[scalar_id].text)
            } else {
                "vec4<f32>".to_string()
            };

            // Generate members for annotated struct
            // @location(L) name_col0 : vec,
            // @location(L+1) name_col1 : vec,
            for i in 0..*cols {
                block.annotated_members.push(format!(
                    "  @location({}) {}_col{} : {},",
                    loc_idx + i,
                    name,
                    i,
                    col_type_str
                ));
            }

            // Conversions
            if is_in {
                // ANGLE_input_global.mat = mat2x2(annotated.mat_col0, annotated.mat_col1);
                let args: Vec<String> = (0..*cols)
                    .map(|i| format!("ANGLE_input_annotated.{}_col{}", name, i))
                    .collect();
                block.conversion_funcs.push(format!(
                    "  ANGLE_input_global.{} = {}({});",
                    name,
                    type_str,
                    args.join(", ")
                ));
            } else {
                // ANGLE_output_annotated.mat_col0 = ANGLE_output_global.mat[0];
                for i in 0..*cols {
                    block.conversion_funcs.push(format!(
                        "  ANGLE_output_annotated.{}_col{} = ANGLE_output_global.{}[{}];",
                        name, i, name, i
                    ));
                }
            }
        } else {
            // Scalar or Vector
            block
                .annotated_members
                .push(format!("  @location({}) {} : {},", loc_idx, name, type_str));
            if is_in {
                block.conversion_funcs.push(format!(
                    "  ANGLE_input_global.{} = ANGLE_input_annotated.{};",
                    name, name
                ));
            } else {
                block.conversion_funcs.push(format!(
                    "  ANGLE_output_annotated.{} = ANGLE_output_global.{};",
                    name, name
                ));
            }
        }
    }

    fn generate_fake_position_builtin(&mut self) {
        // Generate @builtin(position) if missing in vertex shader
        self.output_block
            .annotated_members
            .push("  @builtin(position) gl_Position_ : vec4<f32>,".to_string());
        // Since it's fake and unused, we might need to assign it a dummy value or 0?
        // Or if it's in global struct but not written?
        // Wait, if it's not in global struct, we can't copy from it.
        // C++ says: "generate a @builtin(position) variable by pretending gl_Position is present even if it's not."
        // And then: `GenerateForBuiltinVar(..., "gl_Position")`.
        // If we call that, it adds to global members too.
        // But if we just want to satisfy WGPU, maybe we just output it in annotated struct and assign default?
        // Let's assume we added it to annotated struct.
        // In conversion, we need to assign it.
        self.output_block.conversion_funcs.push(
            "  ANGLE_output_annotated.gl_Position_ = vec4<f32>(0.0, 0.0, 0.0, 1.0);".to_string(),
        );
    }

    pub fn write_structs(&self, out: &mut String) {
        if !self.input_block.global_members.is_empty() {
            writeln!(out, "struct ANGLE_Input_Global {{").unwrap();
            for m in &self.input_block.global_members {
                writeln!(out, "{}", m).unwrap();
            }
            writeln!(out, "}};\nvar<private> ANGLE_input_global : ANGLE_Input_Global;\n").unwrap();

            writeln!(out, "struct ANGLE_Input_Annotated {{").unwrap();
            for m in &self.input_block.annotated_members {
                writeln!(out, "{}", m).unwrap();
            }
            writeln!(out, "}};\n").unwrap();
        }

        if !self.output_block.global_members.is_empty() {
            writeln!(out, "struct ANGLE_Output_Global {{").unwrap();
            for m in &self.output_block.global_members {
                writeln!(out, "{}", m).unwrap();
            }
            writeln!(out, "}};\nvar<private> ANGLE_output_global : ANGLE_Output_Global;\n")
                .unwrap();

            writeln!(out, "struct ANGLE_Output_Annotated {{").unwrap();
            for m in &self.output_block.annotated_members {
                writeln!(out, "{}", m).unwrap();
            }
            writeln!(out, "}};\n").unwrap();
        }
    }

    pub fn write_main_function(&self, out: &mut String, inner_main_name: &str) {
        let stage = match self.shader_type {
            ShaderType::Vertex => "@vertex",
            ShaderType::Fragment => "@fragment",
            ShaderType::Compute => panic!("Compute shaders not supported"),
            _ => "",
        };

        write!(out, "{} fn wgslMain(", stage).unwrap();
        if !self.input_block.annotated_members.is_empty() {
            write!(out, "ANGLE_input_annotated : ANGLE_Input_Annotated").unwrap();
        }
        write!(out, ")").unwrap();

        if !self.output_block.annotated_members.is_empty() {
            write!(out, " -> ANGLE_Output_Annotated").unwrap();
        }
        writeln!(out, " {{").unwrap();

        // Input conversions
        for c in &self.input_block.conversion_funcs {
            writeln!(out, "{}", c).unwrap();
        }

        // Call inner main
        writeln!(out, "  {}();", inner_main_name).unwrap();

        // Output conversions
        if !self.output_block.annotated_members.is_empty() {
            writeln!(out, "  var ANGLE_output_annotated : ANGLE_Output_Annotated;").unwrap();
            for c in &self.output_block.conversion_funcs {
                writeln!(out, "{}", c).unwrap();
            }
            writeln!(out, "  return ANGLE_output_annotated;").unwrap();
        }

        writeln!(out, "}}").unwrap();
    }
}
