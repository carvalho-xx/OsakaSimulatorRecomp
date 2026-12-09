#include "platform/window.h"

#include <SDL_shape.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace osaka::platform {

void clamp_initial_window_pos(int32_t& x,
                              int32_t& y,
                              int32_t width,
                              int32_t height,
                              int32_t screen_w,
                              int32_t screen_h,
                              bool fullscreen) {
    // Matches App_MainWnd_CalcRectAndStyle (VA 0x00427430).
    if (fullscreen || x < 8 - width || x > screen_w - 8) {
        x = 0;
    }
    if (fullscreen || y < 8 - height || y > screen_h - 8) {
        y = 0;
    }
}

PlatformWindow::~PlatformWindow() {
    destroy();
}

bool PlatformWindow::create(const AppConfig& cfg,
                            const char* title,
                            const ClipperMask* clipper_mask,
                            std::string* error_out) {
    destroy();

    if ((SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) == 0u) {
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            if (error_out) {
                *error_out = std::string("SDL_Init(VIDEO) failed: ") + SDL_GetError();
            }
            return false;
        }
        sdl_video_owned_ = true;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    SDL_Rect display_bounds{0, 0, 1280, 1024};
    if (SDL_GetDisplayBounds(0, &display_bounds) != 0) {
        display_bounds = {0, 0, 1280, 1024};
    }

    const int32_t width = cfg.window_width();
    const int32_t height = cfg.window_height();
    int32_t pos_x = cfg.init_x;
    int32_t pos_y = cfg.init_y;
    clamp_initial_window_pos(pos_x,
                             pos_y,
                             width,
                             height,
                             display_bounds.w,
                             display_bounds.h,
                             cfg.is_fullscreen());

    fullscreen_ = cfg.is_fullscreen();
    fix_mode_ = cfg.is_position_fixed();
    clipper_active_ = false;

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    if (cfg.is_topmost()) {
        flags |= SDL_WINDOW_ALWAYS_ON_TOP;
    }
    if (cfg.is_fullscreen()) {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    // Attempt shaped window for Window&Clip mode (VA 0x00427920), with graceful fallback.
    if (cfg.is_clipper_mode() && clipper_mask != nullptr && !clipper_mask->alpha.empty()) {
        const Uint32 shaped_flags = flags | SDL_WINDOW_BORDERLESS;
        SDL_Window* shaped = SDL_CreateShapedWindow(title,
                                                    static_cast<unsigned int>(std::max(0, pos_x)),
                                                    static_cast<unsigned int>(std::max(0, pos_y)),
                                                    static_cast<unsigned int>(width),
                                                    static_cast<unsigned int>(height),
                                                    shaped_flags);
        if (shaped != nullptr && SDL_IsShapedWindow(shaped) == SDL_TRUE) {
            window_ = shaped;
            if (apply_clipper_shape(*clipper_mask)) {
                clipper_active_ = true;
            } else {
                // Fallback gracefully to regular window if compositor rejects shape mask.
                SDL_DestroyWindow(window_);
                window_ = nullptr;
            }
        } else if (shaped != nullptr) {
            SDL_DestroyWindow(shaped);
        }
    }

    if (window_ == nullptr) {
        if (!cfg.is_fullscreen()) {
            flags |= SDL_WINDOW_RESIZABLE;
        }
        const int create_x = cfg.is_fullscreen() ? SDL_WINDOWPOS_UNDEFINED : pos_x;
        const int create_y = cfg.is_fullscreen() ? SDL_WINDOWPOS_UNDEFINED : pos_y;
        window_ = SDL_CreateWindow(title, create_x, create_y, width, height, flags);
        if (window_ == nullptr) {
            if (error_out) {
                *error_out = std::string("SDL_CreateWindow failed: ") + SDL_GetError();
            }
            destroy();
            return false;
        }
    }

    gl_ctx_ = SDL_GL_CreateContext(window_);
    if (gl_ctx_ == nullptr) {
        if (error_out) {
            *error_out = std::string("SDL_GL_CreateContext failed: ") + SDL_GetError();
        }
        destroy();
        return false;
    }
    SDL_GL_SetSwapInterval(1);
    return true;
}

bool PlatformWindow::apply_clipper_shape(const ClipperMask& mask) {
    if (window_ == nullptr || mask.width == 0u || mask.height == 0u) {
        return false;
    }

    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0,
                                                       static_cast<int>(mask.width),
                                                       static_cast<int>(mask.height),
                                                       32,
                                                       SDL_PIXELFORMAT_RGBA32);
    if (surf == nullptr) {
        return false;
    }

    if (SDL_LockSurface(surf) == 0) {
        for (uint32_t y = 0; y < mask.height; ++y) {
            uint8_t* dst = static_cast<uint8_t*>(surf->pixels) +
                           static_cast<size_t>(y) * static_cast<size_t>(surf->pitch);
            const uint8_t* src = mask.alpha.data() + static_cast<size_t>(y) * mask.width;
            for (uint32_t x = 0; x < mask.width; ++x) {
                dst[x * 4u + 0u] = 255u;
                dst[x * 4u + 1u] = 255u;
                dst[x * 4u + 2u] = 255u;
                dst[x * 4u + 3u] = src[x];
            }
        }
        SDL_UnlockSurface(surf);
    }

    SDL_WindowShapeMode mode{};
    mode.mode = ShapeModeBinarizeAlpha;
    mode.parameters.binarizationCutoff = 128;

    const int rc = SDL_SetWindowShape(window_, surf, &mode);
    SDL_FreeSurface(surf);
    return (rc == 0);
}

