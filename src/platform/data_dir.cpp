#include "platform/data_dir.h"

#include "assets/bin_manifest.h"

#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <unordered_set>

namespace fs = std::filesystem;

namespace osaka::platform {

namespace {

fs::path strip_trailing_sep(const fs::path& p) {
    std::string s = p.string();
    while (s.size() > 1 && (s.back() == '/' || s.back() == '\\')) {
        // Preserve Windows drive root like "C:\"
        if (s.size() == 3 && s[1] == ':') {
            break;
        }
        s.pop_back();
    }
    return fs::path(s);
}

fs::path normalize_candidate(const fs::path& p) {
    if (p.empty()) {
        return {};
    }
    std::error_code ec;
    fs::path abs = p.is_absolute() ? p : fs::absolute(p, ec);
    if (ec) {
        abs = p;
    }
    return strip_trailing_sep(abs.lexically_normal());
}

void append_unique(std::vector<fs::path>& list, const fs::path& candidate) {
    if (candidate.empty()) {
        return;
    }
    const fs::path norm = normalize_candidate(candidate);
    for (const auto& existing : list) {
        if (existing == norm) {
            return;
        }
    }
    list.push_back(norm);
}

bool is_path_inside_or_equal(const fs::path& candidate, const fs::path& root) {
    if (candidate.empty() || root.empty()) {
        return false;
    }
    std::error_code ec1;
    std::error_code ec2;
    fs::path abs_cand = fs::weakly_canonical(candidate, ec1);
    fs::path abs_root = fs::weakly_canonical(root, ec2);
    if (ec1) {
        abs_cand = normalize_candidate(candidate);
    }
    if (ec2) {
        abs_root = normalize_candidate(root);
    }
    abs_cand = strip_trailing_sep(abs_cand);
    abs_root = strip_trailing_sep(abs_root);

    auto it_root = abs_root.begin();
    auto it_cand = abs_cand.begin();
    for (; it_root != abs_root.end(); ++it_root, ++it_cand) {
        if (it_cand == abs_cand.end() || *it_cand != *it_root) {
            return false;
        }
    }
    return true;
}

std::vector<fs::path> list_immediate_subdirs(const fs::path& dir) {
    std::vector<fs::path> subdirs;
    if (dir.empty()) {
        return subdirs;
    }
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        return subdirs;
    }
    for (const auto& entry : it) {
        std::error_code entry_ec;
        if (entry.is_directory(entry_ec) && !entry_ec) {
            subdirs.push_back(normalize_candidate(entry.path()));
        }
    }
    std::sort(subdirs.begin(), subdirs.end());
    return subdirs;
}

} // namespace

bool is_valid_game_data_dir(const fs::path& dir) {
    if (dir.empty()) {
        return false;
    }
    std::error_code ec;
    if (!fs::is_directory(dir, ec) || ec) {
        return false;
    }
    static constexpr const char* kRequiredIds[] = {
        "model00",
        "texture00",
        "animation00",
        "sound00",
    };
    for (const char* id : kRequiredIds) {
        const auto* desc = osaka::assets::find_archive(id);
        if (!desc) {
            return false;
        }
        ec.clear();
        if (!fs::is_regular_file(dir / desc->relative_path, ec) || ec) {
            return false;
        }
    }
    return true;
}

fs::path executable_directory(const char* argv0) {
    if (char* base = SDL_GetBasePath()) {
        fs::path dir = strip_trailing_sep(fs::path(base));
        SDL_free(base);
        if (!dir.empty()) {
            return normalize_candidate(dir);
        }
    }

    if (argv0 != nullptr && argv0[0] != '\0') {
        std::error_code ec;
        fs::path exe = fs::weakly_canonical(fs::path(argv0), ec);
        if (ec) {
            exe = fs::path(argv0);
        }
        if (exe.has_parent_path()) {
            return normalize_candidate(exe.parent_path());
        }
    }

    std::error_code ec;
    return normalize_candidate(fs::current_path(ec));
}

