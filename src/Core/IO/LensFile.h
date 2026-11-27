#pragma once
// Saving and loading lens designs as human-readable JSON (.lens files).
//
//   {
//     "format": "LensSimulator", "version": 1, "surrounding_index": 1.0,
//     "elements": [ { "name": "...", "z": 0, "front_radius": 103.4, "rear_radius": -103.4,
//                     "center_thickness": 6, "semi_diameter": 15, "n": 1.5168 } ]
//   }
//
// A flat surface is stored as radius 1e9. Bump kLensFileVersion when the layout changes and
// teach LensFromJson to read the old versions.
#include "Optics/LensSystem/LensDesign.h"
#include <filesystem>
#include <string>

namespace ls {

inline constexpr int kLensFileVersion = 1;

std::string LensToJson(const LensDesign& design);
// On failure returns false, sets `error`, and leaves `out` untouched.
bool LensFromJson(const std::string& text, LensDesign& out, std::string& error);

bool SaveLensFile(const LensDesign& design, const std::filesystem::path& path, std::string& error);
bool LoadLensFile(const std::filesystem::path& path, LensDesign& out, std::string& error);

}
