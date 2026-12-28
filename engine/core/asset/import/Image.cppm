// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/vector.h"

export module ImportImage;
import ImportUtils;
import TypeDefs;
import Primitives;

namespace Corvorium::Import {

export struct ImageData {
    u32 Width{};
    u32 Height{};
    eastl::vector<u8> Data{};
};

export class Image {
public:
    static Result<ImageData> DecodeImage(ConstByteView EncodedImage);
    static Status DecodeImage(ConstByteView EncodedImage, Size2Du& InOutSize, void* Dst);

private:

};

}

