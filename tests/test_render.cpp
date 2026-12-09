// Automated unit + integration tests for Phase 3 (TGA decoder, LH math3d, GLSL shaders,
// HgSceneState skeleton bind-pose identity & animation evaluation).

#include "assets/bin_archive.h"
#include "assets/bin_manifest.h"
#include "hg/hg_loader.h"
#include "render/hg_renderer.h"
#include "render/hg_shaders.h"
#include "render/math3d.h"
#include "render/tga_loader.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void fail(const std::string& msg) {
    std::fprintf(stderr, "[FAIL] %s\n", msg.c_str());
    ++g_failures;
}

void test_tga_unit() {
    // Build a 2x2 uncompressed 32-bit bottom-up TGA (origin_top = 0):
    // File row 0 (bottom): Red, Green
    // File row 1 (top):    Blue, White
    std::vector<uint8_t> tga(18 + 4 * 4, 0);
    tga[2] = 2;   // uncompressed true-color
    tga[12] = 2;  // width = 2
    tga[14] = 2;  // height = 2
    tga[16] = 32; // bpp = 32 (BGRA)
    tga[17] = 8;  // 8 alpha bits, bottom-left origin (bit 5 = 0)

    const uint8_t pixels_bgra[16] = {
        0,   0,   255, 255, // bottom-left: Red
        0,   255, 0,   128, // bottom-right: semi-transparent Green
        255, 0,   0,   255, // top-left: Blue
        255, 255, 255, 255, // top-right: White
    };
    std::memcpy(tga.data() + 18, pixels_bgra, 16);

    osaka::render::RgbaImage img;
    std::string err;
    if (!osaka::render::decode_tga(tga, img, &err)) {
        fail("decode_tga synthetic failed: " + err);
        return;
    }
    if (img.width != 2u || img.height != 2u || !img.has_alpha_channel || img.pixels.size() != 16u) {
        fail("decode_tga synthetic metadata mismatch");
        return;
    }
    // After vertical flip, pixel 0 (top-left) must be Blue (0, 0, 255, 255)
    // and pixel 2 (bottom-left) must be Red (255, 0, 0, 255).
    if (img.pixels[0] != 0 || img.pixels[1] != 0 || img.pixels[2] != 255 || img.pixels[3] != 255 ||
        img.pixels[8] != 255 || img.pixels[9] != 0 || img.pixels[10] != 0 || img.pixels[11] != 255) {
        fail("decode_tga vertical flip or BGRA->RGBA swizzle mismatch");
    }
}

