// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Output legacy AST from the IR.  This generator will no longer be needed once the translator is
// entirely converted to IR.

// TODO: remove when done
#![allow(unused_variables)]

use crate::ir::*;
use crate::*;

const SYMBOL_NAME_NO_ID: u32 = 0xFFFFFFFF;

#[cxx::bridge(namespace = "sh::ir::ffi")]
mod ffi {
    #[derive(Copy, Clone)]
    #[repr(u32)]
    enum ASTSymbolType {
        BuiltIn,
        UserDefined,
        AngleInternal,
        Empty,
    }

    unsafe extern "C++" {
        include!("compiler/translator/ir/src/builder.rs.h");

        // Forward the legacy AST types from builder since it already defines the same types.
        type ASTPrecision = crate::builder::ffi::ASTPrecision;
        type ASTBasicType = crate::builder::ffi::ASTBasicType;
        type ASTQualifier = crate::builder::ffi::ASTQualifier;
        type ASTLayoutImageInternalFormat = crate::builder::ffi::ASTLayoutImageInternalFormat;
        type ASTLayoutMatrixPacking = crate::builder::ffi::ASTLayoutMatrixPacking;
        type ASTLayoutBlockStorage = crate::builder::ffi::ASTLayoutBlockStorage;
        type ASTLayoutDepth = crate::builder::ffi::ASTLayoutDepth;
        type ASTYuvCscStandardEXT = crate::builder::ffi::ASTYuvCscStandardEXT;
        // TODO: not needed?
        //type ASTLayoutPrimitiveType = crate::builder::ffi::ASTLayoutPrimitiveType;
        //type ASTLayoutTessEvaluationType = crate::builder::ffi::ASTLayoutTessEvaluationType;
        // TODO: not needed?
        //type ASTShaderType = crate::builder::ffi::ASTShaderType;
        type ASTLayoutQualifier = crate::builder::ffi::ASTLayoutQualifier;
        type ASTMemoryQualifier = crate::builder::ffi::ASTMemoryQualifier;
        type ASTType = crate::builder::ffi::ASTType;
        // TODO: not needed?
        //type ASTField = crate::builder::ffi::ASTField;
        //type ASTStruct<'a> = crate::builder::ffi::ASTStruct<'a>;

        #[namespace = "sh"]
        type TCompiler;
        #[namespace = "sh"]
        type TType;
        #[namespace = "sh"]
        type TFunction;
        #[namespace = "sh"]
        type TIntermNode;
        #[namespace = "sh"]
        type TIntermTyped;
        #[namespace = "sh"]
        type TIntermBlock;
    }

    struct ASTFieldInfo {
        name: &'static str,
        base_type: *const TType,
        ast_type: ASTType,
    }

    struct SymbolName {
        name: &'static str,
        symbol_type: ASTSymbolType,
        // In some cases, the IR may generate variables with the same name, such as in
        // duplicate_block().  The ID is appended to temporary names to ensure no duplication.
        // When ID is SYMBOL_NAME_NO_ID, the ID should not be appended.
        id: u32,
    }

    unsafe extern "C++" {
        include!("compiler/translator/ir/src/output/ir_to_legacy.h");

        // SAFETY: The following functions produce an AST in C++ and use pool-allocated objects of
        // TType, TInterm* etc.  They take `*mut` pointers mirroring the existing legacy C++ AST
        // code.
        unsafe fn make_basic_type(basic_type: ASTBasicType) -> *mut TType;
        unsafe fn make_vector_type(scalar_type: *const TType, count: u32) -> *mut TType;
        unsafe fn make_matrix_type(vector_type: *const TType, count: u32) -> *mut TType;
        unsafe fn make_array_type(element_type: *const TType, count: u32) -> *mut TType;
        unsafe fn make_unsized_array_type(element_type: *const TType) -> *mut TType;
        unsafe fn make_struct_type(
            compiler: *mut TCompiler,
            name: &SymbolName,
            fields: &[ASTFieldInfo],
            is_interface_block: bool,
        ) -> *mut TType;
        unsafe fn declare_struct(
            compiler: *mut TCompiler,
            struct_type: *const TType,
        ) -> *mut TIntermNode;

        unsafe fn make_float_constant(f: f32) -> *mut TIntermTyped;
        unsafe fn make_int_constant(i: i32) -> *mut TIntermTyped;
        unsafe fn make_uint_constant(u: u32) -> *mut TIntermTyped;
        unsafe fn make_bool_constant(b: bool) -> *mut TIntermTyped;
        unsafe fn make_yuv_csc_constant(yuv_csc: ASTYuvCscStandardEXT) -> *mut TIntermTyped;
        unsafe fn make_composite_constant(
            elements: &[*mut TIntermTyped],
            constant_type: *const TType,
        ) -> *mut TIntermTyped;
        unsafe fn make_constant_variable(
            compiler: *mut TCompiler,
            constant_type: *const TType,
        ) -> *mut TIntermTyped;

        unsafe fn make_variable(
            compiler: *mut TCompiler,
            name: &SymbolName,
            base_type: *const TType,
            ast_type: &ASTType,
        ) -> *mut TIntermTyped;
        unsafe fn declare_variable(variable: *mut TIntermTyped) -> *mut TIntermNode;
        unsafe fn declare_variable_with_initializer(
            variable: *mut TIntermTyped,
            value: *mut TIntermTyped,
        ) -> *mut TIntermNode;

        // TODO: update the qualifier of function param variables to the correct
        // EvqParamIn/Out/etc. Ideally in C++ after passing to ffi function all in one go.
        unsafe fn make_function(
            compiler: *mut TCompiler,
            name: &SymbolName,
            return_type: *const TType,
            return_ast_type: &ASTType,
            params: &[*mut TIntermTyped],
            param_directions: &[ASTQualifier],
        ) -> *mut TFunction;
        unsafe fn declare_function(
            function: *const TFunction,
            body: *mut TIntermBlock,
        ) -> *mut TIntermNode;

        unsafe fn make_interm_block() -> *mut TIntermBlock;
        unsafe fn append_instructions_to_block(
            block: *mut TIntermBlock,
            nodes: &[*mut TIntermNode],
        );
        unsafe fn append_blocks_to_block(
            block: *mut TIntermBlock,
            blocks_to_append: &[*mut TIntermBlock],
        );

        // TODO: remember to setIsTreeRoot() on the root block when returning it back to C++
        // (likely in C++ itself).
    }
}

use ffi::TCompiler;
use ffi::TFunction;
use ffi::TIntermBlock;
use ffi::TIntermNode;
use ffi::TIntermTyped;
use ffi::TType;

pub struct Generator {
    // The IR types are mapped to a base TType; which are augmented with layout qualifiers etc when
    // variables / functions are declared.
    types: HashMap<TypeId, *mut TType>,
    // Small constants are stored in TIntermConstantUnion.  Larger constants are stored in a global
    // variable (in global_variables, with a TIntermSymbol stashed here).
    constants: HashMap<ConstantId, *mut TIntermTyped>,
    variables: HashMap<VariableId, *mut TIntermTyped>,
    functions: HashMap<FunctionId, *mut TFunction>,

    // Global nodes like layout(early_fragment_tests).
    preamble: Vec<*mut TIntermNode>,
    // Struct type declarations
    type_declarations: Vec<*mut TIntermNode>,
    // List of global variables declarations.
    global_variables: Vec<*mut TIntermNode>,
    // The functions (TIntermFunctionDeclaration) in call DAG order
    function_declarations: Vec<*mut TIntermNode>,

    // Every register is a typed value, mapped to a TIntermTyped.  Later when the register is used,
    // the corresponding node is used as child of a new node.  The first use of the node can
    // directly use the pointer, but consecutive uses need to deepCopy() the node.  Unconditional
    // deepCopy() is simpler, but can lead to lots of unnecessary copies.  `needs_deep_copy` tracks
    // this.
    expressions: HashMap<RegisterId, *mut TIntermTyped>,
    needs_deep_copy: HashSet<RegisterId>,

    // Used by legacy code to declare types and variables.
    legacy_compiler: *mut TCompiler,
    // Derived from the GLSL version, used to decide which built-in to use, e.g. texture2D() vs
    // texture() and other ES1 vs ES3 differences.
    is_es1: bool,
}

impl From<Precision> for ffi::ASTPrecision {
    fn from(precision: Precision) -> Self {
        match precision {
            Precision::Low => ffi::ASTPrecision::Low,
            Precision::Medium => ffi::ASTPrecision::Medium,
            Precision::High => ffi::ASTPrecision::High,
            _ => ffi::ASTPrecision::Undefined,
        }
    }
}

impl From<YuvCscStandard> for ffi::ASTYuvCscStandardEXT {
    fn from(value: YuvCscStandard) -> Self {
        match value {
            YuvCscStandard::Itu601 => ffi::ASTYuvCscStandardEXT::Itu601,
            YuvCscStandard::Itu601FullRange => ffi::ASTYuvCscStandardEXT::Itu601FullRange,
            YuvCscStandard::Itu709 => ffi::ASTYuvCscStandardEXT::Itu709,
        }
    }
}

