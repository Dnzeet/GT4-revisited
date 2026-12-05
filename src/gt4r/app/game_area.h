#pragma once

// The game's picture of the frame being drawn (App sets it; race/game_area.h says what the numbers are).

#include "gt4r/race/game_area.h"
#include "gt4r/race/race_display.h"

#include <SDL3/SDL_render.h>

#include <algorithm>

namespace gt4r::game_area {

inline float g_width = 640.0f;
inline bool g_stretch = false; // [video] stretch_menus
inline void set_width(float units, bool stretch_menus = false) {
    g_width = units, g_stretch = stretch_menus;
    race::set_wide_push(race::anchor_push(race::canvas_side(units)));
}
inline float width() { return g_width; }                   // UI units, 360 tall
inline float side() { return race::canvas_side(g_width); }  // canvas units (640 x 480) beside the page
inline float top() { return race::canvas_top(g_width); }    // canvas units above and below it (a picture narrower than 4:3)
inline float scale() { return race::canvas_scale(g_width); } // UI units a canvas unit
// Where the 640-wide page begins on the screen (UI units).
inline float page_left() { return (g_width - 480.0f) * 0.5f; }
// How much wider than 4:3 the game's pages are drawn: with stretch_menus 16:9's 4/3, or the picture's width when narrower; else 1.
inline float menu_stretch() { return g_stretch ? std::clamp(g_width, 480.0f, 640.0f) / 480.0f : 1.0f; }

// While it lives, what is drawn on `r` is stretched across by menu_stretch() about the left edge: the game's 4:3 page then goes
// at page_x() (UI units / the stretch), `scale` UI units a page unit as before. A target set meanwhile keeps its own scale.
class MenuStretch {
public:
    explicit MenuStretch(SDL_Renderer* r) : r_(r), k_(menu_stretch()) {
        if (k_ == 1.0f || !r_) return;
        SDL_GetRenderScale(r_, &sx_, &sy_);
        SDL_SetRenderScale(r_, sx_ * k_, sy_);
    }
    ~MenuStretch() {
        if (k_ != 1.0f && r_) SDL_SetRenderScale(r_, sx_, sy_);
    }
    MenuStretch(const MenuStretch&) = delete;
    MenuStretch& operator=(const MenuStretch&) = delete;
    float k() const { return k_; }
    // The left of a 480-unit-wide page in the middle of a picture `ui_width` wide, in the stretched units.
    float page_x(float ui_width) const { return (ui_width - 480.0f * k_) * 0.5f / k_; }

private:
    SDL_Renderer* r_;
    float k_, sx_ = 1, sy_ = 1;
};

} // namespace gt4r::game_area
