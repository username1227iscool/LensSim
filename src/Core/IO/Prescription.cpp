#include "Core/IO/Prescription.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

namespace ls {
namespace {

struct Row {
    double radius = kFlatRadius;
    double thickness = 0.0;
    double index = 1.0;
    double semiDiameter = 0.0;
    bool hasSemiDiameter = false;
    bool isStop = false;
    int line = 0;
};

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool ParseNumber(const std::string& token, double& value) {
    if (token.empty()) return false;
    char* end = nullptr;
    value = std::strtod(token.c_str(), &end);
    return end == token.c_str() + token.size() && std::isfinite(value);
}

bool IsFlatWord(const std::string& t) {
    const std::string l = Lower(t);
    return l == "inf" || l == "infinity" || l == "flat" || l == "plano" || l == "infinite";
}

std::vector<std::string> Tokenize(std::string line) {
    for (char& c : line) if (c == ',' || c == ';' || c == '\t') c = ' ';
    std::istringstream in(line);
    std::vector<std::string> tokens;
    for (std::string t; in >> t;) tokens.push_back(t);
    return tokens;
}

}

bool ParsePrescription(const std::string& text, LensDesign& out, std::string& error) {
    std::vector<Row> rows;
    std::istringstream in(text);
    std::string raw;
    int lineNo = 0;
    bool sawData = false;
    auto fail = [&](int line, const std::string& msg) {
        error = "Line " + std::to_string(line) + ": " + msg;
        return false;
    };

    while (std::getline(in, raw)) {
        ++lineNo;
        const size_t hash = raw.find('#');
        if (hash != std::string::npos) raw.erase(hash);
        const std::vector<std::string> tok = Tokenize(raw);
        if (tok.empty()) continue;

        double dummy = 0.0;
        if (!sawData && !IsFlatWord(tok[0]) && !ParseNumber(tok[0], dummy)) { sawData = true; continue; }   // header line
        sawData = true;

        if (tok.size() < 3) return fail(lineNo, "expected: radius, thickness, index [, semi_diameter] [, stop].");
        Row r;
        r.line = lineNo;
        if (IsFlatWord(tok[0])) r.radius = kFlatRadius;
        else if (!ParseNumber(tok[0], r.radius)) return fail(lineNo, "radius \"" + tok[0] + "\" is not a number.");
        if (std::abs(r.radius) < 1e-9) r.radius = kFlatRadius;             // 0 = flat, as in most tables
        if (std::abs(r.radius) > kFlatRadius) r.radius = r.radius > 0 ? kFlatRadius : -kFlatRadius;
        if (!ParseNumber(tok[1], r.thickness) || r.thickness < 0.0)
            return fail(lineNo, "thickness \"" + tok[1] + "\" must be a number of at least 0.");
        if (!ParseNumber(tok[2], r.index) || r.index < 1.0)
            return fail(lineNo, "index \"" + tok[2] + "\" must be a number of at least 1 (1.0 = air).");
        for (size_t k = 3; k < tok.size(); ++k) {
            if (Lower(tok[k]) == "stop") { r.isStop = true; continue; }
            if (k == 3 && ParseNumber(tok[k], r.semiDiameter) && r.semiDiameter > 0.0) { r.hasSemiDiameter = true; continue; }
            return fail(lineNo, "unexpected \"" + tok[k] + "\" (semi-diameter must be a positive number, or the word stop).");
        }
        rows.push_back(r);
    }
    if (rows.empty()) { error = "No surfaces found."; return false; }

    // Vertex position of every surface, starting at z = 0.
    std::vector<double> vz(rows.size());
    double z = 0.0;
    for (size_t i = 0; i < rows.size(); ++i) { vz[i] = z; z += rows[i].thickness; }

    LensDesign d;
    d.surroundingIndex = 1.0;
    const double kGlass = 1.0 + 1e-9;

    for (size_t i = 0; i < rows.size(); ++i) {
        const Row& r = rows[i];
        const double before = (i == 0) ? 1.0 : rows[i - 1].index;

        if (r.isStop) {
            if (std::abs(before - r.index) > 1e-9 || r.index > kGlass)
                return fail(r.line, "a stop row must sit in air (index 1.0 before and after).");
            if (!r.hasSemiDiameter) return fail(r.line, "a stop row needs a semi-diameter.");
            if (d.stop.enabled) return fail(r.line, "only one aperture stop is supported.");
            d.stop.enabled = true;
            d.stop.z = vz[i];
            d.stop.semiDiameter = r.semiDiameter;
            continue;
        }
        if (r.index <= kGlass) continue;                                    // air behind this surface: no glass starts here

        // Glass starts at this surface and runs to the next real surface.
        if (i + 1 >= rows.size()) return fail(r.line, "the last surface cannot have glass behind it.");
        if (rows[i + 1].isStop) return fail(rows[i + 1].line, "an aperture stop cannot be inside glass.");
        const Row& next = rows[i + 1];

        Element e;
        e.name = "Element " + std::to_string(d.elements.size() + 1);
        e.frontRadius = r.radius;
        e.rearRadius = next.radius;
        e.centerThickness = r.thickness;
        e.n = r.index;
        e.z = vz[i] + 0.5 * r.thickness;
        e.cementToPrevious = before > kGlass;                               // glass already in front: glued

        // Clear aperture: the smaller of the two surfaces' values; else a sensible default.
        const bool a = r.hasSemiDiameter, b = next.hasSemiDiameter;
        if (a && b) e.semiDiameter = std::min(r.semiDiameter, next.semiDiameter);
        else if (a) e.semiDiameter = r.semiDiameter;
        else if (b) e.semiDiameter = next.semiDiameter;
        else {
            double smallest = 1e300;
            for (double R : {e.frontRadius, e.rearRadius}) if (!IsFlatRadius(R)) smallest = std::min(smallest, std::abs(R));
            e.semiDiameter = std::min(0.9 * smallest, 25.0);
        }
        if (e.centerThickness <= 0.0) return fail(r.line, "glass needs a thickness greater than 0.");
        d.elements.push_back(e);
    }
    if (d.elements.empty()) { error = "No glass found (every index is 1.0)."; return false; }

    SortByPosition(d);
    out = std::move(d);
    return true;
}

bool LoadPrescriptionFile(const std::filesystem::path& path, LensDesign& out, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { error = "Could not open the file."; return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    return ParsePrescription(ss.str(), out, error);
}

}
