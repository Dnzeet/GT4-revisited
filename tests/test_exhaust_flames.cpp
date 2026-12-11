// The afterfire's flames: the flame object's rule (no disc), then the flame's model set and a car's exhaust ends on
// the discs of GT4R_DISC. docs/formats/model.md "The exhaust's flame".

#include "test_framework.h"

#include "gt4r/formats/model/mdls.h"
#include "gt4r/race/backfire_model.h"
#include "gt4r/race/exhaust_flames.h"
#include "gt4r/race/turbo_flutter.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace gt4r;

// The random number: always in [0, 1), spread over the range.
TEST(exhaust_flame_random) {
    u32 seed = 0x54321098;
    float lo = 1, hi = 0, sum = 0;
    const int n = 100000;
    for (int i = 0; i < n; ++i) {
        const float r = race::flame_random(seed);
        CHECK(r >= 0 && r < 1);
        lo = std::min(lo, r), hi = std::max(hi, r), sum += r;
    }
    CHECK(lo < 0.01f && hi > 0.99f);
    // (The bit after the top one is dropped, which leans the numbers low: a mean of about 0.42.)
    CHECK(sum / n > 0.35f && sum / n < 0.5f);
}

// A rise of a strength of 1 starts all four flames together, each living 0.1 .. 0.2 s after a delay of 0.01 .. 0.03 s;
// the latch is set once; a held strength starts nothing more; a weak one (0.1 or less) never starts any.
TEST(exhaust_flames_rule) {
    race::ExhaustFlames f;
    f.step(0.05f);
    CHECK(!f.take_started());
    f.step(1.0f);
    CHECK(f.take_started() && !f.take_started());
    for (const race::ExhaustFlames::Flame& x : f.flames()) {
        CHECK(x.on && x.t < 0);
        CHECK(x.rate >= 5.0f && x.rate <= 10.0f + 1e-4f);
        CHECK(-x.t / x.rate >= 0.01f - 1e-6f && -x.t / x.rate <= 0.03f + 1e-6f);
        CHECK(x.size >= 0.8f && x.size < 1.2f && x.roll >= 0 && x.roll < 360);
    }
    CHECK(!f.showing());
    int shown = 0, steps = 0;
    while (steps < 60) {
        f.step(1.0f); // held: no new rise
        CHECK(!f.take_started());
        ++steps;
        if (f.showing()) ++shown;
        bool any = false;
        for (const race::ExhaustFlames::Flame& x : f.flames()) any |= x.on;
        if (!any) break;
    }
    CHECK(shown >= 4 && steps <= 14); // within 0.23 s of the start
    // Let go and risen again: flames anew.
    f.step(0);
    f.step(1.0f);
    CHECK(f.take_started());
    // A strength of 0.5 starts on about half of its rises.
    race::ExhaustFlames g;
    int starts = 0;
    for (int i = 0; i < 2000; ++i) {
        g.step(0.5f);
        starts += g.take_started();
        for (int k = 0; k < 20; ++k) g.step(0);
    }
    CHECK(starts > 700 && starts < 1300);
}

TEST(exhaust_flames_backfire_scale) {
    using Scale = race::ExhaustFlameLook::BackfireScale;
    CHECK(race::ExhaustFlameLook::parse_backfire_mode("original") == race::BackfireMode::Original);
    CHECK(race::ExhaustFlameLook::parse_backfire_mode("enhanced") == race::BackfireMode::Enhanced);
    CHECK(race::ExhaustFlameLook::parse_backfire_mode("dramatic") == race::BackfireMode::Dramatic);
    CHECK(race::ExhaustFlameLook::parse_backfire_mode("realistic") == race::BackfireMode::Realistic);
    CHECK(race::ExhaustFlameLook::parse_backfire_mode("unknown") == race::BackfireMode::Original);
    const Scale orig = race::ExhaustFlameLook::parse_backfire("original");
    CHECK(orig.width == 1.0f && orig.length == 1.0f && orig.glow == 1.0f);
    const Scale enh = race::ExhaustFlameLook::parse_backfire("enhanced");
    CHECK(enh.width > 1.0f && enh.length > enh.width && enh.glow > 1.0f);
    const Scale dram = race::ExhaustFlameLook::parse_backfire("dramatic");
    CHECK(dram.width > enh.width && dram.length > enh.length && dram.glow > enh.glow);
    const Scale fallback = race::ExhaustFlameLook::parse_backfire("unknown");
    CHECK(fallback.width == 1.0f && fallback.length == 1.0f && fallback.glow == 1.0f);

    race::ExhaustFlames f;
    f.trigger_flame(5.0f, 7.0f, 0.9f, 1.2f, false);
    CHECK(f.take_started());
    CHECK(f.showing());
}

