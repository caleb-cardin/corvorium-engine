// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "EASTL/unique_ptr.h"
#include "EASTL/string.h"
export module VFS:VirtualFileSystem;
import Logging;
import ResultValue;
import TypeDefs;
import :Types;

namespace Corvorium::VFS {
class MountTable;
class IVFSBackend;

export class CRVM_API VirtualFileSystem {
public:
    VirtualFileSystem();
    ~VirtualFileSystem();

    void Mount(const PhysicalPath& PhysicalPath, const eastl::string& Name);

    [[nodiscard]] Result<ByteArray> ReadFile(const VirtualPath& Path) const;

    [[nodiscard]] Status WriteFile(const char* Path, const ByteArray& Bytes) const;
    [[nodiscard]] Status WriteFile(const eastl::string& Path, const ByteArray& Bytes) const;

    [[nodiscard]] Result<PhysicalPath> ResolveVirtualPath(const VirtualPath& Path) const;

private:
    eastl::unique_ptr<MountTable> pMountTable{nullptr};
    eastl::unique_ptr<IVFSBackend> pBackend{nullptr};

    Status Resolve(const VirtualPath& Path, VirtualPathInfo& PathInfo) const;
};
}
