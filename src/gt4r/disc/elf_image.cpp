#include "gt4r/disc/elf_image.h"

#include <algorithm>
#include <vector>

namespace gt4r {

namespace {

u16 u16le(ByteSpan b, size_t at) { return rd16(b, at); }
u32 u32le(ByteSpan b, size_t at) { return rd32(b, at); }

} // namespace

gt3r::CoreImage decode_elf_image(ByteSpan elf) {
    constexpr size_t kElfHeader = 52, kProgramHeader = 32;
    constexpr u32 kLoad = 1;
    if (elf.size() < kElfHeader || elf[0] != 0x7F || elf[1] != 'E' || elf[2] != 'L' || elf[3] != 'F' || elf[4] != 1 || elf[5] != 1 ||
        elf[6] != 1 || u16le(elf, 16) != 2 || u16le(elf, 18) != 8 || u32le(elf, 20) != 1 || u16le(elf, 40) != kElfHeader ||
        u16le(elf, 42) != kProgramHeader)
        throw FormatError("Spec II ELF: unsupported or invalid MIPS32 executable");

    const u32 entry = u32le(elf, 24), phoff = u32le(elf, 28);
    const u16 count = u16le(elf, 44);
    if (count == 0 || count > 128 || phoff > elf.size() || u64(phoff) + u64(count) * kProgramHeader > elf.size())
        throw FormatError("Spec II ELF: invalid program header table");

    struct Segment { u32 address, file_size, memory_size, offset; };
    std::vector<Segment> segments;
    u32 lo = ~u32(0), hi = 0;
    for (u32 i = 0; i < count; ++i) {
        const size_t at = size_t(phoff) + size_t(i) * kProgramHeader;
        if (u32le(elf, at) != kLoad) continue;
        const u32 offset = u32le(elf, at + 4), address = u32le(elf, at + 8);
        const u32 file_size = u32le(elf, at + 16), memory_size = u32le(elf, at + 20);
        if (file_size > memory_size || u64(offset) + file_size > elf.size() || u64(address) + memory_size > 0xFFFFFFFFull)
            throw FormatError("Spec II ELF: invalid load segment");
        if (memory_size == 0) continue;
        segments.push_back({address, file_size, memory_size, offset});
        lo = std::min(lo, address);
        hi = std::max(hi, u32(u64(address) + memory_size));
    }
    if (segments.empty() || hi <= lo || u64(hi) - lo > 0x02000000 || entry < lo || entry >= hi)
        throw FormatError("Spec II ELF: load segments are out of range");

    gt3r::CoreImage image;
    image.entry_point = entry;
    image.load_address = lo;
    image.image_size = hi - lo;
    image.program.assign(image.image_size, 0);
    for (const Segment& s : segments)
        std::copy_n(elf.begin() + s.offset, s.file_size, image.program.begin() + (s.address - lo));
    return image;
}

} // namespace gt4r
