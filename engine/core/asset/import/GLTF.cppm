// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "EASTL/optional.h"

#include "EASTL/string.h"
#include "EASTL/vector.h"

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

export module ImportGLTF;
import ImportImage;
import ImportUtils;

import Asset;
import TypeDefs;
import Flags;
import Logging;

import fastgltf;

#pragma warning(disable: 4583)

namespace Corvorium::Import {
export using MaterialIndex = u32;
export using TextureIndex = u32;

export struct CRVM_API ImportedAsset {
    eastl::vector<Asset::Mesh<MaterialIndex>> Meshes{};
    eastl::vector<Asset::MaterialDesc<TextureIndex>> Materials{};
    eastl::vector<Asset::Texture> Textures{};
};

export class CRVM_API GLTFImporter {
public:
    static Result<ImportedAsset> Import(const eastl::string& Path);

private:
    struct Scratch {
        eastl::vector<TextureIndex> UsedTextureIndices{};
        eastl::vector<MaterialIndex> UsedMaterialIndices{};
    };

    static void LoadMeshes(const fastgltf::Asset& Asset, ImportedAsset& Imported, Scratch& Scratch);
    static void LoadMaterials(const fastgltf::Asset& Asset, ImportedAsset& Imported, Scratch& Scratch);
    static void LoadTextures(const fastgltf::Asset& Asset, ImportedAsset& Imported, Scratch& Scratch);
};

Result<ImportedAsset> GLTFImporter::Import(const eastl::string& Path)
{
    fastgltf::Parser parser{fastgltf::Extensions::KHR_texture_transform};
    const std::filesystem::path path{Path.c_str()};
    auto res = fastgltf::GltfDataBuffer::FromPath(path);
    CRVM_ASSERT(res.error() == fastgltf::Error::None);

    fastgltf::GltfDataBuffer& data{res.get()};

    fastgltf::Asset asset; {
        auto assetRes = parser.loadGltf(data,
                                        path.parent_path(),
                                        fastgltf::Options::LoadExternalBuffers
                                        | fastgltf::Options::LoadExternalImages
                                        | fastgltf::Options::GenerateMeshIndices);
        CRVM_LOG_RETURN_IF(assetRes.error() != fastgltf::Error::None,
                           Fail(Error::InternalError),
                           ImportLogger,
                           kError,
                           "Failed to load gltf asset");
        asset = eastl::move(assetRes.get());
    }

    CRVM_LOG_RETURN_IF(asset.meshes.size() < 1, Fail(Error::InvalidAssetFile), ImportLogger, kWarning, "GLTF file contains no meshes");

    ImportedAsset retVal{};
    Scratch scratch{};

    LoadMeshes(asset, retVal, scratch);
    LoadMaterials(asset, retVal, scratch);
    LoadTextures(asset, retVal, scratch);

    return retVal;
}

void GLTFImporter::LoadMeshes(const fastgltf::Asset& Asset, ImportedAsset& Imported, Scratch& Scratch)
{
    for (const auto& mesh: Asset.meshes)
    {
        Asset::Mesh<MaterialIndex>& meshResult = Imported.Meshes.emplace_back();
        u64 totalVertexCount = 0;
        u64 totalIndexCount = 0;
        for (const auto& primitive: mesh.primitives)
        {
            const auto it = primitive.findAttribute("POSITION");
            CRVM_ASSERT(it != primitive.attributes.end());
            totalVertexCount += Asset.accessors[it->accessorIndex].count;

            const auto accessorOpt = primitive.indicesAccessor;
            CRVM_ASSERT(accessorOpt);
            const auto indicesAccessorIndex = accessorOpt.value();
            totalIndexCount += Asset.accessors[indicesAccessorIndex].count;
        }
        meshResult.Vertices.resize(totalVertexCount);
        meshResult.Indices.resize(totalIndexCount);

        u64 vertexOffset{0};
        u64 indexOffset{0};
        for (const auto& primitive: mesh.primitives)
        {
            Asset::Primitive<MaterialIndex>& primitiveResult = meshResult.Primitives.emplace_back();

            auto TryAddAttribute = [&]<typename ElementT, typename Functor>(const char* AttributeName,
                                                                            const Asset::VertexAttributeFlagBits Flag,
                                                                            Functor&& Fn) {
                const auto attributeAccessor = primitive.findAttribute(AttributeName);
                if (attributeAccessor != primitive.attributes.cend())
                {
                    primitiveResult.Attributes |= Flag;
                    const auto attributeIndex = attributeAccessor->accessorIndex;
                    fastgltf::iterateAccessorWithIndex<ElementT>(Asset,
                                                                 Asset.accessors[attributeIndex],
                                                                 eastl::forward<Functor>(Fn));
                }
            };

            const auto it = primitive.findAttribute("POSITION");
            CRVM_ASSERT(it != primitive.attributes.end());
            primitiveResult.Attributes |= Asset::VertexAttributeFlagBits::Position;

            const auto primitiveVertexCount = Asset.accessors[it->accessorIndex].count;

            fastgltf::iterateAccessorWithIndex<fastgltf::math::f32vec3>(Asset,
                                                                        Asset.accessors[it->accessorIndex],
                                                                        [&](const fastgltf::math::f32vec3& Pos, const u64 Index) {
                                                                            meshResult.Vertices[vertexOffset + Index].Position = {
                                                                                Pos.x(), Pos.y(), Pos.z()
                                                                            };
                                                                        });

            TryAddAttribute.operator()<fastgltf::math::f32vec2>(
                "TEXCOORD_0",
                Asset::VertexAttributeFlagBits::Uv0,
                [&](const fastgltf::math::f32vec2& Uv, const u64 Index) {
                    meshResult.Vertices[vertexOffset + Index].Uv0 = {Uv.x(), Uv.y()};
                }
            );
            TryAddAttribute.operator()<fastgltf::math::f32vec2>(
                "TEXCOORD_1",
                Asset::VertexAttributeFlagBits::Uv1,
                [&](const fastgltf::math::f32vec2& Uv, const u64 Index) {
                    meshResult.Vertices[vertexOffset + Index].Uv1 = {Uv.x(), Uv.y()};
                }
            );
            TryAddAttribute.operator()<fastgltf::math::f32vec3>(
                "NORMAL",
                Asset::VertexAttributeFlagBits::Normal,
                [&](const fastgltf::math::f32vec3& Norm, const u64 Index) {
                    meshResult.Vertices[vertexOffset + Index].Normal = {Norm.x(), Norm.y(), Norm.z(), 1.f};
                }
            );
            TryAddAttribute.operator()<fastgltf::math::f32vec4>(
                "TANGENT",
                Asset::VertexAttributeFlagBits::Tangent,
                [&](const fastgltf::math::f32vec4& Tan, const u64 Index) {
                    meshResult.Vertices[vertexOffset + Index].Tangent = {Tan.x(), Tan.y(), Tan.z(), Tan.w()};
                }
            );
            TryAddAttribute.operator()<fastgltf::math::f32vec4>(
                "COLOR",
                Asset::VertexAttributeFlagBits::Color,
                [&](const fastgltf::math::f32vec4& Color, const u64 Index) {
                    meshResult.Vertices[vertexOffset + Index].Color = {Color.x(), Color.y(), Color.z(), Color.w()};
                }
            );

            if (primitive.materialIndex.has_value())
            {
                const auto matIt = eastl::find(Scratch.UsedMaterialIndices.cbegin(),
                                               Scratch.UsedMaterialIndices.cend(),
                                               primitive.materialIndex.value());
                if (matIt == Scratch.UsedMaterialIndices.cend())
                {
                    primitiveResult.Material = Scratch.UsedMaterialIndices.size();
                    Scratch.UsedMaterialIndices.emplace_back(primitive.materialIndex.value());
                }
                else
                {
                    primitiveResult.Material = static_cast<MaterialIndex>(matIt - Scratch.UsedMaterialIndices.cbegin());
                }
            }
            const auto indicesAccessor = primitive.indicesAccessor;
            CRVM_ASSERT(indicesAccessor);
            const auto indicesAccessorIndex = indicesAccessor.value();
            fastgltf::iterateAccessorWithIndex<u32>(Asset,
                                                    Asset.accessors[indicesAccessorIndex],
                                                    [&](const u32 Value, const u64 Index) {
                                                        meshResult.Indices[indexOffset + Index] = static_cast<u32>(vertexOffset) + Value;
                                                    });

            primitiveResult.IndicesSize = static_cast<u32>(Asset.accessors[indicesAccessorIndex].count);
            primitiveResult.IndicesOffset = static_cast<u32>(indexOffset);

            vertexOffset += primitiveVertexCount;
            indexOffset += primitiveResult.IndicesSize;
        }
    }
}

void GLTFImporter::LoadMaterials(const fastgltf::Asset& Asset, ImportedAsset& Imported, Scratch& Scratch)
{
    for (u64 materialIndex: Scratch.UsedMaterialIndices)
    {
        const fastgltf::PBRData& material = Asset.materials[materialIndex].pbrData;
        Asset::MaterialDesc<TextureIndex>& outMaterial = Imported.Materials.emplace_back();
        const auto& bcf = material.baseColorFactor;
        outMaterial.BaseColorFactor = {
            bcf.x(),
            bcf.y(),
            bcf.z(),
            bcf.w()
        };
        outMaterial.MetallicFactor = material.metallicFactor;
        outMaterial.RoughnessFactor = material.roughnessFactor;

        if (material.baseColorTexture.has_value())
        {
            const auto& texInfo = material.baseColorTexture.value();
            const auto texIt = eastl::find(Scratch.UsedTextureIndices.cbegin(),
                                           Scratch.UsedTextureIndices.cend(),
                                           texInfo.textureIndex);
            if (texIt == Scratch.UsedTextureIndices.cend())
            {
                outMaterial.BaseColorTexture = Asset::TextureSlot<TextureIndex>{
                    static_cast<TextureIndex>(Scratch.UsedTextureIndices.size()),
                    static_cast<u32>(texInfo.texCoordIndex)
                };
                Scratch.UsedTextureIndices.emplace_back(texInfo.textureIndex);
            }
            else
            {
                outMaterial.BaseColorTexture = {
                    static_cast<TextureIndex>(texIt - Scratch.UsedTextureIndices.cbegin()),
                    static_cast<u32>(texInfo.texCoordIndex)
                };
            }
        }
        if (material.metallicRoughnessTexture.has_value())
        {
            const auto& texInfo = material.metallicRoughnessTexture.value();
            const auto texIt = eastl::find(Scratch.UsedTextureIndices.cbegin(),
                                           Scratch.UsedTextureIndices.cend(),
                                           texInfo.textureIndex);
            if (texIt == Scratch.UsedTextureIndices.cend())
            {
                outMaterial.MetallicRoughnessTexture = Asset::TextureSlot<TextureIndex>{
                    static_cast<TextureIndex>(Scratch.UsedTextureIndices.size()),
                    static_cast<u32>(texInfo.texCoordIndex)
                };
                Scratch.UsedTextureIndices.emplace_back(texInfo.textureIndex);
            }
            else
            {
                outMaterial.MetallicRoughnessTexture = {
                    static_cast<TextureIndex>(texIt - Scratch.UsedTextureIndices.cbegin()),
                    static_cast<u32>(texInfo.texCoordIndex)
                };
            }
        }
    }
}

static Asset::TextureFilter ConvertFilter(const fastgltf::Filter InFilter)
{
    switch (InFilter) {
    case fastgltf::Filter::Nearest:
        return Asset::TextureFilter::Nearest;
    case fastgltf::Filter::Linear:
        return Asset::TextureFilter::Linear;
    case fastgltf::Filter::NearestMipMapNearest:
        return Asset::TextureFilter::NearestMipNearest;
    case fastgltf::Filter::NearestMipMapLinear:
        return Asset::TextureFilter::NearestMipLinear;
    case fastgltf::Filter::LinearMipMapNearest:
        return Asset::TextureFilter::LinearMipNearest;
    case fastgltf::Filter::LinearMipMapLinear:
        return Asset::TextureFilter::LinearMipLinear;
    default:
    {
        CRVM_ASSERT_MSG(false, "Unhandled texture filter type");
        return {};
    }
    }
}

static Asset::TextureWrap ConvertWrap(const fastgltf::Wrap InWrap)
{
    switch (InWrap) {
    case fastgltf::Wrap::ClampToEdge:
        return Asset::TextureWrap::Clamp;
    case fastgltf::Wrap::MirroredRepeat:
        return Asset::TextureWrap::Mirror;
    case fastgltf::Wrap::Repeat:
        return Asset::TextureWrap::Repeat;
    default:
    {
        CRVM_ASSERT_MSG(false, "Unhandled texture wrap type");
        return {};
    }
    }

}

void GLTFImporter::LoadTextures(const fastgltf::Asset& Asset, ImportedAsset& Imported, Scratch& Scratch)
{
    for (const u64 textureIndex: Scratch.UsedTextureIndices)
    {
        const fastgltf::Texture& texture = Asset.textures[textureIndex];
        Asset::Texture& outTexture = Imported.Textures.emplace_back();

        if (texture.samplerIndex.has_value())
        {
            const fastgltf::Sampler& sampler = Asset.samplers[texture.samplerIndex.value()];
            outTexture.Sampler.WrapU = ConvertWrap(sampler.wrapS);
            outTexture.Sampler.WrapV = ConvertWrap(sampler.wrapT);
            outTexture.Sampler.MinFilter = sampler.minFilter.has_value() ? ConvertFilter(sampler.minFilter.value()) : Asset::TextureFilter::LinearMipLinear;
            outTexture.Sampler.MagFilter = sampler.magFilter.has_value() ? ConvertFilter(sampler.magFilter.value()) : Asset::TextureFilter::Linear;
        }
        else
        {
            outTexture.Sampler.WrapU = Asset::TextureWrap::Repeat;
            outTexture.Sampler.WrapV = Asset::TextureWrap::Repeat;
            outTexture.Sampler.MinFilter = Asset::TextureFilter::LinearMipLinear;
            outTexture.Sampler.MagFilter = Asset::TextureFilter::Linear;
        }

        const auto imageRes = Asset.textures[textureIndex].imageIndex;
        CRVM_ASSERT(imageRes);
        const auto imageIndex = imageRes.value();

        const auto& image = Asset.images[imageIndex];

        auto FromBytePtr = [&](const std::byte* Data, const u64 Size, const u64 Offset = 0) {
            const ConstByteView view = {reinterpret_cast<const u8*>(Data + Offset), Size};
            auto imgDecodeRes = Image::DecodeImage(view, outTexture.Size, nullptr);
            CRVM_ASSERT(imgDecodeRes);
            outTexture.Buffer.resize(outTexture.Size.X * outTexture.Size.Y);
            imgDecodeRes = Image::DecodeImage(view, outTexture.Size, outTexture.Buffer.data());
            CRVM_ASSERT(imgDecodeRes);
        };

        if (const fastgltf::sources::Vector* vector = std::get_if<fastgltf::sources::Vector>(&image.data))
        {
            FromBytePtr(vector->bytes.data(), vector->bytes.size());
        }
        else if (const fastgltf::sources::Array* array = std::get_if<fastgltf::sources::Array>(&image.data))
        {
            FromBytePtr(array->bytes.data(), array->bytes.size());
        }
        else if (const fastgltf::sources::BufferView* bufferView = std::get_if<fastgltf::sources::BufferView>(&image.data))
        {
            const auto& view = Asset.bufferViews[bufferView->bufferViewIndex];
            const auto& buffer = Asset.buffers[view.bufferIndex];

            if (const fastgltf::sources::Vector* imgVector = std::get_if<fastgltf::sources::Vector>(&buffer.data))
            {
                FromBytePtr(imgVector->bytes.data(), view.byteLength, view.byteOffset);
            }
            else if (const fastgltf::sources::Array* imgArray = std::get_if<fastgltf::sources::Array>(&buffer.data))
            {
                FromBytePtr(imgArray->bytes.data(), view.byteLength, view.byteOffset);
            }
        }
        else CRVM_ASSERT_MSG(false, "Unhandled GLTF image import path");
    }
}

}
