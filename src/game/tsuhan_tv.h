#pragma once

// TSU_HANTV shopping channel controller and yen economy.
// Reversed from TsuHanTV_LoadAnimations (VA 0x00424660), TsuHanTV_StartBroadcast (VA 0x004257A0),
// TsuHanTV_Update (VA 0x00425AD0), and TsuHanTV_HitTestBuyButton (VA 0x00426860).

#include "assets/bin_archive.h"
#include "audio/sound_manager.h"
#include "game/item_catalog.h"
#include "hg/hg_types.h"
#include "render/hg_renderer.h"

#include <cstdint>
#include <random>
#include <string>

namespace osaka::game {

enum class ShopState : uint8_t {
    Inactive = 0,
    Broadcasting = 1,
    RollingMoney = 2,
    Closing = 3,
};

enum class PurchaseResult : uint8_t {
    Ok = 0,
    NoActiveOffer = 1,
    InsufficientFunds = 2,
    AlreadyOwned = 3,
    TriggeredEnding = 4,
};

class TsuHanTVController {
public:
    // Loads model01/TSU_HANTV, animation01/TSU_HANTV, and animation01/TSU_HANTVENDING.
    bool init(const osaka::assets::BinArchive& model01,
              const osaka::assets::BinArchive& animation01,
              std::string* error_out = nullptr);

    // Lightweight initialization for offline unit tests without .bin archives.
    void init_headless();

    // Starts a TSU_HANTV broadcast for the specified offer (VA 0x004257A0).
    // Plays "tvJingle" if audio is provided.
    bool start_broadcast(const ItemDef* offer,
                         int32_t current_money,
                         osaka::audio::SoundManager* audio = nullptr);

    // Attempts to purchase the active offer (VA 0x00425AD0 / 0x00426860).
    // Deducts yen, unlocks item, plays "tvRegi", and begins rolling the displayed money dial.
    PurchaseResult purchase_current_offer(InventoryState& inventory,
                                          osaka::audio::SoundManager* audio = nullptr);

    // Cancels / closes the current broadcast (plays "cancel").
    void dismiss_broadcast(osaka::audio::SoundManager* audio = nullptr);

    // Advances passive yen accrual, periodic broadcast scheduling, broadcast animation,
    // and smooth money-dial roll animation.
    void update(float dt_seconds,
                InventoryState& inventory,
                std::mt19937& rng,
                osaka::audio::SoundManager* audio = nullptr);

    // Returns true once after the player purchases the special "ending" item.
    bool consume_ending_requested();

    // Builds an ASCII HUD banner describing the active broadcast offer and controls.
    std::string build_hud_text(const InventoryState& inventory) const;

    ShopState state() const { return state_; }
    bool is_active() const { return state_ != ShopState::Inactive; }
    bool is_ending_offer() const { return is_ending_offer_; }
    const ItemDef* current_offer() const { return current_offer_; }
    int32_t displayed_money() const { return static_cast<int32_t>(displayed_money_ + 0.5f); }
    float broadcast_elapsed() const { return broadcast_elapsed_; }

    void set_auto_broadcast(bool enabled) { auto_broadcast_enabled_ = enabled; }
    bool auto_broadcast() const { return auto_broadcast_enabled_; }
    void set_broadcast_interval(float seconds) { broadcast_interval_sec_ = seconds; }
    void set_yen_per_second(float yen_per_sec) { yen_per_second_ = yen_per_sec; }

    bool has_scene() const { return has_scene_; }
    const osaka::render::HgSceneState& scene_state() const { return scene_; }
    osaka::render::HgSceneState& scene_state() { return scene_; }

private:
    osaka::render::HgSceneState scene_;
    osaka::hg::HgFile anim_normal_;
    osaka::hg::HgFile anim_ending_;
    float anim_normal_dur_ = 0.0f;
    float anim_ending_dur_ = 0.0f;
    bool has_scene_ = false;

    ShopState state_ = ShopState::Inactive;
    const ItemDef* current_offer_ = nullptr;
    bool is_ending_offer_ = false;
    bool ending_requested_ = false;

    bool auto_broadcast_enabled_ = true;
    float broadcast_interval_sec_ = 45.0f;
    float broadcast_timer_ = 0.0f;
    float broadcast_elapsed_ = 0.0f;
    float anim_frame_ = 0.0f;
    float close_timer_ = 0.0f;

    float yen_per_second_ = 25.0f;
    float money_accum_ = 0.0f;
    float displayed_money_ = 0.0f;
    int32_t target_money_ = 0;
};

} // namespace osaka::game