//impl From<TessellationPrimitive> for ffi::ASTLayoutTessEvaluationType {
//    fn from(value: TessellationPrimitive) -> Self {
//        match value {
//            TessellationPrimitive::Undefined => ffi::ASTLayoutTessEvaluationType::Undefined,
//            TessellationPrimitive::Triangles => ffi::ASTLayoutTessEvaluationType::Triangles,
//            TessellationPrimitive::Quads => ffi::ASTLayoutTessEvaluationType::Quads,
//            TessellationPrimitive::Isolines => ffi::ASTLayoutTessEvaluationType::Isolines,
//        }
//    }
//}
//
//impl From<TessellationSpacing> for ffi::ASTLayoutTessEvaluationType {
//    fn from(value: TessellationSpacing) -> Self {
//        match value {
//            TessellationSpacing::Undefined => ffi::ASTLayoutTessEvaluationType::Undefined,
//            TessellationSpacing::EqualSpacing => ffi::ASTLayoutTessEvaluationType::EqualSpacing,
//            TessellationSpacing::FractionalEvenSpacing => {
//                ffi::ASTLayoutTessEvaluationType::FractionalEvenSpacing
//            }
//            TessellationSpacing::FractionalOddSpacing => {
//                ffi::ASTLayoutTessEvaluationType::FractionalOddSpacing
//            }
//        }
//    }
//}
//
//impl From<TessellationOrdering> for ffi::ASTLayoutTessEvaluationType {
//    fn from(value: TessellationOrdering) -> Self {
//        match value {
//            TessellationOrdering::Undefined => ffi::ASTLayoutTessEvaluationType::Undefined,
//            TessellationOrdering::Cw => ffi::ASTLayoutTessEvaluationType::Cw,
//            TessellationOrdering::Ccw => ffi::ASTLayoutTessEvaluationType::Ccw,
//        }
//    }
//}

//impl From<GeometryPrimitive> for ffi::ASTLayoutPrimitiveType {
//    fn from(value: GeometryPrimitive) -> Self {
//        match value {
//            GeometryPrimitive::Undefined => ffi::ASTLayoutPrimitiveType::Undefined,
//            GeometryPrimitive::Points => ffi::ASTLayoutPrimitiveType::Points,
//            GeometryPrimitive::Lines => ffi::ASTLayoutPrimitiveType::Lines,
//            GeometryPrimitive::LinesAdjacency => ffi::ASTLayoutPrimitiveType::LinesAdjacency,
//            GeometryPrimitive::Triangles => ffi::ASTLayoutPrimitiveType::Triangles,
//            GeometryPrimitive::TrianglesAdjacency => {
//                ffi::ASTLayoutPrimitiveType::TrianglesAdjacency
//            }
//            GeometryPrimitive::LineStrip => ffi::ASTLayoutPrimitiveType::LineStrip,
//            GeometryPrimitive::TriangleStrip => ffi::ASTLayoutPrimitiveType::TriangleStrip,
//        }
//    }
//}

impl From<BlockStorage> for ffi::ASTLayoutBlockStorage {
    fn from(value: BlockStorage) -> Self {
        match value {
            BlockStorage::Shared => ffi::ASTLayoutBlockStorage::Shared,
            BlockStorage::Packed => ffi::ASTLayoutBlockStorage::Packed,
            BlockStorage::Std140 => ffi::ASTLayoutBlockStorage::Std140,
            BlockStorage::Std430 => ffi::ASTLayoutBlockStorage::Std430,
        }
    }
}

impl From<MatrixPacking> for ffi::ASTLayoutMatrixPacking {
    fn from(value: MatrixPacking) -> Self {
        match value {
            MatrixPacking::RowMajor => ffi::ASTLayoutMatrixPacking::RowMajor,
            MatrixPacking::ColumnMajor => ffi::ASTLayoutMatrixPacking::ColumnMajor,
        }
    }
}

impl From<Depth> for ffi::ASTLayoutDepth {
    fn from(value: Depth) -> Self {
        match value {
            Depth::Any => ffi::ASTLayoutDepth::Any,
            Depth::Greater => ffi::ASTLayoutDepth::Greater,
            Depth::Less => ffi::ASTLayoutDepth::Less,
            Depth::Unchanged => ffi::ASTLayoutDepth::Unchanged,
        }
    }
}

impl From<ImageInternalFormat> for ffi::ASTLayoutImageInternalFormat {
    fn from(value: ImageInternalFormat) -> Self {
        match value {
            ImageInternalFormat::RGBA32F => ffi::ASTLayoutImageInternalFormat::RGBA32F,
            ImageInternalFormat::RGBA16F => ffi::ASTLayoutImageInternalFormat::RGBA16F,
            ImageInternalFormat::R32F => ffi::ASTLayoutImageInternalFormat::R32F,
            ImageInternalFormat::RGBA32UI => ffi::ASTLayoutImageInternalFormat::RGBA32UI,
            ImageInternalFormat::RGBA16UI => ffi::ASTLayoutImageInternalFormat::RGBA16UI,
            ImageInternalFormat::RGBA8UI => ffi::ASTLayoutImageInternalFormat::RGBA8UI,
            ImageInternalFormat::R32UI => ffi::ASTLayoutImageInternalFormat::R32UI,
            ImageInternalFormat::RGBA32I => ffi::ASTLayoutImageInternalFormat::RGBA32I,
            ImageInternalFormat::RGBA16I => ffi::ASTLayoutImageInternalFormat::RGBA16I,
            ImageInternalFormat::RGBA8I => ffi::ASTLayoutImageInternalFormat::RGBA8I,
            ImageInternalFormat::R32I => ffi::ASTLayoutImageInternalFormat::R32I,
            ImageInternalFormat::RGBA8 => ffi::ASTLayoutImageInternalFormat::RGBA8,
            ImageInternalFormat::RGBA8SNORM => ffi::ASTLayoutImageInternalFormat::RGBA8SNORM,
        }
    }
}

impl Generator {
    pub fn new(legacy_compiler: *mut TCompiler, is_es1: bool) -> Generator {
        Generator {
            types: HashMap::new(),
            constants: HashMap::new(),
            variables: HashMap::new(),
            functions: HashMap::new(),
            preamble: Vec::new(),
            type_declarations: Vec::new(),
            global_variables: Vec::new(),
            function_declarations: Vec::new(),
            expressions: HashMap::new(),
            needs_deep_copy: HashSet::new(),
            legacy_compiler,
            is_es1,
        }
    }

    fn legacy_symbol_type(name: &Name) -> ffi::ASTSymbolType {
        if name.name.starts_with("gl_") {
            ffi::ASTSymbolType::BuiltIn
        } else {
            match name.source {
                NameSource::ShaderInterface => ffi::ASTSymbolType::UserDefined,
                NameSource::Internal => ffi::ASTSymbolType::AngleInternal,
                NameSource::Temporary => {
                    if name.name.is_empty() {
                        ffi::ASTSymbolType::Empty
                    } else {
                        ffi::ASTSymbolType::UserDefined
                    }
                }
            }
        }
    }

    fn id_to_append(name: &Name, id: u32) -> u32 {
        if name.source == NameSource::Temporary && !name.name.is_empty() {
            id
        } else {
            SYMBOL_NAME_NO_ID
        }
    }

    fn legacy_param_direction(direction: FunctionParamDirection) -> ffi::ASTQualifier {
        match direction {
            FunctionParamDirection::Input => ffi::ASTQualifier::ParamIn,
            FunctionParamDirection::Output => ffi::ASTQualifier::ParamOut,
            FunctionParamDirection::InputOutput => ffi::ASTQualifier::ParamInOut,
        }
    }

    fn legacy_blend_equation_advanced(equations: &AdvancedBlendEquations) -> u32 {
        // Identical to gl::BlendEquationType, only including advanced blend equations.
        const BLEND_MULTIPLY: u32 = 1 << 6;
        const BLEND_SCREEN: u32 = 1 << 7;
        const BLEND_OVERLAY: u32 = 1 << 8;
        const BLEND_DARKEN: u32 = 1 << 9;
        const BLEND_LIGHTEN: u32 = 1 << 10;
        const BLEND_COLORDODGE: u32 = 1 << 11;
        const BLEND_COLORBURN: u32 = 1 << 12;
        const BLEND_HARDLIGHT: u32 = 1 << 13;
        const BLEND_SOFTLIGHT: u32 = 1 << 14;
        const BLEND_DIFFERENCE: u32 = 1 << 16;
        const BLEND_EXCLUSION: u32 = 1 << 18;
        const BLEND_HSL_HUE: u32 = 1 << 19;
        const BLEND_HSL_SATURATION: u32 = 1 << 20;
        const BLEND_HSL_COLOR: u32 = 1 << 21;
        const BLEND_HSL_LUMINOSITY: u32 = 1 << 22;

        let mut value = 0;

        if equations.multiply {
            value |= BLEND_MULTIPLY;
        }
        if equations.screen {
            value |= BLEND_SCREEN;
        }
        if equations.overlay {
            value |= BLEND_OVERLAY;
        }
        if equations.darken {
            value |= BLEND_DARKEN;
        }
        if equations.lighten {
            value |= BLEND_LIGHTEN;
        }
        if equations.colordodge {
            value |= BLEND_COLORDODGE;
        }
        if equations.colorburn {
            value |= BLEND_COLORBURN;
        }
        if equations.hardlight {
            value |= BLEND_HARDLIGHT;
        }
        if equations.softlight {
            value |= BLEND_SOFTLIGHT;
        }
        if equations.difference {
            value |= BLEND_DIFFERENCE;
        }
        if equations.exclusion {
            value |= BLEND_EXCLUSION;
        }
        if equations.hsl_hue {
            value |= BLEND_HSL_HUE;
        }
        if equations.hsl_saturation {
            value |= BLEND_HSL_SATURATION;
        }
        if equations.hsl_color {
            value |= BLEND_HSL_COLOR;
        }
        if equations.hsl_luminosity {
            value |= BLEND_HSL_LUMINOSITY;
        }

        value
    }

