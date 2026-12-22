// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/vector.h"

export module IO:Image;
import :Utils;
import TypeDefs;

namespace Corvorium::IO {


export struct ImageData {
    u32 Width{};
    u32 Height{};
    eastl::vector<u8> Data{};
};

export class Image {
public:
    static ResultValue<ImageData> DecodeImage(ConstByteView EncodedImage);


private:

};

}

