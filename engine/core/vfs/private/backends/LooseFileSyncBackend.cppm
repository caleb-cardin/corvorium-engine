// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Logging.hpp"

module VFS:LooseFileSyncBackend;
import :BackendInterface;
import :Types;
import :Utils;
import std;

namespace Corvorium::VFS {

class LooseFileSyncBackend : public IVFSBackend {
public:
    [[nodiscard]] Result<ByteArray> ReadFile(const PhysicalPath& Path) noexcept override;
    [[nodiscard]] Status WriteFile(const PhysicalPath& Path, const ByteArray& Bytes) noexcept override;
    [[nodiscard]] bool Exists(const PhysicalPath& Path) override;
};

// TODO: I dont think these are used, and otherwise it reads a bit weirdly. This module needs attention.

Result<ByteArray> LooseFileSyncBackend::ReadFile(const PhysicalPath& Path) noexcept
{
    CRVM_LOG_RETURN_IF(!Exists(Path),
                       Fail(Error::FileNotFound),
                       VfsLogger,
                       kError,
                       "File not found");

    const std::filesystem::path path{Path.c_str()};

    std::ifstream file;
    file.open(path, std::ios::in | std::ios::binary | std::ios::ate);

    CRVM_LOG_RETURN_IF(!file.is_open(),
                       Fail(Error::InternalError),
                       VfsLogger,
                       kError,
                       "Failed to open file for read: {}",
                       path.string());

    ByteArray bytes;
    const u64 size = file.tellg();
    file.seekg(0, std::ios::beg);
    bytes.resize(size);
    CRVM_LOG_RETURN_IF(!file.read(reinterpret_cast<char*>(bytes.data()), size),
                       Fail(Error::InternalError),
                       VfsLogger,
                       kError,
                       "Failed to read file : {}",
                       path.string());
    return std::move(bytes);
}

Status LooseFileSyncBackend::WriteFile(const PhysicalPath& Path, const ByteArray& Bytes) noexcept
{
    CRVM_LOG_RETURN_IF(!Exists(Path),
                       Fail(Error::FileNotFound),
                       VfsLogger,
                       kError,
                       "File write failed, file not found {}",
                       Path.c_str());

    const std::filesystem::path path{Path.c_str()};

    std::ofstream file;
    file.open(path, std::ios::out | std::ios::binary);

    CRVM_LOG_RETURN_IF(!file.is_open(),
                       Fail(Error::InternalError),
                       VfsLogger,
                       kError,
                       "Failed to open file for write: {}",
                       path.string());


    CRVM_LOG_RETURN_IF(!file.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size()),
                       Fail(Error::InternalError),
                       VfsLogger,
                       kError,
                       "Failed to write file : {}",
                       path.string());

    return {};
}

bool LooseFileSyncBackend::Exists(const PhysicalPath& Path)
{
    return std::filesystem::exists({Path.c_str()});
}
}