    fn legacy_basic_type(basic_type: BasicType) -> ffi::ASTBasicType {
        match basic_type {
            BasicType::Void => ffi::ASTBasicType::Void,
            BasicType::Float => ffi::ASTBasicType::Float,
            BasicType::Int => ffi::ASTBasicType::Int,
            BasicType::Uint => ffi::ASTBasicType::UInt,
            BasicType::Bool => ffi::ASTBasicType::Bool,
            BasicType::AtomicCounter => ffi::ASTBasicType::AtomicCounter,
            BasicType::YuvCscStandard => ffi::ASTBasicType::YuvCscStandardEXT,
        }
    }

    fn legacy_image_basic_type(
        image_basic_type: ImageBasicType,
        image_type: ImageType,
    ) -> ffi::ASTBasicType {
        match image_type.dimension {
            ImageDimension::D2 => match image_basic_type {
                ImageBasicType::Float => {
                    if image_type.is_sampled {
                        if image_type.is_shadow {
                            if image_type.is_array {
                                ffi::ASTBasicType::Sampler2DArrayShadow
                            } else {
                                ffi::ASTBasicType::Sampler2DShadow
                            }
                        } else {
                            match (image_type.is_ms, image_type.is_array) {
                                (false, false) => ffi::ASTBasicType::Sampler2D,
                                (false, true) => ffi::ASTBasicType::Sampler2DArray,
                                (true, false) => ffi::ASTBasicType::Sampler2DMS,
                                (true, true) => ffi::ASTBasicType::Sampler2DMSArray,
                            }
                        }
                    } else {
                        match (image_type.is_ms, image_type.is_array) {
                            (false, false) => ffi::ASTBasicType::Image2D,
                            (false, true) => ffi::ASTBasicType::Image2DArray,
                            (true, false) => ffi::ASTBasicType::Image2DMS,
                            (true, true) => ffi::ASTBasicType::Image2DMSArray,
                        }
                    }
                }
                ImageBasicType::Int => {
                    if image_type.is_sampled {
                        match (image_type.is_ms, image_type.is_array) {
                            (false, false) => ffi::ASTBasicType::ISampler2D,
                            (false, true) => ffi::ASTBasicType::ISampler2DArray,
                            (true, false) => ffi::ASTBasicType::ISampler2DMS,
                            (true, true) => ffi::ASTBasicType::ISampler2DMSArray,
                        }
                    } else {
                        match (image_type.is_ms, image_type.is_array) {
                            (false, false) => ffi::ASTBasicType::IImage2D,
                            (false, true) => ffi::ASTBasicType::IImage2DArray,
                            (true, false) => ffi::ASTBasicType::IImage2DMS,
                            (true, true) => ffi::ASTBasicType::IImage2DMSArray,
                        }
                    }
                }
                ImageBasicType::Uint => {
                    if image_type.is_sampled {
                        match (image_type.is_ms, image_type.is_array) {
                            (false, false) => ffi::ASTBasicType::USampler2D,
                            (false, true) => ffi::ASTBasicType::USampler2DArray,
                            (true, false) => ffi::ASTBasicType::USampler2DMS,
                            (true, true) => ffi::ASTBasicType::USampler2DMSArray,
                        }
                    } else {
                        match (image_type.is_ms, image_type.is_array) {
                            (false, false) => ffi::ASTBasicType::UImage2D,
                            (false, true) => ffi::ASTBasicType::UImage2DArray,
                            (true, false) => ffi::ASTBasicType::UImage2DMS,
                            (true, true) => ffi::ASTBasicType::UImage2DMSArray,
                        }
                    }
                }
            },
            ImageDimension::D3 => match image_basic_type {
                ImageBasicType::Float => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::Sampler3D
                    } else {
                        ffi::ASTBasicType::Image3D
                    }
                }
                ImageBasicType::Int => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::ISampler3D
                    } else {
                        ffi::ASTBasicType::IImage3D
                    }
                }
                ImageBasicType::Uint => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::USampler3D
                    } else {
                        ffi::ASTBasicType::UImage3D
                    }
                }
            },
            ImageDimension::Cube => match image_basic_type {
                ImageBasicType::Float => {
                    if image_type.is_sampled {
                        if image_type.is_shadow {
                            if image_type.is_array {
                                ffi::ASTBasicType::SamplerCubeArrayShadow
                            } else {
                                ffi::ASTBasicType::SamplerCubeShadow
                            }
                        } else {
                            if image_type.is_array {
                                ffi::ASTBasicType::SamplerCubeArray
                            } else {
                                ffi::ASTBasicType::SamplerCube
                            }
                        }
                    } else {
                        if image_type.is_array {
                            ffi::ASTBasicType::ImageCubeArray
                        } else {
                            ffi::ASTBasicType::ImageCube
                        }
                    }
                }
                ImageBasicType::Int => {
                    if image_type.is_sampled {
                        if image_type.is_array {
                            ffi::ASTBasicType::ISamplerCubeArray
                        } else {
                            ffi::ASTBasicType::ISamplerCube
                        }
                    } else {
                        if image_type.is_array {
                            ffi::ASTBasicType::IImageCubeArray
                        } else {
                            ffi::ASTBasicType::IImageCube
                        }
                    }
                }
                ImageBasicType::Uint => {
                    if image_type.is_sampled {
                        if image_type.is_array {
                            ffi::ASTBasicType::USamplerCubeArray
                        } else {
                            ffi::ASTBasicType::USamplerCube
                        }
                    } else {
                        if image_type.is_array {
                            ffi::ASTBasicType::UImageCubeArray
                        } else {
                            ffi::ASTBasicType::UImageCube
                        }
                    }
                }
            },
            ImageDimension::Rect => match image_basic_type {
                ImageBasicType::Float => {
                    if image_type.is_sampled {
                        if image_type.is_shadow {
                            ffi::ASTBasicType::Sampler2DRectShadow
                        } else {
                            ffi::ASTBasicType::Sampler2DRect
                        }
                    } else {
                        ffi::ASTBasicType::ImageRect
                    }
                }
                ImageBasicType::Int => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::ISampler2DRect
                    } else {
                        ffi::ASTBasicType::IImageRect
                    }
                }
                ImageBasicType::Uint => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::USampler2DRect
                    } else {
                        ffi::ASTBasicType::UImageRect
                    }
                }
            },
            ImageDimension::Buffer => match image_basic_type {
                ImageBasicType::Float => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::SamplerBuffer
                    } else {
                        ffi::ASTBasicType::ImageBuffer
                    }
                }
                ImageBasicType::Int => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::ISamplerBuffer
                    } else {
                        ffi::ASTBasicType::IImageBuffer
                    }
                }
                ImageBasicType::Uint => {
                    if image_type.is_sampled {
                        ffi::ASTBasicType::USamplerBuffer
                    } else {
                        ffi::ASTBasicType::UImageBuffer
                    }
                }
            },
            ImageDimension::External => ffi::ASTBasicType::SamplerExternalOES,
            ImageDimension::ExternalY2Y => ffi::ASTBasicType::SamplerExternal2DY2YEXT,
            ImageDimension::Video => ffi::ASTBasicType::SamplerVideoWEBGL,
            ImageDimension::PixelLocal => match image_basic_type {
                ImageBasicType::Float => ffi::ASTBasicType::PixelLocalANGLE,
                ImageBasicType::Int => ffi::ASTBasicType::IPixelLocalANGLE,
                ImageBasicType::Uint => ffi::ASTBasicType::UPixelLocalANGLE,
            },
            ImageDimension::Subpass => match image_basic_type {
                ImageBasicType::Float => ffi::ASTBasicType::SubpassInput,
                ImageBasicType::Int => ffi::ASTBasicType::ISubpassInput,
                ImageBasicType::Uint => ffi::ASTBasicType::USubpassInput,
            },
        }
    }

    fn get_qualifier(
        shader_type: ShaderType,
        is_es1: bool,
        decorations: &Decorations,
        built_in: Option<BuiltIn>,
        is_global: bool,
    ) -> ffi::ASTQualifier {
        if let Some(built_in) = built_in {
            match built_in {
                BuiltIn::InstanceID => ffi::ASTQualifier::InstanceID,
                BuiltIn::VertexID => ffi::ASTQualifier::VertexID,
                BuiltIn::Position => ffi::ASTQualifier::Position,
                BuiltIn::PointSize => ffi::ASTQualifier::PointSize,
                BuiltIn::DrawID => ffi::ASTQualifier::DrawID,
                BuiltIn::FragCoord => ffi::ASTQualifier::FragCoord,
                BuiltIn::FrontFacing => ffi::ASTQualifier::FrontFacing,
                BuiltIn::PointCoord => ffi::ASTQualifier::PointCoord,
                BuiltIn::HelperInvocation => ffi::ASTQualifier::HelperInvocation,
                BuiltIn::FragColor => ffi::ASTQualifier::FragColor,
                BuiltIn::FragData => ffi::ASTQualifier::FragData,
                BuiltIn::FragDepth => ffi::ASTQualifier::FragDepth,
                BuiltIn::SecondaryFragColorEXT => ffi::ASTQualifier::SecondaryFragColorEXT,
                BuiltIn::SecondaryFragDataEXT => ffi::ASTQualifier::SecondaryFragDataEXT,
                BuiltIn::ViewIDOVR => ffi::ASTQualifier::ViewIDOVR,
                BuiltIn::ClipDistance => ffi::ASTQualifier::ClipDistance,
                BuiltIn::CullDistance => ffi::ASTQualifier::CullDistance,
                BuiltIn::LastFragColor => ffi::ASTQualifier::LastFragColor,
                BuiltIn::LastFragData => ffi::ASTQualifier::LastFragData,
                BuiltIn::LastFragDepth => ffi::ASTQualifier::LastFragDepth,
                BuiltIn::LastFragStencil => ffi::ASTQualifier::LastFragStencil,
                BuiltIn::SampleID => ffi::ASTQualifier::SampleID,
                BuiltIn::SamplePosition => ffi::ASTQualifier::SamplePosition,
                BuiltIn::SampleMaskIn => ffi::ASTQualifier::SampleMaskIn,
                BuiltIn::SampleMask => ffi::ASTQualifier::SampleMask,
                BuiltIn::NumSamples => ffi::ASTQualifier::NumSamples,
                BuiltIn::NumWorkGroups => ffi::ASTQualifier::NumWorkGroups,
                BuiltIn::WorkGroupSize => ffi::ASTQualifier::WorkGroupSize,
                BuiltIn::WorkGroupID => ffi::ASTQualifier::WorkGroupID,
                BuiltIn::LocalInvocationID => ffi::ASTQualifier::LocalInvocationID,
                BuiltIn::GlobalInvocationID => ffi::ASTQualifier::GlobalInvocationID,
                BuiltIn::LocalInvocationIndex => ffi::ASTQualifier::LocalInvocationIndex,
                BuiltIn::PerVertexIn => ffi::ASTQualifier::PerVertexIn,
                BuiltIn::PerVertexOut => ffi::ASTQualifier::PerVertexOut,
                BuiltIn::PrimitiveIDIn => ffi::ASTQualifier::PrimitiveIDIn,
                BuiltIn::InvocationID => ffi::ASTQualifier::InvocationID,
                BuiltIn::PrimitiveID => ffi::ASTQualifier::PrimitiveID,
                BuiltIn::LayerOut => ffi::ASTQualifier::LayerOut,
                BuiltIn::LayerIn => ffi::ASTQualifier::LayerIn,
                BuiltIn::PatchVerticesIn => ffi::ASTQualifier::PatchVerticesIn,
                BuiltIn::TessLevelOuter => ffi::ASTQualifier::TessLevelOuter,
                BuiltIn::TessLevelInner => ffi::ASTQualifier::TessLevelInner,
                BuiltIn::TessCoord => ffi::ASTQualifier::TessCoord,
                BuiltIn::BoundingBoxOES => ffi::ASTQualifier::BoundingBox,
                BuiltIn::PixelLocalEXT => ffi::ASTQualifier::PixelLocalEXT,
            }
        } else if decorations.decorations.iter().any(|&decoration| matches!(decoration, Decoration::SpecConst(_))) {
            ffi::ASTQualifier::SpecConst
        } else {
            let is_input =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Input);
            let is_output =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Output);
            let is_inout = decorations
                .decorations
                .iter()
                .any(|&decoration| decoration == Decoration::InputOutput);
            let is_uniform =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Uniform);
            let is_buffer =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Buffer);
            let is_shared =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Shared);
            let is_smooth =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Smooth);
            let is_flat =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Flat);
            let is_noperspective = decorations
                .decorations
                .iter()
                .any(|&decoration| decoration == Decoration::NoPerspective);
            let is_centroid = decorations
                .decorations
                .iter()
                .any(|&decoration| decoration == Decoration::Centroid);
            let is_sample =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Sample);
            let is_patch =
                decorations.decorations.iter().any(|&decoration| decoration == Decoration::Patch);

            if is_input {
                if is_smooth {
                    ffi::ASTQualifier::SmoothIn
                } else if is_flat {
                    ffi::ASTQualifier::FlatIn
                } else if is_noperspective {
                    if is_centroid {
                        ffi::ASTQualifier::NoPerspectiveCentroidIn
                    } else if is_sample {
                        ffi::ASTQualifier::NoPerspectiveSampleIn
                    } else {
                        ffi::ASTQualifier::NoPerspectiveIn
                    }
                } else if is_centroid {
                    ffi::ASTQualifier::CentroidIn
                } else if is_sample {
                    ffi::ASTQualifier::SampleIn
                } else if is_patch {
                    ffi::ASTQualifier::PatchIn
                } else if is_es1 {
                    if shader_type == ShaderType::Vertex {
                        ffi::ASTQualifier::Attribute
                    } else {
                        ffi::ASTQualifier::VaryingIn
                    }
                } else {
                    match shader_type {
                        ShaderType::Vertex => ffi::ASTQualifier::VertexIn,
                        ShaderType::TessellationControl => ffi::ASTQualifier::TessControlIn,
                        ShaderType::TessellationEvaluation => ffi::ASTQualifier::TessEvaluationIn,
                        ShaderType::Geometry => ffi::ASTQualifier::GeometryIn,
                        ShaderType::Fragment => ffi::ASTQualifier::FragmentIn,
                        ShaderType::Compute => {
                            panic!("Internal error: Unexpected Input decoration in compute shader")
                        }
                    }
                }
            } else if is_output {
                if is_smooth {
                    ffi::ASTQualifier::SmoothOut
                } else if is_flat {
                    ffi::ASTQualifier::FlatOut
                } else if is_noperspective {
                    if is_centroid {
                        ffi::ASTQualifier::NoPerspectiveCentroidOut
                    } else if is_sample {
                        ffi::ASTQualifier::NoPerspectiveSampleOut
                    } else {
                        ffi::ASTQualifier::NoPerspectiveOut
                    }
                } else if is_centroid {
                    ffi::ASTQualifier::CentroidOut
                } else if is_sample {
                    ffi::ASTQualifier::SampleOut
                } else if is_patch {
                    ffi::ASTQualifier::PatchOut
                } else if is_es1 && shader_type != ShaderType::Fragment {
                    ffi::ASTQualifier::VaryingOut
                } else {
                    match shader_type {
                        ShaderType::Vertex => ffi::ASTQualifier::VertexOut,
                        ShaderType::TessellationControl => ffi::ASTQualifier::TessControlOut,
                        ShaderType::TessellationEvaluation => ffi::ASTQualifier::TessEvaluationOut,
                        ShaderType::Geometry => ffi::ASTQualifier::GeometryOut,
                        ShaderType::Fragment => ffi::ASTQualifier::FragmentOut,
                        ShaderType::Compute => {
                            panic!("Internal error: Unexpected Output decoration in compute shader")
                        }
                    }
                }
            } else if is_inout {
                ffi::ASTQualifier::FragmentInOut
            } else if is_global {
                ffi::ASTQualifier::Global
            } else {
                ffi::ASTQualifier::Temporary
            }
        }
    }

    fn get_layout_qualifier(decorations: &Decorations) -> ffi::ASTLayoutQualifier {
        let mut layout_qualifier = ffi::ASTLayoutQualifier {
            location: -1,
            matrix_packing: ffi::ASTLayoutMatrixPacking::Unspecified,
            block_storage: ffi::ASTLayoutBlockStorage::Unspecified,
            binding: -1,
            offset: -1,
            depth: ffi::ASTLayoutDepth::Unspecified,
            image_internal_format: ffi::ASTLayoutImageInternalFormat::Unspecified,
            num_views: -1,
            yuv: false,
            index: -1,
            noncoherent: false,
            push_constant: false,
            input_attachment_index: -1,
            raster_ordered: false,
        };

        for &decoration in &decorations.decorations {
            match decoration {
                Decoration::PushConstant => layout_qualifier.push_constant = true,
                Decoration::NonCoherent => layout_qualifier.noncoherent = true,
                Decoration::YUV => layout_qualifier.yuv = true,
                Decoration::Location(location) => layout_qualifier.location = location as i32,
                Decoration::Index(index) => layout_qualifier.index = index as i32,
                Decoration::InputAttachmentIndex(index) => {
                    layout_qualifier.input_attachment_index = index as i32
                }
                Decoration::SpecConst(location) => layout_qualifier.location = location as i32,
                Decoration::Block(storage) => layout_qualifier.block_storage = storage.into(),
                Decoration::Binding(binding) => layout_qualifier.binding = binding as i32,
                Decoration::Offset(offset) => layout_qualifier.offset = offset as i32,
                Decoration::MatrixPacking(packing) => {
                    layout_qualifier.matrix_packing = packing.into()
                }
                Decoration::Depth(depth) => layout_qualifier.depth = depth.into(),
                Decoration::ImageInternalFormat(format) => {
                    layout_qualifier.image_internal_format = format.into()
                }
                Decoration::NumViews(num_views) => layout_qualifier.num_views = num_views as i32,
                Decoration::RasterOrdered => layout_qualifier.raster_ordered = true,
                _ => (),
            };
        }

        layout_qualifier
    }

    fn get_memory_qualifier(decorations: &Decorations) -> ffi::ASTMemoryQualifier {
        let readonly =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::ReadOnly);
        let writeonly =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::WriteOnly);
        let coherent =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::Coherent);
        let restrict_qualifier =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::Restrict);
        let volatile_qualifier =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::Volatile);

        ffi::ASTMemoryQualifier {
            readonly,
            writeonly,
            coherent,
            restrict_qualifier,
            volatile_qualifier,
        }
    }

    fn get_ast_type(
        shader_type: ShaderType,
        is_es1: bool,
        precision: Precision,
        decorations: &Decorations,
        built_in: Option<BuiltIn>,
        is_global: bool,
    ) -> ffi::ASTType {
        let invariant =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::Invariant);
        let precise =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::Precise);
        let interpolant =
            decorations.decorations.iter().any(|&decoration| decoration == Decoration::Interpolant);

        ffi::ASTType {
            // Note: TypeId is unused after going back to AST.
            type_id: TYPE_ID_VOID.into(),
            qualifier: Self::get_qualifier(shader_type, is_es1, decorations, built_in, is_global),
            precision: precision.into(),
            layout_qualifier: Self::get_layout_qualifier(decorations),
            memory_qualifier: Self::get_memory_qualifier(decorations),
            invariant,
            precise,
            interpolant,
        }
    }

    fn built_in_str(built_in: BuiltIn) -> &'static str {
        match built_in {
            BuiltIn::InstanceID => "gl_InstanceID",
            BuiltIn::VertexID => "gl_VertexID",
            BuiltIn::Position => "gl_Position",
            BuiltIn::PointSize => "gl_PointSize",
            BuiltIn::DrawID => "gl_DrawID",
            BuiltIn::FragCoord => "gl_FragCoord",
            BuiltIn::FrontFacing => "gl_FrontFacing",
            BuiltIn::PointCoord => "gl_PointCoord",
            BuiltIn::HelperInvocation => "gl_HelperInvocation",
            BuiltIn::FragColor => "gl_FragColor",
            BuiltIn::FragData => "gl_FragData",
            BuiltIn::FragDepth => "gl_FragDepth",
            BuiltIn::SecondaryFragColorEXT => "gl_SecondaryFragColorEXT",
            BuiltIn::SecondaryFragDataEXT => "gl_SecondaryFragDataEXT",
            BuiltIn::ViewIDOVR => "gl_ViewIDOVR",
            BuiltIn::ClipDistance => "gl_ClipDistance",
            BuiltIn::CullDistance => "gl_CullDistance",
            BuiltIn::LastFragColor => "gl_LastFragColor",
            BuiltIn::LastFragData => "gl_LastFragData",
            BuiltIn::LastFragDepth => "gl_LastFragDepthARM",
            BuiltIn::LastFragStencil => "gl_LastFragStencilARM",
            BuiltIn::SampleID => "gl_SampleID",
            BuiltIn::SamplePosition => "gl_SamplePosition",
            BuiltIn::SampleMaskIn => "gl_SampleMaskIn",
            BuiltIn::SampleMask => "gl_SampleMask",
            BuiltIn::NumSamples => "gl_NumSamples",
            BuiltIn::NumWorkGroups => "gl_NumWorkGroups",
            BuiltIn::WorkGroupSize => "gl_WorkGroupSize",
            BuiltIn::WorkGroupID => "gl_WorkGroupID",
            BuiltIn::LocalInvocationID => "gl_LocalInvocationID",
            BuiltIn::GlobalInvocationID => "gl_GlobalInvocationID",
            BuiltIn::LocalInvocationIndex => "gl_LocalInvocationIndex",
            BuiltIn::PerVertexIn => "gl_PerVertexIn",
            BuiltIn::PerVertexOut => "gl_PerVertexOut",
            BuiltIn::PrimitiveIDIn => "gl_PrimitiveIDIn",
            BuiltIn::InvocationID => "gl_InvocationID",
            BuiltIn::PrimitiveID => "gl_PrimitiveID",
            BuiltIn::LayerOut => "gl_Layer",
            BuiltIn::LayerIn => "gl_Layer",
            BuiltIn::PatchVerticesIn => "gl_PatchVerticesIn",
            BuiltIn::TessLevelOuter => "gl_TessLevelOuter",
            BuiltIn::TessLevelInner => "gl_TessLevelInner",
            BuiltIn::TessCoord => "gl_TessCoord",
            BuiltIn::BoundingBoxOES => "gl_BoundingBoxOES",
            BuiltIn::PixelLocalEXT => "gl_PixelLocalEXT",
        }
    }

    fn declare_variable(
        &self,
        variable: *mut TIntermTyped,
        initializer: Option<ConstantId>,
    ) -> *mut TIntermNode {
        if let Some(constant_id) = initializer {
            let initializer = self.constants[&constant_id];
            unsafe { ffi::declare_variable_with_initializer(variable, initializer) }
        } else {
            unsafe { ffi::declare_variable(variable) }
        }
    }
}