TEST(exhaust_flames_trigger_pop) {
    race::ExhaustFlames f;
    f.set_slot_count(2);
    CHECK(f.trigger_pop(0.5f, 0.0f));
    CHECK(f.take_started());
    int lit = 0;
    for (const auto& fl : f.flames()) lit += fl.on ? 1 : 0;
    CHECK(lit == 1);

    f.reset();
    f.set_slot_count(2);
    CHECK(f.trigger_pop(0.5f, 2.0f));
    lit = 0;
    for (const auto& fl : f.flames()) lit += fl.on ? 1 : 0;
    CHECK(lit == 2);
    CHECK(!f.trigger_pop(0.5f, 0.0f));

    race::ExhaustFlames weak, strong;
    weak.set_slot_count(1);
    strong.set_slot_count(1);
    CHECK(weak.trigger_pop(0.1f, 0.0f));
    CHECK(strong.trigger_pop(1.0f, 0.0f));
    CHECK(weak.flames()[0].rate > strong.flames()[0].rate);
}

TEST(realistic_backfire_model) {
    constexpr float kDt = 1.0f / 60.0f;
    for (uint32_t seed = 1; seed <= 50; ++seed) {
        race::RealisticBackfire m;
        m.set_seed(seed);
        race::RealisticBackfire::Input in{1.0f, 0.9f, 50.0f, 4, 1, false, 0.5f};
        int pops_during_throttle = 0;
        for (int i = 0; i < 180; ++i) pops_during_throttle += m.step(in, kDt).count;
        CHECK(pops_during_throttle == 0);

        in.pedal = 0.0f;
        int pops_after = 0;
        int first_pop_step = -1;
        for (int i = 0; i < 120; ++i) {
            const int c = m.step(in, kDt).count;
            if (c > 0 && first_pop_step < 0) first_pop_step = i;
            pops_after += c;
        }
        CHECK(pops_after >= 3);
        CHECK(first_pop_step >= 0 && first_pop_step < 18);
    }

    // Short full-throttle pull (0.5 s) does not heat the exhaust enough to pop on lift-off.
    {
        race::RealisticBackfire m;
        race::RealisticBackfire::Input in{1.0f, 0.9f, 50.0f, 4, 1, false, 0.5f};
        for (int i = 0; i < 30; ++i) CHECK(m.step(in, kDt).count == 0);
        in.pedal = 0.0f;
        int pops = 0;
        for (int i = 0; i < 120; ++i) pops += m.step(in, kDt).count;
        CHECK(pops == 0);
    }

    // Gradual pedal release (~0.67 s) after 3 s full throttle still triggers lift-off pops.
    {
        race::RealisticBackfire m;
        race::RealisticBackfire::Input in{1.0f, 0.9f, 50.0f, 4, 1, false, 0.5f};
        for (int i = 0; i < 180; ++i) m.step(in, kDt);
        int pops = 0;
        for (int i = 1; i <= 40; ++i) {
            in.pedal = 1.0f - float(i) / 40.0f;
            pops += m.step(in, kDt).count;
        }
        in.pedal = 0.0f;
        for (int i = 0; i < 120; ++i) pops += m.step(in, kDt).count;
        CHECK(pops >= 3);
    }

    // Zero chance without boost stays silent; with boost pops on lift-off.
    {
        race::RealisticBackfire na, turbo;
        race::RealisticBackfire::Input in{1.0f, 0.9f, 50.0f, 4, 1, false, 0.0f};
        for (int i = 0; i < 180; ++i) na.step(in, kDt);
        in.pedal = 0.0f;
        int na_pops = 0;
        for (int i = 0; i < 120; ++i) na_pops += na.step(in, kDt).count;
        CHECK(na_pops == 0);

        in = {1.0f, 0.9f, 50.0f, 4, 1, true, 0.0f};
        for (int i = 0; i < 180; ++i) turbo.step(in, kDt);
        in.pedal = 0.0f;
        int turbo_pops = 0;
        for (int i = 0; i < 120; ++i) turbo_pops += turbo.step(in, kDt).count;
        CHECK(turbo_pops >= 3);
    }

    // Full-throttle downshift does not pop.
    {
        race::RealisticBackfire m;
        race::RealisticBackfire::Input in{1.0f, 0.9f, 50.0f, 4, 1, true, 0.75f};
        for (int i = 0; i < 180; ++i) m.step(in, kDt);
        in.gear = 3;
        int pops = 0;
        for (int i = 0; i < 60; ++i) pops += m.step(in, kDt).count;
        CHECK(pops == 0);
    }
}

