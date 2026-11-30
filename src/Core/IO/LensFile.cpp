#include "Core/IO/LensFile.h"
#include <nlohmann/json.hpp>
#include <cmath>
#include <fstream>
#include <sstream>

namespace ls {
using json = nlohmann::ordered_json;   // keeps keys in the order we write them

std::string LensToJson(const LensDesign& d) {
    json j;
    j["format"] = "LensSimulator";
    j["version"] = kLensFileVersion;
    j["surrounding_index"] = d.surroundingIndex;
    j["stop"] = {{"enabled", d.stop.enabled}, {"z", d.stop.z}, {"semi_diameter", d.stop.semiDiameter}};
    j["elements"] = json::array();
    for (const Element& e : d.elements) {
        j["elements"].push_back({
            {"name", e.name},
            {"z", e.z},
            {"front_radius", e.frontRadius},
            {"rear_radius", e.rearRadius},
            {"center_thickness", e.centerThickness},
            {"semi_diameter", e.semiDiameter},
            {"n", e.n},
            {"cemented_to_previous", e.cementToPrevious},
        });
    }
    return j.dump(2) + "\n";
}

namespace {

bool ReadNumber(const json& obj, const char* key, double& value, int elementId, std::string& error) {
    auto it = obj.find(key);
    if (it == obj.end() || !it->is_number()) {
        error = "Element " + std::to_string(elementId) + ": missing or non-numeric \"" + key + "\".";
        return false;
    }
    value = it->get<double>();
    if (!std::isfinite(value)) {
        error = "Element " + std::to_string(elementId) + ": \"" + key + "\" is not a finite number.";
        return false;
    }
    return true;
}

}

bool LensFromJson(const std::string& text, LensDesign& out, std::string& error) {
    json j = json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded()) { error = "Not a valid JSON file."; return false; }
    if (!j.is_object() || j.value("format", "") != "LensSimulator") {
        error = "Not a LensSimulator file (missing \"format\": \"LensSimulator\").";
        return false;
    }
    if (!j.contains("version") || !j["version"].is_number_integer()) {
        error = "Missing file version.";
        return false;
    }
    const int version = j["version"].get<int>();
    if (version > kLensFileVersion) {
        error = "This file is version " + std::to_string(version) + " but this build reads up to version " +
                std::to_string(kLensFileVersion) + ". Update the program.";
        return false;
    }
    if (version < 1) { error = "Invalid file version."; return false; }
    if (!j.contains("elements") || !j["elements"].is_array()) {
        error = "Missing \"elements\" list.";
        return false;
    }

    LensDesign d;
    d.surroundingIndex = j.value("surrounding_index", 1.0);
    if (!(d.surroundingIndex >= 1.0)) { error = "\"surrounding_index\" must be at least 1."; return false; }

    if (j.contains("stop") && !j["stop"].is_null()) {                    // added in version 2
        const json& js = j["stop"];
        if (!js.is_object()) { error = "\"stop\" must be an object."; return false; }
        d.stop.enabled = js.value("enabled", false);
        if (d.stop.enabled) {
            if (!js.contains("z") || !js["z"].is_number() || !js.contains("semi_diameter") || !js["semi_diameter"].is_number()) {
                error = "Aperture stop needs numeric \"z\" and \"semi_diameter\".";
                return false;
            }
            d.stop.z = js["z"].get<double>();
            d.stop.semiDiameter = js["semi_diameter"].get<double>();
            if (!(d.stop.semiDiameter > 0.0) || !std::isfinite(d.stop.z)) {
                error = "Aperture stop: semi-diameter must be positive.";
                return false;
            }
        }
    }

    int id = 0;
    for (const json& je : j["elements"]) {
        ++id;
        if (!je.is_object()) { error = "Element " + std::to_string(id) + " is not an object."; return false; }
        Element e;
        if (je.contains("name") && je["name"].is_string()) e.name = je["name"].get<std::string>();
        if (!ReadNumber(je, "z", e.z, id, error)) return false;
        if (!ReadNumber(je, "front_radius", e.frontRadius, id, error)) return false;
        if (!ReadNumber(je, "rear_radius", e.rearRadius, id, error)) return false;
        if (!ReadNumber(je, "center_thickness", e.centerThickness, id, error)) return false;
        if (!ReadNumber(je, "semi_diameter", e.semiDiameter, id, error)) return false;
        if (!ReadNumber(je, "n", e.n, id, error)) return false;

        if (e.n < 1.0)               { error = "Element " + std::to_string(id) + ": n must be at least 1."; return false; }
        if (e.centerThickness <= 0)  { error = "Element " + std::to_string(id) + ": thickness must be positive."; return false; }
        if (e.semiDiameter <= 0)     { error = "Element " + std::to_string(id) + ": semi-diameter must be positive."; return false; }
        if (std::abs(e.frontRadius) < 1e-6 || std::abs(e.rearRadius) < 1e-6) {
            error = "Element " + std::to_string(id) + ": a radius of 0 is not allowed.";
            return false;
        }
        if (je.contains("cemented_to_previous") && je["cemented_to_previous"].is_boolean())   // version 2
            e.cementToPrevious = je["cemented_to_previous"].get<bool>();
        d.elements.push_back(e);
    }
    SortByPosition(d);
    out = std::move(d);
    return true;
}

bool SaveLensFile(const LensDesign& design, const std::filesystem::path& path, std::string& error) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), ec);
        if (ec) { error = "Could not create folder: " + ec.message(); return false; }
    }
    // Write to a temporary file first so a crash can't leave a half-written lens behind.
    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) { error = "Could not open the file for writing."; return false; }
        f << LensToJson(design);
        f.flush();
        if (!f) { error = "Writing failed (disk full?)."; return false; }
    }
    fs::rename(tmp, path, ec);
    if (ec) {                                       // rename can fail over an existing file on some systems
        fs::remove(path, ec);
        fs::rename(tmp, path, ec);
        if (ec) { error = "Could not replace the file: " + ec.message(); return false; }
    }
    return true;
}

bool LoadLensFile(const std::filesystem::path& path, LensDesign& out, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { error = "Could not open the file."; return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    return LensFromJson(ss.str(), out, error);
}

}