impl ast::Target for Generator {
    // TODO: if this makes ast.rs make lots of unsafe calls, maybe turn it into uintptr_t and cast
    // to contain unsafeness to here. But only dereferncing pointer is unsafe, right? Not passing
    // it around?
    type BlockResult = *mut TIntermBlock;

    fn begin(&mut self) {}
    fn end(&mut self) {
        // TODO: put all the items together in a block?
    }

    fn new_type(&mut self, ir_meta: &IRMeta, id: TypeId, type_info: &Type) {
        let legacy_type = match type_info {
            &Type::Scalar(basic_type) => unsafe {
                ffi::make_basic_type(Self::legacy_basic_type(basic_type))
            },
            &Type::Vector(type_id, count) => unsafe {
                ffi::make_vector_type(self.types[&type_id], count)
            },
            &Type::Matrix(type_id, count) => unsafe {
                ffi::make_matrix_type(self.types[&type_id], count)
            },
            &Type::Array(type_id, count) => unsafe {
                ffi::make_array_type(self.types[&type_id], count)
            },
            &Type::UnsizedArray(type_id) => unsafe {
                ffi::make_unsized_array_type(self.types[&type_id])
            },
            &Type::Image(basic_type, image_type) => unsafe {
                ffi::make_basic_type(Self::legacy_image_basic_type(basic_type, image_type))
            },
            Type::Struct(name, fields, specialization) => {
                let is_interface_block = *specialization == StructSpecialization::InterfaceBlock;
                let fields = fields
                    .iter()
                    .map(|field| ffi::ASTFieldInfo {
                        name: field.name.name,
                        base_type: self.types[&field.type_id],
                        ast_type: Self::get_ast_type(
                            ir_meta.get_shader_type(),
                            self.is_es1,
                            field.precision,
                            &field.decorations,
                            None,
                            false,
                        ),
                    })
                    .collect::<Vec<_>>();

                let legacy_type = unsafe {
                    ffi::make_struct_type(
                        self.legacy_compiler,
                        &ffi::SymbolName {
                            name: name.name,
                            symbol_type: Self::legacy_symbol_type(name),
                            id: Self::id_to_append(name, id.id),
                        },
                        &fields,
                        is_interface_block,
                    )
                };
                if !is_interface_block {
                    self.type_declarations
                        .push(unsafe { ffi::declare_struct(self.legacy_compiler, legacy_type) });
                }

                legacy_type
            }
            &Type::Pointer(pointee_type_id) => self.types[&pointee_type_id],
        };

        self.types.insert(id, legacy_type);
    }