TEST(realistic_backfire_adapts) {
    constexpr float kDt = 1.0f / 60.0f;
    const auto sum_lift = [&](float ps, bool boosted, float chance, float intensity, float lift_seconds = 2.0f) {
        int total = 0;
        const int lift_steps = int(lift_seconds * 60.0f + 0.5f);
        for (uint32_t seed = 1; seed <= 20; ++seed) {
            race::RealisticBackfire m;
            m.set_seed(seed);
            race::RealisticBackfire::Input in{1.0f, 0.9f, 50.0f, 4, 1, boosted, chance, ps, 0.0f, intensity};
            for (int i = 0; i < 180; ++i) m.step(in, kDt);
            in.pedal = 0.0f;
            for (int i = 0; i < lift_steps; ++i) total += m.step(in, kDt).count;
        }
        return total;
    };

    // Small cars (< 90 PS) never pop, even if boosted or at high level.
    CHECK(sum_lift(60.0f, true, 0.5f, 1.0f) == 0);
    CHECK(sum_lift(80.0f, true, 0.5f, 1.5f) == 0);

    // Zero-chance turbo cars scale with power.
    CHECK(sum_lift(400.0f, true, 0.0f, 1.0f) > sum_lift(150.0f, true, 0.0f, 1.0f));

    // Intensity level scales pop count monotonically for 300 PS NA.
    const int low = sum_lift(300.0f, false, 0.5f, 0.6f);
    const int normal = sum_lift(300.0f, false, 0.5f, 1.0f);
    const int high = sum_lift(300.0f, false, 0.5f, 1.5f);
    CHECK(low < normal && normal < high);

    // Zero-chance 300 PS NA pops only at high level; 70 PS NA stays silent even at high level.
    CHECK(sum_lift(300.0f, false, 0.0f, 1.0f) == 0);
    CHECK(sum_lift(300.0f, false, 0.0f, 1.5f) > 0);
    CHECK(sum_lift(70.0f, false, 0.0f, 1.5f) == 0);

    // Turbo anti-lag produces more lift-off pops than NA at equal power and chance.
    CHECK(sum_lift(300.0f, true, 0.5f, 1.0f) > sum_lift(300.0f, false, 0.5f, 1.0f));

    // Rev limiter crackle at full throttle without lifting off.
    const auto limiter_pops = [&](float rpm, float ps) {
        race::RealisticBackfire m;
        race::RealisticBackfire::Input in{1.0f, rpm, 50.0f, 4, 1, true, 0.5f, ps, 0.0f, 1.0f};
        int total = 0;
        for (int i = 0; i < 180; ++i) total += m.step(in, kDt).count;
        return total;
    };
    CHECK(limiter_pops(0.99f, 300.0f) > 0);
    CHECK(limiter_pops(0.90f, 300.0f) == 0);
    CHECK(limiter_pops(0.99f, 60.0f) == 0);
}

TEST(realistic_backfire_power_and_revs) {
    constexpr float kDt = 1.0f / 60.0f;
    const auto avg_lift_strength = [&](float ps) {
        double sum = 0.0;
        int count = 0;
        for (uint32_t seed = 1; seed <= 20; ++seed) {
            race::RealisticBackfire m;
            m.set_seed(seed);
            race::RealisticBackfire::Input in{1.0f, 0.9f, 50.0f, 4, 1, false, 0.5f, ps, 0.0f, 1.5f};
            for (int i = 0; i < 180; ++i) m.step(in, kDt);
            in.pedal = 0.0f;
            for (int i = 0; i < 120; ++i) {
                const auto out = m.step(in, kDt);
                for (int k = 0; k < out.count; ++k) sum += out.strength[size_t(k)], ++count;
            }
        }
        return count > 0 ? sum / double(count) : 0.0;
    };
    const double s700 = avg_lift_strength(700.0f);
    const double s300 = avg_lift_strength(300.0f);
    const double s120 = avg_lift_strength(120.0f);
    CHECK(s700 > s300 && s300 > s120 && s120 > 0.0);

    const auto limiter_count = [&](float rev_limit_rpm) {
        int total = 0;
        for (uint32_t seed = 1; seed <= 20; ++seed) {
            race::RealisticBackfire m;
            m.set_seed(seed);
            race::RealisticBackfire::Input in{1.0f, 0.99f, 50.0f, 4, 1, false, 0.5f, 300.0f, rev_limit_rpm, 1.0f};
            for (int i = 0; i < 180; ++i) total += m.step(in, kDt).count;
        }
        return total;
    };
    CHECK(limiter_count(9000.0f) > limiter_count(7000.0f));
    CHECK(limiter_count(7000.0f) > limiter_count(5500.0f));
}

