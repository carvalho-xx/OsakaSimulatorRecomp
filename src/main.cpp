// OsakaSimulatorRecomp - Phase 4 SDL2/OpenGL 3.3 Core host using src/platform/
// Original entry points mapped in tsu_han.exe:
//   - App_InitConfig       (VA 0x0045A7A0)
//   - App_MainWnd_Ctor     (VA 0x00427260) + Clipper_LoadMask (VA 0x00427920)
//   - App_Bootstrap        (VA 0x0045A850)
//   - App_System_FrameTick (VA 0x00459880)

#include "assets/bin_archive.h"
#include "assets/bin_manifest.h"
#include "platform/clipper.h"
#include "platform/clock.h"
#include "platform/config.h"
#include "platform/input.h"
#include "platform/save_data.h"
#include "platform/window.h"
#include "render/gl_loader.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {

constexpr const char* kAppTitle = "Osaka Simulator - Recomp (Phase 4)";
constexpr const char* kAppVersion = "0.1.0-phase4";

void print_usage(const char* argv0) {
    std::printf(
        "Usage: %s [options]\n"
        "  --data-dir <dir>       Read-only game directory (default: \"Osaka Simulator FINAL\")\n"
        "  --window-config <0..2> Override WindowConfig preset (0=640, 1=800, 2=1200/1280)\n"
        "  --window-mode <0..2>   Override WindowMode (0=Window&Clip, 1=Window, 2=Fullscreen)\n"
        "  --smoke-test           Create OpenGL 3.3 window, render 1 frame, and exit\n"
        "  --version              Print build version and exit\n"
        "  --help                 Show this help message\n",
        argv0);
}

} // namespace