    fn new_constant(&mut self, ir_meta: &IRMeta, id: ConstantId, constant: &Constant) {
        let constant = match &constant.value {
            &ConstantValue::Float(f) => unsafe { ffi::make_float_constant(f) },
            &ConstantValue::Int(i) => unsafe { ffi::make_int_constant(i) },
            &ConstantValue::Uint(u) => unsafe { ffi::make_uint_constant(u) },
            &ConstantValue::Bool(b) => unsafe { ffi::make_bool_constant(b) },
            &ConstantValue::YuvCsc(yuv_csc) => unsafe {
                ffi::make_yuv_csc_constant(yuv_csc.into())
            },
            ConstantValue::Composite(elements) => {
                let constant_type = self.types[&constant.type_id];
                let type_info = ir_meta.get_type(constant.type_id);
                let value = unsafe {
                    ffi::make_composite_constant(
                        &elements.iter().map(|element| self.constants[element]).collect::<Vec<_>>(),
                        constant_type,
                    )
                };

                // With the AST, small constants are kept as TIntermConstantUnion, while
                // the rest are stored in temp variables to avoid excessive repetition:
                //
                // - All arrays use temp variables
                // - Otherwise, non-structs use inline constants
                // - Structures with arrays use temp variables
                // - Otherwise only structs with 16 bytes or less are inlined.
                //
                // For simpliciity, small struct constants are also placed in variables (which is
                // not a common scenario).
                if type_info.is_array() || type_info.is_struct() {
                    let variable =
                        unsafe { ffi::make_constant_variable(self.legacy_compiler, constant_type) };
                    let declaration =
                        unsafe { ffi::declare_variable_with_initializer(variable, value) };

                    self.global_variables.push(declaration);
                    variable
                } else {
                    value
                }
            }
        };

        self.constants.insert(id, constant);
    }