TEST(realistic_backfire_swinging_limiter) {
    constexpr float kDt = 1.0f / 60.0f;
    int total = 0;
    int while_cutting = 0;
    int below_limit_no_cut = 0;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        race::RealisticBackfire m;
        m.set_seed(seed);
        float rpm = 0.93f;
        bool limiter = false;
        for (int i = 0; i < 360; ++i) {
            if (!limiter) {
                rpm += 0.07f / 9.0f;
                if (rpm >= 1.0f) {
                    rpm = 1.0f;
                    limiter = true;
                }
            } else {
                rpm -= 0.07f / 6.0f;
                if (rpm <= 0.93f) {
                    rpm = 0.93f;
                    limiter = false;
                }
            }
            race::RealisticBackfire::Input in{1.0f, rpm, 0.0f, 1, 1, false, 0.5f, 300.0f, 7000.0f, 1.5f, limiter};
            const int c = m.step(in, kDt).count;
            total += c;
            if (limiter) while_cutting += c;
            if (!limiter && rpm < 0.96f) below_limit_no_cut += c;
        }
    }
    CHECK(total > 0);
    CHECK(while_cutting * 2 >= total);
    CHECK(below_limit_no_cut == 0);
}

TEST(turbo_flutter) {
    constexpr float kDt = 1.0f / 60.0f;

    // Abrupt lift after 1 s full throttle at spool 1.0, 400 PS turbo.
    {
        race::TurboFlutter f;
        for (int i = 0; i < 60; ++i) CHECK(!f.step({1.0f, 1.0f, true, 400.0f}, kDt).active);
        std::vector<float> levels;
        for (int i = 0; i < 90; ++i) {
            const float spool = std::max(0.2f, 1.0f - float(i) * 0.04f);
            const auto o = f.step({0.0f, spool, true, 400.0f}, kDt);
            if (!o.active) break;
            CHECK(o.level_mul >= 0.2f && o.level_mul <= 1.0f);
            levels.push_back(o.level_mul);
        }
        const float active_seconds = float(levels.size()) * kDt;
        CHECK(active_seconds >= 0.3f && active_seconds <= 1.0f);
        const float min_level = *std::min_element(levels.begin(), levels.end());
        CHECK(min_level < 0.7f);

        auto count_dips = [](const float* data, size_t n) {
            int dips = 0;
            for (size_t i = 1; i + 1 < n; ++i)
                if (data[i] < data[i - 1] && data[i] <= data[i + 1]) ++dips;
            return dips;
        };
        const size_t half = levels.size() / 2;
        CHECK(count_dips(levels.data(), half) >= count_dips(levels.data() + half, levels.size() - half));
    }

    // Lower spool (0.6) and power (150 PS) stays active for a shorter time.
    const auto active_steps = [&](float spool, float ps, bool turbo) {
        race::TurboFlutter f;
        for (int i = 0; i < 60; ++i) f.step({1.0f, spool, turbo, ps}, kDt);
        int n = 0;
        for (int i = 0; i < 90; ++i) {
            const float s = std::max(0.1f, spool - float(i) * 0.04f);
            if (!f.step({0.0f, s, turbo, ps}, kDt).active) break;
            ++n;
        }
        return n;
    };
    const int full_steps = active_steps(1.0f, 400.0f, true);
    const int mild_steps = active_steps(0.6f, 150.0f, true);
    CHECK(mild_steps > 0 && mild_steps < full_steps);

    // Inactive for NA, low spool (0.3), small car (60 PS), and slow lift (2 s).
    CHECK(active_steps(1.0f, 400.0f, false) == 0);
    CHECK(active_steps(0.3f, 400.0f, true) == 0);
    CHECK(active_steps(1.0f, 60.0f, true) == 0);
    {
        race::TurboFlutter f;
        for (int i = 0; i < 60; ++i) f.step({1.0f, 1.0f, true, 400.0f}, kDt);
        int n = 0;
        for (int i = 1; i <= 120; ++i) {
            if (f.step({1.0f - float(i) / 120.0f, 1.0f, true, 400.0f}, kDt).active) ++n;
        }
        CHECK(n == 0);
    }

    // Re-applying throttle (0.8) ends flutter immediately with default output.
    {
        race::TurboFlutter f;
        for (int i = 0; i < 60; ++i) f.step({1.0f, 1.0f, true, 400.0f}, kDt);
        CHECK(f.step({0.0f, 1.0f, true, 400.0f}, kDt).active);
        const auto o = f.step({0.8f, 0.5f, true, 400.0f}, kDt);
        CHECK(!o.active && o.spool_hold == 0.0f && o.level_mul == 1.0f && o.pitch_mul == 1.0f);
    }

    // Constant half throttle (0.5) never activates flutter.
    {
        race::TurboFlutter f;
        for (int i = 0; i < 180; ++i) CHECK(!f.step({0.5f, 1.0f, true, 400.0f}, kDt).active);
    }
}

