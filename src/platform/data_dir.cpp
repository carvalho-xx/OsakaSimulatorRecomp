#include "platform/data_dir.h"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace fs = std::filesystem;

namespace osaka::platform {

namespace {

fs::path normalize_candidate(const fs::path& p) {
    std::error_code ec;
    fs::path abs = p.is_absolute() ? p : fs::absolute(p, ec);
    if (ec) {
        abs = p;
    }
    return abs.lexically_normal();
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

} // namespace

bool is_valid_game_data_dir(const fs::path& dir) {
    if (dir.empty()) {
        return false;
    }
    std::error_code ec;
    if (!fs::is_directory(dir, ec) || ec) {
        return false;
    }
    const bool has_model00 = fs::is_regular_file(dir / "model" / "model00.bin", ec) && !ec;
    ec.clear();
    const bool has_tex00 = fs::is_regular_file(dir / "texture" / "texture00.bin", ec) && !ec;
    return has_model00 && has_tex00;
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
    const fs::path clean_exe = strip_trailing_sep(exe_dir);
    const fs::path clean_cwd = strip_trailing_sep(cwd);

    std::vector<fs::path> candidates;
    if (!clean_exe.empty()) {
        append_unique(candidates, clean_exe / kDefaultDataDirName);
    }
    if (!clean_cwd.empty()) {
        append_unique(candidates, clean_cwd / kDefaultDataDirName);
    }
    if (!clean_exe.empty() && clean_exe.has_parent_path()) {
        const fs::path parent = clean_exe.parent_path();
        if (!parent.empty() && parent != clean_exe) {
            append_unique(candidates, parent / kDefaultDataDirName);
        }
    }
    if (!clean_cwd.empty() && clean_cwd.has_parent_path()) {
        const fs::path parent = clean_cwd.parent_path();
        if (!parent.empty() && parent != clean_cwd) {
            append_unique(candidates, parent / kDefaultDataDirName);
        }
    }

    result.searched_paths = candidates;
    for (const auto& cand : candidates) {
        if (is_valid_game_data_dir(cand)) {
            result.found = true;
            result.resolved_dir = cand;
            return result;
        }
    }
    return result;
}

std::string format_missing_data_dir_message(const DataDirSearchResult& search_result,
                                            const fs::path& explicit_dir) {
    std::ostringstream oss;
    if (!explicit_dir.empty()) {
        oss << "Original game assets were not found in:\n  " << explicit_dir.string() << "\n\n"
            << "Make sure the directory points to your copy of \"" << kDefaultDataDirName
            << "\" containing model/model00.bin and texture/texture00.bin.\n";
        return oss.str();
    }

    oss << "Could not find the original game folder \"" << kDefaultDataDirName << "\".\n\n"
        << "Place your copy of \"" << kDefaultDataDirName << "\" in one of these locations:\n"
        << "  - Next to osaka-sim (e.g. bin/" << kDefaultDataDirName << ")\n"
        << "  - In the extracted release root folder (parent of bin/)\n"
        << "  - In the current working directory\n\n"
        << "Or launch with a custom path:\n"
        << "  osaka-sim --data-dir \"/path/to/" << kDefaultDataDirName << "\"\n";

    if (!search_result.searched_paths.empty()) {
        oss << "\nSearched:\n";
        for (const auto& p : search_result.searched_paths) {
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