int main(int argc, char* argv[]) {
    fs::path data_dir = "Osaka Simulator FINAL";
    int override_window_config = -1;
    int override_window_mode = -1;
    bool smoke_test = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        if (std::strcmp(argv[i], "--version") == 0) {
            std::printf("osaka-sim %s\n", kAppVersion);
            return 0;
        }
        if (std::strcmp(argv[i], "--smoke-test") == 0) {
            smoke_test = true;
        } else if (std::strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
            data_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--window-config") == 0 && i + 1 < argc) {
            override_window_config = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--window-mode") == 0 && i + 1 < argc) {
            override_window_mode = std::atoi(argv[++i]);
        } else {
            std::fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    // 1. Load tsu_han.cfg read-only (falls back to Config_SetDefaults VA 0x0045A130).
    osaka::platform::AppConfig cfg = osaka::platform::AppConfig::defaults();
    std::string err;
    const fs::path cfg_path = data_dir / "tsu_han.cfg";
    if (fs::exists(cfg_path)) {
        if (osaka::platform::load_cfg_file(cfg_path, cfg, &err)) {
            std::printf("[osaka-sim] Loaded %s (preset=%d, mode=%d, sound=%d, cam=%d, hirahira=%d)\n",
                        cfg_path.string().c_str(),
                        cfg.window_config,
                        cfg.window_mode,
                        cfg.sound_mode,
                        cfg.camera_mode,
                        cfg.hirahira_mode);
        } else {
            std::fprintf(stderr, "[warn] %s; using defaults\n", err.c_str());
        }
    }
    if (override_window_config >= 0 && override_window_config <= 2) {
        cfg.window_config = override_window_config;
    }
    if (override_window_mode >= 0 && override_window_mode <= 2) {
        cfg.window_mode = override_window_mode;
    }

    // 2. Load tsu_han.dat read-only for status summary.
    osaka::platform::SaveData save{};
    const fs::path dat_path = data_dir / "tsu_han.dat";
    if (fs::exists(dat_path)) {
        if (osaka::platform::load_dat_file(dat_path, save, &err)) {
            size_t unlocked = 0;
            for (const auto& item : save.items) {
                if (item.count > 0) {
                    ++unlocked;
                }
            }
            std::printf("[osaka-sim] Loaded %s (money=%d, items=%zu, unlocked=%zu)\n",
                        dat_path.string().c_str(),
                        save.money,
                        save.items.size(),
                        unlocked);
        } else {
            std::fprintf(stderr, "[warn] %s\n", err.c_str());
        }
    }

    // 3. Open clipper00.bin (read-only) so preset changes in Window&Clip mode can swap masks.
    osaka::assets::BinArchive clip_arch;
    bool has_clip_arch = false;
    if (const auto* clip_desc = osaka::assets::find_archive("clipper00")) {
        if (clip_arch.load(data_dir, *clip_desc, &err)) {
            has_clip_arch = true;
        }
    }

    osaka::platform::ClipperMask clipper_mask;
    auto load_mask_for_cfg = [&](const osaka::platform::AppConfig& c)
        -> const osaka::platform::ClipperMask* {
        if (!c.is_clipper_mode() || !has_clip_arch) {
            return nullptr;
        }
        std::string merr;
        if (osaka::platform::load_clipper_mask(clip_arch,
                                               static_cast<uint32_t>(c.window_width()),
                                               static_cast<uint32_t>(c.window_height()),
                                               clipper_mask,
                                               &merr)) {
            return &clipper_mask;
        }
        std::fprintf(stderr, "[warn] Clipper mask unavailable (%s); using standard window\n",
                     merr.c_str());
        return nullptr;
    };

    const osaka::platform::ClipperMask* mask_ptr = load_mask_for_cfg(cfg);

    // 4. Create SDL2 + OpenGL 3.3 Core window via PlatformWindow (native WM drag via hit-test).
    osaka::platform::PlatformWindow window;
    if (!window.create(cfg, kAppTitle, mask_ptr, &err)) {
        std::fprintf(stderr, "[error] %s\n", err.c_str());
        return 1;
    }

    osaka::gl::Functions gl_funcs{};
    if (!osaka::gl::load(gl_funcs)) {
        std::fprintf(stderr, "[error] Failed to load OpenGL 3.3 Core functions.\n");
        return 1;
    }
    uint64_t gl_gen = window.gl_context_generation();

    const auto* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const auto* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto* glsl = reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION));

    std::printf("[osaka-sim] Window %dx%d | Mode=%d | Clipper=%s\n"
                "[osaka-sim] OpenGL: %s / %s / %s (GLSL %s)\n"
                "[osaka-sim] Keys: 1/2/3=Preset | F11=Fullscreen | Drag=Move | ESC=Quit\n",
                cfg.window_width(),
                cfg.window_height(),
                cfg.window_mode,
                window.clipper_active() ? "active" : "fallback/off",
                vendor ? vendor : "(unknown)",
                renderer ? renderer : "(unknown)",
                version ? version : "(unknown)",
                glsl ? glsl : "(unknown)");

    osaka::platform::InputState input;
    osaka::platform::MonotonicClock clock;

    auto apply_preset = [&](int32_t preset) {
        cfg.window_config = preset;
        std::string rerr;
        if (!window.reconfigure(cfg, load_mask_for_cfg(cfg), &rerr)) {
            std::fprintf(stderr, "[warn] Window reconfigure failed: %s\n", rerr.c_str());
            return;
        }
        if (window.gl_context_generation() != gl_gen) {
            osaka::gl::load(gl_funcs);
            gl_gen = window.gl_context_generation();
        }
        std::printf("[osaka-sim] Preset %d -> %dx%d (Clipper=%s)\n",
                    preset,
                    cfg.window_width(),
                    cfg.window_height(),
                    window.clipper_active() ? "active" : "off");
    };

    bool running = true;
    while (running) {
        window.poll_events(input);
        const double dt = clock.tick(0.1);
        (void)dt;

        if (input.quit_requested() || input.key_pressed(SDL_SCANCODE_ESCAPE)) {
            running = false;
        }
        if (input.key_pressed(SDL_SCANCODE_F11)) {
            std::string ferr;
            if (!window.set_fullscreen(!window.is_fullscreen(), &ferr)) {
                std::fprintf(stderr, "[warn] Fullscreen toggle failed: %s\n", ferr.c_str());
            } else {
                if (window.gl_context_generation() != gl_gen) {
                    osaka::gl::load(gl_funcs);
                    gl_gen = window.gl_context_generation();
                }
                std::printf("[osaka-sim] Fullscreen=%s (Clipper=%s)\n",
                            window.is_fullscreen() ? "ON" : "OFF",
                            window.clipper_active() ? "active" : "off");
            }
        }
        if (!window.is_fullscreen()) {
            if (input.key_pressed(SDL_SCANCODE_1)) {
                apply_preset(0);
            } else if (input.key_pressed(SDL_SCANCODE_2)) {
                apply_preset(1);
            } else if (input.key_pressed(SDL_SCANCODE_3)) {
                apply_preset(2);
            }
        }

        int drawable_w = 1;
        int drawable_h = 1;
        window.drawable_size(drawable_w, drawable_h);
        glViewport(0, 0, drawable_w, drawable_h);

        glClearColor(0.11f, 0.23f, 0.34f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        window.swap_buffers();

        if (smoke_test) {
            running = false;
        }
    }

    const GLenum gl_err = glGetError();
    if (gl_err != GL_NO_ERROR) {
        std::fprintf(stderr, "[warn] GL error at shutdown: 0x%04X\n", static_cast<unsigned>(gl_err));
    }
    return 0;
}
