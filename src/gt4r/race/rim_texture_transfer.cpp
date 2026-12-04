#include "gt4r/race/rim_texture_transfer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace gt4r::race {

namespace {

struct Corner {
    float x, y, z; // the model's point
    float u, v;    // texture coordinates (0..1 over the picture)
};
struct Tri {
    std::array<Corner, 3> k;
    int texture;
};

// The lit (non-reflection) textured triangles of a model.
std::vector<Tri> lit_triangles(const scene::Model& m) {
    std::vector<Tri> out;
    for (const scene::Mesh& mesh : m.meshes)
        for (const scene::Primitive& p : mesh.primitives) {
            if (p.texture < 0 || size_t(p.texture) >= m.textures.size() || (p.flags & scene::kEnvironmentMap)) continue;
            for (u32 i = 0; i + 2 < p.index_count; i += 3) {
                Tri t;
                t.texture = p.texture;
                for (u32 j = 0; j < 3; ++j) {
                    const scene::Vertex& v = mesh.vertices[mesh.indices[p.first_index + i + j]];
                    t.k[j] = {v.pos[0], v.pos[1], v.pos[2], v.uv[0], v.uv[1]};
                }
                out.push_back(t);
            }
        }
    return out;
}

// Barycentric weights of (px, py) in the triangle (a, b, c); false when outside (or degenerate).
bool weights(float ax, float ay, float bx, float by, float cx, float cy, float px, float py, float w[3]) {
    const float d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
    if (std::fabs(d) < 1e-12f) return false;
    w[0] = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / d;
    w[1] = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / d;
    w[2] = 1 - w[0] - w[1];
    constexpr float e = -1e-4f;
    return w[0] >= e && w[1] >= e && w[2] >= e;
}

// The race wheel's triangles in a grid across the axle (y, z), for finding the one under a point.
class Lookup {
public:
    explicit Lookup(const std::vector<Tri>& tris) : tris_(tris) {
        for (const Tri& t : tris)
            for (const Corner& c : t.k) y0_ = std::min(y0_, c.y), y1_ = std::max(y1_, c.y), z0_ = std::min(z0_, c.z), z1_ = std::max(z1_, c.z);
        if (tris.empty() || y1_ <= y0_ || z1_ <= z0_) return;
        cells_.resize(size_t(kCells) * kCells);
        for (size_t i = 0; i < tris.size(); ++i) {
            float ya = 1e30f, yb = -1e30f, za = 1e30f, zb = -1e30f;
            for (const Corner& c : tris[i].k) ya = std::min(ya, c.y), yb = std::max(yb, c.y), za = std::min(za, c.z), zb = std::max(zb, c.z);
            for (int gy = cell(ya, y0_, y1_); gy <= cell(yb, y0_, y1_); ++gy)
                for (int gz = cell(za, z0_, z1_); gz <= cell(zb, z0_, z1_); ++gz) cells_[size_t(gy) * kCells + size_t(gz)].push_back(u32(i));
        }
    }
    // The triangle under (y, z) whose point there lies nearest `x` along the axle, and its weights; null when none.
    const Tri* under(float x, float y, float z, float w[3]) const {
        if (cells_.empty() || y < y0_ || y > y1_ || z < z0_ || z > z1_) return nullptr;
        const Tri* best = nullptr;
        float best_d = std::numeric_limits<float>::max();
        for (u32 i : cells_[size_t(cell(y, y0_, y1_)) * kCells + size_t(cell(z, z0_, z1_))]) {
            const Tri& t = tris_[i];
            float b[3];
            if (!weights(t.k[0].y, t.k[0].z, t.k[1].y, t.k[1].z, t.k[2].y, t.k[2].z, y, z, b)) continue;
            const float d = std::fabs(b[0] * t.k[0].x + b[1] * t.k[1].x + b[2] * t.k[2].x - x);
            if (d < best_d) best_d = d, best = &t, w[0] = b[0], w[1] = b[1], w[2] = b[2];
        }
        return best;
    }

private:
    static constexpr int kCells = 64;
    static int cell(float v, float a, float b) { return std::clamp(int((v - a) / (b - a) * kCells), 0, kCells - 1); }
    const std::vector<Tri>& tris_;
    float y0_ = 1e30f, y1_ = -1e30f, z0_ = 1e30f, z1_ = -1e30f;
    std::vector<std::vector<u32>> cells_;
};

// The picture's color at texture coordinates (u, v), bilinear, wrapping or clamped as the texture is sampled.
u32 sample(const scene::Texture& t, float u, float v) {
    const auto at = [&](int x, int y) {
        x = t.clamp_u ? std::clamp(x, 0, int(t.width) - 1) : ((x % int(t.width)) + int(t.width)) % int(t.width);
        y = t.clamp_v ? std::clamp(y, 0, int(t.height) - 1) : ((y % int(t.height)) + int(t.height)) % int(t.height);
        return t.rgba[size_t(y) * t.width + size_t(x)];
    };
    const float fx = u * float(t.width) - 0.5f, fy = v * float(t.height) - 0.5f;
    const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
    const float ax = fx - float(x0), ay = fy - float(y0);
    const u32 p[4] = {at(x0, y0), at(x0 + 1, y0), at(x0, y0 + 1), at(x0 + 1, y0 + 1)};
    u32 out = 0;
    for (int c = 0; c < 4; ++c) {
        const auto ch = [&](u32 px) { return float((px >> (8 * c)) & 0xFF); };
        const float top = ch(p[0]) + (ch(p[1]) - ch(p[0])) * ax, bottom = ch(p[2]) + (ch(p[3]) - ch(p[2])) * ax;
        out |= u32(std::clamp(std::lround(top + (bottom - top) * ay), 0L, 255L)) << (8 * c);
    }
    return out;
}

} // namespace

