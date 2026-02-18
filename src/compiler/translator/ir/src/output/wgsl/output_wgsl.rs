// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Output WGSL from the IR.

use crate::ir::*;
use crate::output::wgsl::*;
use crate::output::*;
use crate::*;
use std::collections::{HashMap, HashSet};
use std::fmt::Write;

struct WgslType {
    text: String,
}

struct WgslConstant {
    text: String,
}

struct WgslVariable {
    name: String,
    text: String,
}

struct WgslFunction {
    name: String,
    text: String,
}

pub struct Generator {
    types: HashMap<TypeId, WgslType>,
    constants: HashMap<ConstantId, WgslConstant>,
    variables: HashMap<VariableId, WgslVariable>,
    functions: HashMap<FunctionId, WgslFunction>,

    expressions: HashMap<RegisterId, String>,

    preamble: String,
    type_declarations: String,
    global_variables: String,
    function_declarations: String,

    pipeline_vars: Option<rewrite_pipeline_vars::RewritePipelineVarOutput>,
    // Need to store ir_meta reference or clone needed parts?
    // Generator traits don't pass ir_meta to end(), so we might need to cache main_id if we want
    // to find main name.
    main_function_id: Option<FunctionId>,
}

impl Generator {
    pub fn new() -> Generator {
        Generator {
            types: HashMap::new(),
            constants: HashMap::new(),
            variables: HashMap::new(),
            functions: HashMap::new(),
            expressions: HashMap::new(),
            preamble: String::new(),
            type_declarations: String::new(),
            global_variables: String::new(),
            function_declarations: String::new(),
            pipeline_vars: None,
            main_function_id: None,
        }
    }

    fn basic_type_str(basic_type: BasicType) -> &'static str {
        match basic_type {
            BasicType::Void => "void",
            BasicType::Float => "f32",
            BasicType::Int => "i32",
            BasicType::Uint => "u32",
            BasicType::Bool => "bool",
            // TODO: atomic_uint -> atomic<u32>
            BasicType::AtomicCounter => "atomic<u32>",
            BasicType::YuvCscStandard => "u32", // Placeholder
        }
    }

    fn image_type_str(basic_type: ImageBasicType, image_type: &ImageType) -> String {
        // TODO: This needs to match the extensive logic in Utils.cpp
        // WriteWgslBareTypeName/WriteWgslType for textures/samplers.
        // For now, minimal placeholder.
        let type_suffix = match basic_type {
            ImageBasicType::Float => "f32",
            ImageBasicType::Int => "i32",
            ImageBasicType::Uint => "u32",
        };
        let dim_str = match image_type.dimension {
            ImageDimension::D2 => "2d",
            ImageDimension::D3 => "3d",
            ImageDimension::Cube => "cube",
            ImageDimension::Rect => "2d", /* WGSL doesn't strictly have rect, mapped to 2d */
            // usually? or texture_2d
            ImageDimension::Buffer => "1d", // Buffer texture?
            ImageDimension::External => "external",
            ImageDimension::ExternalY2Y => "external_y2y",
            ImageDimension::Video => "video",
            ImageDimension::PixelLocal => "pixel_local",
            ImageDimension::Subpass => "subpass",
        };
        if image_type.is_sampled {
            if image_type.is_shadow {
                format!("texture_depth_{}", dim_str)
            } else {
                format!("texture_{}<{}>", dim_str, type_suffix)
            }
        } else {
            // Storage texture
            // texture_storage_2d<format, access>
            format!("texture_storage_{}<{}, write>", dim_str, type_suffix) // Defaulting to write?
        }
    }

    fn name_str(name: &Name, temp_prefix: &str, id: u32) -> String {
        match name.source {
            NameSource::ShaderInterface => {
                // Ensure user symbols don't clash with WGSL keywords if necessary,
                // mostly handled by parser/rewriter?
                if name.name.is_empty() {
                    String::new()
                } else {
                    // Legacy behavior: prefix with _u
                    format!("_u{}", name.name)
                }
            }
            NameSource::Internal => name.name.to_string(),
            NameSource::Temporary => {
                format!("{}{}{}", temp_prefix, name.name, id)
            }
        }
    }

    fn get_expression(&self, id: TypedId) -> String {
        match id.id {
            Id::Register(rid) => self
                .expressions
                .get(&rid)
                .cloned()
                .unwrap_or_else(|| format!("/* missing reg {:?} */", rid)),
            Id::Constant(cid) => self
                .constants
                .get(&cid)
                .map(|c| c.text.clone())
                .unwrap_or_else(|| format!("/* missing const {:?} */", cid)),
            Id::Variable(vid) => {
                if let Some(ref pv) = self.pipeline_vars {
                    let is_input = pv.is_input(vid);
                    let is_output = pv.is_output(vid);
                    if is_input || is_output {
                        let var_info = &self.variables[&vid];
                        let struct_name =
                            if is_input { "ANGLE_input_global" } else { "ANGLE_output_global" };
                        // Builtins usually have _ suffix in the struct member name if we followed
                        // C++ logic, but user variables don't.
                        // We can check if it looks like a builtin based on var_info name (e.g.
                        // starts with gl_) Or rely on the fact that our
                        // name generation logic matches.
                        // rewrite_pipeline_vars.rs appends `_` to builtins.
                        // But `WslVariable.name` holds `gl_VertexID` (without underscore) or
                        // `_uUser`. Wait, `rewrite_pipeline_vars` uses
                        // `var.name` from IR. Generator uses `name_str`
                        // which might modify it. Let's assume consistent
                        // naming or check for gl_ prefix.
                        let member_name = if var_info.name.starts_with("gl_") {
                            format!("{}_", var_info.name)
                        } else {
                            var_info.name.clone()
                        };
                        return format!("{}.{}", struct_name, member_name);
                    }
                }
                self.variables
                    .get(&vid)
                    .map(|v| v.name.clone())
                    .unwrap_or_else(|| format!("/* missing var {:?} */", vid))
            }
        }
    }

    fn indent(block: String) -> String {
        block.lines().map(|line| format!("  {}\n", line)).collect()
    }
}

