// OsakaSimulatorRecomp - Phase 7 playable SDL2/OpenGL 3.3 Core host
// Integrates Platform, Audio (25 WAVs), Render (room/Osaka/ending), Engine (camera/cloth/raycast),
// UI (BitmapFont/ConfigMenu/ScreenSaver), and Game (85-item inventory, Osaka FSM, TSU_HANTV, Ending).

#include "assets/bin_archive.h"
#include "assets/bin_manifest.h"
#include "audio/sound_manager.h"
#include "engine/camera.h"
#include "engine/cloth_dynamics.h"
#include "engine/raycast.h"
#include "game/ending_sequence.h"
#include "game/item_catalog.h"
#include "game/osaka_fsm.h"
#include "game/tsuhan_tv.h"
#include "hg/hg_loader.h"
#include "platform/clipper.h"
#include "platform/clock.h"
#include "platform/config.h"
#include "platform/input.h"
#include "platform/window.h"
#include "render/gl_loader.h"
#include "render/hg_renderer.h"
#include "ui/bitmap_font.h"
#include "ui/config_menu.h"
#include "ui/screen_saver.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr const char* kAppTitle = "Osaka Simulator - Recomp (Phase 7)";
constexpr const char* kAppVersion = "0.1.0-phase7";

void print_usage(const char* argv0) {
    std::printf(
        "Usage: %s [options]\n"
        "  --data-dir <dir>       Read-only game directory (default: \"Osaka Simulator FINAL\")\n"
        "  --save-dir <dir>       Writable save directory outside data-dir (default: \"build/user_save\")\n"
        "  --window-config <0..2> Override WindowConfig preset (0=640, 1=800, 2=1200/1280)\n"
        "  --window-mode <0..2>   Override WindowMode (0=Window&Clip, 1=Window, 2=Fullscreen)\n"
        "  --routine <id>         Start with a specific Osaka routine (e.g. chair, chairRide, kotatsu)\n"
        "  --time <day|evening|night> Override room time of day\n"
        "  --no-audio             Use Null audio backend\n"
        "  --smoke-test           Render 1 frame and exit without saving\n"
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
    fs::path save_dir = "build/user_save";
    std::string initial_routine;
    std::string override_time;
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
        } else if (std::strcmp(argv[i], "--save-dir") == 0 && i + 1 < argc) {
            save_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--routine") == 0 && i + 1 < argc) {
            initial_routine = argv[++i];
        } else if (std::strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
            override_time = argv[++i];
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

    if (osaka::game::is_path_inside_dir(save_dir, data_dir)) {
        std::fprintf(stderr,
                     "[error] --save-dir (%s) must be outside read-only --data-dir (%s)\n",
                     save_dir.string().c_str(),
                     data_dir.string().c_str());
        return 1;
    }

    // 1. Load tsu_han.cfg strictly read-only.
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

    // 2. Load read-only game archives.
    osaka::assets::BinArchive model00;
    osaka::assets::BinArchive model01;
    osaka::assets::BinArchive model02;
    osaka::assets::BinArchive model03;
    osaka::assets::BinArchive model04;
    osaka::assets::BinArchive anim00;
    osaka::assets::BinArchive anim01;
    osaka::assets::BinArchive anim02;
    osaka::assets::BinArchive anim03;
    osaka::assets::BinArchive clip_arch;

    if (!model00.load(data_dir, *osaka::assets::find_archive("model00"), &err) ||
        !model01.load(data_dir, *osaka::assets::find_archive("model01"), &err) ||
        !model02.load(data_dir, *osaka::assets::find_archive("model02"), &err) ||
        !model03.load(data_dir, *osaka::assets::find_archive("model03"), &err) ||
        !model04.load(data_dir, *osaka::assets::find_archive("model04"), &err) ||
        !anim00.load(data_dir, *osaka::assets::find_archive("animation00"), &err) ||
        !anim01.load(data_dir, *osaka::assets::find_archive("animation01"), &err) ||
        !anim02.load(data_dir, *osaka::assets::find_archive("animation02"), &err) ||
        !anim03.load(data_dir, *osaka::assets::find_archive("animation03"), &err)) {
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

    // 3. Parse Room, Cloth, UI, Audio, and initialize GameSession.
    osaka::hg::HgFile room_file;
    osaka::hg::HgFile cloth_file;
    if (!load_hg_entry(model00, "ROOM", room_file, err) ||
        !load_hg_entry(model04, "DYNAMICSCLOTHPINK", cloth_file, err)) {
        std::fprintf(stderr, "[error] %s\n", err.c_str());
        return 1;
    }

    osaka::render::HgSceneState room_state;
    room_state.init_from_file(std::move(room_file));
    room_state.update_world_matrices();

    osaka::engine::ClothSimulator cloth_sim;
    if (!cloth_file.geometries.empty() && !cloth_file.materials.empty()) {
        cloth_sim.init(cloth_file.geometries[0], cloth_file.materials[0]);
    }

    osaka::engine::RoomCamera camera;
    camera.set_mode(cfg.camera_mode ? osaka::engine::CameraMode::Auto
                                    : osaka::engine::CameraMode::Manual);

    osaka::game::GameSession session;
    if (!session.init(model01, model03, model04, anim00, anim01, anim03, &err)) {
        std::fprintf(stderr, "[error] GameSession::init failed: %s\n", err.c_str());
        return 1;
    }
    if (!session.load_progress(data_dir, save_dir, cfg, &camera, &err)) {
        std::fprintf(stderr, "[warn] Save load failed (%s); starting New Game\n", err.c_str());
        session.inventory().reset_new_game();
    }
    if (!initial_routine.empty()) {
        session.osaka().start_routine(initial_routine, nullptr);
    }
    if (override_time == "day") {
        session.room_time().set_time_of_day(osaka::game::TimeOfDay::Day);
    } else if (override_time == "evening") {
        session.room_time().set_time_of_day(osaka::game::TimeOfDay::Evening);
    } else if (override_time == "night") {
        session.room_time().set_time_of_day(osaka::game::TimeOfDay::Night);
    }
    session.room_time().apply_to_room(room_state);

    osaka::ui::BitmapFont font;
    if (!font.load_from_archive(texture_archives[0], &err)) {
        std::fprintf(stderr, "[warn] BitmapFont load failed: %s\n", err.c_str());
    }

    osaka::ui::ConfigMenuController config_menu;
    config_menu.init(model02, nullptr);
    config_menu.set_status(session.inventory().money(), session.inventory().collection_ratio());

    osaka::ui::ScreenSaverController screen_saver;
    screen_saver.init(model02, anim02, nullptr);
    screen_saver.set_idle_timeout(30.0f); // ScreenSaver_Update VA 0x00420CB0 (30000 ms)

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
    osaka::render::HgGpuModel endroll_gpu;
    osaka::render::HgGpuModel smoke_gpu;
    uint64_t gl_gen = 0;

    auto init_gpu_resources = [&]() -> bool {
        renderer.reset_gpu_handles();
        room_gpu.reset_gpu_handles();
        osaka_gpu.reset_gpu_handles();
        endroll_gpu.reset_gpu_handles();
        smoke_gpu.reset_gpu_handles();
        font.reset_gpu_handles();
        if (!osaka::gl::load(gl)) {
            return false;
        }
        if (!renderer.init(gl, &texture_archives, &err)) {
            std::fprintf(stderr, "[error] HgRenderer::init failed: %s\n", err.c_str());
            return false;
        }
        room_gpu.upload(gl, room_state);
        osaka_gpu.upload(gl, session.osaka().scene_state());
        session.inventory().apply_equipment_visuals(
            session.osaka().scene_state(), &osaka_gpu, session.osaka().face_index());
        endroll_gpu.upload(gl, session.ending().endroll_scene());
        smoke_gpu.upload(gl, session.ending().smoke_scene());
        if (font.is_loaded()) {
            font.init_gpu(gl, nullptr);
        }
        gl_gen = window.gl_context_generation();
        return true;
    };

    if (!init_gpu_resources()) {
        return 1;
    }

    osaka::render::LightParams light;
    light.mode = osaka::render::LightMode::Directional;
    light.direction = {0.4f, 0.7f, -0.6f};
    light.ambient = {0.45f, 0.45f, 0.48f};
    light.diffuse = {0.75f, 0.74f, 0.72f};

    std::printf(
        "[osaka-sim] Phase 7 ready | Yen:%d Items:%zu/%zu Time:%s\n"
        "  Keys: LMB=Click Osaka | T=Shop | Enter/Space=Buy | Backspace=CloseShop\n"
        "        O=Outfit | A=Accessory | N=NextRoutine | D=Day/Eve/Night | E=Ending\n"
        "        M/RMB=Menu | C=Camera | H=Hirahira | 1/2/3=Preset | F11=Fullscreen | ESC=Quit\n",
        session.inventory().money(),
        session.inventory().unlocked_count(),
        session.inventory().total_items(),
        session.room_time().label());

    osaka::platform::InputState input;
    osaka::platform::MonotonicClock clock;
    size_t manual_routine_idx = 0;

    bool running = true;
    while (running) {
        window.poll_events(input);
        const float dt = static_cast<float>(clock.tick(0.1));

        const bool had_input = input.mouse_pressed(osaka::platform::MouseButton::Left) ||
                               input.mouse_pressed(osaka::platform::MouseButton::Right) ||
                               input.mouse_dx() != 0 || input.mouse_dy() != 0 ||
                               input.wheel_y() != 0;
        if (had_input) {
            screen_saver.notify_activity();
        }

        if (input.quit_requested()) {
            running = false;
        }
        if (input.key_pressed(SDL_SCANCODE_ESCAPE)) {
            screen_saver.notify_activity();
            if (session.ending().is_active()) {
                session.ending().stop(&audio);
            } else if (session.shop().is_active()) {
                session.shop().dismiss_broadcast(&audio);
            } else if (config_menu.is_open()) {
                config_menu.close(&audio);
            } else {
                running = false;
            }
        }

        if (input.key_pressed(SDL_SCANCODE_F11)) {
            screen_saver.notify_activity();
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
                screen_saver.notify_activity();
                cfg.window_config = new_preset;
                if (window.reconfigure(cfg, load_mask_for_cfg(cfg), nullptr) &&
                    window.gl_context_generation() != gl_gen) {
                    init_gpu_resources();
                }
            }
        }

        if (input.key_pressed(SDL_SCANCODE_C)) {
            screen_saver.notify_activity();
            cfg.camera_mode = cfg.camera_mode ? 0 : 1;
            camera.set_mode(cfg.camera_mode ? osaka::engine::CameraMode::Auto
                                            : osaka::engine::CameraMode::Manual);
            audio.play("kettei");
        }
        if (input.key_pressed(SDL_SCANCODE_H)) {
            screen_saver.notify_activity();
            cfg.hirahira_mode = cfg.hirahira_mode ? 0 : 1;
            audio.play("kettei");
        }
        if (input.key_pressed(SDL_SCANCODE_D)) {
            screen_saver.notify_activity();
            const auto next_tod = static_cast<osaka::game::TimeOfDay>(
                (static_cast<int>(session.room_time().current()) + 1) % 3);
            session.room_time().set_time_of_day(next_tod);
            session.room_time().apply_to_room(room_state);
            audio.play("kettei");
        }
        if (input.key_pressed(SDL_SCANCODE_E)) {
            screen_saver.notify_activity();
            if (session.ending().is_active()) {
                session.ending().stop(&audio);
            } else {
                session.shop().dismiss_broadcast(nullptr);
                session.ending().start(&audio, nullptr);
            }
        }

        if (!session.ending().is_active()) {
            if (input.key_pressed(SDL_SCANCODE_M) ||
                (!config_menu.is_open() && !session.shop().is_active() &&
                 input.mouse_pressed(osaka::platform::MouseButton::Right))) {
                screen_saver.notify_activity();
                if (config_menu.is_open()) {
                    config_menu.close(&audio);
                } else {
                    config_menu.set_status(session.inventory().money(),
                                           session.inventory().collection_ratio());
                    config_menu.open(&audio);
                }
            }

            if (!config_menu.is_open()) {
                if (input.key_pressed(SDL_SCANCODE_T)) {
                    screen_saver.notify_activity();
                    if (!session.shop().is_active()) {
                        session.trigger_shop_broadcast(&audio);
                    }
                }
                if (session.shop().is_active()) {
                    if (input.key_pressed(SDL_SCANCODE_RETURN) ||
                        input.key_pressed(SDL_SCANCODE_SPACE)) {
                        screen_saver.notify_activity();
                        const auto res = session.shop().purchase_current_offer(
                            session.inventory(), &audio);
                        if (res == osaka::game::PurchaseResult::Ok ||
                            res == osaka::game::PurchaseResult::TriggeredEnding) {
                            config_menu.set_status(session.inventory().money(),
                                                   session.inventory().collection_ratio());
                            if (!smoke_test) {
                                session.save_progress(data_dir, save_dir, &camera, nullptr);
                            }
                        }
                    } else if (input.key_pressed(SDL_SCANCODE_BACKSPACE)) {
                        screen_saver.notify_activity();
                        session.shop().dismiss_broadcast(&audio);
                    }
                } else {
                    if (input.key_pressed(SDL_SCANCODE_O)) {
                        screen_saver.notify_activity();
                        session.inventory().cycle_owned_outfit();
                        session.inventory().apply_equipment_visuals(
                            session.osaka().scene_state(),
                            &osaka_gpu,
                            session.osaka().face_index());
                        audio.play("kettei");
                    }
                    if (input.key_pressed(SDL_SCANCODE_A)) {
                        screen_saver.notify_activity();
                        session.inventory().cycle_owned_accessory();
                        session.inventory().apply_equipment_visuals(
                            session.osaka().scene_state(),
                            &osaka_gpu,
                            session.osaka().face_index());
                        audio.play("kettei");
                    }
                    if (input.key_pressed(SDL_SCANCODE_N)) {
                        screen_saver.notify_activity();
                        const auto routines = osaka::game::osaka_routines();
                        manual_routine_idx = (manual_routine_idx + 1) % routines.size();
                        session.osaka().start_routine(routines[manual_routine_idx].id, &audio);
                    }
                }
            }
        }

        int draw_w = 1;
        int draw_h = 1;
        window.drawable_size(draw_w, draw_h);
        const float aspect = static_cast<float>(draw_w) / static_cast<float>(draw_h);

        if (config_menu.is_open() && !session.ending().is_active()) {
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
        } else if (!session.ending().is_active()) {
            if (camera.mode() == osaka::engine::CameraMode::Manual) {
                const float drag_dx = input.mouse_down(osaka::platform::MouseButton::Left)
                                          ? static_cast<float>(input.mouse_dx())
                                          : 0.0f;
                const float drag_dy = input.mouse_down(osaka::platform::MouseButton::Left)
                                          ? static_cast<float>(input.mouse_dy())
                                          : 0.0f;
                camera.apply_manual_input(drag_dx, drag_dy, static_cast<float>(input.wheel_y()));
            }

            // 3D raycast click on Osaka (koshi bounding sphere)
            if (!session.shop().is_active() &&
                input.mouse_pressed(osaka::platform::MouseButton::Left)) {
                const auto view_proj_pick = camera.view_proj_matrix(aspect);
                osaka::engine::Ray ray{};
                if (osaka::engine::screen_to_world_ray(static_cast<float>(input.mouse_x()),
                                                       static_cast<float>(input.mouse_y()),
                                                       static_cast<float>(draw_w),
                                                       static_cast<float>(draw_h),
                                                       view_proj_pick,
                                                       ray)) {
                    const auto koshi = session.osaka().koshi_world_position();
                    if (osaka::engine::intersect_ray_sphere(
                            ray, {koshi.x, koshi.y + 15.0f, koshi.z}, 110.0f, nullptr)) {
                        session.handle_osaka_click(&audio);
                        session.inventory().apply_equipment_visuals(
                            session.osaka().scene_state(),
                            &osaka_gpu,
                            session.osaka().face_index());
                    }
                }
            }
        }

        // Advance simulation
        session.update(dt, room_state, &audio);
        cloth_sim.step_unskinned(dt, cfg.hirahira_mode != 0);
        screen_saver.update(dt);

        const auto koshi = session.osaka().koshi_world_position();
        camera.update_auto({koshi.x, koshi.y + 15.0f, koshi.z}, 1450.0f, dt);

        // Render frame
        glViewport(0, 0, draw_w, draw_h);
        if (session.ending().is_active()) {
            glClearColor(0.05f, 0.06f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            const auto end_view = osaka::render::mat4_look_at_lh(
                {0.0f, 50.0f, -600.0f}, {0.0f, 50.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
            const auto end_proj = osaka::render::mat4_perspective_lh_gl(
                0.78539816f, aspect, 10.0f, 10000.0f);
            const auto end_vp = osaka::render::mat4_mul(end_view, end_proj);
            renderer.draw_scene(gl, session.ending().endroll_scene(), endroll_gpu, end_vp, light, false);
            renderer.draw_scene(gl, session.ending().smoke_scene(), smoke_gpu, end_vp, light, false);
        } else {
            glClearColor(0.55f, 0.72f, 0.88f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            const auto view_proj = camera.view_proj_matrix(aspect);
            renderer.draw_scene(gl, room_state, room_gpu, view_proj, light, false);
            renderer.draw_scene(
                gl, session.osaka().scene_state(), osaka_gpu, view_proj, light, false);
        }

        // HUD overlay
        if (font.is_loaded()) {
            const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            const float yellow[4] = {1.0f, 0.95f, 0.45f, 1.0f};
            if (session.ending().is_active()) {
                char end_hud[160]{};
                std::snprintf(end_hud,
                              sizeof(end_hud),
                              "ENDING ROLL  %.1fs / %.1fs\n[ESC] SKIP TO ROOM",
                              session.ending().elapsed_seconds(),
                              session.ending().total_duration_seconds());
                font.draw_text(gl, end_hud, 20.0f, 20.0f, 1.0f, draw_w, draw_h, yellow);
            } else if (config_menu.is_open()) {
                font.draw_text(gl,
                               config_menu.build_overlay_text(cfg),
                               24.0f,
                               24.0f,
                               1.0f,
                               draw_w,
                               draw_h,
                               white);
            } else if (session.shop().is_active()) {
                font.draw_text(gl,
                               session.shop().build_hud_text(session.inventory()),
                               20.0f,
                               20.0f,
                               1.0f,
                               draw_w,
                               draw_h,
                               yellow);
            } else {
                const auto* routine = session.osaka().current_routine();
                const auto* outfit = session.inventory().equipped_outfit();
                char hud[256]{};
                std::snprintf(hud,
                              sizeof(hud),
                              "YEN:%d  ITEMS:%zu/%zu  TIME:%s  CAM:%s\n"
                              "ACT:%s  OUTFIT:%s  [T]SHOP [O]OUTFIT [A]ACCE [M]MENU",
                              session.inventory().money(),
                              session.inventory().unlocked_count(),
                              session.inventory().total_items(),
                              session.room_time().label(),
                              cfg.camera_mode ? "AUTO" : "MAN",
                              routine ? routine->id : "idle",
                              outfit ? outfit->id : "default");
                font.draw_text(gl, hud, 16.0f, 16.0f, 1.0f, draw_w, draw_h, white);
            }
        }

        window.swap_buffers();
        if (smoke_test) {
            running = false;
        }
    }

    if (!smoke_test) {
        session.save_progress(data_dir, save_dir, &camera, nullptr);
    }

    session.ending().stop(&audio);
    font.destroy_gpu(gl);
    smoke_gpu.destroy(gl);
    endroll_gpu.destroy(gl);
    osaka_gpu.destroy(gl);
    room_gpu.destroy(gl);
    renderer.destroy(gl);
    return 0;
}
