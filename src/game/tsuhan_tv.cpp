#include "game/tsuhan_tv.h"

#include "hg/hg_loader.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace osaka::game {

namespace {

float compute_anim_duration(const osaka::hg::HgFile& anim) {
    float max_dur = 0.0f;
    for (const auto& c : anim.anim_curves) {
        max_dur = std::max(max_dur, c.total_duration());
    }
    return max_dur;
}

const char* category_label(ItemCategory cat) {
    switch (cat) {
        case ItemCategory::RoomItem:
            return "ITEM";
        case ItemCategory::Outfit:
            return "OUTFIT";
        case ItemCategory::Accessory:
            return "ACCE";
        case ItemCategory::Ending:
            return "SPECIAL";
    }
    return "ITEM";
}

} // namespace

bool TsuHanTVController::init(const osaka::assets::BinArchive& model01,
                              const osaka::assets::BinArchive& animation01,
                              std::string* error_out) {
    const auto tv_bytes = model01.find("TSU_HANTV");
    if (tv_bytes.empty()) {
        if (error_out) {
            *error_out = "TSU_HANTV model not found in model01.bin";
        }
        return false;
    }
    osaka::hg::HgFile tv_file;
    if (!osaka::hg::parse_hg_stream(tv_bytes, tv_file, 0xFFFFFFFFu, error_out)) {
        return false;
    }

    const auto anim_norm_bytes = animation01.find("TSU_HANTV");
    const auto anim_end_bytes = animation01.find("TSU_HANTVENDING");
    if (anim_norm_bytes.empty() || anim_end_bytes.empty()) {
        if (error_out) {
            *error_out = "TSU_HANTV / TSU_HANTVENDING animations not found in animation01.bin";
        }
        return false;
    }
    if (!osaka::hg::parse_hg_stream(anim_norm_bytes, anim_normal_, 0xFFFFFFFFu, error_out) ||
        !osaka::hg::parse_hg_stream(anim_end_bytes, anim_ending_, 0xFFFFFFFFu, error_out)) {
        return false;
    }

    anim_normal_dur_ = compute_anim_duration(anim_normal_);
    anim_ending_dur_ = compute_anim_duration(anim_ending_);

    scene_.init_from_file(std::move(tv_file));
    scene_.update_world_matrices();
    has_scene_ = true;

    state_ = ShopState::Inactive;
    current_offer_ = nullptr;
    is_ending_offer_ = false;
    ending_requested_ = false;
    broadcast_timer_ = 0.0f;
    broadcast_elapsed_ = 0.0f;
    anim_frame_ = 0.0f;
    close_timer_ = 0.0f;
    money_accum_ = 0.0f;
    return true;
}

void TsuHanTVController::init_headless() {
    has_scene_ = false;
    anim_normal_dur_ = 60.0f;
    anim_ending_dur_ = 60.0f;
    state_ = ShopState::Inactive;
    current_offer_ = nullptr;
    is_ending_offer_ = false;
    ending_requested_ = false;
    broadcast_timer_ = 0.0f;
    broadcast_elapsed_ = 0.0f;
    anim_frame_ = 0.0f;
    close_timer_ = 0.0f;
    money_accum_ = 0.0f;
}

bool TsuHanTVController::start_broadcast(const ItemDef* offer,
                                         int32_t current_money,
                                         osaka::audio::SoundManager* audio) {
    if (!offer) {
        return false;
    }
    current_offer_ = offer;
    is_ending_offer_ = (offer->category == ItemCategory::Ending);
    state_ = ShopState::Broadcasting;
    broadcast_timer_ = 0.0f;
    broadcast_elapsed_ = 0.0f;
    anim_frame_ = 0.0f;
    displayed_money_ = static_cast<float>(std::max<int32_t>(0, current_money));
    target_money_ = std::max<int32_t>(0, current_money);

    if (audio) {
        audio->play("tvJingle");
    }
    if (has_scene_) {
        scene_.reset_to_rest_pose();
        scene_.apply_animation(is_ending_offer_ ? anim_ending_ : anim_normal_, 0.0f, true);
        scene_.update_world_matrices();
    }
    return true;
}

PurchaseResult TsuHanTVController::purchase_current_offer(InventoryState& inventory,
                                                          osaka::audio::SoundManager* audio) {
    if (state_ != ShopState::Broadcasting || !current_offer_) {
        return PurchaseResult::NoActiveOffer;
    }
    if (inventory.is_owned(current_offer_->id)) {
        if (audio) {
            audio->play("cancel");
        }
        return PurchaseResult::AlreadyOwned;
    }
    if (inventory.money() < current_offer_->price) {
        if (audio) {
            audio->play("cancel");
        }
        return PurchaseResult::InsufficientFunds;
    }

    displayed_money_ = static_cast<float>(inventory.money());
    if (!inventory.spend_money(current_offer_->price)) {
        return PurchaseResult::InsufficientFunds;
    }
    inventory.unlock(current_offer_->id);
    target_money_ = inventory.money();
    state_ = ShopState::RollingMoney;

    if (audio) {
        audio->play("tvRegi");
    }

    if (current_offer_->category == ItemCategory::Ending) {
        ending_requested_ = true;
        return PurchaseResult::TriggeredEnding;
    }
    return PurchaseResult::Ok;
}