impl ast::Target for Generator {
    type BlockResult = String;

    fn begin(&mut self) {}

    fn end(&mut self) -> Self::BlockResult {
        // Concatenate everything
        let mut result = String::new();
        result.push_str(&self.preamble);
        result.push_str("\n");

        if let Some(ref pv) = self.pipeline_vars {
            pv.write_structs(&mut result);
        }

        result.push_str(&self.type_declarations);
        result.push_str("\n");
        result.push_str(&self.global_variables);
        result.push_str("\n");
        result.push_str(&self.function_declarations);

        if let Some(ref pv) = self.pipeline_vars {
            if let Some(main_id) = self.main_function_id {
                if let Some(func) = self.functions.get(&main_id) {
                    pv.write_main_function(&mut result, &func.name);
                }
            }
        }

        result
    }

    fn new_type(&mut self, ir_meta: &IRMeta, id: TypeId, type_info: &Type) {
        let text = match type_info {
            Type::Scalar(basic) => Self::basic_type_str(*basic).to_string(),
            Type::Vector(elem_id, count) => {
                let elem_type = &self.types[elem_id];
                format!("vec{}<{}>", count, elem_type.text)
            }
            Type::Matrix(col_type_id, count) => {
                // In IR Matrix(col_type, count), col_type is a Vector.
                // WGSL: matCxR<T>.
                // col_type_id is the vector type of the column.
                // We need the scalar type and row count.
                let col_type = ir_meta.get_type(*col_type_id);
                if let Type::Vector(scalar_id, rows) = col_type {
                    let scalar_type = &self.types[scalar_id];
                    format!("mat{}x{}<{}>", count, rows, scalar_type.text)
                } else {
                    panic!("Matrix column type must be vector");
                }
            }
            Type::Array(elem_id, count) => {
                let elem_type = &self.types[elem_id];
                format!("array<{}, {}>", elem_type.text, count)
            }
            Type::UnsizedArray(elem_id) => {
                let elem_type = &self.types[elem_id];
                format!("array<{}>", elem_type.text)
            }
            Type::Image(basic, image_type) => Self::image_type_str(*basic, image_type),
            Type::Struct(name, fields, specialization) => {
                // Generate struct declaration
                let struct_name = Self::name_str(name, TEMP_STRUCT_PREFIX, id.id);
                let mut decl = format!("struct {} {{\n", struct_name);
                for (i, field) in fields.iter().enumerate() {
                    let field_name =
                        Self::name_str(&field.name, TEMP_STRUCT_FIELD_PREFIX, i as u32);
                    let field_type = &self.types[&field.type_id];
                    // TODO: Attributes like @align, @location
                    writeln!(decl, "  {}: {},", field_name, field_type.text).unwrap();
                }
                decl.push_str("};\n");

                if *specialization == StructSpecialization::Struct {
                    self.type_declarations.push_str(&decl);
                }

                struct_name
            }
            Type::Pointer(pointee) => {
                // We generally store the value type string here.
                // Explicit pointers use ptr<AS, T>.
                // For variables we usually want T, but for function params we might want ptr.
                // Storing T seems safer for general reuse, handling ptr at usage site.
                self.types[pointee].text.clone()
            }
            Type::DeadCodeEliminated => String::new(),
        };

        self.types.insert(id, WgslType { text });
    }

