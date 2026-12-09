#include "game/room_props.h"

#include "hg/hg_loader.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace osaka::game {

namespace {

// Permanent furniture vs handheld/active-only props matching Osaka Simulator room layout.
bool is_permanent_furniture(std::string_view item_id) {
    return item_id == "chair" || item_id == "kotatsu" || item_id == "tv" ||
           item_id == "reizouko" || item_id == "senpuki" || item_id == "segway" ||
           item_id == "door" || item_id == "furin" || item_id == "papaMakura" ||
           item_id == "punchingBag" || item_id == "bodyVibrator" || item_id == "conga" ||
           item_id == "teleporter";
}

constexpr const char* kOutfitModelKeys[] = {
    "CHUCHU",
    "CLOTH",
    "DYNAMICSCLOTHBLUE",
    "DYNAMICSCLOTHPINK",
    "ETONADRESS",
    "KATAHIMO",
    "MINISKIRT",
    "NAGASODE",
    "OSAKANAGASODE",
    "TIGHTSKIRT",
};

void compute_scene_bounds(const osaka::render::HgSceneState& scene,
                          osaka::render::Vec3& out_center,
                          float& out_radius) {
    float min_x = std::numeric_limits<float>::max();
    float min_y = std::numeric_limits<float>::max();
    float min_z = std::numeric_limits<float>::max();
    float max_x = std::numeric_limits<float>::lowest();
    float max_y = std::numeric_limits<float>::lowest();
    float max_z = std::numeric_limits<float>::lowest();
    bool any = false;

    for (const auto& g : scene.file().geometries) {
        for (const auto& v : g.vertices) {
            min_x = std::min(min_x, v.pos[0]);
            min_y = std::min(min_y, v.pos[1]);
            min_z = std::min(min_z, v.pos[2]);
            max_x = std::max(max_x, v.pos[0]);
            max_y = std::max(max_y, v.pos[1]);
            max_z = std::max(max_z, v.pos[2]);
            any = true;
        }
    }
    if (!any) {
        out_center = {0.0f, 0.0f, 0.0f};
        out_radius = 50.0f;
        return;
    }
    out_center = {(min_x + max_x) * 0.5f, (min_y + max_y) * 0.5f, (min_z + max_z) * 0.5f};
    const float dx = max_x - min_x;
    const float dy = max_y - min_y;
    const float dz = max_z - min_z;
    out_radius = std::max(10.0f, 0.5f * std::sqrt(dx * dx + dy * dy + dz * dz));
}

} // namespace

bool RoomPropsManager::init(const osaka::assets::BinArchive& model00,
                            const osaka::assets::BinArchive& model04,
                            std::string* error_out) {
    props_.clear();
    prop_by_item_.clear();
    outfits_.clear();
    outfit_by_key_.clear();

    // 1. Load all cataloged RoomItem models from model00.bin.
    for (const auto& def : item_catalog()) {
        if (def.category != ItemCategory::RoomItem || def.room_model == nullptr) {
            continue;
        }
        const auto bytes = model00.find(def.room_model);
        if (bytes.empty()) {
            if (error_out) {
                *error_out = std::string("Missing room prop model: ") + def.room_model;
            }
            return false;
        }
        osaka::hg::HgFile hg_file;
        if (!osaka::hg::parse_hg_stream(bytes, hg_file, 0xFFFFFFFFu, error_out)) {
            return false;
        }

        auto asset = std::make_unique<PropAsset>();
        asset->item_id = def.id;
        asset->model_key = def.room_model;
        asset->permanent_in_room = is_permanent_furniture(def.id);
        asset->scene.init_from_file(std::move(hg_file));

        // Hide broken TV debris by default (shown only during OSAKATVBROKEN00).
        if (asset->model_key == "TV") {
            asset->scene.set_node_visible_override("TVbroken", false);
        }
        asset->scene.update_world_matrices();
        compute_scene_bounds(asset->scene, asset->bound_center, asset->bound_radius);

        PropAsset* raw = asset.get();
        props_.push_back(std::move(asset));
        prop_by_item_.emplace(raw->item_id, raw);
    }

    // 2. Load all 10 skinned outfit meshes from model04.bin.
    for (const char* key : kOutfitModelKeys) {
        const auto bytes = model04.find(key);
        if (bytes.empty()) {
            if (error_out) {
                *error_out = std::string("Missing outfit mesh in model04.bin: ") + key;
            }
            return false;
        }
        osaka::hg::HgFile hg_file;
        if (!osaka::hg::parse_hg_stream(bytes, hg_file, 0xFFFFFFFFu, error_out)) {
            return false;
        }

        auto outfit = std::make_unique<OutfitMeshAsset>();
        outfit->model_key = key;
        outfit->scene.init_from_file(std::move(hg_file));
        outfit->scene.update_world_matrices();

        OutfitMeshAsset* raw = outfit.get();
        outfits_.push_back(std::move(outfit));
        outfit_by_key_.emplace(raw->model_key, raw);
    }

    return true;
}

