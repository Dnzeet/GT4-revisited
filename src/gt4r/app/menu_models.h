#pragma once

// The model faces of the running menus (MModelFace): each one's model set drawn with its camera
// and lights where its rectangle is, turned as the runtime steps it (menu/faces_model.h). docs/formats/menu.md, "Models".

#include "gt4r/menu/faces_model.h"
#include "gt4r/menu/project.h"
#include "render/gpu_model.h"
#include "render/view3d.h"

#include <SDL3/SDL_render.h>

#include <map>
#include <memory>
#include <string>

namespace gt4r {

class App;

class MenuModels {
public:
    explicit MenuModels(App& app);
    ~MenuModels();

    void begin_frame();
    void end_frame();
    void draw(const menu::LiveWidget& face, menu::Project* project, const std::string& page, const menu::Rect& at, const SDL_FRect& dst, float opacity);
    size_t shown() const { return faces_.size(); }

private:
    struct Face {
        std::weak_ptr<script::Heap> widget;
        bool seen = false;
        u64 drawn = 0; // the shown picture (shown_) it was last drawn in
    };
    const gt3r::render::GpuModel* model(menu::Project* project, const std::string& page, const menu::ModelFaceSettings& s);
    SDL_GPUTexture* env_texture(menu::Project* project, const std::string& page, const std::string& path);

    App& app_;
    std::unique_ptr<gt3r::render::View3D> view_;
    // A view of its own for each face: the 2D renderer reads a view's picture when the frame is
    // submitted, so two faces drawn through one view in a frame both showed the last one's
    // (Japan's showroom with Korea's flag); kept while the face is shown.
    std::map<const menu::LiveWidget*, std::unique_ptr<gt3r::render::View3D>> views_;
    std::map<std::string, std::unique_ptr<gt3r::render::GpuModel>> models_; // by page and path (null: did not load)
    std::map<const menu::LiveWidget*, Face> faces_;
    std::map<u64, SDL_GPUTexture*> env_; // by image_key
    std::vector<gt3r::render::DrawItem> items_;
    u64 shown_ = 0; // the pictures shown (begin_frame calls)
};

} // namespace gt4r
