#include "game/osaka_fsm.h"

#include "hg/hg_loader.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace osaka::game {

namespace {

// All animation keys verified verbatim against animation00.bin TOC.
constexpr RoutineDef kOsakaRoutines[] = {
    {"chair",      "chair",      "OSAKACHAIRDOWN00",       "OSAKACHAIR00",       "OSAKACHAIRUP00",       "chair0",       1, 2},
    {"chairRide",  "chair",      "OSAKACHAIRRIDEON00",     "OSAKACHAIRRIDE00",   "OSAKACHAIRRIDEOFF00",  "chair1",       1, 1},
    {"kotatsu",    "kotatsu",    "OSAKAKOTATSUIN00",       "OSAKAKOTATSU00",     "OSAKAKOTATSUOUT00",    nullptr,        1, 2},
    {"watchTV",    "tv",         "OSAKATVDOWN00",          "OSAKATVNEW00",       "OSAKATVUP00",          "chime",        1, 2},
    {"sleep",      nullptr,      "OSAKASLEEPIN00",         "OSAKASLEEP00",       "OSAKASLEEPOUT00",      nullptr,        1, 2},
    {"iceCream",   "iceCream",   "OSAKAEATDOWN00",         "OSAKAICECREAM00",    "OSAKAEATUP00",         nullptr,        1, 2},
    {"milk",       "milk",       "OSAKAEATDOWN00",         "OSAKAMILK00",        "OSAKAEATUP01",         nullptr,        1, 2},
    {"conga",      "conga",      "OSAKACONGAON00",         "OSAKACONGA00",       "OSAKACONGAOFF00",      "conga0",       1, 2},
    {"segway",     "segway",     "OSAKASEGWAYON00",        "OSAKASEGWAY04",      "OSAKASEGWAYOFF02",     nullptr,        1, 1},
    {"senpuki",    "senpuki",    "OSAKASENPUKION00",       "OSAKASENPUKI00",     "OSAKASENPUKIOFF00",    nullptr,        1, 2},
    {"reizouko",   "reizouko",   nullptr,                  "OSAKAREIZOUKOON00",  "OSAKAREIZOUKOON01",    nullptr,        1, 1},
    {"lightSaber", "lightSaber", nullptr,                  "OSAKALIGHTSABER00",  nullptr,                "lightSaber",   1, 2},
    {"teleporter", "teleporter", nullptr,                  "OSAKATELEPORTER00",  nullptr,                "teleporterIn", 1, 1},
    {"door",       "door",       "OSAKADOOROUT00",         "OSAKADOORIN00",      nullptr,                "doorOut",      1, 1},
    {"roll",       nullptr,      nullptr,                  "OSAKAROLL00",        nullptr,                nullptr,        1, 1},
    {"walk",       nullptr,      nullptr,                  "OSAKAWALK02",        nullptr,                nullptr,        1, 2},
    {"stand",      nullptr,      nullptr,                  "OSAKASTAND01",       nullptr,                nullptr,        1, 2},
};

} // namespace

std::span<const RoutineDef> osaka_routines() {
    return std::span<const RoutineDef>(kOsakaRoutines);
}

bool OsakaController::init(const osaka::assets::BinArchive& model04,
                           const osaka::assets::BinArchive& anim00,
                           std::string* error_out) {
    anim00_ = &anim00;
    anim_cache_.clear();

    const auto osaka_bytes = model04.find("OSAKA");
    if (osaka_bytes.empty()) {
        if (error_out) {
            *error_out = "OSAKA.hgm not found in model04.bin";
        }
        return false;
    }

    osaka::hg::HgFile osaka_file;
    if (!osaka::hg::parse_hg_stream(osaka_bytes, osaka_file, 0xFFFFFFFFu, error_out)) {
        return false;
    }

    scene_.init_from_file(std::move(osaka_file));
    // Matches Osaka_Init (VA 0x0042E5B7): osakaRoot uniform scale 16.66f.
    scene_.set_node_rest_scale("osakaRoot", 16.66f, 16.66f, 16.66f);
    scene_.set_node_visible_override("headAcce", false);
    scene_.update_world_matrices();

    face_index_ = 1;
    completed_routines_ = 0;
    return start_routine("chair", nullptr);
}

bool OsakaController::load_phase_anim(const char* anim_key) {
    if (anim_key == nullptr || anim00_ == nullptr) {
        return false;
    }
    const std::string key(anim_key);
    auto it = anim_cache_.find(key);
    if (it == anim_cache_.end()) {
        const auto bytes = anim00_->find(key);
        if (bytes.empty()) {
            return false;
        }
        osaka::hg::HgFile parsed;
        if (!osaka::hg::parse_hg_stream(bytes, parsed, 0xFFFFFFFFu, nullptr)) {
            return false;
        }
        it = anim_cache_.emplace(key, std::move(parsed)).first;
    }

    current_anim_key_ = key;
    current_anim_ = &it->second;
    anim_frame_ = 0.0f;
    current_anim_dur_ = 0.0f;
    for (const auto& c : current_anim_->anim_curves) {
        current_anim_dur_ = std::max(current_anim_dur_, c.total_duration());
    }
    if (current_anim_dur_ <= 0.0f) {
        current_anim_dur_ = 30.0f;
    }
    return true;
}