    fn new_variable(&mut self, ir_meta: &IRMeta, id: VariableId, variable: &Variable) {
        let var_type = self.types[&variable.type_id];
        let is_global = variable.scope == VariableScope::Global;
        let ast_type = Self::get_ast_type(
            ir_meta.get_shader_type(),
            self.is_es1,
            variable.precision,
            &variable.decorations,
            variable.built_in,
            is_global,
        );

        let var_name = if let Some(built_in) = variable.built_in {
            Self::built_in_str(built_in)
        } else {
            variable.name.name
        };
        let symbol_type = Self::legacy_symbol_type(&variable.name);

        let legacy_variable = unsafe {
            ffi::make_variable(
                self.legacy_compiler,
                &ffi::SymbolName {
                    name: var_name,
                    symbol_type,
                    id: Self::id_to_append(&variable.name, id.id),
                },
                var_type,
                &ast_type,
            )
        };

        self.variables.insert(id, legacy_variable);
    }

    fn new_function(&mut self, ir_meta: &IRMeta, id: FunctionId, function: &Function) {
        let params = function
            .params
            .iter()
            .map(|param| self.variables[&param.variable_id])
            .collect::<Vec<_>>();
        let param_directions = function
            .params
            .iter()
            .map(|param| Self::legacy_param_direction(param.direction))
            .collect::<Vec<_>>();

        let return_type = self.types[&function.return_type_id];
        let return_ast_type = Self::get_ast_type(
            ir_meta.get_shader_type(),
            self.is_es1,
            function.return_precision,
            &Decorations::new_none(),
            None,
            false,
        );
        let symbol_type = Self::legacy_symbol_type(&function.name);

        let legacy_function = unsafe {
            ffi::make_function(
                self.legacy_compiler,
                &ffi::SymbolName {
                    name: function.name.name,
                    symbol_type,
                    id: Self::id_to_append(&function.name, id.id),
                },
                return_type,
                &return_ast_type,
                &params,
                &param_directions,
            )
        };
        self.functions.insert(id, legacy_function);
    }

    fn global_scope(&mut self, ir_meta: &IRMeta) {
        // The global properties such as early_fragment_tests, blend_equation_advanced, TCS, TES
        // and GS parameters are already parsed and stashed in TCompiler. The IR currently does not
        // modify them, so there is no need to pass them back to it.

        // Declare global variables. Local variables are declared in the block they are
        // encountered.
        ir_meta.all_global_variables().iter().for_each(|&id| {
            let variable = ir_meta.get_variable(id);
            if variable.scope == VariableScope::Global {
                let declaration = self.declare_variable(self.variables[&id], variable.initializer);
                self.global_variables.push(declaration);
            }
        });
    }

    fn begin_block(&mut self, ir_meta: &IRMeta, variables: &Vec<VariableId>) -> *mut TIntermBlock {
        let block = unsafe { ffi::make_interm_block() };
        variables.iter().for_each(|&id| {
            let variable = ir_meta.get_variable(id);
            let declaration = self.declare_variable(self.variables[&id], variable.initializer);
            unsafe { ffi::append_instructions_to_block(block, &[declaration]) };
        });
        block
    }

    fn merge_blocks(&mut self, blocks: Vec<*mut TIntermBlock>) -> *mut TIntermBlock {
        debug_assert!(!blocks.is_empty());
        unsafe { ffi::append_blocks_to_block(blocks[0], &blocks[1..]) };
        blocks[0]
    }

