#pragma once

// Cross-platform generic auto-detection of the read-only original game files.
// Does not depend on any specific folder name: probes for the required original .bin archives.

#include <filesystem>
#include <string>
#include <vector>

namespace osaka::platform {

struct DataDirSearchResult {
    bool found = false;
    std::filesystem::path resolved_dir;
    std::vector<std::filesystem::path> searched_roots;
};

// Returns true iff dir is an existing directory containing the core original game archives
// (model/model00.bin, animation/animation00.bin, texture/texture00.bin, sound/sound00.bin).
bool is_valid_game_data_dir(const std::filesystem::path& dir);

// Returns the directory containing the running executable (via SDL_GetBasePath with argv0 fallback).
std::filesystem::path executable_directory(const char* argv0 = nullptr);

// Searches for the folder containing the original game files without relying on its folder name:
//   1. Directly in cwd (.) and exe_dir
//   2. Any immediate subdirectory of cwd and exe_dir
//   3. Parent directory (..) of exe_dir / cwd and their immediate subdirectories
DataDirSearchResult find_game_data_dir(const std::filesystem::path& exe_dir,
                                       const std::filesystem::path& cwd);

// Resolves a writable default save directory strictly outside the read-only data_dir.
// Prefers preferred_default (e.g. "build/user_save") unless it would fall inside data_dir
// (e.g. when the executable is placed directly inside the original game folder), in which case
// it falls back to the OS user data directory via SDL_GetPrefPath.
std::filesystem::path resolve_default_save_dir(
    const std::filesystem::path& data_dir,
    const std::filesystem::path& preferred_default = "build/user_save");

// Builds a clear English error message explaining where to place the original game files.
std::string format_missing_data_dir_message(const DataDirSearchResult& search_result,
                                            const std::filesystem::path& explicit_dir = {});

// Prints the missing-assets error to stderr and displays an SDL_ShowSimpleMessageBox error dialog
// when allow_gui_dialog is true and SDL_VIDEODRIVER is not "dummy".
void show_missing_data_dir_error(const std::string& message, bool allow_gui_dialog = true);

} // namespace osaka::platform