namespace {

// Every texel of `o` not marked in `from` takes the color (RGB; its own alpha kept) of the nearest marked one, nearest by steps to
// the eight neighbours, the picture wrapping as it is sampled. How many changed.
size_t fill_from_nearest(std::vector<u32>& o, const std::vector<bool>& from, const std::vector<bool>& keep, const scene::Texture& t) {
    const int W = int(t.width), H = int(t.height);
    std::vector<int> source(o.size(), -1), queue;
    queue.reserve(o.size());
    for (size_t i = 0; i < o.size(); ++i)
        if (from[i]) source[i] = int(i), queue.push_back(int(i));
    if (queue.empty()) return 0;
    for (size_t q = 0; q < queue.size(); ++q) {
        const int i = queue[q], x = i % W, y = i / W;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                int nx = x + dx, ny = y + dy;
                if (t.clamp_u ? nx < 0 || nx >= W : (nx = (nx + W) % W, false)) continue;
                if (t.clamp_v ? ny < 0 || ny >= H : (ny = (ny + H) % H, false)) continue;
                const int n = ny * W + nx;
                if (source[size_t(n)] >= 0) continue;
                source[size_t(n)] = source[size_t(i)];
                queue.push_back(n);
            }
    }
    size_t filled = 0;
    for (size_t i = 0; i < o.size(); ++i)
        if (!from[i] && !keep[i] && source[i] >= 0) o[i] = (o[size_t(source[i])] & 0x00FFFFFFu) | (o[i] & 0xFF000000u), ++filled;
    return filled;
}

} // namespace

