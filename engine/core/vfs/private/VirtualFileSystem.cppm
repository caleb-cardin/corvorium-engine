// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Logging.hpp"

#include "EASTL/unique_ptr.h"
#include "EASTL/string.h"
module VFS:VirtualFileSystemImpl;
import :VirtualFileSystem;
import :MountTable;
import :LooseFileSyncBackend;

namespace Corvorium::VFS {
VirtualFileSystem::VirtualFileSystem()
    : pMountTable{eastl::make_unique<MountTable>()}
    , pBackend{eastl::make_unique<LooseFileSyncBackend>()}
{}

VirtualFileSystem::~VirtualFileSystem() = default;

void VirtualFileSystem::Mount(const eastl::string& PhysicalPath, const eastl::string& Name)
{
    CRVM_LOG_RETURN_IF(pMountTable->IsMounted(Name),
                       /*void*/
                       ;,
                       VfsLogger,
                       kError,
                       "Attempted to mount and existing asset.");

    pMountTable->Mount(Name, pBackend.get(), PhysicalPath);
}

Result<eastl::vector<u8>> VirtualFileSystem::ReadFile(const eastl::string& Path) const
{
    VirtualPathInfo info;
    if (const auto status = Resolve(Path, info); !status)
    {
        return Fail(status.error());
    }
    if (!(info.Flags & MountFlagBits::Read))
    {
        return Fail(Error::PermissionDenied);
    }

    return info.Backend->ReadFile(info.PhysicalPath);
}

Status VirtualFileSystem::WriteFile(const char* Path, const ByteArray& Bytes) const
{
    return WriteFile(eastl::string{Path}, Bytes);
}

Status VirtualFileSystem::WriteFile(const eastl::string& Path, const ByteArray& Bytes) const
{
    VirtualPathInfo info;
    if (const auto err = Resolve(Path, info); !err)
    {
        return err;
    }
    if (!(info.Flags & MountFlagBits::Write))
    {
        return Fail(Error::PermissionDenied);
    }

    return info.Backend->WriteFile(Path, Bytes);
}

Result<eastl::string> VirtualFileSystem::ResolveVirtualPath(const VirtualPath& Path) const
{
    VirtualPathInfo info;
    auto status = Resolve(Path, info);
    CRVM_LOG_RETURN_IF(!status, Fail(status.error()), VfsLogger, kError, "Failed to resolve path {}", Path.c_str());
    return eastl::move(info.PhysicalPath);
}

Status VirtualFileSystem::Resolve(const VirtualPath& Path, VirtualPathInfo& PathInfo) const
{
    Result<VirtualPathInfo> result = pMountTable->Resolve(Path);
    if (!result) return Fail(result.error());

    PathInfo = std::move(result.value());
    return {};
}
}
