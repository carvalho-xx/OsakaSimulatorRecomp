// OsakaSimulatorRecomp - Phase 6 integrated SDL2/OpenGL 3.3 Core host
// Wires Platform (cfg/dat/window/Clipper/input/clock), Audio (25 WAVs), Render (room + Osaka),
// Engine (RoomCamera Manual/Auto, Hirahira ClothSimulator, raycast), and UI (BitmapFont, ConfigMenu).

#include "assets/bin_archive.h"
#include "assets/bin_manifest.h"
#include "audio/sound_manager.h"
#include "engine/camera.h"
#include "engine/cloth_dynamics.h"
#include "engine/raycast.h"
#include "hg/hg_loader.h"
#include "platform/clipper.h"
#include "platform/clock.h"
#include "platform/config.h"
#include "platform/input.h"
#include "platform/save_data.h"
#include "platform/window.h"
#include "render/gl_loader.h"
#include "render/hg_renderer.h"
#include "ui/bitmap_font.h"
#include "ui/config_menu.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr const char* kAppTitle = "Osaka Simulator - Recomp (Phase 6)";
constexpr const char* kAppVersion = "0.1.0-phase6";

void print_usage(const char* argv0) {
    std::printf(
        "Usage: %s [options]\n"
        "  --data-dir <dir>       Read-only game directory (default: \"Osaka Simulator FINAL\")\n"
        "  --window-config <0..2> Override WindowConfig preset (0=640, 1=800, 2=1200/1280)\n"
        "  --window-mode <0..2>   Override WindowMode (0=Window&Clip, 1=Window, 2=Fullscreen)\n"
        "  --anim <key>           Initial animation from animation00.bin (default: OSAKACHAIR00)\n"
        "  --no-audio             Use Null audio backend\n"
        "  --smoke-test           Render 1 frame and exit\n"
        "  --version              Print build version and exit\n"
        "  --help                 Show this help message\n",
        argv0);
}

bool load_hg_entry(const osaka::assets::BinArchive& arch,
                   std::string_view key,
                   osaka::hg::HgFile& out,
                   std::string& err) {
    const auto bytes = arch.find(key);
    if (bytes.empty()) {
        err = "Asset not found: " + std::string(key);
        return false;
    }
    return osaka::hg::parse_hg_stream(bytes, out, 0xFFFFFFFFu, &err);
}

} // namespace