    fn new_constant(&mut self, _ir_meta: &IRMeta, id: ConstantId, constant: &Constant) {
        let text = match &constant.value {
            ConstantValue::Bool(b) => format!("{}", b),
            ConstantValue::Float(f) => format!("{:?}", f), // TODO: Handle NaN/Inf/formatting
            ConstantValue::Int(i) => format!("{}i", i),
            ConstantValue::Uint(u) => format!("{}u", u),
            ConstantValue::YuvCsc(_) => String::from("0u"), // Placeholder
            ConstantValue::Composite(elems) => {
                let type_text = &self.types[&constant.type_id].text;
                let args = elems
                    .iter()
                    .map(|e| self.constants[e].text.clone())
                    .collect::<Vec<_>>()
                    .join(", ");
                format!("{}({})", type_text, args)
            }
        };
        self.constants.insert(id, WgslConstant { text });
    }

    fn new_variable(&mut self, ir_meta: &IRMeta, id: VariableId, variable: &Variable) {
        let name = Self::name_str(&variable.name, TEMP_VARIABLE_PREFIX, id.id);

        let mut text = String::new();

        // Determine storage class / var vs let vs const
        let is_global = variable.scope == VariableScope::Global;

        // Pointers in IR are explicit types. The Variable type_id points to a Pointer(T).
        // We want to extract T for the declaration.
        let type_info = ir_meta.get_type(variable.type_id);
        let value_type_id = if let Type::Pointer(p) = type_info { *p } else { variable.type_id };
        let type_text = &self.types[&value_type_id].text;

        if is_global {
            if variable.decorations.has(Decoration::Uniform) {
                text.push_str("var<uniform> ");
            } else if variable.decorations.has(Decoration::Buffer) {
                text.push_str("var<storage> "); // + access mode
            } else {
                text.push_str("var<private> ");
            }
        } else {
            // Local variable
            text.push_str("var ");
        }

        text.push_str(&name);
        text.push_str(" : ");
        text.push_str(type_text);

        if let Some(init) = variable.initializer {
            text.push_str(" = ");
            text.push_str(&self.constants[&init].text);
        }
        text.push_str(";");

        self.variables.insert(id, WgslVariable { name, text });
    }

