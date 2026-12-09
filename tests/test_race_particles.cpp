// The race's sparks and leaves (race/race_particles.h).

#include "gt4r/race/race_particles.h"
#include "test_framework.h"

#include <cmath>
#include <cstring>

using namespace gt4r;
namespace render = gt3r::render;

namespace {

// A flat road at height 2, 200 m across, all of one material and one set of flags.
course::Runway flat_road(u8 material, u8 flags) {
    course::Runway r;
    r.vertices.resize(4);
    r.vertices[0].pos = {-100, 2, -100}, r.vertices[1].pos = {-100, 2, 100}, r.vertices[2].pos = {100, 2, -100}, r.vertices[3].pos = {100, 2, 100};
    for (course::Runway::Vertex& v : r.vertices) v.b = 51; // a light of 0.2
    course::Runway::Triangle a, b;
    a.v = {0, 1, 2}, b.v = {2, 1, 3};
    a.bits = b.bits = material, a.kind = b.kind = flags;
    r.triangles = {a, b};
    return r;
}

// A car facing -z at `kmh`.
race::CarState car_at(float kmh) {
    race::CarState s;
    s.forward = {0, 0, -1};
    s.velocity = {0, 0, -kmh / 3.6f};
    for (race::WheelState& w : s.wheels) w.center = {0, 2.3f, 0};
    return s;
}

int sparks(bool prologue, u8 material, float kmh, float depth) {
    race::RaceParticles p(prologue);
    const render::Vec3 point{0, 0, 1.3f};
    p.emit_sparks(car_at(kmh), render::translate({0, 2.0f - depth, 0}), {&point, 1}, nullptr, flat_road(material, 0));
    return p.particles().active();
}

} // namespace

TEST(race_particles_road_point) {
    const auto g = race::road_point(flat_road(7, 0x21), 3, 4, 3);
    CHECK(g && std::fabs(g->height - 2) < 1e-4f && std::fabs(g->normal.y - 1) < 1e-4f && std::fabs(g->d + 2) < 1e-4f);
    CHECK(g && std::fabs(g->light - 0.2f) < 1e-3f && g->material == 7 && g->flags == 0x21);
    CHECK(!race::road_point(flat_road(7, 0), 3, 4, 1)); // (the road is above the point)
}

// 5 to 20 sparks by the depth (200 a metre) from 100 km/h on, on each game's paved materials.
TEST(race_particles_spark_gates) {
    CHECK(sparks(false, 0, 120, 0.001f) == 5);
    CHECK(sparks(false, 0, 120, 0.0524f) == 10);
    CHECK(sparks(false, 0, 120, 0.5f) == 20);
    CHECK(sparks(false, 0, 120, -0.01f) == 0);
    CHECK(sparks(false, 0, 99, 0.05f) == 0);
    for (u8 m = 0; m < 16; ++m) {
        const bool both = m == 0 || m == 1 || m == 7 || m == 9;
        CHECK((sparks(false, m, 120, 0.05f) > 0) == (both || (m >= 10 && m <= 12)));
        CHECK((sparks(true, m, 120, 0.05f) > 0) == both);
    }
}

// The sparks start 5 cm over the plane under the wheels in Gran Turismo 4, over the road in Prologue; all are gone in 2 s.
TEST(race_particles_spark_plane) {
    const render::Vec3 point{0, 0, 0};
    const render::Mat4 ground = render::translate({0, 1.9f, 0});
    for (bool prologue : {false, true}) {
        race::RaceParticles p(prologue);
        p.emit_sparks(car_at(200), render::translate({0, 1.95f, 0}), {&point, 1}, &ground, flat_road(0, 0));
        CHECK(p.particles().active() > 0);
        const auto& s = p.particles().pool()[size_t(p.particles().first())];
        CHECK(std::fabs(s.pos.y.host() - (prologue ? 2.05f : 1.95f)) < 1e-3f);
        CHECK(s.size.host() < 0.02f);
        for (int i = 0; i < 125; ++i) p.update();
        CHECK(p.particles().active() == 0);
    }
}

// Leaves only off ground with the flag, from a wheel slipping fast enough; a spinning wheel throws them back and up, a locked
// one ahead; they fall to the ground and are gone.
TEST(race_particles_leaves) {
    auto throw_leaves = [](race::RaceParticles& p, u8 flags, float slip) {
        race::CarState s = car_at(0);
        for (race::WheelState& w : s.wheels) w.slip_speed = slip;
        const course::Runway road = flat_road(2, flags);
        for (int i = 0; i < 4; ++i) p.emit_leaves(s, road);
        return p.particles().active();
    };
    race::RaceParticles none;
    CHECK(throw_leaves(none, 0, 10) == 0);
    CHECK(throw_leaves(none, 0x20, 1.9f) == 0);
    for (float slip : {10.0f, -10.0f}) {
        race::RaceParticles p;
        CHECK(throw_leaves(p, 0x20, slip) == 16);
        for (int k = p.particles().first(); k >= 0; k = p.particles().pool()[size_t(k)].next) {
            CHECK(p.particles().is_leaf(k));
            const auto& l = p.particles().leaves()[size_t(k)];
            CHECK(l.vel.z.host() * slip > 0 && l.vel.y.host() > 0); // (the car faces -z: back is +z)
            CHECK(std::fabs(l.shade.host() - 0.2f) < 1e-3f);
        }
        for (int i = 0; i < 1200; ++i) p.update();
        CHECK(p.particles().active() == 0);
        p.clear();
        CHECK(p.particles().leaves_on());
    }
}

TEST(race_particles_car_file_points) {
    Bytes f(0x100, u8(0));
    auto w = [&](size_t at, u32 v) { std::memcpy(f.data() + at, &v, 4); };
    std::memcpy(f.data(), "CAR4", 4);
    w(0x10, 0x40), w(0x70, 1), w(0x74, 0xC0), w(0xC8, 0x3F800000); // (info at 0x40: one point at 0xC0, z 1)
    const auto p = race::read_spark_points(f);
    CHECK(p.size() == 1 && p[0].x == 0 && p[0].z == 1);
    w(0x74, 0xFC); // past the end
    CHECK(race::read_spark_points(f).empty());
}
