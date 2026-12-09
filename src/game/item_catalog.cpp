#include "game/item_catalog.h"

#include <algorithm>
#include <vector>

namespace osaka::game {

namespace {

// Exact 85 items matching Osaka Simulator FINAL/tsu_han.dat in alphabetical order.
constexpr ItemDef kItemCatalog[85] = {
    {"akazukinCap",      "Akazukin Cap",       ItemCategory::Accessory, 1200, nullptr, nullptr, nullptr, nullptr, "akazukinCap"},
    {"alianCap",         "Alien Cap",          ItemCategory::Accessory, 1500, nullptr, nullptr, nullptr, nullptr, "alianCap"},
    {"antenaCap",        "Antenna Cap",        ItemCategory::Accessory, 1200, nullptr, nullptr, nullptr, nullptr, "capAntena"},
    {"aoringoCap",       "Aoringo Cap",        ItemCategory::Accessory, 1400, nullptr, nullptr, nullptr, nullptr, "capAoringo"},
    {"asukaMimi",        "Asuka Ears",         ItemCategory::Accessory, 1800, nullptr, nullptr, nullptr, nullptr, "mimiAsuka"},
    {"bodyBlade",        "Body Blade",         ItemCategory::RoomItem,  4800, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"bodyVac",          "Body Vacuum",        ItemCategory::RoomItem,  4200, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"bodyVibrator",     "Belt Vibrator",      ItemCategory::RoomItem,  3800, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"chair",            "Chair",              ItemCategory::RoomItem,  1500, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"chiyoCap",         "Chiyo Cap",          ItemCategory::Accessory, 1800, nullptr, nullptr, nullptr, nullptr, "chiyoCap"},
    {"chiyoMimi",        "Chiyo Pigtails",     ItemCategory::Accessory, 2000, nullptr, nullptr, nullptr, nullptr, "osageChiyo"},
    {"chuchu",           "Tutu Outfit",        ItemCategory::Outfit,    3200, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"clothAzmanga",     "Azumanga Uniform",   ItemCategory::Outfit,    2800, "osaka_skinAzmanga.tga", "osaka_armAzmanga.tga", "osaka_legAzmanga.tga", "osaka_skinNeck.tga", nullptr},
    {"clothBlue",        "Blue Dress",         ItemCategory::Outfit,    2200, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"clothCheerLeader", "Cheerleader",        ItemCategory::Outfit,    3500, "osaka_skinCheerLeader.tga", "osaka_armCheerLeader.tga", "osaka_legCheerLeader.tga", "osaka_neckCheerLeader.tga", nullptr},
    {"clothDefault",     "Default Outfit",     ItemCategory::Outfit,       0, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"clothHatan",       "Hatan Outfit",       ItemCategory::Outfit,    3000, "osaka_skinHatan.tga", "osaka_armHatan.tga", "osaka_legHatan.tga", "osaka_neckHatan.tga", nullptr},
    {"clothPink",        "Pink Dress",         ItemCategory::Outfit,    2200, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"clothPink2",       "Orange Dress",       ItemCategory::Outfit,    2400, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"clothTrainingA",   "Gym Uniform A",      ItemCategory::Outfit,    2600, "osaka_skinBodyTrainingA.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"clothTrainingB",   "Gym Uniform B",      ItemCategory::Outfit,    2600, "osaka_skinBodyTrainingB.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"clothYamayuri",    "Yamayuri Uniform",   ItemCategory::Outfit,    3000, "osaka_skinYamayuri.tga", "osaka_armYamayuri.tga", "osaka_legYamayuri.tga", "osaka_skinNeck.tga", nullptr},
    {"conga",            "Conga Drums",        ItemCategory::RoomItem,  2800, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"diabolos",         "Diabolo",            ItemCategory::RoomItem,  2400, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"domohornWinkle",   "Domohorn Wrinkle",   ItemCategory::RoomItem,  2000, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"door",             "Room Door",          ItemCategory::RoomItem,  1000, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"ending",           "Grand Finale",       ItemCategory::Ending,    5000, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"etona",            "Etna Outfit",        ItemCategory::Outfit,    4000, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"etonaBraceletL",   "Etna Bracelet L",    ItemCategory::Accessory, 1200, nullptr, nullptr, nullptr, nullptr, "etonaBraceletL"},
    {"etonaBraceletR",   "Etna Bracelet R",    ItemCategory::Accessory, 1200, nullptr, nullptr, nullptr, nullptr, "etonaBraceletR"},
    {"etonaKubiwa",      "Etna Choker",        ItemCategory::Accessory, 1400, nullptr, nullptr, nullptr, nullptr, "etonaKubiwa"},
    {"etonaOsage",       "Etna Pigtails",      ItemCategory::Accessory, 1800, nullptr, nullptr, nullptr, nullptr, "etonaOsage"},
    {"etonaWing",        "Etna Wings",         ItemCategory::Accessory, 2500, nullptr, nullptr, nullptr, nullptr, "etonaWing"},
    {"flypanB",          "Frying Pan",         ItemCategory::RoomItem,  1800, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"furin",            "Wind Chime",         ItemCategory::RoomItem,  1600, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"greenCap",         "Green Cap",          ItemCategory::Accessory, 1200, nullptr, nullptr, nullptr, nullptr, "greenCap"},
    {"haibane",          "Haibane Outfit",     ItemCategory::Outfit,    3600, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"haibaneRing",      "Haibane Halo",       ItemCategory::Accessory, 2200, nullptr, nullptr, nullptr, nullptr, "haibaneRing"},
    {"helmetCap",        "Helmet",             ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "helmetCap"},
    {"henshinBelt",      "Henshin Belt",       ItemCategory::Accessory, 2400, nullptr, nullptr, nullptr, nullptr, "henshinBelt"},
    {"houchou",          "Kitchen Knife",      ItemCategory::RoomItem,  2200, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"iceCream",         "Ice Cream",          ItemCategory::RoomItem,  1200, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"jazi",             "Tracksuit Red",      ItemCategory::Outfit,    2600, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"jaziYellow",       "Tracksuit Yellow",   ItemCategory::Outfit,    2600, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"kitarouCap",       "Kitarou Hair",       ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "kitarouCap"},
    {"kosmosCap",        "KOS-MOS Visor",      ItemCategory::Accessory, 2400, nullptr, nullptr, nullptr, nullptr, "capKosmos"},
    {"kotatsu",          "Kotatsu Table",      ItemCategory::RoomItem,  2500, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"kumaMimi",         "Bear Ears",          ItemCategory::Accessory, 1400, nullptr, nullptr, nullptr, nullptr, "kumaMimi"},
    {"kurobuchiMegane",  "Black Glasses",      ItemCategory::Accessory, 1400, nullptr, nullptr, nullptr, nullptr, "kurobuchiMegane"},
    {"leotard",          "Leotard",            ItemCategory::Outfit,    3200, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"lightSaber",       "Lightsaber",         ItemCategory::RoomItem,  5000, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"maidCap",          "Maid Headband",      ItemCategory::Accessory, 1800, nullptr, nullptr, nullptr, nullptr, "maidCap"},
    {"milk",             "Milk Carton",        ItemCategory::RoomItem,  1000, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"momo",             "Momo Outfit",        ItemCategory::Outfit,    3200, "osaka_skinMomo.tga", "osaka_armMomo.tga", "osaka_legMomo.tga", "osaka_neckMomo.tga", nullptr},
    {"momoMimi",         "Momo Ears",          ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "mimiMomo"},
    {"mugiwaraCap",      "Straw Hat",          ItemCategory::Accessory, 1500, nullptr, nullptr, nullptr, nullptr, "mugiwaraCap"},
    {"multiMimi",        "Multi Ears",         ItemCategory::Accessory, 1800, nullptr, nullptr, nullptr, nullptr, "multiMimi"},
    {"nekoMimi",         "Cat Ears",           ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "nekoMimi"},
    {"nekoShippo",       "Cat Tail",           ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "nekoShippo"},
    {"nenekoCap",        "Neneko Cap",         ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "capNeneko"},
    {"nurseCap",         "Nurse Cap",          ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "nurseCap"},
    {"osageCap",         "Pigtails Cap",       ItemCategory::Accessory, 1500, nullptr, nullptr, nullptr, nullptr, "osageCap"},
    {"otama",            "Ladle",              ItemCategory::RoomItem,  1400, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"pajamaOrange",     "Orange Pajamas",     ItemCategory::Outfit,    2400, "osaka_skinBody.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"papaMakura",       "Chiyo-Chichi Pillow",ItemCategory::RoomItem,  2400, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"punchingBag",      "Punching Bag",       ItemCategory::RoomItem,  3600, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"reiMimi",          "Rei Hairclips",      ItemCategory::Accessory, 1800, nullptr, nullptr, nullptr, nullptr, "mimiRei"},
    {"reizouko",         "Refrigerator",       ItemCategory::RoomItem,  3800, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"ribbonDeFronCap",  "Ribbon Cap",         ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "capRibbonDeFron"},
    {"saruMimi",         "Monkey Ears",        ItemCategory::Accessory, 1400, nullptr, nullptr, nullptr, nullptr, "saruMimi"},
    {"saruShippo",       "Monkey Tail",        ItemCategory::Accessory, 1400, nullptr, nullptr, nullptr, nullptr, "saruShippo"},
    {"segway",           "Segway",             ItemCategory::RoomItem,  5500, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"senpuki",          "Electric Fan",       ItemCategory::RoomItem,  2800, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"shampooCap",       "Shampoo Hat",        ItemCategory::Accessory, 1200, nullptr, nullptr, nullptr, nullptr, "shampooCap"},
    {"starMegane",       "Star Glasses",       ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "starMegane"},
    {"summerCap",        "Summer Hat",         ItemCategory::Accessory, 1400, nullptr, nullptr, nullptr, nullptr, "summerCap"},
    {"swim",             "School Swimsuit",    ItemCategory::Outfit,    2800, "osaka_skinBodySwim.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"swimNoSholder1",   "Swimsuit NS1",       ItemCategory::Outfit,    3000, "osaka_skinBodySwimNS1.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"swimNoSholder2",   "Swimsuit NS2",       ItemCategory::Outfit,    3000, "osaka_skinBodySwimNS2.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"swimSholder1",     "Swimsuit S1",        ItemCategory::Outfit,    3000, "osaka_skinBodySwimSholder1.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"swimSholder2",     "Swimsuit S2",        ItemCategory::Outfit,    3000, "osaka_skinBodySwimSholder2.tga", "osaka_skinArm.tga", "osaka_skinLeg.tga", "osaka_skinNeck.tga", nullptr},
    {"teleporter",       "Teleporter",         ItemCategory::RoomItem,  6000, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"tv",               "Television",         ItemCategory::RoomItem,  2000, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"usaMimi",          "Bunny Ears",         ItemCategory::Accessory, 1600, nullptr, nullptr, nullptr, nullptr, "usaMimi"},
    {"witchCap",         "Witch Hat",          ItemCategory::Accessory, 1800, nullptr, nullptr, nullptr, nullptr, "mimiWitch"},
};

} // namespace

std::span<const ItemDef> item_catalog() {
    return std::span<const ItemDef>(kItemCatalog);
}

const ItemDef* find_item_def(std::string_view id) {
    for (const auto& def : kItemCatalog) {
        if (def.id == id) {
            return &def;
        }
    }
    return nullptr;
}

InventoryState::InventoryState() : counts_(85u, 0) {
    reset_new_game();
}

int InventoryState::find_index(std::string_view id) const {
    for (size_t i = 0; i < 85u; ++i) {
        if (kItemCatalog[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void InventoryState::reset_new_game() {
    std::fill(counts_.begin(), counts_.end(), 0);
    money_ = 3000;
    // Starter essentials matching fresh Osaka Simulator room.
    set_owned("clothDefault", true);
    set_owned("chair", true);
    set_owned("kotatsu", true);
    set_owned("tv", true);
    set_owned("door", true);
    equipped_outfit_idx_ = find_index("clothDefault");
    equipped_accessory_idx_ = -1;
}

void InventoryState::load_from_save(const osaka::platform::SaveData& save) {
    std::fill(counts_.begin(), counts_.end(), 0);
    money_ = std::clamp(save.money, 0, 100000000);
    for (const auto& item : save.items) {
        const int idx = find_index(item.name);
        if (idx >= 0) {
            counts_[static_cast<size_t>(idx)] = item.count;
        }
    }
    // Ensure default outfit is always usable.
    const int def_idx = find_index("clothDefault");
    if (def_idx >= 0 && counts_[static_cast<size_t>(def_idx)] <= 0) {
        counts_[static_cast<size_t>(def_idx)] = 1;
    }
    equipped_outfit_idx_ = def_idx;
    equipped_accessory_idx_ = -1;
}

void InventoryState::store_to_save(osaka::platform::SaveData& save) const {
    save.version = osaka::platform::kSaveDataVersion;
    save.money = money_;
    save.items.clear();
    save.items.reserve(85u);
    for (size_t i = 0; i < 85u; ++i) {
        save.items.push_back(osaka::platform::SaveItem{kItemCatalog[i].id, counts_[i]});
    }
}

bool InventoryState::is_owned(std::string_view id) const {
    return item_count(id) > 0;
}

int32_t InventoryState::item_count(std::string_view id) const {
    const int idx = find_index(id);
    return (idx >= 0) ? counts_[static_cast<size_t>(idx)] : 0;
}

bool InventoryState::unlock(std::string_view id) {
    const int idx = find_index(id);
    if (idx < 0) {
        return false;
    }
    if (counts_[static_cast<size_t>(idx)] <= 0) {
        counts_[static_cast<size_t>(idx)] = 1;
        return true;
    }
    return false;
}

void InventoryState::set_owned(std::string_view id, bool owned) {
    const int idx = find_index(id);
    if (idx >= 0) {
        counts_[static_cast<size_t>(idx)] = owned ? 1 : 0;
    }
}

void InventoryState::set_money(int32_t yen) {
    money_ = std::clamp(yen, 0, 100000000);
}

void InventoryState::add_money(int32_t delta_yen) {
    set_money(money_ + delta_yen);
}

bool InventoryState::spend_money(int32_t price) {
    if (price < 0 || money_ < price) {
        return false;
    }
    money_ -= price;
    return true;
}

size_t InventoryState::unlocked_count() const {
    size_t n = 0;
    for (int32_t c : counts_) {
        if (c > 0) {
            ++n;
        }
    }
    return n;
}

float InventoryState::collection_ratio() const {
    return counts_.empty() ? 0.0f
                           : (static_cast<float>(unlocked_count()) / static_cast<float>(counts_.size()));
}

const ItemDef* InventoryState::pick_next_shop_offer(std::mt19937& rng) const {
    // Matches Osaka_PickNextShopOffer (VA 0x004452F0):
    // 1. Collect all unowned items; if ONLY "ending" remains, offer "ending" unconditionally.
    std::vector<size_t> all_unowned;
    std::vector<size_t> weighted_pool;
    all_unowned.reserve(85u);
    weighted_pool.reserve(160u);

    for (size_t i = 0; i < 85u; ++i) {
        if (counts_[i] > 0) {
            continue;
        }
        all_unowned.push_back(i);
        const auto& def = kItemCatalog[i];
        if (def.category == ItemCategory::Ending) {
            continue;
        }
        if (def.price <= money_) {
            const int weight = (def.category == ItemCategory::RoomItem) ? 4 : 1;
            for (int w = 0; w < weight; ++w) {
                weighted_pool.push_back(i);
            }
        }
    }

    if (all_unowned.size() == 1u &&
        kItemCatalog[all_unowned[0]].category == ItemCategory::Ending) {
        return &kItemCatalog[all_unowned[0]];
    }

    if (weighted_pool.empty()) {
        return nullptr;
    }
    std::uniform_int_distribution<size_t> dist(0, weighted_pool.size() - 1u);
    return &kItemCatalog[weighted_pool[dist(rng)]];
}

const ItemDef* InventoryState::equipped_outfit() const {
    if (equipped_outfit_idx_ < 0 || equipped_outfit_idx_ >= 85) {
        return nullptr;
    }
    return &kItemCatalog[equipped_outfit_idx_];
}

const ItemDef* InventoryState::equipped_accessory() const {
    if (equipped_accessory_idx_ < 0 || equipped_accessory_idx_ >= 85) {
        return nullptr;
    }
    return &kItemCatalog[equipped_accessory_idx_];
}

bool InventoryState::equip_outfit(std::string_view id) {
    const int idx = find_index(id);
    if (idx < 0 || kItemCatalog[idx].category != ItemCategory::Outfit ||
        counts_[static_cast<size_t>(idx)] <= 0) {
        return false;
    }
    equipped_outfit_idx_ = idx;
    return true;
}

bool InventoryState::equip_accessory(std::string_view id) {
    if (id.empty()) {
        equipped_accessory_idx_ = -1;
        return true;
    }
    const int idx = find_index(id);
    if (idx < 0 || kItemCatalog[idx].category != ItemCategory::Accessory ||
        counts_[static_cast<size_t>(idx)] <= 0) {
        return false;
    }
    equipped_accessory_idx_ = idx;
    return true;
}

const ItemDef* InventoryState::cycle_owned_outfit() {
    for (int step = 1; step <= 85; ++step) {
        const int idx = (equipped_outfit_idx_ + step + 85) % 85;
        if (kItemCatalog[idx].category == ItemCategory::Outfit &&
            counts_[static_cast<size_t>(idx)] > 0) {
            equipped_outfit_idx_ = idx;
            return &kItemCatalog[idx];
        }
    }
    return equipped_outfit();
}

const ItemDef* InventoryState::cycle_owned_accessory() {
    // Cycles through owned accessories and then "none" (-1).
    for (int idx = equipped_accessory_idx_ + 1; idx < 85; ++idx) {
        if (kItemCatalog[idx].category == ItemCategory::Accessory &&
            counts_[static_cast<size_t>(idx)] > 0) {
            equipped_accessory_idx_ = idx;
            return &kItemCatalog[idx];
        }
    }
    equipped_accessory_idx_ = -1;
    return nullptr;
}

void InventoryState::apply_equipment_visuals(osaka::render::HgSceneState& osaka_scene,
                                             osaka::render::HgGpuModel* osaka_gpu,
                                             int face_index) const {
    const int clamped_face = std::clamp(face_index, 1, 12);
    const auto* outfit = equipped_outfit();
    if (osaka_gpu != nullptr) {
        if (outfit != nullptr && outfit->skin_body != nullptr) {
            osaka_gpu->set_texture_override("osaka_skinBody", outfit->skin_body);
            osaka_gpu->set_texture_override("osaka_skinArm", outfit->skin_arm);
            osaka_gpu->set_texture_override("osaka_skinLeg", outfit->skin_leg);
            osaka_gpu->set_texture_override("osaka_skinNeck", outfit->skin_neck);
        }
        osaka_gpu->set_texture_override("osaka_face",
                                        "OSAKA_FACE_" + std::to_string(clamped_face) + ".tga");
    }

    const auto* acce = equipped_accessory();
    osaka_scene.set_node_visible_override("headAcce", acce != nullptr);
}

} // namespace osaka::game