    fn new_function(&mut self, ir_meta: &IRMeta, id: FunctionId, function: &Function) {
        let name = Self::name_str(&function.name, TEMP_FUNCTION_PREFIX, id.id);
        let mut text = format!("fn {}(", name);

        let mut params = Vec::new();
        for param in &function.params {
            let var = &self.variables[&param.variable_id];
            let var_obj = ir_meta.get_variable(param.variable_id);
            let type_info = ir_meta.get_type(var_obj.type_id);
            // Params are pointers in IR. In WGSL params are values or pointers.
            // If direction is Out/InOut, must be ptr.
            // For now assume value or check decorators.
            // Using the variable name which we stored, and its type text.
            // Note: variables map stores the whole declaration text in `text`, but we just want
            // name:type here. We need to fetch type again or parse it out? Better to
            // look up type from IR.
            let val_type_id = if let Type::Pointer(p) = type_info { *p } else { var_obj.type_id };
            let type_str = &self.types[&val_type_id].text;

            let param_decl = if param.direction == FunctionParamDirection::Input {
                format!("{} : {}", var.name, type_str)
            } else {
                format!("{} : ptr<function, {}>", var.name, type_str)
            };
            params.push(param_decl);
        }
        text.push_str(&params.join(", "));
        text.push_str(")");

        if function.return_type_id != TYPE_ID_VOID {
            text.push_str(" -> ");
            text.push_str(&self.types[&function.return_type_id].text);
        }

        self.functions.insert(id, WgslFunction { name, text });
    }

    fn global_scope(&mut self, ir_meta: &IRMeta) {
        self.main_function_id = ir_meta.get_main_function_id();

        let pipeline_vars =
            rewrite_pipeline_vars::RewritePipelineVarOutput::new(ir_meta, &self.types);

        for &var_id in ir_meta.all_global_variables() {
            // If variable is rewritten, don't output its global declaration
            if pipeline_vars.is_input(var_id) || pipeline_vars.is_output(var_id) {
                continue;
            }

            let var = &self.variables[&var_id];
            // TODO: Check if it's a builtin or needs suppression
            self.global_variables.push_str(&var.text);
            self.global_variables.push_str("\n");
        }

        self.pipeline_vars = Some(pipeline_vars);
    }

    fn begin_block(&mut self, ir_meta: &IRMeta, variables: &[VariableId]) -> Self::BlockResult {
        let mut s = String::new();
        s.push_str("{\n");
        for &var_id in variables {
            let var = &self.variables[&var_id];
            s.push_str("  ");
            s.push_str(&var.text);
            s.push_str("\n");
        }
        s
    }

    fn merge_blocks(&mut self, blocks: Vec<Self::BlockResult>) -> Self::BlockResult {
        blocks.join("")
    }

    fn swizzle_single(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        id: TypedId,
        index: u32,
    ) {
        let expr = self.get_expression(id);
        let comp = match index {
            0 => "x",
            1 => "y",
            2 => "z",
            3 => "w",
            _ => "x",
        };
        self.expressions.insert(result, format!("{}.{}", expr, comp));
    }

    fn swizzle_multi(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        id: TypedId,
        indices: &[u32],
    ) {
        let expr = self.get_expression(id);
        let comps: String = indices
            .iter()
            .map(|&i| match i {
                0 => 'x',
                1 => 'y',
                2 => 'z',
                3 => 'w',
                _ => 'x',
            })
            .collect();
        self.expressions.insert(result, format!("{}.{}", expr, comps));
    }

    fn index(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        id: TypedId,
        index: TypedId,
    ) {
        let expr = self.get_expression(id);
        let idx = self.get_expression(index);
        self.expressions.insert(result, format!("{}[{}]", expr, idx));
    }

    fn select_field(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        id: TypedId,
        index: u32,
        field: &Field,
    ) {
        let expr = self.get_expression(id);
        // We need the field name.
        // TODO: Field names might need mangling matching struct definition.
        let field_name = Self::name_str(&field.name, TEMP_STRUCT_FIELD_PREFIX, index);
        self.expressions.insert(result, format!("{}.{}", expr, field_name));
    }