bool OsakaController::start_routine(std::string_view routine_id, osaka::audio::SoundManager* audio) {
    const RoutineDef* found = nullptr;
    for (const auto& r : kOsakaRoutines) {
        if (r.id == routine_id) {
            found = &r;
            break;
        }
    }
    if (found == nullptr) {
        return false;
    }

    current_routine_ = found;
    remaining_loops_ = std::max(1, found->min_loops);

    if (found->enter_anim != nullptr && load_phase_anim(found->enter_anim)) {
        phase_ = RoutinePhase::Enter;
    } else if (load_phase_anim(found->loop_anim)) {
        phase_ = RoutinePhase::Loop;
        if (audio != nullptr && found->sfx_on_loop != nullptr) {
            audio->play(found->sfx_on_loop);
        }
    } else {
        return false;
    }

    // Apply frame 0 immediately so world positions (koshi, maruKage) are valid on start.
    scene_.reset_to_rest_pose();
    scene_.apply_animation(*current_anim_, 0.0f, false);
    scene_.update_world_matrices();
    const auto koshi = scene_.node_world_position("koshi");
    scene_.set_node_current_translation("maruKage", koshi.x, 1.0f, koshi.z);
    scene_.update_world_matrices();
    return true;
}

const RoutineDef* OsakaController::choose_next_routine(const InventoryState& inventory,
                                                       std::mt19937& rng) const {
    std::vector<const RoutineDef*> candidates;
    candidates.reserve(std::size(kOsakaRoutines));
    for (const auto& r : kOsakaRoutines) {
        if (r.required_item == nullptr || inventory.is_owned(r.required_item)) {
            if (current_routine_ != nullptr && &r == current_routine_ && candidates.size() > 1u) {
                continue;
            }
            candidates.push_back(&r);
        }
    }
    if (candidates.empty()) {
        return &kOsakaRoutines[0];
    }
    std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1u);
    return candidates[dist(rng)];
}

void OsakaController::advance_phase(const InventoryState& inventory,
                                    std::mt19937& rng,
                                    osaka::audio::SoundManager* audio) {
    if (current_routine_ == nullptr) {
        start_routine("chair", audio);
        return;
    }

    if (phase_ == RoutinePhase::Enter) {
        phase_ = RoutinePhase::Loop;
        load_phase_anim(current_routine_->loop_anim);
        if (audio != nullptr && current_routine_->sfx_on_loop != nullptr) {
            audio->play(current_routine_->sfx_on_loop);
        }
        return;
    }

    if (phase_ == RoutinePhase::Loop) {
        --remaining_loops_;
        if (remaining_loops_ > 0) {
            anim_frame_ = 0.0f;
            return;
        }
        if (current_routine_->exit_anim != nullptr && load_phase_anim(current_routine_->exit_anim)) {
            phase_ = RoutinePhase::Exit;
            return;
        }
    }

    // Routine finished -> pick next unlocked autonomous routine.
    ++completed_routines_;
    const RoutineDef* next = choose_next_routine(inventory, rng);
    start_routine(next->id, audio);
    if (next->max_loops > next->min_loops) {
        std::uniform_int_distribution<int> ldist(next->min_loops, next->max_loops);
        remaining_loops_ = ldist(rng);
    }
}

void OsakaController::update(float dt_seconds,
                             const InventoryState& inventory,
                             std::mt19937& rng,
                             osaka::audio::SoundManager* audio) {
    if (current_anim_ == nullptr) {
        return;
    }

    const float dt = std::clamp(dt_seconds, 0.0f, 0.1f);
    anim_frame_ += dt * 30.0f;

    if (anim_frame_ >= current_anim_dur_) {
        advance_phase(inventory, rng, audio);
    }

    if (current_anim_ != nullptr) {
        scene_.reset_to_rest_pose();
        scene_.apply_animation(*current_anim_, anim_frame_, false);
        scene_.update_world_matrices();

        // Track koshi pelvis for maruKage shadow disc at y=1.0f (Osaka_Update VA 0x00445749).
        const auto koshi = scene_.node_world_position("koshi");
        scene_.set_node_current_translation("maruKage", koshi.x, 1.0f, koshi.z);
        scene_.update_world_matrices();
    }
}

void OsakaController::on_clicked(osaka::audio::SoundManager* audio) {
    face_index_ = (face_index_ % 12) + 1;
    if (audio != nullptr) {
        audio->play("kettei");
    }
}

void OsakaController::set_face_index(int face) {
    face_index_ = std::clamp(face, 1, 12);
}

} // namespace osaka::game
