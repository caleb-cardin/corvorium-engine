// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "EASTL/string.h"
#include "EASTL/string_hash_map.h"
#include "EASTL/vector.h"
export module ShaderCompiler:Types;
import ResultValue;
import TypeDefs;
import RenderingCommon;

namespace Corvorium::ShaderCompiler {
export enum class ShaderCompilerResult : u32 {
    Success,
    InitializationError,
    ShaderCompileFailure,
    ShaderReflectionFailure,
    InvalidShaderFile,
    InternalError
};

export template<typename T>
using ResultValue = Error::ResultValueType<T, ShaderCompilerResult>;

export using ResultError = Error::ResultErrorType<ShaderCompilerResult>;

export enum class OptimizationLevel {
    None,
    Default,
    High,
    Max
};

export enum class OutputIL : u8 {
    SPIRV,
    DXIL
};

export struct EnvironmentSettings {
    struct PreprocessorMacro {
        eastl::string name{};
        eastl::string value{};
    };

    OutputIL OutputTarget{OutputIL::SPIRV};
    OptimizationLevel Optimization{OptimizationLevel::Default};
    eastl::vector<eastl::string> SearchPaths{};
    eastl::vector<PreprocessorMacro> PreprocessorMacros{};
};

export const EnvironmentSettings kDefaultEnvironmentSettings{};

export struct StageVariable {
    eastl::string Name;
    u32 Location;

    enum class ScalarType : u8 {
        None,
        Void,
        Bool,
        Int8, Uint8,
        Int16, Uint16,
        Int32, Uint32,
        Int64, Uint64,
        Float16, Float32, Float64,
        IntPtr, UintPtr,
    } Type;

    u8 Rows{};
    u8 Columns{};

    bool operator==(const StageVariable& Other) const
    {
        return /*explicitly dont check that names match.*/
                Location == Other.Location
                && Type == Other.Type
                && Rows == Other.Rows
                && Columns == Other.Columns;
    }
};

export struct CompiledShaderEntryPoint {
    eastl::string Name;
    Rendering::ShaderStageFlagBits Stage;
    eastl::vector<u8> ByteCode;
    eastl::vector<StageVariable> Inputs;
    eastl::vector<StageVariable> Outputs;
};

export struct CompiledShader {
    eastl::string_hash_map<CompiledShaderEntryPoint> EntryPoints;
};
}
