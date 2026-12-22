// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "EASTL/string.h"
#include "EASTL/vector.h"

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

export module IO:GLTF;
export import :Image;
import TypeDefs;

import fastgltf;

namespace Corvorium::IO {
export struct CRVM_API Vertex {
    glm::vec3 Position;
    glm::vec2 UV;
};

export class CRVM_API GLTF {
public:
    static bool LoadSingleMesh(const eastl::string& Path,
                               eastl::vector<Vertex>& Vertices,
                               eastl::vector<u32>& Indices,
                               ImageData& ColorTextureImage);

private:
    inline static fastgltf::Parser gParser{fastgltf::Extensions::KHR_texture_transform};
};

bool GLTF::LoadSingleMesh(const eastl::string& Path, eastl::vector<Vertex>& Vertices, eastl::vector<u32>& Indices, ImageData& ColorTextureImage)
{
    std::filesystem::path path{Path.c_str()};
    auto res = fastgltf::GltfDataBuffer::FromPath(path);
    CRVM_ASSERT(res.error() == fastgltf::Error::None);

    fastgltf::GltfDataBuffer& data{res.get()};

    auto assetRes = gParser.loadGltf(data,
                                     path.parent_path(),
                                     fastgltf::Options::LoadExternalBuffers
                                     | fastgltf::Options::LoadExternalImages
                                     | fastgltf::Options::GenerateMeshIndices);
    CRVM_ASSERT(res.error() == fastgltf::Error::None);

    fastgltf::Asset& asset{assetRes.get()};

    CRVM_ASSERT(asset.meshes.size() > 0);
    CRVM_ASSERT(asset.meshes[0].primitives.size() > 0);

    const auto positionAccessor = asset.meshes[0].primitives[0].findAttribute("POSITION");
    const auto positionAccessorIndex = positionAccessor->accessorIndex;

    const auto texCoordAccessor = asset.meshes[0].primitives[0].findAttribute("TEXCOORD_0");
    const auto texCoordAccessorIndex = texCoordAccessor->accessorIndex;

    Vertices.resize(asset.accessors[positionAccessorIndex].count);
    fastgltf::iterateAccessorWithIndex<fastgltf::math::f32vec3>(asset, asset.accessors[positionAccessorIndex],
    [&](const fastgltf::math::f32vec3& Pos, const u64 Index) {
        Vertices[Index].Position = {Pos.x(), Pos.y(), Pos.z()};
    });

    fastgltf::iterateAccessorWithIndex<fastgltf::math::f32vec2>(asset, asset.accessors[texCoordAccessorIndex],
        [&](const fastgltf::math::f32vec2& UV, const u64 Index) {
            Vertices[Index].UV = {UV.x(), UV.y()};
        });

    const auto indicesAccessor = asset.meshes[0].primitives[0].indicesAccessor;
    CRVM_ASSERT(indicesAccessor.has_value());
    const auto indicesAccessorIndex = indicesAccessor.value();

    Indices.resize(asset.accessors[indicesAccessorIndex].count);
    fastgltf::copyFromAccessor<u32>(asset, asset.accessors[indicesAccessorIndex], Indices.data());

    auto matResult = asset.meshes[0].primitives[0].materialIndex;
    CRVM_ASSERT(matResult.has_value());
    auto matIndex = matResult.value();

    auto texResult = asset.materials[matIndex].pbrData.baseColorTexture;
    CRVM_ASSERT(texResult.has_value());
    const auto textureIndex = texResult.value().textureIndex;

    const auto imageRes = asset.textures[textureIndex].imageIndex;
    CRVM_ASSERT(imageRes.has_value());
    const auto imageIndex = imageRes.value();

    const auto& image = asset.images[imageIndex];

    auto fromVector = [&](const fastgltf::sources::Vector* Vector, const u64 Offset = 0, u64 Size = 0) {
        if (Size == 0) Size = Vector->bytes.size();
        auto imgDecodeRes = Image::DecodeImage({reinterpret_cast<const u8*>(Vector->bytes.data() + Offset), Size});
        CRVM_ASSERT(imgDecodeRes.has_value());
        ColorTextureImage = eastl::move(imgDecodeRes.value());
    };
    auto fromArray = [&](const fastgltf::sources::Array* Array, const u64 Offset = 0, u64 Size = 0) {
        if (Size == 0) Size = Array->bytes.size();
        auto imgDecodeRes = Image::DecodeImage({reinterpret_cast<const u8*>(Array->bytes.data() + Offset), Size});
        CRVM_ASSERT(imgDecodeRes.has_value());
        ColorTextureImage = eastl::move(imgDecodeRes.value());
    };

    if (const fastgltf::sources::Vector* vector = std::get_if<fastgltf::sources::Vector>(&image.data))
    {
        fromVector(vector);
    }
    else if (const fastgltf::sources::Array* array = std::get_if<fastgltf::sources::Array>(&image.data))
    {
        fromArray(array);
    }
    else if (const fastgltf::sources::BufferView* bufferView = std::get_if<fastgltf::sources::BufferView>(&image.data))
    {
        const auto& view = asset.bufferViews[bufferView->bufferViewIndex];
        const auto& buffer = asset.buffers[view.bufferIndex];

        if (const fastgltf::sources::Vector* imgVector = std::get_if<fastgltf::sources::Vector>(&buffer.data))
        {
            fromVector(imgVector, view.byteOffset, view.byteLength);
        }
        else if (const fastgltf::sources::Array* imgArray = std::get_if<fastgltf::sources::Array>(&buffer.data))
        {
            fromArray(imgArray, view.byteOffset, view.byteLength);
        }
    }

    return true;
}
}