    fn construct_single(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        type_id: TypeId,
        id: TypedId,
    ) {
        let type_text = &self.types[&type_id].text;
        let val = self.get_expression(id);
        self.expressions.insert(result, format!("{}({})", type_text, val));
    }

    fn construct_multi(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        type_id: TypeId,
        ids: &[TypedId],
    ) {
        let type_text = &self.types[&type_id].text;
        let args = ids.iter().map(|id| self.get_expression(*id)).collect::<Vec<_>>().join(", ");
        self.expressions.insert(result, format!("{}({})", type_text, args));
    }

    fn load(&mut self, _block: &mut Self::BlockResult, result: RegisterId, pointer: TypedId) {
        // Implicit load in WGSL if variable, but if pointer we might need deref (*ptr)
        // For now assume implicit or handled by get_expression
        let expr = self.get_expression(pointer);
        // If it's a pointer type variable in WGSL (like function param), we might need *
        // but let's assume auto-deref for now or that we simply alias the expression string.
        self.expressions.insert(result, expr);
    }

    fn store(&mut self, block: &mut Self::BlockResult, pointer: TypedId, value: TypedId) {
        let ptr_expr = self.get_expression(pointer);
        let val_expr = self.get_expression(value);
        writeln!(block, "  {} = {};", ptr_expr, val_expr).unwrap();
    }

    fn call(
        &mut self,
        block: &mut Self::BlockResult,
        result: Option<RegisterId>,
        function_id: FunctionId,
        params: &[TypedId],
    ) {
        let func_name = &self.functions[&function_id].name;
        let args = params.iter().map(|id| self.get_expression(*id)).collect::<Vec<_>>().join(", ");
        let call_expr = format!("{}({})", func_name, args);

        if let Some(res) = result {
            self.expressions.insert(res, call_expr);
        } else {
            writeln!(block, "  {};", call_expr).unwrap();
        }
    }

    fn unary(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        unary_op: UnaryOpCode,
        id: TypedId,
    ) {
        let val = self.get_expression(id);
        let expr = match unary_op {
            UnaryOpCode::Negate => format!("-{}", val),
            UnaryOpCode::LogicalNot => format!("!{}", val),
            UnaryOpCode::BitwiseNot => format!("~{}", val),
            UnaryOpCode::Any => format!("any({})", val),
            UnaryOpCode::All => format!("all({})", val),
            // TODO: Other unary ops mappings
            _ => format!("unary_op_{:?}({})", unary_op, val),
        };
        self.expressions.insert(result, expr);
    }

    fn binary(
        &mut self,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        binary_op: BinaryOpCode,
        lhs: TypedId,
        rhs: TypedId,
    ) {
        let l = self.get_expression(lhs);
        let r = self.get_expression(rhs);
        let op = match binary_op {
            BinaryOpCode::Add => "+",
            BinaryOpCode::Sub => "-",
            BinaryOpCode::Mul => "*",
            BinaryOpCode::Div => "/",
            BinaryOpCode::IMod => "%",
            BinaryOpCode::Equal => "==",
            BinaryOpCode::NotEqual => "!=",
            BinaryOpCode::LessThan => "<",
            BinaryOpCode::GreaterThan => ">",
            BinaryOpCode::LessThanEqual => "<=",
            BinaryOpCode::GreaterThanEqual => ">=",
            BinaryOpCode::LogicalXor => "!=", // bool xor is !=
            BinaryOpCode::BitwiseAnd => "&",
            BinaryOpCode::BitwiseOr => "|",
            BinaryOpCode::BitwiseXor => "^",
            BinaryOpCode::BitShiftLeft => "<<",
            BinaryOpCode::BitShiftRight => ">>",
            // TODO: builtin functions for other ops
            _ => "??",
        };

        let expr = if op == "??" {
            format!("binary_op_{:?}({}, {})", binary_op, l, r)
        } else {
            format!("({} {} {})", l, op, r)
        };
        self.expressions.insert(result, expr);
    }