void test_math3d_unit() {
    using namespace osaka::render;
    const Mat4 proj = mat4_perspective_lh_gl(1.0f, 1.0f, 10.0f, 100.0f);

    auto project_z = [&](float z) {
        // Row-vector [0, 0, z, 1] * proj
        const float zc = z * proj.m[2][2] + proj.m[3][2];
        const float wc = z * proj.m[2][3] + proj.m[3][3];
        return zc / wc;
    };

    if (std::fabs(project_z(10.0f) - (-1.0f)) > 1e-5f ||
        std::fabs(project_z(100.0f) - 1.0f) > 1e-5f) {
        fail("mat4_perspective_lh_gl failed near/far NDC mapping");
    }

    const Mat4 view = mat4_look_at_lh({0.0f, 0.0f, -10.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    // Origin (0,0,0,1) * view -> view_z should be +10.0
    if (std::fabs(view.m[3][2] - 10.0f) > 1e-5f) {
        fail("mat4_look_at_lh failed forward +Z mapping");
    }
}

void test_glsl_sources() {
    const std::string_view vs = osaka::render::hg_vertex_shader_glsl();
    const std::string_view fs = osaka::render::hg_fragment_shader_glsl();
    if (vs.find("#version 330 core") == std::string_view::npos ||
        vs.find("uBones[64]") == std::string_view::npos ||
        vs.find("halfLambert") == std::string_view::npos ||
        fs.find("#version 330 core") == std::string_view::npos ||
        fs.find("texture(uTex0, vUV)") == std::string_view::npos) {
        fail("GLSL 330 shader source missing required constructs");
    }
}

void test_all_252_tgas_and_osaka_skinning(const fs::path& data_dir) {
    // 1. Decode all 252 .tga textures across texture00..04.bin.
    size_t decoded_tgas = 0;
    size_t alpha_tgas = 0;
    for (const auto& desc : osaka::assets::all_archives()) {
        if (desc.kind != osaka::assets::ArchiveKind::Texture) {
            continue;
        }
        osaka::assets::BinArchive arch;
        std::string err;
        if (!arch.load(data_dir, desc, &err)) {
            fail(err);
            continue;
        }
        for (size_t i = 0; i < desc.entry_count; ++i) {
            osaka::render::RgbaImage img;
            if (!osaka::render::decode_tga(arch.entry_bytes(i), img, &err)) {
                fail(std::string(desc.id) + "/" + desc.entries[i].key + ": " + err);
                continue;
            }
            if (img.pixels.size() != static_cast<size_t>(img.width) * img.height * 4u) {
                fail(std::string(desc.id) + "/" + desc.entries[i].key + ": bad RGBA buffer size");
                continue;
            }
            ++decoded_tgas;
            if (img.has_alpha_channel) {
                ++alpha_tgas;
            }
        }
    }
    if (decoded_tgas != 252u) {
        fail("Expected 252 decoded TGA textures, got " + std::to_string(decoded_tgas));
    }

    // 2. Verify bind-pose InvBind * World == Identity on all 57 joints of OSAKA.hgm.
    osaka::assets::BinArchive model04;
    osaka::assets::BinArchive anim00;
    std::string err;
    if (!model04.load(data_dir, *osaka::assets::find_archive("model04"), &err) ||
        !anim00.load(data_dir, *osaka::assets::find_archive("animation00"), &err)) {
        fail(err);
        return;
    }

    osaka::hg::HgFile osaka_file;
    osaka::hg::HgFile anim_file;
    if (!osaka::hg::parse_hg_stream(model04.find("OSAKA"), osaka_file, 0xFFFFFFFFu, &err) ||
        !osaka::hg::parse_hg_stream(anim00.find("OSAKACHAIR00"), anim_file, 0xFFFFFFFFu, &err)) {
        fail(err);
        return;
    }

    osaka::render::HgSceneState state;
    state.init_from_file(std::move(osaka_file));
    state.update_world_matrices();

    float max_bind_err = 0.0f;
    size_t joint_count = 0;
    for (const auto& n : state.nodes()) {
        if (!n.is_joint) {
            continue;
        }
        ++joint_count;
        const auto prod = osaka::render::mat4_mul(n.inv_bind, n.world);
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                const float target = (r == c) ? 1.0f : 0.0f;
                max_bind_err = std::max(max_bind_err, std::fabs(prod.m[r][c] - target));
            }
        }
    }
    if (joint_count != 57u || max_bind_err > 1e-3f) {
        fail("OSAKA.hgm bind-pose identity check failed (joints=" + std::to_string(joint_count) +
             ", max_err=" + std::to_string(max_bind_err) + ")");
    }

    // 3. Verify osakaRoot 16.66f scale (VA 0x0042E5B7) places koshi pelvis at ~72.8 cm
    //    and maruKage shadow disc at y = 1.0f (VA 0x00445749).
    state.set_node_rest_scale("osakaRoot", 16.66f, 16.66f, 16.66f);
    state.reset_to_rest_pose();
    state.update_world_matrices();
    const auto koshi_scaled = state.node_world_position("koshi");
    if (koshi_scaled.y < 70.0f || koshi_scaled.y > 76.0f) {
        fail("Expected scaled koshi.y ~72.8 cm, got " + std::to_string(koshi_scaled.y));
    }
    state.set_node_current_translation("maruKage", koshi_scaled.x, 1.0f, koshi_scaled.z);
    state.update_world_matrices();
    const auto kage_pos = state.node_world_position("maruKage");
    if (std::fabs(kage_pos.y - 1.0f) > 1e-4f) {
        fail("Expected maruKage.y == 1.0f, got " + std::to_string(kage_pos.y));
    }

    // 4. Apply OSAKACHAIR00.hga and verify bone palettes are finite and deformed from rest pose.
    const size_t applied = state.apply_animation(anim_file, 45.0f, true);
    state.update_world_matrices();
    if (applied < 100u) {
        fail("Expected >= 100 animated channels applied to OSAKA.hgm, got " +
             std::to_string(applied));
    }

    std::vector<osaka::render::Mat4> palette;
    bool checked_palette = false;
    float max_anim_delta = 0.0f;
    for (const auto& mat : state.file().materials) {
        if (mat.bone_names.empty()) {
            continue;
        }
        state.compute_bone_palette(mat, palette);
        for (const auto& bm : palette) {
            for (int r = 0; r < 4; ++r) {
                for (int c = 0; c < 4; ++c) {
                    if (!std::isfinite(bm.m[r][c])) {
                        fail("Non-finite animated bone matrix in material " + mat.name);
                        return;
                    }
                    const float target = (r == c) ? 1.0f : 0.0f;
                    max_anim_delta = std::max(max_anim_delta, std::fabs(bm.m[r][c] - target));
                }
            }
        }
        checked_palette = true;
    }
    if (!checked_palette || max_anim_delta < 1e-3f) {
        fail("Animated bone palette did not deform as expected");
    }

    std::printf("[ok] Decoded %zu TGA (%zu with alpha); OSAKA 57-joint bind err=%.6f; "
                "OSAKACHAIR00 applied %zu channels\n",
                decoded_tgas,
                alpha_tgas,
                max_bind_err,
                applied);
}

} // namespace

int main(int argc, char* argv[]) {
    fs::path data_dir;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--data-dir" && i + 1 < argc) {
            data_dir = argv[++i];
        }
    }

    test_tga_unit();
    test_math3d_unit();
    test_glsl_sources();

    if (!data_dir.empty()) {
        if (fs::exists(data_dir)) {
            test_all_252_tgas_and_osaka_skinning(data_dir);
        } else {
            std::printf("[skip] Data directory not found (%s)\n", data_dir.string().c_str());
        }
    }

    if (g_failures != 0) {
        std::fprintf(stderr, "[FAILED] %d assertion(s) failed.\n", g_failures);
        return 1;
    }
    return 0;
}
