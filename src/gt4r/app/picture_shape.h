#pragma once

// Pictures' shapes under Stretch images to 16:9 (game_area::MenuStretch, RaceDisplayStretch). A mod drawn for a TV that stretches
// the console's picture to 16:9 has some pictures squeezed across by 3/4 (its picture 4/3 wider in shape than the disc's) and
// others at their own shape (fonts, most of the race display's). Stretched with the page, the squeezed ones come out right. Text,
// and the race display's other pictures, are drawn back at their shape, narrowed about their middle (a text line about its
// anchor: the left, middle or right its alignment gives); pictures a third of the page wide or more stretch with it. The menus'
// pages draw only their text through here: their buttons and frames are pieces side by side.

#include "formats/tex1.h"

#include <SDL3/SDL_render.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace gt4r::shape {

// 4/3 when `img` (a mod's picture) is 4/3 wider in shape than the disc's it stands for (its layout size), else 1.
inline float squeeze_of(const gt3r::Tex1::Image& img) {
    const double lw = img.layout_width(), lh = img.layout_height();
    if (!img.width || !img.height || lw <= 0 || lh <= 0) return 1.0f;
    const double r = (double(img.width) / lw) / (double(img.height) / lh);
    return r > 1.2 && r < 1.45 ? 4.0f / 3.0f : 1.0f;
}

inline constexpr const char* kSqueezeProperty = "gt4r.squeeze";
inline void mark(SDL_Texture* t, float squeeze) {
    if (t) SDL_SetFloatProperty(SDL_GetTextureProperties(t), kSqueezeProperty, squeeze);
}
inline void mark(SDL_Texture* t, const gt3r::Tex1::Image& img) { mark(t, squeeze_of(img)); }
inline float squeeze(SDL_Texture* t) { return t ? SDL_GetFloatProperty(SDL_GetTextureProperties(t), kSqueezeProperty, 1.0f) : 1.0f; }

// The stretch being drawn under and its page's width (render units, before the stretch); set by the stretch scopes.
inline float g_stretch = 1.0f, g_page_width = 0.0f;
inline float g_anchor = std::numeric_limits<float>::quiet_NaN(); // a text line's anchor (render units), while one is drawn

class Stretched {
public:
    Stretched(float k, float page_width) : k_(g_stretch), w_(g_page_width) { g_stretch = k, g_page_width = page_width; }
    ~Stretched() { g_stretch = k_, g_page_width = w_; }
    Stretched(const Stretched&) = delete;
    Stretched& operator=(const Stretched&) = delete;

private:
    float k_, w_;
};

// While it lives, pictures are narrowed about `x` (render units) instead of their own middle: a text line's glyphs keep their
// places to each other.
class Anchor {
public:
    explicit Anchor(float x) : was_(g_anchor) { g_anchor = x; }
    ~Anchor() { g_anchor = was_; }
    Anchor(const Anchor&) = delete;
    Anchor& operator=(const Anchor&) = delete;

private:
    float was_;
};

// What a picture of texture `t`, `width` render units wide, is scaled across by: its squeeze over the stretch, or 1.
inline float factor(SDL_Texture* t, float width) {
    if (g_stretch == 1.0f) return 1.0f;
    const float s = squeeze(t);
    if (s == 1.0f && std::isnan(g_anchor) && g_page_width > 0 && std::fabs(width) * 3 >= g_page_width) return 1.0f;
    return s / g_stretch;
}
inline float about(float middle) { return std::isnan(g_anchor) ? middle : g_anchor; }

inline void fix(SDL_Texture* t, SDL_FRect& r) {
    const float f = factor(t, r.w);
    if (f == 1.0f) return;
    const float c = about(r.x + r.w * 0.5f);
    r.x = c + (r.x - c) * f, r.w *= f;
}
inline void fix(SDL_Texture* t, SDL_Vertex* v, int n) {
    if (g_stretch == 1.0f || n <= 0) return;
    float x0 = v[0].position.x, x1 = x0;
    for (int i = 1; i < n; ++i) x0 = std::min(x0, v[i].position.x), x1 = std::max(x1, v[i].position.x);
    const float f = factor(t, x1 - x0);
    if (f == 1.0f) return;
    const float c = about((x0 + x1) * 0.5f);
    for (int i = 0; i < n; ++i) v[i].position.x = c + (v[i].position.x - c) * f;
}

// SDL_RenderTexture and SDL_RenderGeometry with the picture at its shape.
inline bool render_texture(SDL_Renderer* r, SDL_Texture* t, const SDL_FRect* src, const SDL_FRect* dst) {
    if (!dst || g_stretch == 1.0f) return SDL_RenderTexture(r, t, src, dst);
    SDL_FRect d = *dst;
    fix(t, d);
    return SDL_RenderTexture(r, t, src, &d);
}
inline bool render_geometry(SDL_Renderer* r, SDL_Texture* t, const SDL_Vertex* v, int n, const int* index, int count) {
    if (!t || g_stretch == 1.0f || n > 64) return SDL_RenderGeometry(r, t, v, n, index, count);
    SDL_Vertex w[64];
    std::copy(v, v + n, w);
    fix(t, w, n);
    return SDL_RenderGeometry(r, t, w, n, index, count);
}

} // namespace gt4r::shape
