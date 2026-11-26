#pragma once

#include "UI/Panels/Panels.h"
#include <imgui.h>
#include <cmath>
#include <cstdio>
#include <vector>

#include "Optics/OpticsCore.h"
namespace ls::ui {
	void DrawRayArrow(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float thickness);
}