    fn built_in(
        &mut self,
        block: &mut Self::BlockResult,
        result: Option<RegisterId>,
        built_in_op: BuiltInOpCode,
        args: &[TypedId],
    ) {
        let arg_strs = args.iter().map(|a| self.get_expression(*a)).collect::<Vec<_>>().join(", ");
        let name = match built_in_op {
            BuiltInOpCode::Mix => "mix",
            BuiltInOpCode::Clamp => "clamp",
            // TODO: Map all builtins
            _ => "builtin_TODO",
        };
        let expr = format!("{}({})", name, arg_strs);
        if let Some(res) = result {
            self.expressions.insert(res, expr);
        } else {
            writeln!(block, "  {};", expr).unwrap();
        }
    }

    fn texture(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        _is_proj: bool,
        _offset: Option<TypedId>,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        // TODO: sampler/texture split. WGSL takes texture and sampler separate.
        // IR might need to provide both IDs or we deduce one name from another if we rely on names.
        // Assuming 'sampler' here is the texture object? Or combined?
        // For now, placeholder.
        self.expressions.insert(result, format!("textureSample({}, sampler_for_{}, {})", t, t, c));
    }

    fn texture_compare(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        compare: TypedId,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let cmp = self.get_expression(compare);
        self.expressions.insert(
            result,
            format!("textureSampleCompare({}, sampler_for_{}, {}, {})", t, t, c, cmp),
        );
    }

    fn texture_lod(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        _is_proj: bool,
        lod: TypedId,
        _offset: Option<TypedId>,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let l = self.get_expression(lod);
        self.expressions
            .insert(result, format!("textureSampleLevel({}, sampler_for_{}, {}, {})", t, t, c, l));
    }

    fn texture_compare_lod(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        compare: TypedId,
        lod: TypedId,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let cmp = self.get_expression(compare);
        let l = self.get_expression(lod);
        self.expressions.insert(
            result,
            format!("textureSampleCompareLevel({}, sampler_for_{}, {}, {}, {})", t, t, c, cmp, l),
        );
    }

    fn texture_bias(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        _is_proj: bool,
        bias: TypedId,
        _offset: Option<TypedId>,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let b = self.get_expression(bias);
        self.expressions
            .insert(result, format!("textureSampleBias({}, sampler_for_{}, {}, {})", t, t, c, b));
    }

    fn texture_compare_bias(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        compare: TypedId,
        bias: TypedId,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let cmp = self.get_expression(compare);
        let b = self.get_expression(bias);
        // WGSL doesn't support bias with compare
        self.expressions
            .insert(result, format!("textureSampleCompareBias_TODO({}, {}, {}, {})", t, c, cmp, b));
    }

    fn texture_grad(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        _is_proj: bool,
        dx: TypedId,
        dy: TypedId,
        _offset: Option<TypedId>,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let x = self.get_expression(dx);
        let y = self.get_expression(dy);
        self.expressions.insert(
            result,
            format!("textureSampleGrad({}, sampler_for_{}, {}, {}, {})", t, t, c, x, y),
        );
    }

    fn texture_gather(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        _offset: Option<TypedId>,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        self.expressions.insert(result, format!("textureGather({}, sampler_for_{}, {})", t, t, c));
    }

    fn texture_gather_component(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        component: TypedId,
        _offset: Option<TypedId>,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let comp = self.get_expression(component);
        self.expressions.insert(
            result,
            format!("textureGatherComponent({}, sampler_for_{}, {}, {})", t, t, c, comp),
        );
    }

    fn texture_gather_ref(
        &mut self,
        _ir_meta: &IRMeta,
        _block: &mut Self::BlockResult,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        refz: TypedId,
        _offset: Option<TypedId>,
    ) {
        let t = self.get_expression(sampler);
        let c = self.get_expression(coord);
        let r = self.get_expression(refz);
        self.expressions.insert(
            result,
            format!("textureGatherCompare({}, sampler_for_{}, {}, {})", t, t, c, r),
        );
    }