namespace {

Disc* gt4_disc() {
    for (Disc* d : test::reference_discs())
        if (d->info().game == Game::GT4 && d->volume().find("race/after_fire.mdl")) return d;
    return nullptr;
}

} // namespace

// The model set: model 0 the flame (a cone along +z, 1 m long) and model 1 the glow (a quad on y = 0), each with six
// frames chosen by the callback's id 0 and two key shapes blended by the morph weight; a car's two exhaust ends at its
// back pointing back.
TEST(exhaust_flames_disc) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("needs a Gran Turismo 4 disc (GT4R_DISC)");
    const Bytes set = disc->volume().read(*disc->volume().find("race/after_fire.mdl"));
    CHECK(mdls::is_mdls(set));
    const mdls::Header h = mdls::read_header(set);
    CHECK(h.models == 2 && h.shapes == 12);
    float longest = 0;
    for (int model = 0; model < 2; ++model) {
        for (int k = 0; k < 6; ++k) {
            float zmin[2] = {1e9f, 1e9f}, zmax[2] = {-1e9f, -1e9f}, ymax[2] = {-1e9f, -1e9f};
            size_t tris = 0;
            for (int w = 0; w < 2; ++w) {
                mdls::Options o;
                o.model = model;
                o.scene.resolve_callbacks = true;
                o.scene.callback_values[0] = k;
                o.scene.morph_weight = float(w);
                const gt3r::scene::Model m = mdls::build_model(set, o, "after_fire");
                for (const gt3r::scene::Mesh& mesh : m.meshes) {
                    if (w == 0) tris += mesh.indices.size() / 3;
                    for (const gt3r::scene::Vertex& v : mesh.vertices)
                        zmin[w] = std::min(zmin[w], v.pos[2]), zmax[w] = std::max(zmax[w], v.pos[2]), ymax[w] = std::max(ymax[w], std::fabs(v.pos[1]));
                }
            }
            CHECK(tris > 0);
            if (model == 0) CHECK(zmin[0] > -0.05f && zmax[1] < 1.05f && zmax[1] > zmin[1]);
            else CHECK(ymax[0] < 1e-3f && ymax[1] < 1e-3f && zmin[0] > -0.25f && zmax[0] < 1.0f);
            longest = std::max(longest, model == 0 ? zmax[1] : 0.0f);
            std::printf("  model %d frame %d: z %.3f .. %.3f, its second key %.3f .. %.3f, |y| %.3f\n", model, k, double(zmin[0]), double(zmax[0]),
                        double(zmin[1]), double(zmax[1]), double(ymax[0]));
        }
    }
    CHECK(longest > 0.9f); // the flame at its longest: a metre
    // The Nismo 400R: two ends, side by side at the back, pointing straight back.
    if (const gt3r::Volume::Entry* e = disc->volume().find("car/lod/nism0001")) {
        const std::vector<race::ExhaustEnd> ends = race::read_exhaust_ends(disc->volume().read(*e));
        CHECK(ends.size() == 2);
        for (const race::ExhaustEnd& x : ends) CHECK(x.pos.z > 1.5f && std::fabs(x.pos.x) > 0.2f && x.dir.z > 0.99f);
    }
}