int main(int argc, char* argv[]) {
    fs::path data_dir = "Osaka Simulator FINAL";
    std::string initial_anim = "OSAKACHAIR00";
    int override_window_config = -1;
    int override_window_mode = -1;
    bool no_audio = false;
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
        } else if (std::strcmp(argv[i], "--no-audio") == 0) {
            no_audio = true;
        } else if (std::strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
            data_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--anim") == 0 && i + 1 < argc) {
            initial_anim = argv[++i];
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

    // 1. Load tsu_han.cfg and tsu_han.dat strictly read-only.
    osaka::platform::AppConfig cfg = osaka::platform::AppConfig::defaults();
    std::string err;
    const fs::path cfg_path = data_dir / "tsu_han.cfg";
    if (fs::exists(cfg_path)) {
        osaka::platform::load_cfg_file(cfg_path, cfg, nullptr);
    }
    if (override_window_config >= 0 && override_window_config <= 2) {
        cfg.window_config = override_window_config;
    }
    if (override_window_mode >= 0 && override_window_mode <= 2) {
        cfg.window_mode = override_window_mode;
    }

    osaka::platform::SaveData save{};
    size_t unlocked_count = 0;
    const fs::path dat_path = data_dir / "tsu_han.dat";
    if (fs::exists(dat_path) && osaka::platform::load_dat_file(dat_path, save, nullptr)) {
        for (const auto& it : save.items) {
            if (it.count > 0) {
                ++unlocked_count;
            }
        }
    }

    // 2. Load read-only game archives (models, textures, animations, clipper).
    osaka::assets::BinArchive model00;
    osaka::assets::BinArchive model02;
    osaka::assets::BinArchive model04;
    osaka::assets::BinArchive anim00;
    osaka::assets::BinArchive clip_arch;
    if (!model00.load(data_dir, *osaka::assets::find_archive("model00"), &err) ||
        !model02.load(data_dir, *osaka::assets::find_archive("model02"), &err) ||
        !model04.load(data_dir, *osaka::assets::find_archive("model04"), &err) ||
        !anim00.load(data_dir, *osaka::assets::find_archive("animation00"), &err)) {
        std::fprintf(stderr, "[error] Failed to load model/animation archives: %s\n", err.c_str());
        return 1;
    }
    const bool has_clip_arch =
        clip_arch.load(data_dir, *osaka::assets::find_archive("clipper00"), nullptr);

    std::vector<osaka::assets::BinArchive> texture_archives;
    texture_archives.reserve(5);
    for (const char* tid : {"texture00", "texture01", "texture02", "texture03", "texture04"}) {
        osaka::assets::BinArchive ta;
        if (!ta.load(data_dir, *osaka::assets::find_archive(tid), &err)) {
            std::fprintf(stderr, "[error] %s\n", err.c_str());
            return 1;
        }
        texture_archives.push_back(std::move(ta));
    }

    // 3. Parse Room, Osaka, Cloth dynamics, ConfigMenu, BitmapFont, and Audio.
    osaka::hg::HgFile room_file;
    osaka::hg::HgFile osaka_file;
    osaka::hg::HgFile cloth_file;
    osaka::hg::HgFile anim_file;
    if (!load_hg_entry(model00, "ROOM", room_file, err) ||
        !load_hg_entry(model04, "OSAKA", osaka_file, err) ||
        !load_hg_entry(model04, "DYNAMICSCLOTHPINK", cloth_file, err) ||
        !load_hg_entry(anim00, initial_anim, anim_file, err)) {
        std::fprintf(stderr, "[error] %s\n", err.c_str());
        return 1;
    }

    osaka::render::HgSceneState room_state;
    room_state.init_from_file(std::move(room_file));
    room_state.set_node_visible_override("skyCilinderDay", true);
    room_state.set_node_visible_override("room_mado1_Day", true);
    room_state.set_node_visible_override("skyCilinderEvening", false);
    room_state.set_node_visible_override("room_mado2_evening", false);
    room_state.set_node_visible_override("skyCilinderNight", false);
    room_state.set_node_visible_override("room_mado0_Night", false);
    room_state.update_world_matrices();

    osaka::render::HgSceneState osaka_state;
    osaka_state.init_from_file(std::move(osaka_file));
    osaka_state.set_node_rest_scale("osakaRoot", 16.66f, 16.66f, 16.66f);
    osaka_state.set_node_visible_override("headAcce", false);
    osaka_state.update_world_matrices();

    osaka::engine::ClothSimulator cloth_sim;
    if (!cloth_file.geometries.empty() && !cloth_file.materials.empty()) {
        cloth_sim.init(cloth_file.geometries[0], cloth_file.materials[0]);
    }

    osaka::ui::BitmapFont font;
    if (!font.load_from_archive(texture_archives[0], &err)) {
        std::fprintf(stderr, "[warn] BitmapFont load failed: %s\n", err.c_str());
    }

    osaka::ui::ConfigMenuController config_menu;
    config_menu.init(model02, nullptr);
    const float coll_ratio =
        save.items.empty() ? 0.0f
                           : (static_cast<float>(unlocked_count) / static_cast<float>(save.items.size()));
    config_menu.set_status(save.money, coll_ratio);

    osaka::audio::SoundManager audio;
    const auto audio_backend =
        no_audio ? osaka::audio::AudioBackend::Null : osaka::audio::AudioBackend::Sdl2;
    if (!audio.init(data_dir, cfg, audio_backend, &err)) {
        std::fprintf(stderr, "[warn] Audio fallback to Null (%s)\n", err.c_str());
        audio.init(data_dir, cfg, osaka::audio::AudioBackend::Null, nullptr);
    }

    // 4. Create SDL2 + OpenGL 3.3 window with Clipper support.
    osaka::platform::ClipperMask clipper_mask;
    auto load_mask_for_cfg = [&](const osaka::platform::AppConfig& c)
        -> const osaka::platform::ClipperMask* {
        if (!c.is_clipper_mode() || !has_clip_arch) {
            return nullptr;
        }
        if (osaka::platform::load_clipper_mask(clip_arch,
                                               static_cast<uint32_t>(c.window_width()),
                                               static_cast<uint32_t>(c.window_height()),
                                               clipper_mask,
                                               nullptr)) {
            return &clipper_mask;
        }
        return nullptr;
    };

    osaka::platform::PlatformWindow window;
    window.set_drag_mode(osaka::platform::WindowDragMode::ClipperBorder);
    if (!window.create(cfg, kAppTitle, load_mask_for_cfg(cfg), &err)) {
        std::fprintf(stderr, "[error] %s\n", err.c_str());
        return 1;
    }

    osaka::gl::Functions gl{};
    osaka::render::HgRenderer renderer;
    osaka::render::HgGpuModel room_gpu;
    osaka::render::HgGpuModel osaka_gpu;
    uint64_t gl_gen = 0;

    auto init_gpu_resources = [&]() -> bool {
        renderer.reset_gpu_handles();
        room_gpu.reset_gpu_handles();
        osaka_gpu.reset_gpu_handles();
        font.reset_gpu_handles();
        if (!osaka::gl::load(gl)) {
            return false;
        }
        if (!renderer.init(gl, &texture_archives, &err)) {
            std::fprintf(stderr, "[error] HgRenderer::init failed: %s\n", err.c_str());
            return false;
        }
        room_gpu.upload(gl, room_state);
        osaka_gpu.upload(gl, osaka_state);
        osaka_gpu.set_texture_override("osaka_face", "OSAKA_FACE_1.tga");
        if (font.is_loaded()) {
            font.init_gpu(gl, nullptr);
        }
        gl_gen = window.gl_context_generation();
        return true;
    };

    if (!init_gpu_resources()) {
        return 1;
    }

    osaka::engine::RoomCamera camera;
    camera.load_from_save(save);
    camera.set_mode(cfg.camera_mode ? osaka::engine::CameraMode::Auto
                                    : osaka::engine::CameraMode::Manual);

    osaka::render::LightParams light;
    light.mode = osaka::render::LightMode::Directional;
    light.direction = {0.4f, 0.7f, -0.6f};
    light.ambient = {0.45f, 0.45f, 0.48f};
    light.diffuse = {0.75f, 0.74f, 0.72f};

    std::printf("[osaka-sim] Phase 6 ready | Keys: M/RMB=ConfigMenu | C=Camera(Auto/Manual) | "
                "H=Hirahira | 1/2/3=Preset | F11=Fullscreen | ESC=Quit\n");

    osaka::platform::InputState input;
    osaka::platform::MonotonicClock clock;
    float anim_frame = 0.0f;
    float anim_dur = 0.0f;
    for (const auto& c : anim_file.anim_curves) {
        anim_dur = std::max(anim_dur, c.total_duration());
    }

    bool running = true;
    while (running) {
        window.poll_events(input);
        const float dt = static_cast<float>(clock.tick(0.1));

        if (input.quit_requested() || input.key_pressed(SDL_SCANCODE_ESCAPE)) {
            running = false;
        }
        if (input.key_pressed(SDL_SCANCODE_C)) {
            cfg.camera_mode = cfg.camera_mode ? 0 : 1;
            camera.set_mode(cfg.camera_mode ? osaka::engine::CameraMode::Auto
                                            : osaka::engine::CameraMode::Manual);
            audio.play("kettei");
        }
        if (input.key_pressed(SDL_SCANCODE_H)) {
            cfg.hirahira_mode = cfg.hirahira_mode ? 0 : 1;
            audio.play("kettei");
        }
        if (input.key_pressed(SDL_SCANCODE_M) ||
            (!config_menu.is_open() && input.mouse_pressed(osaka::platform::MouseButton::Right))) {
            if (config_menu.is_open()) {
                config_menu.close(&audio);
            } else {
                config_menu.open(&audio);
            }
        }
        if (input.key_pressed(SDL_SCANCODE_F11)) {
            if (window.set_fullscreen(!window.is_fullscreen(), nullptr) &&
                window.gl_context_generation() != gl_gen) {
                init_gpu_resources();
            }
        }
        if (!window.is_fullscreen()) {
            int32_t new_preset = -1;
            if (input.key_pressed(SDL_SCANCODE_1)) new_preset = 0;
            if (input.key_pressed(SDL_SCANCODE_2)) new_preset = 1;
            if (input.key_pressed(SDL_SCANCODE_3)) new_preset = 2;
            if (new_preset >= 0) {
                cfg.window_config = new_preset;
                if (window.reconfigure(cfg, load_mask_for_cfg(cfg), nullptr) &&
                    window.gl_context_generation() != gl_gen) {
                    init_gpu_resources();
                }
            }
        }

        int draw_w = 1;
        int draw_h = 1;
        window.drawable_size(draw_w, draw_h);

        if (config_menu.is_open()) {
            const auto action = config_menu.handle_click(
                static_cast<float>(input.mouse_x()),
                static_cast<float>(input.mouse_y()),
                draw_w,
                draw_h,
                input.mouse_pressed(osaka::platform::MouseButton::Left),
                input.mouse_pressed(osaka::platform::MouseButton::Right),
                cfg,
                &audio);
            if (action == osaka::ui::ConfigMenuAction::RequestExit) {
                running = false;
            } else if (action == osaka::ui::ConfigMenuAction::ConfigChanged) {
                camera.set_mode(cfg.camera_mode ? osaka::engine::CameraMode::Auto
                                                : osaka::engine::CameraMode::Manual);
                audio.set_enabled(cfg.sound_mode != 0);
            }
        } else if (camera.mode() == osaka::engine::CameraMode::Manual) {
            const float drag_dx = input.mouse_down(osaka::platform::MouseButton::Left)
                                      ? static_cast<float>(input.mouse_dx())
                                      : 0.0f;
            const float drag_dy = input.mouse_down(osaka::platform::MouseButton::Left)
                                      ? static_cast<float>(input.mouse_dy())
                                      : 0.0f;
            camera.apply_manual_input(drag_dx, drag_dy, static_cast<float>(input.wheel_y()));
        }

        anim_frame += dt * 30.0f;
        if (anim_dur > 0.0f && anim_frame >= anim_dur) {
            anim_frame = std::fmod(anim_frame, anim_dur);
        }

        osaka_state.reset_to_rest_pose();
        osaka_state.apply_animation(anim_file, anim_frame, true);
        osaka_state.update_world_matrices();
        const auto koshi = osaka_state.node_world_position("koshi");
        osaka_state.set_node_current_translation("maruKage", koshi.x, 1.0f, koshi.z);
        osaka_state.update_world_matrices();

        cloth_sim.step_unskinned(dt, cfg.hirahira_mode != 0);
        camera.update_auto({koshi.x, koshi.y + 15.0f, koshi.z}, 1450.0f, dt);

        glViewport(0, 0, draw_w, draw_h);
        glClearColor(0.55f, 0.72f, 0.88f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const float aspect = static_cast<float>(draw_w) / static_cast<float>(draw_h);
        const auto view_proj = camera.view_proj_matrix(aspect);
        renderer.draw_scene(gl, room_state, room_gpu, view_proj, light, false);
        renderer.draw_scene(gl, osaka_state, osaka_gpu, view_proj, light, false);

        if (font.is_loaded()) {
            const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            if (config_menu.is_open()) {
                font.draw_text(gl, config_menu.build_overlay_text(cfg), 24.0f, 24.0f, 1.0f,
                               draw_w, draw_h, white);
            } else {
                char hud[160]{};
                std::snprintf(hud, sizeof(hud), "CAM:%s  HIRAHIRA:%s  SND:%s",
                              cfg.camera_mode ? "AUTO" : "MAN",
                              cfg.hirahira_mode ? "ON" : "OFF",
                              cfg.sound_mode ? "ON" : "OFF");
                font.draw_text(gl, hud, 16.0f, 16.0f, 1.0f, draw_w, draw_h, white);
            }
        }

        window.swap_buffers();
        if (smoke_test) {
            running = false;
        }
    }

    font.destroy_gpu(gl);
    osaka_gpu.destroy(gl);
    room_gpu.destroy(gl);
    renderer.destroy(gl);
    return 0;
}
