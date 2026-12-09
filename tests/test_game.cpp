#include "assets/bin_archive.h"
#include "assets/bin_manifest.h"
#include "audio/sound_manager.h"
#include "engine/camera.h"
#include "game/ending_sequence.h"
#include "game/item_catalog.h"
#include "game/osaka_fsm.h"
#include "game/room_props.h"
#include "game/tsuhan_tv.h"
#include "hg/hg_loader.h"
#include "platform/config.h"
#include "platform/save_data.h"
#include "render/hg_renderer.h"
#include "ui/config_menu.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <random>
#include <string>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "[FAIL] %s\n", msg);
        ++g_failures;
    }
}

bool vec3_finite(const osaka::render::Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

void test_catalog_and_inventory_unit() {
    const auto cat = osaka::game::item_catalog();
    check(cat.size() == 85u, "item_catalog has exactly 85 items");

    // Verify strictly ascending alphabetical order matching tsu_han.dat.
    bool sorted = true;
    for (size_t i = 1; i < cat.size(); ++i) {
        if (std::string_view(cat[i - 1].id) >= std::string_view(cat[i].id)) {
            sorted = false;
            break;
        }
    }
    check(sorted, "item_catalog is strictly alphabetically sorted");

    const auto* ending = osaka::game::find_item_def("ending");
    check(ending != nullptr && ending->category == osaka::game::ItemCategory::Ending,
          "ending item exists with ItemCategory::Ending");

    // New Game & SaveData round-trip.
    osaka::game::InventoryState inv;
    inv.reset_new_game();
    check(inv.total_items() == 85u, "InventoryState has 85 slots");
    check(inv.is_owned("clothDefault"), "clothDefault owned on New Game");
    check(!inv.is_owned("ending"), "ending not owned on New Game");

    inv.set_money(12345);
    inv.unlock("nekoMimi");
    osaka::platform::SaveData save{};
    inv.store_to_save(save);
    check(save.items.size() == 85u, "SaveData serialized 85 items");
    check(save.money == 12345, "SaveData serialized money");

    osaka::game::InventoryState reloaded;
    reloaded.load_from_save(save);
    check(reloaded.money() == 12345, "reloaded money matches");
    check(reloaded.is_owned("nekoMimi"), "reloaded nekoMimi owned");
    check(reloaded.unlocked_count() == inv.unlocked_count(), "reloaded unlock count matches");

    // 4x RoomItem weighting (VA 0x004452F0):
    // Leave only 1 RoomItem ("bodyBlade") and 1 Outfit ("clothAzmanga") + "ending" unowned.
    osaka::game::InventoryState weighted;
    for (const auto& def : cat) {
        weighted.set_owned(def.id, true);
    }
    weighted.set_owned("bodyBlade", false);
    weighted.set_owned("clothAzmanga", false);
    weighted.set_owned("ending", false);
    weighted.set_money(50000);

    std::mt19937 rng(42u);
    int room_picks = 0;
    int outfit_picks = 0;
    constexpr int kTrials = 4000;
    for (int i = 0; i < kTrials; ++i) {
        const auto* offer = weighted.pick_next_shop_offer(rng);
        check(offer != nullptr, "weighted offer non-null");
        if (offer && std::string_view(offer->id) == "bodyBlade") {
            ++room_picks;
        } else if (offer && std::string_view(offer->id) == "clothAzmanga") {
            ++outfit_picks;
        }
    }
    const double room_ratio = static_cast<double>(room_picks) / static_cast<double>(kTrials);
    check(room_picks + outfit_picks == kTrials, "only the 2 non-ending unowned items were picked");
    check(room_ratio > 0.72 && room_ratio < 0.88,
          "RoomItem receives ~4x weight (80% vs 20%) in pick_next_shop_offer");

    // Ending trigger: when all 84 other items are owned, pick_next_shop_offer MUST return "ending".
    weighted.set_owned("bodyBlade", true);
    weighted.set_owned("clothAzmanga", true);
    weighted.set_money(0);
    const auto* end_offer = weighted.pick_next_shop_offer(rng);
    check(end_offer != nullptr && std::string_view(end_offer->id) == "ending",
          "pick_next_shop_offer returns ending when 84/84 other items are owned");

    weighted.set_owned("ending", true);
    check(weighted.pick_next_shop_offer(rng) == nullptr,
          "pick_next_shop_offer returns nullptr when 85/85 items are owned");

    // Outfit & accessory cycling.
    inv.unlock("clothAzmanga");
    const auto* o1 = inv.cycle_owned_outfit();
    check(o1 != nullptr && inv.is_owned(o1->id), "cycle_owned_outfit selects owned outfit");
    const auto* a1 = inv.cycle_owned_accessory();
    check(a1 == nullptr || inv.is_owned(a1->id), "cycle_owned_accessory selects owned or none");
}

void test_shop_and_time_unit() {
    osaka::game::InventoryState inv;
    inv.reset_new_game();
    inv.set_money(500);

    osaka::game::TsuHanTVController shop;
    shop.init_headless();
    shop.set_auto_broadcast(false);
    shop.set_yen_per_second(100.0f);

    std::mt19937 rng(7u);
    // Passive yen accrual while inactive.
    shop.update(2.0f, inv, rng, nullptr);
    check(inv.money() == 700, "passive yen accrual adds 200 yen over 2s");

    // Broadcast + insufficient funds check + TsuHanTV_HitTestBuyButton (VA 0x00426860).
    const auto* chair = osaka::game::find_item_def("chair");
    check(chair != nullptr, "chair item exists");
    inv.set_owned("chair", false);
    check(shop.start_broadcast(chair, inv.money(), nullptr), "start_broadcast succeeds");
    check(shop.state() == osaka::game::ShopState::Broadcasting, "shop state is Broadcasting");
    // At 640x640, tv_x=+15000, tv_y=-4000, tv_scale=1.0:
    // Screen center (320, 320) -> local_x = -15000 (in [-32000,0)), local_y = +4000 (in [0,24000)) -> HIT!
    check(shop.hit_test_buy_button(320.0f, 320.0f, 640, 640),
          "TsuHanTV_HitTestBuyButton hits center of TV screen at 640x640");
    check(!shop.hit_test_buy_button(620.0f, 620.0f, 640, 640),
          "TsuHanTV_HitTestBuyButton misses outside bottom-right corner at 640x640");
    check(shop.hit_test_buy_button(600.0f, 600.0f, 1200, 1200),
          "TsuHanTV_HitTestBuyButton scales cleanly to 1200x1200");
    check(shop.purchase_current_offer(inv, nullptr) == osaka::game::PurchaseResult::InsufficientFunds,
          "purchase fails with InsufficientFunds when money < price");
    check(!inv.is_owned("chair"), "chair remains unowned after failed purchase");

    // Sufficient funds purchase + money dial roll + closing transition.
    inv.set_money(chair->price + 1000);
    const auto res = shop.purchase_current_offer(inv, nullptr);
    check(res == osaka::game::PurchaseResult::Ok, "purchase succeeds with sufficient yen");
    check(inv.is_owned("chair"), "chair unlocked after purchase");
    check(inv.money() == 1000, "exact price deducted from inventory");
    check(shop.state() == osaka::game::ShopState::RollingMoney,
          "shop transitions to RollingMoney after purchase");

    for (int i = 0; i < 120 && shop.state() != osaka::game::ShopState::Inactive; ++i) {
        shop.update(0.05f, inv, rng, nullptr);
    }
    check(shop.state() == osaka::game::ShopState::Inactive,
          "shop completes RollingMoney -> Closing -> Inactive");
    check(shop.displayed_money() == 1000, "displayed_money settles at 1000");

    // Purchasing "ending" sets ending_requested flag once.
    const auto* ending = osaka::game::find_item_def("ending");
    inv.set_money(ending->price + 500);
    check(shop.start_broadcast(ending, inv.money(), nullptr), "start ending broadcast");
    check(shop.is_ending_offer(), "shop recognizes ending offer");
    check(shop.purchase_current_offer(inv, nullptr) == osaka::game::PurchaseResult::TriggeredEnding,
          "purchasing ending returns TriggeredEnding");
    check(shop.consume_ending_requested(), "consume_ending_requested returns true once");
    check(!shop.consume_ending_requested(), "consume_ending_requested resets after consumption");

    // Dismiss broadcast.
    shop.dismiss_broadcast(nullptr);
    check(!shop.is_active(), "dismiss_broadcast returns shop to Inactive");

    // RoomTimeController classification (VA 0x0045B5F0).
    for (int h = 0; h < 24; ++h) {
        const auto tod = osaka::game::RoomTimeController::classify_hour(h);
        if (h >= 7 && h < 16) {
            check(tod == osaka::game::TimeOfDay::Day, "07..15 classified as Day");
        } else if (h >= 16 && h < 18) {
            check(tod == osaka::game::TimeOfDay::Evening, "16..17 classified as Evening");
        } else {
            check(tod == osaka::game::TimeOfDay::Night, "18..06 classified as Night");
        }
    }

    // Path guard check.
    check(osaka::game::is_path_inside_dir("/tmp/orig/sub", "/tmp/orig"),
          "subdirectory detected inside forbidden data_dir");
    check(osaka::game::is_path_inside_dir("/tmp/orig", "/tmp/orig"),
          "exact forbidden data_dir detected");
    check(!osaka::game::is_path_inside_dir("/tmp/orig_save", "/tmp/orig"),
          "sibling directory allowed outside forbidden data_dir");
}

void test_full_loop_with_assets(const fs::path& data_dir, const fs::path& tmp_dir) {
    osaka::assets::BinArchive model00, model01, model02, model03, model04;
    osaka::assets::BinArchive anim00, anim01, anim03;
    std::string err;

    check(model00.load(data_dir, *osaka::assets::find_archive("model00"), &err), "load model00");
    check(model01.load(data_dir, *osaka::assets::find_archive("model01"), &err), "load model01");
    check(model02.load(data_dir, *osaka::assets::find_archive("model02"), &err), "load model02");
    check(model03.load(data_dir, *osaka::assets::find_archive("model03"), &err), "load model03");
    check(model04.load(data_dir, *osaka::assets::find_archive("model04"), &err), "load model04");
    check(anim00.load(data_dir, *osaka::assets::find_archive("animation00"), &err), "load anim00");
    check(anim01.load(data_dir, *osaka::assets::find_archive("animation01"), &err), "load anim01");
    check(anim03.load(data_dir, *osaka::assets::find_archive("animation03"), &err), "load anim03");

    osaka::hg::HgFile room_file;
    check(osaka::hg::parse_hg_stream(model00.find("ROOM"), room_file, 0xFFFFFFFFu, &err),
          "parse ROOM.hgm");
    osaka::render::HgSceneState room_scene;
    room_scene.init_from_file(std::move(room_file));

    // Clean temporary save dir.
    std::error_code ec;
    fs::remove_all(tmp_dir, ec);
    fs::create_directories(tmp_dir, ec);

    osaka::platform::AppConfig cfg = osaka::platform::AppConfig::defaults();
    osaka::audio::SoundManager audio;
    check(audio.init(data_dir, cfg, osaka::audio::AudioBackend::Null, &err),
          "init SoundManager (Null)");

    osaka::game::GameSession session;
    session.seed_rng(1337u);
    check(session.init(model01, model03, model04, anim00, anim01, anim03, &err),
          "GameSession::init succeeds with original archives");

    // Load original tsu_han.dat read-only and verify 1-to-1 parity with 85-item catalog.
    osaka::platform::SaveData orig_dat{};
    check(osaka::platform::load_dat_file(data_dir / "tsu_han.dat", orig_dat, &err),
          "load original tsu_han.dat");
    check(orig_dat.items.size() == 85u, "original tsu_han.dat has 85 items");
    const auto cat = osaka::game::item_catalog();
    bool ids_match = (orig_dat.items.size() == cat.size());
    for (size_t i = 0; i < cat.size() && ids_match; ++i) {
        if (orig_dat.items[i].name != cat[i].id) {
            ids_match = false;
        }
    }
    check(ids_match, "all 85 item_catalog IDs match original tsu_han.dat 1-to-1 in exact order");

    osaka::engine::RoomCamera camera;
    check(session.load_progress(data_dir, tmp_dir, cfg, &camera, &err),
          "load_progress reads original tsu_han.dat when save_dir has no save yet");
    check(session.inventory().money() == 7940, "loaded original money == 7940");
    check(session.inventory().unlocked_count() == 19u, "loaded original unlocked_count == 19");

    // Verify all 35 cataloged accessory nodes exist verbatim inside OSAKA.hgm.
    size_t acce_checked = 0;
    bool all_acce_nodes_exist = true;
    for (const auto& def : cat) {
        if (def.accessory_node != nullptr) {
            ++acce_checked;
            if (session.osaka().scene_state().find_node(def.accessory_node) < 0) {
                std::fprintf(stderr, "Missing OSAKA.hgm node for %s: %s\n", def.id, def.accessory_node);
                all_acce_nodes_exist = false;
            }
        }
    }
    check(acce_checked >= 35u && all_acce_nodes_exist,
          "all 35 cataloged accessory nodes exist verbatim in OSAKA.hgm");

    // Verify RoomPropsManager loads all 23 room props + 10 outfit meshes and animates cleanly.
    osaka::game::RoomPropsManager props;
    check(props.init(model00, model04, &err), "RoomPropsManager::init loads all props & outfits");
    check(props.loaded_prop_count() >= 23u, "RoomPropsManager loaded >= 23 room props");
    check(props.loaded_outfit_mesh_count() == 10u, "RoomPropsManager loaded all 10 model04 outfits");
    props.update(session.inventory(), session.osaka());
    check(props.visible_prop_count() >= 4u, "owned furniture props are visible in room");
    check(props.find_prop("chair") != nullptr && props.find_prop("chair")->visible_now,
          "owned chair prop is visible");

    // Verify ConfigMenu extracts exact hitboxes from CONFIGMENU.hgm nodes (e.g. ok0 at x=+124, z=+136).
    osaka::ui::ConfigMenuController cfg_menu;
    check(cfg_menu.init(model02, &err), "ConfigMenuController::init loads CONFIGMENU.hgm");
    const auto& ok_r = cfg_menu.close_button_rect();
    check(ok_r.contains(124.0f, 136.0f), "ConfigMenu ok0 hitbox matches CONFIGMENU.hgm node (124,136)");
    const auto& quit_r = cfg_menu.exit_button_rect();
    check(quit_r.contains(8.0f, 136.0f), "ConfigMenu quit0 hitbox matches CONFIGMENU.hgm node (8,136)");
    const auto& init_r = cfg_menu.clear_button_rect();
    check(init_r.contains(-108.0f, 136.0f),
          "ConfigMenu initialize0 hitbox matches CONFIGMENU.hgm node (-108,136)");

    // Verify strict write guard against data_dir.
    check(!session.save_progress(data_dir, data_dir, &camera, &err),
          "save_progress refuses writing directly into data_dir");
    check(!session.save_progress(data_dir, data_dir / "subdir", &camera, &err),
          "save_progress refuses writing into subdirectory of data_dir");

    // Step Osaka FSM through full Enter -> Loop -> Exit cycles.
    session.shop().set_auto_broadcast(false);
    check(session.osaka().start_routine("chair", &audio), "start chair routine");
    bool saw_enter = (session.osaka().current_phase() == osaka::game::RoutinePhase::Enter);
    bool saw_loop = false;
    bool saw_exit = false;
    bool all_koshi_finite = true;
    for (int i = 0; i < 4000 && session.osaka().completed_routines() < 1u; ++i) {
        session.update(0.05f, room_scene, &audio);
        if (session.osaka().current_phase() == osaka::game::RoutinePhase::Loop) {
            saw_loop = true;
        } else if (session.osaka().current_phase() == osaka::game::RoutinePhase::Exit) {
            saw_exit = true;
        }
        if (!vec3_finite(session.osaka().koshi_world_position())) {
            all_koshi_finite = false;
            break;
        }
    }
    check(saw_enter && saw_loop && saw_exit, "chair routine visited Enter -> Loop -> Exit phases");
    check(all_koshi_finite, "koshi world position remains finite throughout chair routine");
    check(session.osaka().completed_routines() >= 1u,
          "Osaka FSM completed at least 1 full Enter->Loop->Exit routine");

    // Click interaction awards +100 yen and updates face.
    const int32_t yen_before_click = session.inventory().money();
    session.handle_osaka_click(&audio);
    check(session.inventory().money() == yen_before_click + 100,
          "handle_osaka_click awards +100 yen");

    // Trigger TSU_HANTV broadcast, verify Osaka pauses, purchase item, save to tmp_dir, reload.
    check(session.trigger_shop_broadcast(&audio), "trigger_shop_broadcast opens offer");
    check(session.shop().is_active(), "shop is active after trigger");
    const auto* offered = session.shop().current_offer();
    check(offered != nullptr, "active shop offer is non-null");
    const float frame_before_pause = session.osaka().current_anim_frame();
    session.update(0.1f, room_scene, &audio);
    check(session.osaka().current_anim_frame() == frame_before_pause,
          "Osaka FSM pauses while TSU_HANTV broadcast is active");

    if (offered) {
        session.inventory().set_money(offered->price + 2000);
        const auto buy_res = session.shop().purchase_current_offer(session.inventory(), &audio);
        check(buy_res == osaka::game::PurchaseResult::Ok, "purchased active TSU_HANTV offer");
        check(session.inventory().is_owned(offered->id), "purchased item unlocked in inventory");
        check(session.inventory().money() == 2000, "remaining money is 2000 after purchase");

        check(session.save_progress(data_dir, tmp_dir, &camera, &err),
              "save_progress writes updated tsu_han.dat into tmp_dir");
        check(fs::exists(tmp_dir / "tsu_han.dat"), "tmp_dir/tsu_han.dat created");

        osaka::game::GameSession reloaded_session;
        check(reloaded_session.load_progress(data_dir, tmp_dir, cfg, nullptr, &err),
              "reload saved progress from tmp_dir");
        check(reloaded_session.inventory().is_owned(offered->id),
              "reloaded save preserves unlocked item");
        check(reloaded_session.inventory().money() == 2000,
              "reloaded save preserves updated money");
    }

    // Dismiss/settle shop, then unlock all 84 non-ending items and trigger Ending Sequence.
    session.shop().dismiss_broadcast(nullptr);
    for (const auto& def : cat) {
        session.inventory().set_owned(def.id, def.category != osaka::game::ItemCategory::Ending);
    }
    session.inventory().set_money(10000);

    check(session.trigger_shop_broadcast(&audio), "trigger ending shop broadcast");
    check(session.shop().is_ending_offer(), "shop broadcast is ending offer when 84/84 owned");
    check(session.shop().current_offer() != nullptr &&
              std::string_view(session.shop().current_offer()->id) == "ending",
          "shop offer ID is 'ending'");

    const auto end_buy = session.shop().purchase_current_offer(session.inventory(), &audio);
    check(end_buy == osaka::game::PurchaseResult::TriggeredEnding,
          "purchasing 'ending' returns TriggeredEnding");

    // Next session.update() starts EndingSequence & loads ed_mix_master.wav from sound01.bin.
    session.update(1.0f / 30.0f, room_scene, &audio);
    check(session.ending().is_active(), "EndingSequence automatically activates after purchase");
    check(audio.is_ending_loaded(), "ed_mix_master.wav loaded on demand from sound01.bin");

    for (int i = 0; i < 30; ++i) {
        session.update(1.0f / 30.0f, room_scene, &audio);
    }
    check(session.ending().elapsed_seconds() > 0.5f, "EndingSequence advances elapsed time");

    session.ending().stop(&audio);
    check(!session.ending().is_active(), "EndingSequence stops cleanly");
    check(!audio.is_ending_loaded(), "ed_mix_master.wav unloaded on EndingSequence::stop");

    // Verify ClearMode=1 resets progress cleanly.
    cfg.clear_mode = 1;
    check(session.load_progress(data_dir, tmp_dir, cfg, nullptr, &err),
          "load_progress with ClearMode=1 succeeds");
    check(!session.inventory().is_owned("ending"), "ClearMode=1 clears ending unlock");
    check(session.inventory().unlocked_count() < 10u, "ClearMode=1 resets to starter items");
}

} // namespace

int main(int argc, char* argv[]) {
    fs::path data_dir;
    fs::path tmp_dir;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
            data_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--tmp-dir") == 0 && i + 1 < argc) {
            tmp_dir = argv[++i];
        }
    }

    if (data_dir.empty()) {
        test_catalog_and_inventory_unit();
        test_shop_and_time_unit();
    } else {
        if (tmp_dir.empty()) {
            tmp_dir = fs::temp_directory_path() / "osaka_test_game_tmp";
        }
        test_full_loop_with_assets(data_dir, tmp_dir);
    }

    if (g_failures > 0) {
        std::fprintf(stderr, "test_game finished with %d failure(s).\n", g_failures);
        return 1;
    }
    std::printf("test_game passed.\n");
    return 0;
}
