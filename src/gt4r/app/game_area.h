#pragma once

// The game's picture of the frame being drawn (App sets it; race/game_area.h says what the numbers are).

#include "gt4r/race/game_area.h"
#include "gt4r/app/picture_shape.h"
#include "gt4r/race/race_display.h"

#include <SDL3/SDL_render.h>

#include <algorithm>
#include <optional>

namespace gt4r::game_area {

inline float g_width = 640.0f;
inline bool g_stretch = false; // [video] stretch_images_to_16_9
inline void set_width(float units, bool stretch = false) {
    g_width = units, g_stretch = stretch;
    race::set_wide_push(race::anchor_push(race::canvas_side(units)));
}
inline float width() { return g_width; }                   // UI units, 360 tall
inline float side() { return race::canvas_side(g_width); }  // canvas units (640 x 480) beside the page
inline float top() { return race::canvas_top(g_width); }    // canvas units above and below it (a picture narrower than 4:3)
inline float scale() { return race::canvas_scale(g_width); } // UI units a canvas unit
// Where the 640-wide page begins on the screen (UI units).
inline float page_left() { return (g_width - 480.0f) * 0.5f; }
// How much wider than 4:3 the game's pages and the race display are drawn: with stretch_images_to_16_9 16:9's 4/3, or the picture's
// width when narrower; else 1.
inline float stretch() { return g_stretch ? std::clamp(g_width, 480.0f, 640.0f) / 480.0f : 1.0f; }

// While it lives, what is drawn on `r` is stretched across by stretch() about the left edge: the game's 4:3 page then goes
// at page_x() (UI units / the stretch), `scale` UI units a page unit as before. A target set meanwhile keeps its own scale.
// Pictures drawn through picture_shape.h keep their shape.
class MenuStretch {
public:
    explicit MenuStretch(SDL_Renderer* r) : r_(r), k_(stretch()) {
        if (k_ == 1.0f || !r_) return;
        SDL_GetRenderScale(r_, &sx_, &sy_);
        SDL_SetRenderScale(r_, sx_ * k_, sy_);
        shape_.emplace(k_, 480.0f); // (the page: 640 page units at 360 / 480 UI units each)
    }
    ~MenuStretch() {
        if (k_ != 1.0f && r_) SDL_SetRenderScale(r_, sx_, sy_);
    }
    MenuStretch(const MenuStretch&) = delete;
    MenuStretch& operator=(const MenuStretch&) = delete;
    float k() const { return k_; }
    // The left of a 480-unit-wide page in the middle of the picture, in the stretched units.
    float page_x() const { return (g_width - 480.0f * k_) * 0.5f / k_; }

private:
    SDL_Renderer* r_;
    float k_, sx_ = 1, sy_ = 1;
    std::optional<shape::Stretched> shape_;
};

// While it lives, the race display is laid out on a picture stretch() narrower (side(), top(), scale() and the
// 16:9 push as there) and what is drawn on `r` stretched across by it about the left edge, filling the picture again: a
// 640-unit picture shows the 4:3 display 4/3 wider. With no renderer only the layout changes (screen units: x times k()).
class RaceDisplayStretch {
public:
    explicit RaceDisplayStretch(SDL_Renderer* r) : r_(r), k_(stretch()), width_(g_width) {
        if (k_ == 1.0f) return;
        set_width(width_ / k_, g_stretch);
        if (r_) SDL_GetRenderScale(r_, &sx_, &sy_), SDL_SetRenderScale(r_, sx_ * k_, sy_), shape_.emplace(k_, 640.0f * scale());
    }
    ~RaceDisplayStretch() {
        if (k_ == 1.0f) return;
        set_width(width_, g_stretch);
        if (r_) SDL_SetRenderScale(r_, sx_, sy_);
    }
    RaceDisplayStretch(const RaceDisplayStretch&) = delete;
    RaceDisplayStretch& operator=(const RaceDisplayStretch&) = delete;
    float k() const { return k_; }

private:
    SDL_Renderer* r_;
    float k_, width_, sx_ = 1, sy_ = 1;
    std::optional<shape::Stretched> shape_; // (pictures drawn through picture_shape.h keep their shape)
};

} // namespace gt4r::game_area
