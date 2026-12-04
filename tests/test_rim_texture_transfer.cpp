// The showroom wheel taking the race wheel's colors (race/rim_texture_transfer.h): each texel the color of the race
// picture at the same point of the rim, whatever each picture's layout, its own alpha kept.

#include "test_framework.h"

#include "gt4r/race/rim_texture_transfer.h"

#include <algorithm>

using namespace gt4r;
namespace scene = gt3r::scene;

namespace {

// A square face across the axle, (y, z) in [-1, 1], at x = 0, drawn with one picture laid out by `uv`.
scene::Model face(u32 size, u32 color, float (*uv)(float)) {
    scene::Model m;
    scene::Mesh mesh;
    const float c[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (const auto& p : c) {
        scene::Vertex v;
        v.pos[1] = p[0], v.pos[2] = p[1];
        v.uv[0] = uv(p[0]), v.uv[1] = (p[1] + 1) / 2;
        mesh.vertices.push_back(v);
    }
    mesh.indices = {0, 1, 2, 0, 2, 3};
    scene::Primitive p;
    p.index_count = 6, p.texture = 0;
    mesh.primitives.push_back(p);
    m.meshes.push_back(mesh);
    scene::Texture t;
    t.width = t.height = size;
    t.rgba.edit().assign(size_t(size) * size, color);
    m.textures.push_back(t);
    return m;
}

} // namespace

TEST(rim_texture_transfer_takes_the_race_color_at_each_point) {
    // The showroom picture as laid out across y; the race's mirrored, at twice the size, red rising across its width.
    scene::Model showroom = face(8, 0xC8FFFFFFu, [](float y) { return (y + 1) / 2; });
    scene::Model race = face(16, 0, [](float y) { return 1 - (y + 1) / 2; });
    std::vector<u32>& r = race.textures[0].rgba.edit();
    for (u32 y = 0; y < 16; ++y)
        for (u32 x = 0; x < 16; ++x) r[y * 16 + x] = 0xFF000000u | (y * 16) << 8 | x * 16;
    const race::RimTransfer done = race::take_race_rim_colors(showroom, race);
    CHECK(done.texels == 64 && done.filled == 0);
    const scene::Texture& t = showroom.textures[0];
    for (u32 y = 0; y < 8; ++y)
        for (u32 x = 0; x < 8; ++x) {
            const u32 px = t.rgba[y * 8 + x];
            // The race picture's texel under the showroom texel's middle: mirrored across, the same way down.
            CHECK(int(px & 0xFF) == int(232 - 32 * x));
            CHECK(int((px >> 8) & 0xFF) == int(32 * y + 8));
            CHECK((px >> 24) == 0xC8); // (the showroom rim's own alpha)
        }
}

TEST(rim_texture_transfer_leaves_a_wheel_without_race_triangles) {
    scene::Model showroom = face(4, 0xFF808080u, [](float y) { return (y + 1) / 2; });
    scene::Model none;
    const race::RimTransfer done = race::take_race_rim_colors(showroom, none);
    CHECK(done.texels == 0 && done.filled == 0);
    CHECK(showroom.textures[0].rgba[5] == 0xFF808080u);
}

TEST(rim_texture_transfer_leaves_no_showroom_color) {
    // A race wheel over half the rim (y < 0): the showroom texels with nothing behind them, and the picture's texels no triangle
    // draws, take the nearest race color; every texel keeps its own alpha.
    scene::Model showroom = face(8, 0x80808080u, [](float y) { return (y + 1) / 4; }); // (the face over the picture's left half)
    scene::Model race = face(8, 0xFF2020C0u, [](float y) { return (y + 1) / 2; });
    for (scene::Vertex& v : race.meshes[0].vertices) v.pos[1] = std::min(v.pos[1], 0.0f);
    const race::RimTransfer done = race::take_race_rim_colors(showroom, race);
    CHECK(done.texels > 0 && done.filled > 0 && done.texels + done.filled == 64);
    for (u32 px : showroom.textures[0].rgba.vec()) {
        CHECK((px & 0x00FFFFFFu) == 0x002020C0u);
        CHECK((px >> 24) == 0x80);
    }
}

TEST(rim_texture_transfer_facing_out_only) {
    // The showroom rim: a face across the axle on the picture's left half, and a surface facing sideways (along z, like a spoke's
    // side) on its right half. Within 60 degrees of the axle only the face takes the race red; the side keeps its grey, unfilled.
    scene::Model showroom = face(8, 0xFF808080u, [](float y) { return (y + 1) / 4; });
    scene::Mesh& mesh = showroom.meshes[0];
    const u32 base = u32(mesh.vertices.size());
    const float side[4][3] = {{0, -1, 0.5f}, {-0.5f, -1, 0.5f}, {-0.5f, 1, 0.5f}, {0, 1, 0.5f}}; // (x, y, z): normal along z
    const float uv[4][2] = {{0.5f, 0}, {1, 0}, {1, 1}, {0.5f, 1}};
    for (int i = 0; i < 4; ++i) {
        scene::Vertex v;
        v.pos[0] = side[i][0], v.pos[1] = side[i][1], v.pos[2] = side[i][2];
        v.uv[0] = uv[i][0], v.uv[1] = uv[i][1];
        mesh.vertices.push_back(v);
    }
    for (u32 k : {0u, 1u, 2u, 0u, 2u, 3u}) mesh.indices.push_back(base + k);
    scene::Primitive p;
    p.first_index = 6, p.index_count = 6, p.texture = 0;
    mesh.primitives.push_back(p);
    const scene::Model race = face(8, 0xFF2020C0u, [](float y) { return (y + 1) / 2; });
    const race::RimTransfer done = race::take_race_rim_colors(showroom, race, 60);
    CHECK(done.kept == 32);
    const scene::Texture& t = showroom.textures[0];
    for (u32 y = 0; y < 8; ++y) {
        CHECK(t.rgba[y * 8 + 1] == 0xFF2020C0u); // (the face)
        CHECK(t.rgba[y * 8 + 6] == 0xFF808080u); // (the side)
    }
}