    fn branch_discard(&mut self, block: &mut Self::BlockResult) {
        writeln!(block, "  discard;").unwrap();
    }

    fn branch_return(&mut self, block: &mut Self::BlockResult, value: Option<TypedId>) {
        if let Some(val) = value {
            let expr = self.get_expression(val);
            writeln!(block, "  return {};", expr).unwrap();
        } else {
            writeln!(block, "  return;").unwrap();
        }
    }

    fn branch_break(&mut self, block: &mut Self::BlockResult) {
        writeln!(block, "  break;").unwrap();
    }

    fn branch_continue(&mut self, block: &mut Self::BlockResult) {
        writeln!(block, "  continue;").unwrap();
    }

    fn branch_if(
        &mut self,
        block: &mut Self::BlockResult,
        condition: TypedId,
        true_block: Option<Self::BlockResult>,
        false_block: Option<Self::BlockResult>,
    ) {
        let cond = self.get_expression(condition);
        writeln!(block, "  if ({}) {{", cond).unwrap();
        if let Some(tb) = true_block {
            block.push_str(&Self::indent(tb));
        }
        block.push_str("  }");
        if let Some(fb) = false_block {
            block.push_str(" else {\n");
            block.push_str(&Self::indent(fb));
            block.push_str("  }");
        }
        block.push_str("\n");
    }

    fn branch_loop(
        &mut self,
        block: &mut Self::BlockResult,
        loop_condition_block: Option<Self::BlockResult>,
        body_block: Option<Self::BlockResult>,
    ) {
        writeln!(block, "  loop {{").unwrap();
        // WGSL loops are simple loops. Condition and updates must be inside.
        // loop_condition_block in IR usually contains the check and a break.
        if let Some(cb) = loop_condition_block {
            block.push_str(&Self::indent(cb));
        }
        if let Some(bb) = body_block {
            block.push_str(&Self::indent(bb));
        }
        writeln!(block, "  }}").unwrap();
    }

    fn branch_do_loop(
        &mut self,
        block: &mut Self::BlockResult,
        body_block: Option<Self::BlockResult>,
    ) {
        // Do-loop in WGSL? loop { body; if (!cond) break; }
        writeln!(block, "  loop {{").unwrap();
        if let Some(bb) = body_block {
            block.push_str(&Self::indent(bb));
        }
        writeln!(block, "  }}").unwrap();
    }

    fn branch_loop_if(&mut self, block: &mut Self::BlockResult, condition: TypedId) {
        // IR LoopIf jumps to body if true, merges if false.
        // So this corresponds to: if (condition) { } else { break; }
        // or just: if (!condition) { break; }
        let cond = self.get_expression(condition);
        writeln!(block, "  if (!{}) {{ break; }}", cond).unwrap();
    }

    fn branch_switch(
        &mut self,
        block: &mut Self::BlockResult,
        value: TypedId,
        case_ids: &[Option<ConstantId>],
        case_blocks: Vec<Self::BlockResult>,
    ) {
        let val = self.get_expression(value);
        writeln!(block, "  switch {} {{", val).unwrap();

        for (i, case_block) in case_blocks.into_iter().enumerate() {
            let id_opt = case_ids[i];
            if let Some(cid) = id_opt {
                let c = &self.constants[&cid];
                writeln!(block, "    case {}: {{", c.text).unwrap();
            } else {
                writeln!(block, "    default: {{").unwrap();
            }
            block.push_str(&Self::indent(case_block));
            writeln!(block, "    }}").unwrap();
        }
        writeln!(block, "  }}").unwrap();
    }

    fn end_function(&mut self, block: Self::BlockResult, id: FunctionId) {
        let mut func = self.functions.get_mut(&id).unwrap();
        // Add body
        func.text.push_str(" {\n");
        func.text.push_str(&Self::indent(block));
        func.text.push_str("}\n");

        self.function_declarations.push_str(&func.text);
        self.function_declarations.push_str("\n");
    }
}
