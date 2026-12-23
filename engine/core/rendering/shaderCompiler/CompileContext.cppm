// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include <expected>

#include "EASTL/string.h"

#include "slang/slang.h"
#include "slang/slang-com-ptr.h"
export module ShaderCompiler:CompileContext;
import :Types;

namespace Corvorium::ShaderCompiler {
export class CompileContext {
public:
    CompileContext() = default;
    CompileContext(const CompileContext&) = delete;
    CompileContext(CompileContext&&) noexcept = default;
    CompileContext& operator=(const CompileContext&) = delete;
    CompileContext& operator=(CompileContext&&) noexcept = default;
    ~CompileContext() = default;

    [[nodiscard]] ResultValue<CompiledShader> CompileShader(const eastl::string& ShaderFile) const;

private:
    friend class Compiler;

    Slang::ComPtr<slang::ISession> Session{nullptr};

    static ShaderCompilerResult ReflectCompiledShader(const Slang::ComPtr<slang::IComponentType>& InLinked,
                                                      const Slang::ComPtr<slang::IBlob>& ByteCode,
                                                      CompiledShader& OutCompiled);
};
}
