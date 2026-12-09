#include "ui/config_menu.h"

#include "hg/hg_loader.h"

#include <algorithm>
#include <cstdio>

namespace osaka::ui {

bool ConfigMenuController::init(const osaka::assets::BinArchive& model02, std::string* error_out) {
    const auto bytes = model02.find("CONFIGMENU");
    if (bytes.empty()) {
        if (error_out) {
            *error_out = "CONFIGMENU.hgm not found in model02.bin";
        }
        return false;
    }
    osaka::hg::HgFile file;
    if (!osaka::hg::parse_hg_stream(bytes, file, 0xFFFFFFFFu, error_out)) {
        return false;
    }
    scene_.init_from_file(std::move(file));
    scene_.update_world_matrices();
    open_ = false;
    dialog_ = ConfirmDialog::None;
    return true;
}

void ConfigMenuController::open(osaka::audio::SoundManager* audio) {
    open_ = true;
    dialog_ = ConfirmDialog::None;
    if (audio != nullptr) {
        audio->play("open");
    }
}

void ConfigMenuController::close(osaka::audio::SoundManager* audio) {
    open_ = false;
    dialog_ = ConfirmDialog::None;
    if (audio != nullptr) {
        audio->play("kettei");
    }
}

void ConfigMenuController::screen_to_ui(float screen_x,
                                        float screen_y,
                                        int viewport_w,
                                        int viewport_h,
                                        float& out_ui_x,
                                        float& out_ui_y) {
    // Matches ConfigMenu_ScreenToUi (VA 0x0042A8E0): center around viewport midpoint
    // and normalize to virtual 640x480 reference scale.
    const float w = static_cast<float>(std::max(1, viewport_w));
    const float h = static_cast<float>(std::max(1, viewport_h));
    const float scale = std::min(w / 640.0f, h / 480.0f);
    const float safe_scale = (scale > 1e-4f) ? scale : 1.0f;
    out_ui_x = (screen_x - w * 0.5f) / safe_scale;
    out_ui_y = (screen_y - h * 0.5f) / safe_scale;
}

bool ConfigMenuController::hit_test_panel(float screen_x,
                                          float screen_y,
                                          int viewport_w,
                                          int viewport_h) const {
    if (!open_) {
        return false;
    }
    float ux = 0.0f;
    float uy = 0.0f;
    screen_to_ui(screen_x, screen_y, viewport_w, viewport_h, ux, uy);
    return panel_rect_.contains(ux, uy);
}

ConfigMenuAction ConfigMenuController::handle_click(float screen_x,
                                                    float screen_y,
                                                    int viewport_w,
                                                    int viewport_h,
                                                    bool left_clicked,
                                                    bool right_clicked,
                                                    osaka::platform::AppConfig& cfg,
                                                    osaka::audio::SoundManager* audio) {
    if (!open_) {
        return ConfigMenuAction::None;
    }

    float ux = 0.0f;
    float uy = 0.0f;
    screen_to_ui(screen_x, screen_y, viewport_w, viewport_h, ux, uy);

    auto play_sfx = [&](const char* id) {
        if (audio != nullptr) {
            audio->play(id);
        }
    };

    // Confirmation modals (Exit / ClearData) take precedence (VA 0x0042A950).
    if (dialog_ != ConfirmDialog::None) {
        if (right_clicked || (left_clicked && confirm_no_rect_.contains(ux, uy))) {
            dialog_ = ConfirmDialog::None;
            play_sfx("cancel");
            return ConfigMenuAction::None;
        }
        if (left_clicked && confirm_yes_rect_.contains(ux, uy)) {
            const ConfirmDialog d = dialog_;
            dialog_ = ConfirmDialog::None;
            play_sfx("kettei");
            if (d == ConfirmDialog::ExitConfirm) {
                open_ = false;
                return ConfigMenuAction::RequestExit;
            }
            cfg.clear_mode = 1;
            return ConfigMenuAction::RequestClearSave;
        }
        return ConfigMenuAction::None;
    }

    if (right_clicked) {
        open_ = false;
        play_sfx("cancel");
        return ConfigMenuAction::Closed;
    }
    if (!left_clicked) {
        return ConfigMenuAction::None;
    }

    for (int i = 0; i < 3; ++i) {
        if (preset_rects_[i].contains(ux, uy)) {
            cfg.window_config = i;
            play_sfx("kettei");
            return ConfigMenuAction::ConfigChanged;
        }
        if (mode_rects_[i].contains(ux, uy)) {
            cfg.window_mode = i;
            play_sfx("kettei");
            return ConfigMenuAction::ConfigChanged;
        }
    }
    for (int i = 0; i < 2; ++i) {
        if (fix_rects_[i].contains(ux, uy)) {
            cfg.fix_mode = i;
            play_sfx("kettei");
            return ConfigMenuAction::ConfigChanged;
        }
        if (topmost_rects_[i].contains(ux, uy)) {
            cfg.topmost_mode = i;
            play_sfx("kettei");
            return ConfigMenuAction::ConfigChanged;
        }
        if (camera_rects_[i].contains(ux, uy)) {
            cfg.camera_mode = i;
            play_sfx("kettei");
            return ConfigMenuAction::ConfigChanged;
        }
        if (hirahira_rects_[i].contains(ux, uy)) {
            cfg.hirahira_mode = i;
            play_sfx("kettei");
            return ConfigMenuAction::ConfigChanged;
        }
        if (sound_rects_[i].contains(ux, uy)) {
            cfg.sound_mode = i;
            if (audio != nullptr) {
                audio->set_enabled(i != 0);
                if (i != 0) {
                    audio->play("kettei");
                }
            }
            return ConfigMenuAction::ConfigChanged;
        }
    }

    if (exit_rect_.contains(ux, uy)) {
        dialog_ = ConfirmDialog::ExitConfirm;
        play_sfx("kettei");
        return ConfigMenuAction::None;
    }
    if (clear_rect_.contains(ux, uy)) {
        dialog_ = ConfirmDialog::ClearDataConfirm;
        play_sfx("kettei");
        return ConfigMenuAction::None;
    }
    if (close_rect_.contains(ux, uy)) {
        open_ = false;
        play_sfx("kettei");
        return ConfigMenuAction::Closed;
    }

    return ConfigMenuAction::None;
}

void ConfigMenuController::set_status(int32_t money, float collection_ratio) {
    // Matches ConfigMenu_Update (VA 0x0042A950): money capped at 100,000,000.
    display_money_ = std::clamp(money, 0, 100000000);
    collection_percent_ = std::clamp(collection_ratio * 100.0f, 0.0f, 100.0f);
}

std::string ConfigMenuController::build_overlay_text(const osaka::platform::AppConfig& cfg) const {
    char buf[512]{};
    std::snprintf(buf,
                  sizeof(buf),
                  "CONFIG MENU\n"
                  "PRESET:%d MODE:%d FIX:%d TOP:%d\n"
                  "CAMERA:%s HIRAHIRA:%s SOUND:%s\n"
                  "MONEY:%d YEN  COLL:%.1f%%",
                  cfg.window_config,
                  cfg.window_mode,
                  cfg.fix_mode,
                  cfg.topmost_mode,
                  cfg.camera_mode ? "AUTO" : "MANUAL",
                  cfg.hirahira_mode ? "ON" : "OFF",
                  cfg.sound_mode ? "ON" : "OFF",
                  display_money_,
                  collection_percent_);
    return std::string(buf);
}

} // namespace osaka::ui
