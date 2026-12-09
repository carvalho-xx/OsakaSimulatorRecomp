#pragma once

// Portable SDL2 + OpenGL 3.3 Core window wrapper replacing MFC App_MainWnd (VA 0x00427260).
// Supports Window&Clip (SDL_CreateShapedWindow + graceful fallback), Window, Fullscreen,
// TopmostMode, FixMode, InitX/InitY bounds clamping (VA 0x00427430), and window dragging.

#include "platform/clipper.h"
#include "platform/config.h"
#include "platform/input.h"

#include <SDL.h>

#include <cstdint>
#include <string>

namespace osaka::platform {

// Matches App_MainWnd_CalcRectAndStyle (VA 0x00427430): keeps at least 8 pixels on screen.
void clamp_initial_window_pos(int32_t& x,
                              int32_t& y,
                              int32_t width,
                              int32_t height,
                              int32_t screen_w,
                              int32_t screen_h,
                              bool fullscreen);

class PlatformWindow {
public:
    PlatformWindow() = default;
    ~PlatformWindow();

    PlatformWindow(const PlatformWindow&) = delete;
    PlatformWindow& operator=(const PlatformWindow&) = delete;

    // Creates the SDL2 window and OpenGL 3.3 Core context using AppConfig.
    // If cfg.is_clipper_mode() and optional clipper_mask is non-null, attempts a shaped
    // transparent window with automatic graceful fallback to a standard window.
    bool create(const AppConfig& cfg,
                const char* title,
                const ClipperMask* clipper_mask = nullptr,
                std::string* error_out = nullptr);

    void destroy();

    // Pumps all pending SDL events into InputState.
    void poll_events(InputState& input);

    void swap_buffers();

    void drawable_size(int& out_w, int& out_h) const;
    void window_position(int& out_x, int& out_y) const;
    void set_position(int x, int y);
    void move_by(int dx, int dy);

    bool set_fullscreen(bool fullscreen);
    bool set_topmost(bool topmost);
    void set_window_size(int width, int height);
    void set_title(const char* title);

    SDL_Window* sdl_window() const { return window_; }
    SDL_GLContext gl_context() const { return gl_ctx_; }
    bool is_open() const { return window_ != nullptr; }
    bool clipper_active() const { return clipper_active_; }
    bool is_fullscreen() const { return fullscreen_; }
    bool is_position_fixed() const { return fix_mode_; }

private:
    bool apply_clipper_shape(const ClipperMask& mask);

    SDL_Window* window_ = nullptr;
    SDL_GLContext gl_ctx_ = nullptr;
    bool sdl_video_owned_ = false;
    bool clipper_active_ = false;
    bool fullscreen_ = false;
    bool fix_mode_ = false;
};

} // namespace osaka::platform
