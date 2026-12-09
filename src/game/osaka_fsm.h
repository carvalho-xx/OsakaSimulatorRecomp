#pragma once

// Autonomous behavioral finite state machine for Osaka (Enter -> Loop -> Exit routines).
// Reversed from Osaka_StateMachine_Tick (VA 0x00411210) and Osaka_Update (VA 0x00445630).

#include "assets/bin_archive.h"
#include "audio/sound_manager.h"
#include "game/item_catalog.h"
#include "hg/hg_types.h"
#include "render/hg_renderer.h"

#include <cstdint>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

namespace osaka::game {

enum class RoutinePhase : uint8_t {
    Enter = 0,
    Loop = 1,
    Exit = 2,
};

struct RoutineDef {
    const char* id;
    const char* required_item; // nullptr if always available
    const char* enter_anim;    // nullptr if no enter transition
    const char* loop_anim;     // required main animation key in animation00.bin
    const char* exit_anim;     // nullptr if no exit transition
    const char* sfx_on_loop;   // optional SFX logical ID played when entering Loop
    int min_loops = 1;
    int max_loops = 2;
};

std::span<const RoutineDef> osaka_routines();

class OsakaController {
public:
    bool init(const osaka::assets::BinArchive& model04,
              const osaka::assets::BinArchive& anim00,
              std::string* error_out = nullptr);

    // Picks and starts a specific routine by ID (returns false if unknown or missing animation).
    bool start_routine(std::string_view routine_id, osaka::audio::SoundManager* audio = nullptr);

    // Advances animation playback, handles Enter->Loop->Exit transitions, updates maruKage shadow,
    // and selects a new autonomous routine when the current one completes.
    void update(float dt_seconds,
                const InventoryState& inventory,
                std::mt19937& rng,
                osaka::audio::SoundManager* audio = nullptr);

    // Called when the user clicks on Osaka in 3D: triggers a playful reaction, face change & SFX.
    void on_clicked(osaka::audio::SoundManager* audio = nullptr);

    int face_index() const { return face_index_; }
    void set_face_index(int face);

    const RoutineDef* current_routine() const { return current_routine_; }
    RoutinePhase current_phase() const { return phase_; }
    const std::string& current_anim_key() const { return current_anim_key_; }
    const osaka::hg::HgFile* current_anim() const { return current_anim_; }
    float current_anim_frame() const { return anim_frame_; }
    float current_anim_duration() const { return current_anim_dur_; }
    uint32_t completed_routines() const { return completed_routines_; }

    osaka::render::Vec3 koshi_world_position() const {
        return scene_.node_world_position("koshi");
    }

    const osaka::render::HgSceneState& scene_state() const { return scene_; }
    osaka::render::HgSceneState& scene_state() { return scene_; }

private:
    bool load_phase_anim(const char* anim_key);
    void advance_phase(const InventoryState& inventory,
                       std::mt19937& rng,
                       osaka::audio::SoundManager* audio);
    const RoutineDef* choose_next_routine(const InventoryState& inventory, std::mt19937& rng) const;

    const osaka::assets::BinArchive* anim00_ = nullptr;
    osaka::render::HgSceneState scene_;
    std::unordered_map<std::string, osaka::hg::HgFile> anim_cache_;

    const RoutineDef* current_routine_ = nullptr;
    RoutinePhase phase_ = RoutinePhase::Loop;
    int remaining_loops_ = 1;
    std::string current_anim_key_;
    const osaka::hg::HgFile* current_anim_ = nullptr;
    float anim_frame_ = 0.0f;
    float current_anim_dur_ = 0.0f;
    int face_index_ = 1;
    uint32_t completed_routines_ = 0;
};

} // namespace osaka::game