RimTransfer take_race_rim_colors(scene::Model& showroom_wheel, const scene::Model& race_wheel, float max_angle) {
    RimTransfer r;
    const float min_axial = max_angle >= 90 ? -1.0f : std::cos(max_angle * 3.14159265f / 180);
    const std::vector<Tri> race = lit_triangles(race_wheel);
    if (race.empty()) return r;
    const Lookup lookup(race);
    std::vector<std::vector<u32>> out(showroom_wheel.textures.size());
    std::vector<std::vector<bool>> took(showroom_wheel.textures.size()); // (a texel on two triangles' shared edge counted once)
    std::vector<std::vector<bool>> keep(showroom_wheel.textures.size()); // drawn by a triangle facing too far from the axle
    for (const Tri& t : lit_triangles(showroom_wheel)) {
        const scene::Texture& tex = showroom_wheel.textures[size_t(t.texture)];
        if (tex.width == 0 || tex.height == 0 || tex.rgba.size() < size_t(tex.width) * tex.height) continue;
        std::vector<u32>& o = out[size_t(t.texture)];
        if (o.empty()) o = tex.rgba.vec(), took[size_t(t.texture)].assign(o.size(), false), keep[size_t(t.texture)].assign(o.size(), false);
        const float W = float(tex.width), H = float(tex.height);
        // Its facing against the axle (x), either way: past max_angle its texels keep the showroom rim's colors.
        const float ax = t.k[1].x - t.k[0].x, ay = t.k[1].y - t.k[0].y, az = t.k[1].z - t.k[0].z;
        const float bx = t.k[2].x - t.k[0].x, by = t.k[2].y - t.k[0].y, bz = t.k[2].z - t.k[0].z;
        const float nx = ay * bz - az * by, len = std::hypot(nx, az * bx - ax * bz, ax * by - ay * bx);
        const bool faces_out = len > 0 && std::fabs(nx) / len >= min_axial;
        float u0 = 1e30f, u1 = -1e30f, v0 = 1e30f, v1 = -1e30f;
        for (const Corner& c : t.k) u0 = std::min(u0, c.u * W), u1 = std::max(u1, c.u * W), v0 = std::min(v0, c.v * H), v1 = std::max(v1, c.v * H);
        // (texels of triangles whose coordinates leave the picture: as far as it reaches)
        const int xa = std::max(0, int(std::floor(u0))), xb = std::min(int(tex.width) - 1, int(std::ceil(u1)));
        const int ya = std::max(0, int(std::floor(v0))), yb = std::min(int(tex.height) - 1, int(std::ceil(v1)));
        for (int y = ya; y <= yb; ++y)
            for (int x = xa; x <= xb; ++x) {
                float w[3];
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                if (!weights(t.k[0].u * W, t.k[0].v * H, t.k[1].u * W, t.k[1].v * H, t.k[2].u * W, t.k[2].v * H, px, py, w)) continue;
                if (!faces_out) {
                    keep[size_t(t.texture)][size_t(y) * tex.width + size_t(x)] = true;
                    continue;
                }
                const float mx = w[0] * t.k[0].x + w[1] * t.k[1].x + w[2] * t.k[2].x;
                const float my = w[0] * t.k[0].y + w[1] * t.k[1].y + w[2] * t.k[2].y;
                const float mz = w[0] * t.k[0].z + w[1] * t.k[1].z + w[2] * t.k[2].z;
                float r[3];
                const Tri* hit = lookup.under(mx, my, mz, r);
                if (!hit) continue;
                const float ru = r[0] * hit->k[0].u + r[1] * hit->k[1].u + r[2] * hit->k[2].u;
                const float rv = r[0] * hit->k[0].v + r[1] * hit->k[1].v + r[2] * hit->k[2].v;
                const scene::Texture& rt = race_wheel.textures[size_t(hit->texture)];
                if (rt.width == 0 || rt.height == 0) continue;
                const size_t i = size_t(y) * tex.width + size_t(x);
                o[i] = (sample(rt, ru, rv) & 0x00FFFFFFu) | (tex.rgba[i] & 0xFF000000u);
                took[size_t(t.texture)][i] = true;
                keep[size_t(t.texture)][i] = false; // (a texel a triangle facing out draws takes the race color)
            }
    }
    // No showroom color left but the kept ones: the texels without the race wheel behind them, and those between the picture's
    // drawn parts (which filtering and the smaller mip levels blend in at the edges), take the nearest race color.
    for (size_t k = 0; k < out.size(); ++k) {
        if (out[k].empty()) continue;
        r.texels += size_t(std::count(took[k].begin(), took[k].end(), true));
        for (size_t i = 0; i < keep[k].size(); ++i) r.kept += keep[k][i] && !took[k][i];
        r.filled += fill_from_nearest(out[k], took[k], keep[k], showroom_wheel.textures[k]);
        showroom_wheel.textures[k].rgba.edit() = std::move(out[k]);
    }
    return r;
}

} // namespace gt4r::race