DataDirSearchResult find_game_data_dir(const fs::path& exe_dir, const fs::path& cwd) {
    DataDirSearchResult result;
    const fs::path norm_cwd = normalize_candidate(cwd);
    const fs::path norm_exe = normalize_candidate(exe_dir);

    std::vector<fs::path> direct_roots;
    append_unique(direct_roots, norm_cwd);
    append_unique(direct_roots, norm_exe);

    std::vector<fs::path> parent_roots;
    if (!norm_exe.empty() && norm_exe.has_parent_path()) {
        const fs::path p = normalize_candidate(norm_exe.parent_path());
        if (!p.empty() && p != norm_exe) {
            append_unique(parent_roots, p);
        }
    }
    if (!norm_cwd.empty() && norm_cwd.has_parent_path()) {
        const fs::path p = normalize_candidate(norm_cwd.parent_path());
        if (!p.empty() && p != norm_cwd) {
            append_unique(parent_roots, p);
        }
    }

    for (const auto& r : direct_roots) {
        append_unique(result.searched_roots, r);
    }
    for (const auto& r : parent_roots) {
        append_unique(result.searched_roots, r);
    }

    std::unordered_set<std::string> visited;
    auto probe = [&](const fs::path& cand) -> bool {
        if (cand.empty()) {
            return false;
        }
        const fs::path norm = normalize_candidate(cand);
        if (!visited.insert(norm.string()).second) {
            return false;
        }
        if (is_valid_game_data_dir(norm)) {
            result.found = true;
            result.resolved_dir = norm;
            return true;
        }
        return false;
    };

    // 1. Directly in cwd (.) and executable directory.
    for (const auto& root : direct_roots) {
        if (probe(root)) {
            return result;
        }
    }

    // 2. Any immediate subdirectory of cwd and executable directory (any folder name).
    for (const auto& root : direct_roots) {
        for (const auto& sub : list_immediate_subdirs(root)) {
            if (probe(sub)) {
                return result;
            }
        }
    }

    // 3. Parent directory (..) of exe_dir / cwd, then their immediate subdirectories.
    for (const auto& parent : parent_roots) {
        if (probe(parent)) {
            return result;
        }
    }
    for (const auto& parent : parent_roots) {
        for (const auto& sub : list_immediate_subdirs(parent)) {
            if (probe(sub)) {
                return result;
            }
        }
    }

    return result;
}

fs::path resolve_default_save_dir(const fs::path& data_dir, const fs::path& preferred_default) {
    if (!preferred_default.empty() && !is_path_inside_or_equal(preferred_default, data_dir)) {
        return preferred_default;
    }

    if (char* pref = SDL_GetPrefPath("OsakaSimulatorRecomp", "OsakaSimulator")) {
        fs::path pref_dir = strip_trailing_sep(fs::path(pref));
        SDL_free(pref);
        if (!pref_dir.empty() && !is_path_inside_or_equal(pref_dir, data_dir)) {
            return pref_dir;
        }
    }

    std::error_code ec;
    const fs::path tmp_save = fs::temp_directory_path(ec) / "OsakaSimulatorRecomp_save";
    if (!ec && !is_path_inside_or_equal(tmp_save, data_dir)) {
        return tmp_save;
    }
    return preferred_default;
}

std::string format_missing_data_dir_message(const DataDirSearchResult& search_result,
                                            const fs::path& explicit_dir) {
    std::ostringstream oss;
    if (!explicit_dir.empty()) {
        oss << "Original game files were not found in:\n  " << explicit_dir.string() << "\n\n"
            << "Make sure --data-dir points to the folder containing the original game files\n"
            << "(model/model00.bin, model/texture00.bin, animation/animation00.bin, sound/sound00.bin).\n";
        return oss.str();
    }

    oss << "Could not find the original game files\n"
        << "(model/model00.bin, model/texture00.bin, animation/animation00.bin, sound/sound00.bin).\n\n"
        << "To fix this, do one of the following:\n"
        << "  - Place the original game files directly next to osaka-sim\n"
        << "  - Place the original game folder (any name) next to osaka-sim or in the parent folder of bin/\n"
        << "  - Pass a custom path via command line:\n"
        << "      osaka-sim --data-dir \"/path/to/original/game/folder\"\n";

    if (!search_result.searched_roots.empty()) {
        oss << "\nSearched (including immediate subfolders):\n";
        for (const auto& p : search_result.searched_roots) {
            oss << "  - " << p.string() << "\n";
        }
    }
    return oss.str();
}

void show_missing_data_dir_error(const std::string& message, bool allow_gui_dialog) {
    std::fprintf(stderr, "[error] %s\n", message.c_str());

    if (!allow_gui_dialog) {
        return;
    }
    const char* video_drv = std::getenv("SDL_VIDEODRIVER");
    if (video_drv != nullptr && std::strcmp(video_drv, "dummy") == 0) {
        return;
    }
    SDL_ShowSimpleMessageBox(
        SDL_MESSAGEBOX_ERROR, "Osaka Simulator - Missing Game Assets", message.c_str(), nullptr);
}

} // namespace osaka::platform