void RoomPropsManager::upload_gpu(const osaka::gl::Functions& gl) {
    for (auto& p : props_) {
        p->gpu.reset_gpu_handles();
        p->gpu.upload(gl, p->scene);
    }
    for (auto& o : outfits_) {
        o->gpu.reset_gpu_handles();
        o->gpu.upload(gl, o->scene);
    }
}

void RoomPropsManager::reset_gpu_handles() {
    for (auto& p : props_) {
        p->gpu.reset_gpu_handles();
    }
    for (auto& o : outfits_) {
        o->gpu.reset_gpu_handles();
    }
}

void RoomPropsManager::destroy_gpu(const osaka::gl::Functions& gl) {
    for (auto& p : props_) {
        p->gpu.destroy(gl);
    }
    for (auto& o : outfits_) {
        o->gpu.destroy(gl);
    }
}

void RoomPropsManager::update(const InventoryState& inventory, const OsakaController& osaka) {
    const RoutineDef* routine = osaka.current_routine();
    const std::string_view active_item =
        (routine != nullptr && routine->required_item != nullptr) ? routine->required_item : "";
    const osaka::hg::HgFile* anim = osaka.current_anim();
    const float anim_frame = osaka.current_anim_frame();

    for (auto& p : props_) {
        const bool owned = inventory.is_owned(p->item_id);
        const bool is_active = (!active_item.empty() && active_item == p->item_id);
        p->visible_now = (p->permanent_in_room && owned) || is_active;
        if (!p->visible_now) {
            continue;
        }

        p->scene.reset_to_rest_pose();
        if (anim != nullptr) {
            // Applies matching prop curves (e.g. chairHandling, segwayHandling, reizouko_doorVC)
            // directly from Osaka's active animation00.bin clip.
            p->scene.apply_animation(*anim, anim_frame, false);
        }
        p->scene.update_world_matrices();
    }
}

void RoomPropsManager::draw_room_props(const osaka::gl::Functions& gl,
                                       osaka::render::HgRenderer& renderer,
                                       const osaka::render::Mat4& view_proj,
                                       const osaka::render::LightParams& light) const {
    for (const auto& p : props_) {
        if (!p->visible_now) {
            continue;
        }
        renderer.draw_scene(gl, p->scene, p->gpu, view_proj, light, false);
    }
}

void RoomPropsManager::draw_osaka_outfit(const osaka::gl::Functions& gl,
                                         osaka::render::HgRenderer& renderer,
                                         const InventoryState& inventory,
                                         const osaka::render::HgSceneState& osaka_scene,
                                         const osaka::render::Mat4& view_proj,
                                         const osaka::render::LightParams& light) {
    const ItemDef* outfit = inventory.equipped_outfit();
    if (outfit == nullptr || outfit->outfit_model == nullptr) {
        return;
    }

    auto it = outfit_by_key_.find(outfit->outfit_model);
    if (it == outfit_by_key_.end()) {
        return;
    }

    OutfitMeshAsset& mesh = *it->second;
    mesh.gpu.clear_texture_overrides();
    if (outfit->outfit_tex != nullptr) {
        for (const auto& tex : mesh.scene.file().textures) {
            mesh.gpu.set_texture_override(tex.name, outfit->outfit_tex);
        }
        for (const auto& mat : mesh.scene.file().materials) {
            if (!mat.texture_name.empty() && mat.texture_name != "__NOTEX__") {
                mesh.gpu.set_material_texture_override(mat.name, outfit->outfit_tex);
            }
        }
    }

    // Skin directly against OSAKA.hgm's animated bone palette (osakaRoot scaled 16.66x).
    renderer.draw_scene(gl, mesh.scene, mesh.gpu, view_proj, light, false, &osaka_scene, true);
}

const PropAsset* RoomPropsManager::find_prop(std::string_view item_id) const {
    const auto it = prop_by_item_.find(std::string(item_id));
    return (it == prop_by_item_.end()) ? nullptr : it->second;
}

PropAsset* RoomPropsManager::find_prop(std::string_view item_id) {
    const auto it = prop_by_item_.find(std::string(item_id));
    return (it == prop_by_item_.end()) ? nullptr : it->second;
}

const OutfitMeshAsset* RoomPropsManager::find_outfit_mesh(std::string_view model_key) const {
    const auto it = outfit_by_key_.find(std::string(model_key));
    return (it == outfit_by_key_.end()) ? nullptr : it->second;
}

size_t RoomPropsManager::visible_prop_count() const {
    size_t count = 0;
    for (const auto& p : props_) {
        if (p->visible_now) {
            ++count;
        }
    }
    return count;
}

} // namespace osaka::game