void TsuHanTVController::dismiss_broadcast(osaka::audio::SoundManager* audio) {
    if (state_ == ShopState::Inactive) {
        return;
    }
    if (audio) {
        audio->play("cancel");
    }
    state_ = ShopState::Inactive;
    current_offer_ = nullptr;
    is_ending_offer_ = false;
    broadcast_timer_ = 0.0f;
    broadcast_elapsed_ = 0.0f;
    close_timer_ = 0.0f;
}

void TsuHanTVController::update(float dt_seconds,
                                InventoryState& inventory,
                                std::mt19937& rng,
                                osaka::audio::SoundManager* audio) {
    if (dt_seconds <= 0.0f) {
        return;
    }

    if (state_ == ShopState::Inactive) {
        if (yen_per_second_ > 0.0f) {
            money_accum_ += dt_seconds * yen_per_second_;
            if (money_accum_ >= 1.0f) {
                const auto whole_yen = static_cast<int32_t>(std::floor(money_accum_));
                money_accum_ -= static_cast<float>(whole_yen);
                inventory.add_money(whole_yen);
            }
        }
        displayed_money_ = static_cast<float>(inventory.money());
        target_money_ = inventory.money();

        if (auto_broadcast_enabled_ && broadcast_interval_sec_ > 0.0f) {
            broadcast_timer_ += dt_seconds;
            if (broadcast_timer_ >= broadcast_interval_sec_) {
                broadcast_timer_ = 0.0f;
                const ItemDef* offer = inventory.pick_next_shop_offer(rng);
                if (offer) {
                    start_broadcast(offer, inventory.money(), audio);
                }
            }
        }
        return;
    }

    broadcast_elapsed_ += dt_seconds;
    anim_frame_ += dt_seconds * 30.0f;
    const float dur = is_ending_offer_ ? anim_ending_dur_ : anim_normal_dur_;
    if (dur > 0.0f && anim_frame_ >= dur) {
        anim_frame_ = std::fmod(anim_frame_, dur);
    }

    if (has_scene_) {
        scene_.reset_to_rest_pose();
        scene_.apply_animation(is_ending_offer_ ? anim_ending_ : anim_normal_, anim_frame_, true);
        scene_.update_world_matrices();
    }

    if (state_ == ShopState::Broadcasting) {
        displayed_money_ = static_cast<float>(inventory.money());
        target_money_ = inventory.money();
    } else if (state_ == ShopState::RollingMoney) {
        const float target_f = static_cast<float>(target_money_);
        const float diff = target_f - displayed_money_;
        const float step = std::max(500.0f, std::fabs(diff) * 4.0f) * dt_seconds;
        if (std::fabs(diff) <= step || std::fabs(diff) < 1.0f) {
            displayed_money_ = target_f;
            state_ = ShopState::Closing;
            close_timer_ = 0.6f;
        } else {
            displayed_money_ += (diff > 0.0f ? step : -step);
        }
    } else if (state_ == ShopState::Closing) {
        close_timer_ -= dt_seconds;
        if (close_timer_ <= 0.0f) {
            state_ = ShopState::Inactive;
            current_offer_ = nullptr;
            is_ending_offer_ = false;
            broadcast_timer_ = 0.0f;
            broadcast_elapsed_ = 0.0f;
            close_timer_ = 0.0f;
        }
    }
}

bool TsuHanTVController::consume_ending_requested() {
    if (!ending_requested_) {
        return false;
    }
    ending_requested_ = false;
    return true;
}

std::string TsuHanTVController::build_hud_text(const InventoryState& inventory) const {
    if (!is_active() || !current_offer_) {
        return {};
    }
    char buf[384]{};
    if (state_ == ShopState::RollingMoney || state_ == ShopState::Closing) {
        std::snprintf(buf,
                      sizeof(buf),
                      "=== TSU_HANTV ===\n"
                      "PURCHASED: %s\n"
                      "YEN: %d\n"
                      "COLLECTION: %zu/%zu",
                      current_offer_->display_name,
                      displayed_money(),
                      inventory.unlocked_count(),
                      inventory.total_items());
    } else {
        const bool can_afford = inventory.money() >= current_offer_->price;
        std::snprintf(buf,
                      sizeof(buf),
                      "=== TSU_HANTV [%s] ===\n"
                      "OFFER: %s\n"
                      "PRICE: %d YEN   YOUR YEN: %d\n"
                      "%s\n"
                      "[ENTER/SPACE] BUY   [BACKSPACE] CLOSE",
                      category_label(current_offer_->category),
                      current_offer_->display_name,
                      current_offer_->price,
                      inventory.money(),
                      can_afford ? "STATUS: READY TO BUY" : "STATUS: NOT ENOUGH YEN");
    }
    return buf;
}

} // namespace osaka::game
