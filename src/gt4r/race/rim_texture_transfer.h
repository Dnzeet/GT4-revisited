#pragma once
// The showroom wheel in a race with the race wheel's colors (an experiment): every texel the showroom rim's lit triangles draw
// takes the color the race wheel's own picture has at the same point of the rim, its alpha kept (the showroom rim's cut-outs).
//
// Both wheels are built in the same space, units of the rim's radius with the outer face at x = 0 and the axle along x. A
// texel's point on the showroom rim comes from the triangle that draws it (its place inside the triangle's texture coordinates
// carried to the triangle's corners); the race wheel's triangle under that point across the axle (y, z), the one nearest it
// along the axle, gives the texture coordinates the race picture is read at (bilinear). Texels no showroom triangle draws, or
// with no race triangle under them, take the color of the nearest texel that took one, so no showroom color is left in the
// pictures (only their alpha). Reflection passes (environment-mapped) are left as they are.

#include "gt4r/base/types.h"
#include "scene/model.h"

namespace gt4r::race {

namespace scene = gt3r::scene;

struct RimTransfer {
    size_t texels = 0; // the texels that took the race picture's color at their point
    size_t filled = 0; // the rest of the showroom rim's pictures, given the nearest of those
    size_t kept = 0;   // texels only triangles facing past `max_angle` draw: the showroom rim's own colors
};

// `max_angle` (degrees): only the showroom triangles facing within it of the axle, either way, take race colors; the texels only
// the others draw (spoke sides, the barrel) keep the showroom rim's own colors and are not filled. 90 or more: every triangle.
RimTransfer take_race_rim_colors(scene::Model& showroom_wheel, const scene::Model& race_wheel, float max_angle = 180);


} // namespace gt4r::race
