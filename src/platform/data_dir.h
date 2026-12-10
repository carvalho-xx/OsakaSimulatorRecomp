#pragma once

// Cross-platform auto-detection of the read-only original game folder ("Osaka Simulator FINAL").
// Allows launching osaka-sim directly (e.g. double-clicking bin/osaka-sim.exe on Windows)
// without passing --data-dir explicitly.

#include <filesystem>
#include <string>
#include <vector>

namespace osaka::platform {

inline constexpr const char* kDefaultDataDirName = "Osaka Simulator FINAL";

struct DataDirSearchResult {
    bool found = false;
    std::filesystem::path resolved_dir;
    std::vector<std::filesystem::path> searched_paths;
};

// Returns true iff dir is an existing directory containing the core original archives
// (model/model00.bin and texture/texture00.bin).
bool is_valid_game_data_dir(const std::filesystem::path& dir);

// Returns the directory containing the running executable (via SDL_GetBasePath with argv0 fallback).
std::filesystem::path executable_directory(const char* argv0 = nullptr);

// Searches for "Osaka Simulator FINAL" in priority order:
//   1. exe_dir / "Osaka Simulator FINAL"
//   2. cwd / "Osaka Simulator FINAL"
//   3. exe_dir.parent_path() / "Osaka Simulator FINAL"   (e.g. extracted release root above bin/)
//   4. cwd.parent_path() / "Osaka Simulator FINAL"
DataDirSearchResult find_game_data_dir(const std::filesystem::path& exe_dir,
                                       const std::filesystem::path& cwd);

// Builds a clear English error message explaining where to place "Osaka Simulator FINAL".
std::string format_missing_data_dir_message(const DataDirSearchResult& search_result,
                                            const std::filesystem::path& explicit_dir = {});

// Prints the missing-assets error to stderr and displays an SDL_ShowSimpleMessageBox error dialog
// when allow_gui_dialog is true and SDL_VIDEODRIVER is not "dummy".
void show_missing_data_dir_error(const std::string& message, bool allow_gui_dialog = true);

} // namespace osaka::platform
