#include "test_framework.h"

#include "gt4r/disc/elf_image.h"

using namespace gt4r;

namespace {

void put16(Bytes& b, size_t at, u16 v) {
    b[at] = u8(v);
    b[at + 1] = u8(v >> 8);
}

void put32(Bytes& b, size_t at, u32 v) {
    for (unsigned i = 0; i < 4; ++i) b[at + i] = u8(v >> (8 * i));
}

bool rejects(ByteSpan elf) {
    try {
        decode_elf_image(elf);
        return false;
    } catch (const std::exception&) {
        return true;
    }
}

Bytes elf_fixture() {
    Bytes b(0x108, 0);
    b[0] = 0x7F; b[1] = 'E'; b[2] = 'L'; b[3] = 'F';
    b[4] = 1; b[5] = 1; b[6] = 1;
    put16(b, 16, 2); put16(b, 18, 8); put32(b, 20, 1);
    put32(b, 24, 0x00100000); put32(b, 28, 52);
    put16(b, 40, 52); put16(b, 42, 32); put16(b, 44, 2);
    // First load segment: four bytes of code and four BSS bytes.
    put32(b, 52, 1); put32(b, 56, 0x100); put32(b, 60, 0x00100000);
    put32(b, 68, 4); put32(b, 72, 8);
    // Second load segment, with a gap between segments.
    put32(b, 84, 1); put32(b, 88, 0x104); put32(b, 92, 0x00100010);
    put32(b, 100, 4); put32(b, 104, 4);
    b.resize(0x108);
    b[0x100] = 0x11; b[0x101] = 0x22; b[0x102] = 0x33; b[0x103] = 0x44;
    b[0x104] = 0x55; b[0x105] = 0x66; b[0x106] = 0x77; b[0x107] = 0x88;
    return b;
}

} // namespace

TEST(specii_elf_segments_and_bss) {
    const gt3r::CoreImage image = decode_elf_image(elf_fixture());
    CHECK(image.entry_point == 0x00100000);
    CHECK(image.load_address == 0x00100000);
    CHECK(image.image_size == 0x14);
    CHECK(image.program.size() == 0x14);
    CHECK(image.program[0] == 0x11 && image.program[3] == 0x44);
    CHECK(image.program[4] == 0 && image.program[7] == 0);
    CHECK(image.program[8] == 0 && image.program[15] == 0);
    CHECK(image.program[16] == 0x55 && image.program[19] == 0x88);
}

TEST(specii_elf_rejects_wrong_machine_and_truncated_headers) {
    Bytes bad = elf_fixture();
    put16(bad, 18, 3);
    CHECK(rejects(bad));
    bad = elf_fixture();
    bad.resize(40);
    CHECK(rejects(bad));
}
