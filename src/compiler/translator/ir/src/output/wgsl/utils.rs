// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

use crate::ir::*;
use std::fmt::Write;

pub fn write_name_str(out: &mut String, name: &Name, temp_prefix: &str, id: u32) {
    match name.source {
        NameSource::ShaderInterface => {
            // Ensure user symbols don't clash with WGSL keywords.
            if !name.name.is_empty() {
                // Legacy behavior: prefix with _u
                write!(out, "_u{}", name.name).unwrap();
            }
        }
        NameSource::Internal => {
            out.push_str(name.name);
        }
        NameSource::Temporary => {
            write!(out, "{}{}{}", temp_prefix, name.name, id).unwrap();
        }
    }
}

pub fn get_name_str(name: &Name, temp_prefix: &str, id: u32) -> String {
    let mut s = String::new();
    write_name_str(&mut s, name, temp_prefix, id);
    s
}

pub fn get_built_in_name_str(built_in: BuiltIn, shader_type: ShaderType) -> String {
    format!("{}_", built_in.glsl_name(shader_type))
}

pub fn write_wgsl_bare_type_name_str(out: &mut String, ir_meta: &IRMeta, type_id: TypeId) {
    let type_info = ir_meta.get_type(type_id);
    match type_info {
        Type::Scalar(basic) => match basic {
            BasicType::Void => out.push_str("void"),
            BasicType::Float => out.push_str("f32"),
            BasicType::Int => out.push_str("i32"),
            BasicType::Uint => out.push_str("u32"),
            BasicType::Bool => out.push_str("bool"),
            // TODO: atomic_uint -> atomic<u32>
            BasicType::AtomicCounter => out.push_str("atomic<u32>"),
            BasicType::YuvCscStandard => out.push_str("u32"), // Placeholder
        },
        Type::Struct(name, _, specialization) => {
             let prefix = if *specialization == StructSpecialization::InterfaceBlock {
                 TEMP_STRUCT_PREFIX
            } else {
                 TEMP_STRUCT_PREFIX
            };
            write_name_str(out, name, prefix, type_id.id);
        }
        Type::Image(_basic, _image_type) => {
                // Variables of sampler type should be written elsewhere since they require special
                // handling; they are split into two different variables in WGSL.

                // TODO(anglebug.com/389145696): this is reachable if a sampler is passed as a
                // function parameter. They should be monomorphized.

                out.push_str("UNIMPLEMENTED_sampler");
        }
        Type::Pointer(_pointee) => {
             // Write the pointee type name for now.
             // TODO: depends on how we want to output pointers.
             write_wgsl_bare_type_name_str(out, ir_meta, type_info.get_element_type_id().unwrap());
        }
        _ => {
            // Should not happen for bare type name?
             panic!("Unexpected type in write_wgsl_bare_type_name: {:?}", type_info);
        }
    }
}

pub fn get_wgsl_bare_type_name_str(ir_meta: &IRMeta, type_id: TypeId) -> String {
    let mut s = String::new();
    write_wgsl_bare_type_name_str(&mut s, ir_meta, type_id);
    s
}

pub fn write_wgsl_type_str(out: &mut String, ir_meta: &IRMeta, type_id: TypeId) {
    let type_info = ir_meta.get_type(type_id);
    match type_info {
        Type::Array(elem_id, count) => {
            out.push_str("array<");
            // TODO: ElementTypeNeedsUniformWrapperStruct check (skipped for now)
            write_wgsl_type_str(out, ir_meta, *elem_id);
            write!(out, ", {}>", count).unwrap();
        }
        Type::UnsizedArray(elem_id) => {
             out.push_str("array<");
             write_wgsl_type_str(out, ir_meta, *elem_id);
             out.push_str(">");
        }
        Type::Vector(elem_id, count) => {
            write!(out, "vec{}<", count).unwrap();
            write_wgsl_bare_type_name_str(out, ir_meta, *elem_id);
            out.push_str(">");
        }
        Type::Matrix(col_type_id, count) => {
            // In IR Matrix(col_type, count), col_type is a Vector.
            // WGSL: matCxR<T>.
            let col_type = ir_meta.get_type(*col_type_id);
            if let Type::Vector(scalar_id, rows) = col_type {
                 // TODO: wrapper check (skipped for now)
                 write!(out, "mat{}x{}<", count, rows).unwrap();
                 write_wgsl_bare_type_name_str(out, ir_meta, *scalar_id);
                 out.push_str(">");
            } else {
                panic!("Matrix column type must be vector");
            }
        }
        Type::Pointer(pointee) => {
             write_wgsl_type_str(out, ir_meta, *pointee);
        }
        Type::DeadCodeEliminated => {}
        _ => {
            write_wgsl_bare_type_name_str(out, ir_meta, type_id);
        }
    }
}

pub fn get_wgsl_type_str(ir_meta: &IRMeta, type_id: TypeId) -> String {
    let mut s = String::new();
    write_wgsl_type_str(&mut s, ir_meta, type_id);
    s
}
