// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include <mimalloc.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_MALLOC(_size) mi_malloc(_size)
#define STBI_REALLOC(_ptr, _size) mi_realloc(_ptr, _size)
#define STBI_FREE(_ptr) mi_free(_ptr)
#include <stb_image.h>

module ImportImage:Impl;
import ImportImage;
import ImportUtils;

import std;

namespace Corvorium::Import {
Result<ImageData> Image::DecodeImage(ConstByteView EncodedImage)
{
    int w, h, channels;
    unsigned char* pData = stbi_load_from_memory(
        EncodedImage.data(),
        static_cast<i32>(EncodedImage.size()),
        &w,
        &h,
        &channels,
        4);
    CRVM_LOG_RETURN_IF(!pData, Fail(Error::ImageDecodeFailure), ImportLogger, kError, "Failed to decode image file: {}", stbi_failure_reason());

    ImageData decoded{};
    decoded.Width = static_cast<u32>(w);
    decoded.Height = static_cast<u32>(h);
    decoded.Data.resize(w * h * 4);
    std::memcpy(decoded.Data.data(), pData, w * h * 4);
    stbi_image_free(pData);
    return decoded;
}

Status Image::DecodeImage(const ConstByteView EncodedImage, Size2Du& InOutSize, void* Dst)
{
    int w, h, channels;
    if (!Dst)
    {
        const auto ok = stbi_info_from_memory(EncodedImage.data(), static_cast<i32>(EncodedImage.size()), &w, &h, &channels);
        if (!ok) return Fail(Error::ImageDecodeFailure);
        InOutSize = {static_cast<u32>(w), static_cast<u32>(h)};
        return {};
    }
    unsigned char* pData = stbi_load_from_memory(
        EncodedImage.data(),
        static_cast<i32>(EncodedImage.size()),
        &w,
        &h,
        &channels,
        4);
    CRVM_LOG_RETURN_IF(!pData,
                       Fail(Error::ImageDecodeFailure),
                       ImportLogger,
                       kError,
                       "Failed to decode image file: {}",
                       stbi_failure_reason());
    InOutSize = {static_cast<u32>(w), static_cast<u32>(h)};
    std::memcpy(Dst, pData, w * h * 4);
    stbi_image_free(pData);
    return {};
}
}