    fn swizzle_single(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        id: TypedId,
        index: u32,
    ) {
        //let expr = format!("{}.{}", self.get_expression(id), Self::get_swizzle(index));
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn swizzle_multi(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        id: TypedId,
        indices: &Vec<u32>,
    ) {
        //let expr = format!("{}.{}", self.get_expression(id), Self::get_swizzle_multi(indices));
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn index(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        id: TypedId,
        index: TypedId,
    ) {
        //let expr = format!("{}[{}]", self.get_expression(id), self.get_expression(index));
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn select_field(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        id: TypedId,
        index: u32,
        field: &Field,
    ) {
        //let lhs = self.get_expression(id);
        //let field_name = Self::name_str(&field.name, TEMP_STRUCT_FIELD_PREFIX, index);
        //// Note: if selecting the field of a nameless interface block, just use the field.
        //let expr = if lhs == "" { field_name } else { format!("{}.{}", lhs, field_name) };
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn construct_single(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        type_id: TypeId,
        id: TypedId,
    ) {
        //let type_info = &self.types[&type_id];
        //let expr = format!(
        //    "{}{}({})",
        //    type_info.use_text_pre,
        //    type_info.use_text_post,
        //    self.get_expression(id)
        //);
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn construct_multi(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        type_id: TypeId,
        ids: &Vec<TypedId>,
    ) {
        //let type_info = &self.types[&type_id];
        //let expr = format!(
        //    "{}{}({})",
        //    type_info.use_text_pre,
        //    type_info.use_text_post,
        //    ids.iter().map(|&id| self.get_expression(id).clone()).collect::<Vec<_>>().join(", ")
        //);
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn load(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        pointer: TypedId,
    ) {
        //let expr = self.get_expression(pointer).clone();
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn store(&mut self, block_result: &mut *mut TIntermBlock, pointer: TypedId, value: TypedId) {
        //let statement =
        //    format!("{} = ({});\n", self.get_expression(pointer), self.get_expression(value));
        //block_result.push_str(&statement);
        todo!()
    }

    fn call(
        &mut self,
        block_result: &mut *mut TIntermBlock,
        result: Option<RegisterId>,
        function_id: FunctionId,
        params: &Vec<TypedId>,
    ) {
        //let statement = format!(
        //    "{}({})",
        //    self.functions[&function_id].name,
        //    params.iter().map(|&id| self.get_expression(id).clone()).collect::<Vec<_>>().join(",
        // ")
        //);
        //match result {
        //    Some(result) => {
        //        self.expressions.insert(result, statement);
        //    }
        //    None => {
        //        write!(block_result, "{statement};\n").unwrap();
        //    }
        //};
        todo!()
    }

    fn unary(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        unary_op: UnaryOpCode,
        id: TypedId,
    ) {
        //let id = self.get_expression(id);
        //let expr = match unary_op {
        //    UnaryOpCode::ArrayLength => format!("({id}).length()"),
        //    UnaryOpCode::Negate => format!("-({id})"),
        //    UnaryOpCode::PostfixIncrement => format!("({id})++"),
        //    UnaryOpCode::PostfixDecrement => format!("({id})--"),
        //    UnaryOpCode::PrefixIncrement => format!("++({id})"),
        //    UnaryOpCode::PrefixDecrement => format!("--({id})"),
        //    UnaryOpCode::LogicalNot => format!("!({id})"),
        //    UnaryOpCode::BitwiseNot => format!("~({id})"),
        //    UnaryOpCode::Radians => format!("radians({id})"),
        //    UnaryOpCode::Degrees => format!("degrees({id})"),
        //    UnaryOpCode::Sin => format!("sin({id})"),
        //    UnaryOpCode::Cos => format!("cos({id})"),
        //    UnaryOpCode::Tan => format!("tan({id})"),
        //    UnaryOpCode::Asin => format!("asin({id})"),
        //    UnaryOpCode::Acos => format!("acos({id})"),
        //    UnaryOpCode::Atan => format!("atan({id})"),
        //    UnaryOpCode::Sinh => format!("sinh({id})"),
        //    UnaryOpCode::Cosh => format!("cosh({id})"),
        //    UnaryOpCode::Tanh => format!("tanh({id})"),
        //    UnaryOpCode::Asinh => format!("asinh({id})"),
        //    UnaryOpCode::Acosh => format!("acosh({id})"),
        //    UnaryOpCode::Atanh => format!("atanh({id})"),
        //    UnaryOpCode::Exp => format!("exp({id})"),
        //    UnaryOpCode::Log => format!("log({id})"),
        //    UnaryOpCode::Exp2 => format!("exp2({id})"),
        //    UnaryOpCode::Log2 => format!("log2({id})"),
        //    UnaryOpCode::Sqrt => format!("sqrt({id})"),
        //    UnaryOpCode::Inversesqrt => format!("unversesqrt({id})"),
        //    UnaryOpCode::Abs => format!("abs({id})"),
        //    UnaryOpCode::Sign => format!("sign({id})"),
        //    UnaryOpCode::Floor => format!("floor({id})"),
        //    UnaryOpCode::Trunc => format!("trunc({id})"),
        //    UnaryOpCode::Round => format!("round({id})"),
        //    UnaryOpCode::RoundEven => format!("roundEven({id})"),
        //    UnaryOpCode::Ceil => format!("ceil({id})"),
        //    UnaryOpCode::Fract => format!("fract({id})"),
        //    UnaryOpCode::Isnan => format!("isnan({id})"),
        //    UnaryOpCode::Isinf => format!("isinf({id})"),
        //    UnaryOpCode::FloatBitsToInt => format!("floatBitsToInt({id})"),
        //    UnaryOpCode::FloatBitsToUint => format!("FloatBitsToUint({id})"),
        //    UnaryOpCode::IntBitsToFloat => format!("intBitsToFloat({id})"),
        //    UnaryOpCode::UintBitsToFloat => format!("UintBitsToFloat({id})"),
        //    UnaryOpCode::PackSnorm2x16 => format!("packSnorm2x16({id})"),
        //    UnaryOpCode::PackHalf2x16 => format!("packHalf2x16({id})"),
        //    UnaryOpCode::UnpackSnorm2x16 => format!("unpackSnorm2x16({id})"),
        //    UnaryOpCode::UnpackHalf2x16 => format!("unpackHalf2x16({id})"),
        //    UnaryOpCode::PackUnorm2x16 => format!("packUnorm2x16({id})"),
        //    UnaryOpCode::UnpackUnorm2x16 => format!("unpackUnorm2x16({id})"),
        //    UnaryOpCode::PackUnorm4x8 => format!("packUnorm4x8({id})"),
        //    UnaryOpCode::PackSnorm4x8 => format!("packSnorm4x8({id})"),
        //    UnaryOpCode::UnpackUnorm4x8 => format!("unpackUnorm4x8({id})"),
        //    UnaryOpCode::UnpackSnorm4x8 => format!("unpackSnorm4x8({id})"),
        //    UnaryOpCode::Length => format!("length({id})"),
        //    UnaryOpCode::Normalize => format!("normalize({id})"),
        //    UnaryOpCode::Transpose => format!("transpose({id})"),
        //    UnaryOpCode::Determinant => format!("determinant({id})"),
        //    UnaryOpCode::Inverse => format!("inverse({id})"),
        //    UnaryOpCode::Any => format!("any({id})"),
        //    UnaryOpCode::All => format!("all({id})"),
        //    UnaryOpCode::Not => format!("not({id})"),
        //    UnaryOpCode::BitfieldReverse => format!("bitfieldReverse({id})"),
        //    UnaryOpCode::BitCount => format!("bitCount({id})"),
        //    UnaryOpCode::FindLSB => format!("findLSB({id})"),
        //    UnaryOpCode::FindMSB => format!("findMSB({id})"),
        //    UnaryOpCode::DFdx => format!("dFdx({id})"),
        //    UnaryOpCode::DFdy => format!("dFdy({id})"),
        //    UnaryOpCode::Fwidth => format!("fwidth({id})"),
        //    UnaryOpCode::InterpolateAtCentroid => format!("interpolateAtCentroid({id})"),
        //    UnaryOpCode::AtomicCounter => format!("atomicCounter({id})"),
        //    UnaryOpCode::AtomicCounterIncrement => format!("atomicCounterIncrement({id})"),
        //    UnaryOpCode::AtomicCounterDecrement => format!("atomicCounterDecrement({id})"),
        //    UnaryOpCode::ImageSize => format!("imageSize({id})"),
        //    UnaryOpCode::PixelLocalLoadANGLE => {
        //        panic!("Internal error: Unexpected non-GLSL opcode for GLSL generator")
        //    }
        //};
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn binary(
        &mut self,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        binary_op: BinaryOpCode,
        lhs: TypedId,
        rhs: TypedId,
    ) {
        //let lhs = self.get_expression(lhs);
        //let rhs = self.get_expression(rhs);
        //let (call, op) = match binary_op {
        //    BinaryOpCode::Add => (false, "+"),
        //    BinaryOpCode::Sub => (false, "-"),
        //    BinaryOpCode::Mul => (false, "*"),
        //    BinaryOpCode::VectorTimesScalar => (false, "*"),
        //    BinaryOpCode::MatrixTimesScalar => (false, "*"),
        //    BinaryOpCode::VectorTimesMatrix => (false, "*"),
        //    BinaryOpCode::MatrixTimesVector => (false, "*"),
        //    BinaryOpCode::MatrixTimesMatrix => (false, "*"),
        //    BinaryOpCode::Div => (false, "/"),
        //    BinaryOpCode::IMod => (false, "%"),
        //    BinaryOpCode::LogicalXor => (false, "^^"),
        //    BinaryOpCode::Equal => (false, "=="),
        //    BinaryOpCode::NotEqual => (false, "!="),
        //    BinaryOpCode::LessThan => (false, "<"),
        //    BinaryOpCode::GreaterThan => (false, ">"),
        //    BinaryOpCode::LessThanEqual => (false, "<="),
        //    BinaryOpCode::GreaterThanEqual => (false, ">="),
        //    BinaryOpCode::BitShiftLeft => (false, "<<"),
        //    BinaryOpCode::BitShiftRight => (false, ">>"),
        //    BinaryOpCode::BitwiseOr => (false, "|"),
        //    BinaryOpCode::BitwiseXor => (false, "^"),
        //    BinaryOpCode::BitwiseAnd => (false, "&"),
        //    BinaryOpCode::Atan => (true, "atan"),
        //    BinaryOpCode::Pow => (true, "pow"),
        //    BinaryOpCode::Mod => (true, "mod"),
        //    BinaryOpCode::Min => (true, "min"),
        //    BinaryOpCode::Max => (true, "max"),
        //    BinaryOpCode::Step => (true, "step"),
        //    BinaryOpCode::Modf => (true, "modf"),
        //    BinaryOpCode::Frexp => (true, "frexp"),
        //    BinaryOpCode::Ldexp => (true, "ldexp"),
        //    BinaryOpCode::Distance => (true, "distance"),
        //    BinaryOpCode::Dot => (true, "dot"),
        //    BinaryOpCode::Cross => (true, "cross"),
        //    BinaryOpCode::Reflect => (true, "reflect"),
        //    BinaryOpCode::MatrixCompMult => (true, "matrixCompMult"),
        //    BinaryOpCode::OuterProduct => (true, "outerProduct"),
        //    BinaryOpCode::LessThanVec => (true, "lessThan"),
        //    BinaryOpCode::LessThanEqualVec => (true, "lessThanEqual"),
        //    BinaryOpCode::GreaterThanVec => (true, "greaterThan"),
        //    BinaryOpCode::GreaterThanEqualVec => (true, "greaterThanEqual"),
        //    BinaryOpCode::EqualVec => (true, "equal"),
        //    BinaryOpCode::NotEqualVec => (true, "notEqual"),
        //    BinaryOpCode::InterpolateAtSample => (true, "interpolateAtSample"),
        //    BinaryOpCode::InterpolateAtOffset => (true, "interpolateAtOffset"),
        //    BinaryOpCode::AtomicAdd => (true, "atomicAdd"),
        //    BinaryOpCode::AtomicMin => (true, "atomicMin"),
        //    BinaryOpCode::AtomicMax => (true, "atomicMax"),
        //    BinaryOpCode::AtomicAnd => (true, "atomicAnd"),
        //    BinaryOpCode::AtomicOr => (true, "atomicOr"),
        //    BinaryOpCode::AtomicXor => (true, "atomicXor"),
        //    BinaryOpCode::AtomicExchange => (true, "atomicExchange"),
        //};
        //let expr =
        //    if call { format!("{op}({lhs}, {rhs})") } else { format!("({lhs}) {op} ({rhs})") };
        //self.expressions.insert(result, expr);
        todo!()
    }

    fn built_in(
        &mut self,
        block_result: &mut *mut TIntermBlock,
        result: Option<RegisterId>,
        built_in_op: BuiltInOpCode,
        args: &Vec<TypedId>,
    ) {
        //let built_in = match built_in_op {
        //    BuiltInOpCode::Clamp => "clamp",
        //    BuiltInOpCode::Mix => "mix",
        //    BuiltInOpCode::Smoothstep => "smoothstep",
        //    BuiltInOpCode::Fma => "fma",
        //    BuiltInOpCode::Faceforward => "faceforward",
        //    BuiltInOpCode::Refract => "refract",
        //    BuiltInOpCode::BitfieldExtract => "bitfieldExtract",
        //    BuiltInOpCode::BitfieldInsert => "bitfieldInsert",
        //    BuiltInOpCode::UaddCarry => "uaddCarry",
        //    BuiltInOpCode::UsubBorrow => "usubBorrow",
        //    BuiltInOpCode::UmulExtended => "umulExtended",
        //    BuiltInOpCode::ImulExtended => "imulExtended",
        //    BuiltInOpCode::TextureSize => "textureSize",
        //    BuiltInOpCode::TextureQueryLod => "textureQueryLod",
        //    BuiltInOpCode::TexelFetch => "texelFetch",
        //    BuiltInOpCode::TexelFetchOffset => "texelFetchOffset",
        //    BuiltInOpCode::Rgb2Yuv => "rgb_2_yuv",
        //    BuiltInOpCode::Yuv2Rgb => "yuv_2_rgb",
        //    BuiltInOpCode::AtomicCompSwap => "atomicCompSwap",
        //    BuiltInOpCode::ImageStore => "imageStore",
        //    BuiltInOpCode::ImageLoad => "imageLoad",
        //    BuiltInOpCode::ImageAtomicAdd => "imageAtomicAdd",
        //    BuiltInOpCode::ImageAtomicMin => "imageAtomicMin",
        //    BuiltInOpCode::ImageAtomicMax => "imageAtomicMax",
        //    BuiltInOpCode::ImageAtomicAnd => "imageAtomicAnd",
        //    BuiltInOpCode::ImageAtomicOr => "imageAtomicOr",
        //    BuiltInOpCode::ImageAtomicXor => "imageAtomicXor",
        //    BuiltInOpCode::ImageAtomicExchange => "imageAtomicExchange",
        //    BuiltInOpCode::ImageAtomicCompSwap => "imageAtomicCompSwap",
        //    BuiltInOpCode::MemoryBarrier => "memoryBarrier",
        //    BuiltInOpCode::MemoryBarrierAtomicCounter => "memoryBarrierAtomicCounter",
        //    BuiltInOpCode::MemoryBarrierBuffer => "memoryBarrierBuffer",
        //    BuiltInOpCode::MemoryBarrierImage => "memoryBarrierImage",
        //    BuiltInOpCode::Barrier => "barrier",
        //    BuiltInOpCode::MemoryBarrierShared => "memoryBarrierShared",
        //    BuiltInOpCode::GroupMemoryBarrier => "groupMemoryBarrier",
        //    BuiltInOpCode::EmitVertex => "emitVertex",
        //    BuiltInOpCode::EndPrimitive => "endPrimitive",
        //    BuiltInOpCode::BeginInvocationInterlockNV => "beginInvocationInterlockNV",
        //    BuiltInOpCode::EndInvocationInterlockNV => "endInvocationInterlockNV",
        //    BuiltInOpCode::BeginFragmentShaderOrderingINTEL => "beginFragmentShaderOrderingINTEL",
        //    BuiltInOpCode::BeginInvocationInterlockARB => "beginInvocationInterlockARB",
        //    BuiltInOpCode::EndInvocationInterlockARB => "endInvocationInterlockARB",
        //    BuiltInOpCode::PixelLocalStoreANGLE
        //    | BuiltInOpCode::SubpassLoad
        //    | BuiltInOpCode::NumSamples
        //    | BuiltInOpCode::SamplePosition
        //    | BuiltInOpCode::InterpolateAtCenter
        //    | BuiltInOpCode::Saturate => {
        //        panic!("Internal error: Unexpected non-GLSL opcode for GLSL generator")
        //    }
        //};
        //let expr = format!("{built_in}({})", self.get_expressions(&mut args.iter()));
        //if let Some(result) = result {
        //    self.expressions.insert(result, expr);
        //} else {
        //    write!(block_result, "{expr};\n").unwrap();
        //}
        todo!()
    }

    fn texture(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        is_proj: bool,
        offset: Option<TypedId>,
    ) {
        //if let Some(offset) = offset {
        //    let built_in = if is_proj { "textureProjOffset" } else { "textureOffset" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, offset]);
        //} else {
        //    let built_in = if is_proj { "textureProj" } else { "texture" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord]);
        //}
        todo!()
    }

    fn texture_compare(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        compare: TypedId,
    ) {
        //self.texture_common(ir_meta, "texture", result, sampler, &[coord, compare]);
        todo!()
    }

    fn texture_lod(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        is_proj: bool,
        lod: TypedId,
        offset: Option<TypedId>,
    ) {
        //if let Some(offset) = offset {
        //    let built_in = if is_proj { "textureProjLod" } else { "textureLod" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, lod, offset]);
        //} else {
        //    let built_in = if is_proj { "textureProjLodOffset" } else { "textureLodOffset" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, lod]);
        //}
        todo!()
    }

    fn texture_compare_lod(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        compare: TypedId,
        lod: TypedId,
    ) {
        //self.texture_common(ir_meta, "textureLod", result, sampler, &[coord, compare, lod]);
        todo!()
    }

    fn texture_bias(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        is_proj: bool,
        bias: TypedId,
        offset: Option<TypedId>,
    ) {
        //if let Some(offset) = offset {
        //    let built_in = if is_proj { "textureProjOffset" } else { "textureOffset" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, offset, bias]);
        //} else {
        //    let built_in = if is_proj { "textureProj" } else { "texture" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, bias]);
        //}
        todo!()
    }

    fn texture_compare_bias(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        compare: TypedId,
        bias: TypedId,
    ) {
        //self.texture_common(ir_meta, "texture", result, sampler, &[coord, compare, bias]);
        todo!()
    }

    fn texture_grad(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        is_proj: bool,
        dx: TypedId,
        dy: TypedId,
        offset: Option<TypedId>,
    ) {
        //if let Some(offset) = offset {
        //    let built_in = if is_proj { "textureProjGradOffset" } else { "textureGradOffset" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, dx, dy, offset]);
        //} else {
        //    let built_in = if is_proj { "textureProjGrad" } else { "textureGrad" };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, dx, dy]);
        //}
        todo!()
    }

    fn texture_gather(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        offset: Option<TypedId>,
    ) {
        //if let Some(offset) = offset {
        //    let built_in = if ir_meta.get_type(offset.type_id).is_array() {
        //        "textureGatherOffsets"
        //    } else {
        //        "textureGatherOffset"
        //    };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, offset]);
        //} else {
        //    self.texture_common(ir_meta, "textureGather", result, sampler, &[coord]);
        //}
        todo!()
    }

    fn texture_gather_component(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        component: TypedId,
        offset: Option<TypedId>,
    ) {
        //if let Some(offset) = offset {
        //    let built_in = if ir_meta.get_type(offset.type_id).is_array() {
        //        "textureGatherOffsets"
        //    } else {
        //        "textureGatherOffset"
        //    };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, offset, component]);
        //} else {
        //    self.texture_common(ir_meta, "textureGather", result, sampler, &[coord, component]);
        //}
        todo!()
    }

    fn texture_gather_ref(
        &mut self,
        ir_meta: &IRMeta,
        _block_result: &mut *mut TIntermBlock,
        result: RegisterId,
        sampler: TypedId,
        coord: TypedId,
        refz: TypedId,
        offset: Option<TypedId>,
    ) {
        //if let Some(offset) = offset {
        //    let built_in = if ir_meta.get_type(offset.type_id).is_array() {
        //        "textureGatherOffsets"
        //    } else {
        //        "textureGatherOffset"
        //    };
        //    self.texture_common(ir_meta, built_in, result, sampler, &[coord, refz, offset]);
        //} else {
        //    self.texture_common(ir_meta, "textureGather", result, sampler, &[coord, refz]);
        //}
        todo!()
    }

    fn branch_discard(&mut self, block: &mut *mut TIntermBlock) {
        //block.push_str("discard;\n");
        todo!()
    }
    fn branch_return(&mut self, block: &mut *mut TIntermBlock, value: Option<TypedId>) {
        //if let Some(id) = value {
        //    write!(block, "return {};\n", self.get_expression(id)).unwrap();
        //} else {
        //    block.push_str("return;\n");
        //}
        todo!()
    }
    fn branch_break(&mut self, block: &mut *mut TIntermBlock) {
        //block.push_str("break;\n");
        todo!()
    }
    fn branch_continue(&mut self, block: &mut *mut TIntermBlock) {
        //block.push_str("continue;\n");
        todo!()
    }
    fn branch_if(
        &mut self,
        block: &mut *mut TIntermBlock,
        condition: TypedId,
        true_block: Option<*mut TIntermBlock>,
        false_block: Option<*mut TIntermBlock>,
    ) {
        //// The true block should always be present.
        //write!(
        //    block,
        //    "if ({}) {{\n{}}}\n",
        //    self.get_expression(condition),
        //    Self::indent_block(true_block.unwrap(), 1)
        //)
        //.unwrap();
        //if let Some(false_block) = false_block {
        //    write!(block, "else {{\n{}}}\n", Self::indent_block(false_block, 1)).unwrap();
        //}
        todo!()
    }
    fn branch_loop(
        &mut self,
        block: &mut *mut TIntermBlock,
        loop_condition_block: Option<*mut TIntermBlock>,
        body_block: Option<*mut TIntermBlock>,
    ) {
        //// The condition and body blocks should always be present.
        //write!(
        //    block,
        //    "for (;;) {{\n{}\n{}}}\n",
        //    Self::indent_block(loop_condition_block.unwrap(), 1),
        //    Self::indent_block(body_block.unwrap(), 1)
        //)
        //.unwrap();
        todo!()
    }
    fn branch_do_loop(
        &mut self,
        block: &mut *mut TIntermBlock,
        body_block: Option<*mut TIntermBlock>,
    ) {
        //// The condition and body blocks should always be present.  The difference between
        //// DoLoop and Loop is effectively that the condition block is evaluated after the body
        //// instead of before.
        //write!(block, "for (;;) {{\n{}}}\n", Self::indent_block(body_block.unwrap(),
        // 1)).unwrap();
        todo!()
    }
    fn branch_loop_if(&mut self, block: &mut *mut TIntermBlock, condition: TypedId) {
        //// The condition block of a loop ends in `if (!condition) break;`
        //write!(block, "if (!({}))\n  break;\n", self.get_expression(condition)).unwrap();
        todo!()
    }
    fn branch_switch(
        &mut self,
        block: &mut *mut TIntermBlock,
        value: TypedId,
        case_ids: &Vec<Option<ConstantId>>,
        case_blocks: Vec<*mut TIntermBlock>,
    ) {
        //write!(block, "switch ({}) {{\n", self.get_expression(value)).unwrap();
        //case_blocks.into_iter().zip(case_ids).for_each(|(case, &case_id)| {
        //    let case_line = if let Some(case_id) = case_id {
        //        format!("  case {}:\n", self.get_constant_expression(case_id))
        //    } else {
        //        "  default:\n".to_string()
        //    };

        //    let case_body = if case.is_empty() {
        //        "".to_string()
        //    } else {
        //        format!("  {{\n{}  }}\n", Self::indent_block(case, 2))
        //    };

        //    block.push_str(&case_line);
        //    block.push_str(&case_body);
        //});
        //block.push_str("}\n");
        todo!()
    }

    // Take the current AST and place it as the body of the given function.
    fn end_function(&mut self, block_result: *mut TIntermBlock, id: FunctionId) {
        let declaration = unsafe { ffi::declare_function(self.functions[&id], block_result) };
        self.function_declarations.push(declaration);
    }
}
