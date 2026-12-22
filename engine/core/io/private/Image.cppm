// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Logging.hpp"

#include <mimalloc.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_MALLOC(_size) mi_malloc(_size)
#define STBI_REALLOC(_ptr, _size) mi_realloc(_ptr, _size)
#define STBI_FREE(_ptr) mi_free(_ptr)
#include <stb_image.h>

module IO:ImageImpl;
import :Image;
import :Utils;

import std;

namespace Corvorium::IO {
ResultValue<ImageData> Image::DecodeImage(ConstByteView EncodedImage)
{
    int w, h, channels;
    unsigned char* pData = stbi_load_from_memory(
        EncodedImage.data(),
        static_cast<i32>(EncodedImage.size()),
        &w,
        &h,
        &channels,
        4);
    CRVM_LOG_RETURN_IF(!pData, ResultError(IOError::DecodeFailure), IOLogger, kError, "Failed to decode image file: {}", stbi_failure_reason());

    CRVM_LOG_IF(channels != 4, IOLogger, kWarning, "Converting image with {} channels to RGBA. Possible wasted memory.", channels);

    ImageData decoded{};
    decoded.Width = static_cast<u32>(w);
    decoded.Height = static_cast<u32>(h);
    decoded.Data.resize(w * h * 4);
    std::memcpy(decoded.Data.data(), pData, w * h * 4);
    return decoded;
}
}