void PlatformWindow::destroy() {
    if (gl_ctx_ != nullptr) {
        SDL_GL_DeleteContext(gl_ctx_);
        gl_ctx_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (sdl_video_owned_) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        sdl_video_owned_ = false;
    }
    clipper_active_ = false;
    fullscreen_ = false;
}

void PlatformWindow::poll_events(InputState& input) {
    input.begin_frame();
    SDL_Event ev{};
    while (SDL_PollEvent(&ev) != 0) {
        input.handle_event(ev);
    }
}

void PlatformWindow::swap_buffers() {
    if (window_ != nullptr) {
        SDL_GL_SwapWindow(window_);
    }
}

void PlatformWindow::drawable_size(int& out_w, int& out_h) const {
    out_w = 1;
    out_h = 1;
    if (window_ != nullptr) {
        SDL_GL_GetDrawableSize(window_, &out_w, &out_h);
        if (out_w <= 0) {
            out_w = 1;
        }
        if (out_h <= 0) {
            out_h = 1;
        }
    }
}

void PlatformWindow::window_position(int& out_x, int& out_y) const {
    out_x = 0;
    out_y = 0;
    if (window_ != nullptr) {
        SDL_GetWindowPosition(window_, &out_x, &out_y);
    }
}

void PlatformWindow::set_position(int x, int y) {
    if (window_ != nullptr && !fullscreen_ && !fix_mode_) {
        SDL_SetWindowPosition(window_, x, y);
    }
}

void PlatformWindow::move_by(int dx, int dy) {
    if (window_ == nullptr || fullscreen_ || fix_mode_ || (dx == 0 && dy == 0)) {
        return;
    }
    int x = 0;
    int y = 0;
    SDL_GetWindowPosition(window_, &x, &y);
    SDL_SetWindowPosition(window_, x + dx, y + dy);
}

bool PlatformWindow::set_fullscreen(bool fullscreen) {
    if (window_ == nullptr) {
        return false;
    }
    const Uint32 flag = fullscreen ? static_cast<Uint32>(SDL_WINDOW_FULLSCREEN_DESKTOP) : 0u;
    if (SDL_SetWindowFullscreen(window_, flag) != 0) {
        return false;
    }
    fullscreen_ = fullscreen;
    return true;
}

bool PlatformWindow::set_topmost(bool topmost) {
    if (window_ == nullptr) {
        return false;
    }
    SDL_SetWindowAlwaysOnTop(window_, topmost ? SDL_TRUE : SDL_FALSE);
    return true;
}

void PlatformWindow::set_window_size(int width, int height) {
    if (window_ != nullptr && !fullscreen_ && width > 0 && height > 0) {
        SDL_SetWindowSize(window_, width, height);
    }
}

void PlatformWindow::set_title(const char* title) {
    if (window_ != nullptr && title != nullptr) {
        SDL_SetWindowTitle(window_, title);
    }
}

} // namespace osaka::platform
