#pragma once

// In-game 3D ConfigMenu controller (model02/CONFIGMENU.hgm, texture03/CONFIG.tga).
// Reversed from ConfigMenu_ScreenToUi (VA 0x0042A8E0), ConfigMenu_Update (VA 0x0042A950),
// and ConfigMenu_HitTestPanel (VA 0x0042B820).

#include "assets/bin_archive.h"
#include "audio/sound_manager.h"
#include "platform/config.h"
#include "render/hg_renderer.h"

#include <cstdint>
#include <string>
#include <vector>

namespace osaka::ui {

struct UiRect {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;

    bool contains(float x, float y) const {
        return x >= x0 && x < x1 && y >= y0 && y < y1;
    }
};

enum class ConfigMenuAction : uint8_t {
    None = 0,
    ConfigChanged = 1,
    RequestExit = 2,
    RequestClearSave = 3,
    Closed = 4,
};

enum class ConfirmDialog : uint8_t {
    None = 0,
    ExitConfirm = 1,
    ClearDataConfirm = 2,
};

class ConfigMenuController {
public:
    // Loads model02/CONFIGMENU.hgm into an HgSceneState (headless-safe).
    bool init(const osaka::assets::BinArchive& model02, std::string* error_out = nullptr);

    void open(osaka::audio::SoundManager* audio = nullptr);
    void close(osaka::audio::SoundManager* audio = nullptr);
    bool is_open() const { return open_; }

    ConfirmDialog active_dialog() const { return dialog_; }

    // Maps window pixel coords to centered UI coords (ConfigMenu_ScreenToUi VA 0x0042A8E0).
    static void screen_to_ui(float screen_x,
                             float screen_y,
                             int viewport_w,
                             int viewport_h,
                             float& out_ui_x,
                             float& out_ui_y);

    // Hit-tests the menu panel bounds (ConfigMenu_HitTestPanel VA 0x0042B820).
    bool hit_test_panel(float screen_x, float screen_y, int viewport_w, int viewport_h) const;

    // Processes pointer click/hover and updates AppConfig + confirmation dialogs (VA 0x0042A950).
    ConfigMenuAction handle_click(float screen_x,
                                  float screen_y,
                                  int viewport_w,
                                  int viewport_h,
                                  bool left_clicked,
                                  bool right_clicked,
                                  osaka::platform::AppConfig& cfg,
                                  osaka::audio::SoundManager* audio = nullptr);

    void set_status(int32_t money, float collection_ratio);
    int32_t display_money() const { return display_money_; }
    float collection_percent() const { return collection_percent_; }

    // Builds compact HUD text summary for overlay rendering with BitmapFont.
    std::string build_overlay_text(const osaka::platform::AppConfig& cfg) const;

    const osaka::render::HgSceneState& scene_state() const { return scene_; }
    osaka::render::HgSceneState& scene_state() { return scene_; }

    // Button hit rects in UI space (exposed for deterministic unit tests).
    const UiRect& panel_rect() const { return panel_rect_; }
    const UiRect& close_button_rect() const { return close_rect_; }
    const UiRect& camera_toggle_rect(int idx) const { return camera_rects_[idx & 1]; }
    const UiRect& hirahira_toggle_rect(int idx) const { return hirahira_rects_[idx & 1]; }
    const UiRect& sound_toggle_rect(int idx) const { return sound_rects_[idx & 1]; }

private:
    osaka::render::HgSceneState scene_;
    bool open_ = false;
    ConfirmDialog dialog_ = ConfirmDialog::None;
    int32_t display_money_ = 0;
    float collection_percent_ = 0.0f;

    // Normalized UI-space rects matching the layout of model02/CONFIGMENU.hgm.
    UiRect panel_rect_{-240.0f, -200.0f, 240.0f, 200.0f};
    UiRect preset_rects_[3] = {
        {-180.0f, -150.0f, -70.0f, -120.0f},
        {-60.0f,  -150.0f,  50.0f, -120.0f},
        { 60.0f,  -150.0f, 170.0f, -120.0f},
    };
    UiRect mode_rects_[3] = {
        {-180.0f, -110.0f, -70.0f, -80.0f},
        {-60.0f,  -110.0f,  50.0f, -80.0f},
        { 60.0f,  -110.0f, 170.0f, -80.0f},
    };
    UiRect fix_rects_[2] = {
        {-180.0f, -70.0f, -20.0f, -40.0f},
        {  20.0f, -70.0f, 180.0f, -40.0f},
    };
    UiRect topmost_rects_[2] = {
        {-180.0f, -30.0f, -20.0f,   0.0f},
        {  20.0f, -30.0f, 180.0f,   0.0f},
    };
    UiRect camera_rects_[2] = {
        {-180.0f,  10.0f, -20.0f,  40.0f},
        {  20.0f,  10.0f, 180.0f,  40.0f},
    };
    UiRect hirahira_rects_[2] = {
        {-180.0f,  50.0f, -20.0f,  80.0f},
        {  20.0f,  50.0f, 180.0f,  80.0f},
    };
    UiRect sound_rects_[2] = {
        {-180.0f,  90.0f, -20.0f, 120.0f},
        {  20.0f,  90.0f, 180.0f, 120.0f},
    };
    UiRect exit_rect_{-180.0f, 140.0f, -70.0f, 175.0f};
    UiRect clear_rect_{-55.0f, 140.0f,  55.0f, 175.0f};
    UiRect close_rect_{ 70.0f, 140.0f, 180.0f, 175.0f};
    UiRect confirm_yes_rect_{-120.0f, 20.0f, -10.0f, 65.0f};
    UiRect confirm_no_rect_{  10.0f,  20.0f, 120.0f, 65.0f};
};

} // namespace osaka::ui
