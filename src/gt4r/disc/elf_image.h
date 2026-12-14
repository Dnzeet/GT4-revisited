#pragma once

#include "disc/core_image.h"
#include "gt4r/base/types.h"

namespace gt4r {

// Reads the MIPS32 little-endian executable placed on the Spec II disc.
gt3r::CoreImage decode_elf_image(ByteSpan elf);

} // namespace gt4r
