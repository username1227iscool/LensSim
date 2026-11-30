#pragma once
// Import a lens "prescription" table - the format used in patents, textbooks and optical design
// software - and turn it into a LensDesign.
//
// One row per surface, front to back:
//
//     radius, thickness, index, semi_diameter [, stop]
//
//   radius         mm. + = centre of curvature on the right. 0, "inf" or "flat" = flat surface.
//   thickness      mm from this surface to the next one (along the axis).
//   index          refractive index of the medium BEHIND this surface (1.0 = air).
//   semi_diameter  mm, optional (a sensible value is chosen if you leave it out).
//   stop           put the word "stop" on a flat air-to-air row to mark the aperture stop.
//
// Commas, spaces, tabs and semicolons all work as separators; "#" starts a comment; a header line
// (non-numeric first word) is skipped. Glass followed directly by glass is read as a CEMENTED pair.
//
// Example (a singlet):
//     60.0,  6.0, 1.5168, 15
//    -60.0, 80.0, 1.0,    15
#include "Optics/LensSystem/LensDesign.h"
#include <filesystem>
#include <string>

namespace ls {

// On failure returns false, sets `error` (with the line number) and leaves `out` untouched.
bool ParsePrescription(const std::string& text, LensDesign& out, std::string& error);
bool LoadPrescriptionFile(const std::filesystem::path& path, LensDesign& out, std::string& error);

}
