// File handling: New / Open / Save / Save As, presets, the unsaved-changes prompt, Ctrl+S/O/N.
// Menu items and shortcuts only set PanelState::fileRequest; everything happens here, once per frame.
// (Popups must be opened and drawn from the same place in the ImGui ID stack, which is why.)
#include "UI/Panels/Panels.h"
#include "Core/IO/LensFile.h"
#include "Core/IO/Prescription.h"
#include "Core/Log/Log.h"
#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ls::ui {
namespace fs = std::filesystem;
namespace {

// Dialog state that only this file needs.
bool        g_openSaveAs = false, g_openOpen = false, g_openConfirm = false;
FileAction  g_pending = FileAction::None;      // what to do once the user confirms discarding changes
fs::path    g_pendingPath;
char        g_nameBuf[96] = "";
std::string g_dialogError;

std::string SanitizeName(const char* raw) {
    std::string s;
    for (const char* p = raw; *p; ++p) {
        const char c = *p;
        if (std::strchr("<>:\"/\\|?*", c) || static_cast<unsigned char>(c) < 32) continue;
        s += c;
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    return s;
}

bool IsPreset(const fs::path& p) {
    std::error_code ec;
    return fs::equivalent(p.parent_path(), PresetDirectory(), ec) && !ec;
}

void DoNew(PanelState& s) {
    s.design = LensDesign{};
    s.selectedLens = -1;
    s.currentFile.clear();
    s.dirty = false;
    SetStatus(s, "New empty design");
}

bool LoadFrom(PanelState& s, const fs::path& path, std::string& error) {
    LensDesign loaded;
    const std::string ext = path.extension().string();
    const bool isTable = (ext == ".csv" || ext == ".txt");            // a prescription table, not a .lens file
    if (!(isTable ? LoadPrescriptionFile(path, loaded, error) : LoadLensFile(path, loaded, error))) {
        LS_WARN("Could not open {}: {}", path.string(), error);
        return false;
    }
    s.design = std::move(loaded);
    s.selectedLens = s.design.elements.empty() ? -1 : 0;
    // Presets and imported tables are never overwritten by Save: the first Save asks for a new name.
    s.currentFile = (isTable || IsPreset(path)) ? fs::path{} : path;
    s.dirty = false;
    SetStatus(s, std::string(isTable ? "Imported " : "Opened ") + path.filename().string() + (IsPreset(path) ? " (preset)" : ""));
    LS_INFO("Opened {} ({} lenses)", path.string(), s.design.elements.size());
    return true;
}

bool SaveTo(PanelState& s, const fs::path& path) {
    std::string error;
    if (!SaveLensFile(s.design, path, error)) {
        SetStatus(s, "Save failed: " + error);
        LS_ERROR("Save failed for {}: {}", path.string(), error);
        return false;
    }
    s.currentFile = path;
    s.dirty = false;
    SetStatus(s, "Saved " + path.filename().string());
    LS_INFO("Saved {}", path.string());
    return true;
}

// Run an action that discards the current document (after the user has agreed, or if nothing changed).
void Proceed(PanelState& s, FileAction action, const fs::path& path) {
    switch (action) {
        case FileAction::New:      DoNew(s); break;
        case FileAction::Open:     g_openOpen = true; g_dialogError.clear(); break;
        case FileAction::OpenPath: {
            std::string err;
            if (!LoadFrom(s, path, err)) SetStatus(s, "Could not open: " + err);
            break;
        }
        default: break;
    }
}

}

fs::path UserLensDirectory() { std::error_code ec; return fs::current_path(ec) / "lenses"; }
fs::path PresetDirectory()   { std::error_code ec; return fs::current_path(ec) / "assets" / "presets"; }
fs::path PrescriptionDirectory() { std::error_code ec; return fs::current_path(ec) / "assets" / "prescriptions"; }

std::vector<fs::path> ListFiles(const fs::path& dir, const char* extension) {
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && it->path().extension() == extension) files.push_back(it->path());
    std::sort(files.begin(), files.end());
    return files;
}

std::vector<fs::path> ListLensFiles(const fs::path& dir) { return ListFiles(dir, ".lens"); }

std::string DisplayName(const PanelState& s) {
    return s.currentFile.empty() ? "Untitled" : s.currentFile.filename().string();
}

void SetStatus(PanelState& s, const std::string& message) {
    s.status = message;
    s.statusUntil = ImGui::GetTime() + 5.0;
}

void DrawFileDialogs(PanelState& s) {
    ImGuiIO& io = ImGui::GetIO();

    // ---- Keyboard shortcuts (ignored while typing in a text box) ---------------------------
    if (io.KeyCtrl && !io.WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_S, false)) s.fileRequest = io.KeyShift ? FileAction::SaveAs : FileAction::Save;
        else if (ImGui::IsKeyPressed(ImGuiKey_O, false)) s.fileRequest = FileAction::Open;
        else if (ImGui::IsKeyPressed(ImGuiKey_N, false)) s.fileRequest = FileAction::New;
    }

    // ---- Handle a request made by the menu or a shortcut -------------------------------------
    const FileAction req = s.fileRequest;
    s.fileRequest = FileAction::None;
    switch (req) {
        case FileAction::Save:
            if (s.currentFile.empty()) { g_openSaveAs = true; }
            else SaveTo(s, s.currentFile);
            break;
        case FileAction::SaveAs: g_openSaveAs = true; break;
        case FileAction::New:
        case FileAction::Open:
        case FileAction::OpenPath:
            if (s.dirty) { g_pending = req; g_pendingPath = s.requestedPath; g_openConfirm = true; }
            else Proceed(s, req, s.requestedPath);
            break;
        default: break;
    }

    // ---- Unsaved changes ----------------------------------------------------------------------
    if (g_openConfirm) { ImGui::OpenPopup("Unsaved changes"); g_openConfirm = false; }
    if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("\"%s\" has changes that are not saved.", DisplayName(s).c_str());
        ImGui::Spacing();
        if (!s.currentFile.empty() && ImGui::Button("Save and continue")) {
            if (SaveTo(s, s.currentFile)) { Proceed(s, g_pending, g_pendingPath); ImGui::CloseCurrentPopup(); }
        }
        if (!s.currentFile.empty()) ImGui::SameLine();
        if (ImGui::Button("Discard changes")) {
            s.dirty = false;
            Proceed(s, g_pending, g_pendingPath);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // ---- Save As ------------------------------------------------------------------------------
    if (g_openSaveAs) {
        ImGui::OpenPopup("Save lens as");
        const std::string stem = s.currentFile.empty() ? "my_lens" : s.currentFile.stem().string();
        std::snprintf(g_nameBuf, sizeof g_nameBuf, "%s", stem.c_str());
        g_openSaveAs = false;
    }
    if (ImGui::BeginPopupModal("Save lens as", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextDisabled("Saved in: %s", UserLensDirectory().string().c_str());
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        const bool enter = ImGui::InputText("Name", g_nameBuf, sizeof g_nameBuf, ImGuiInputTextFlags_EnterReturnsTrue);
        const std::string name = SanitizeName(g_nameBuf);
        const fs::path target = UserLensDirectory() / (name + ".lens");
        std::error_code ec;
        const bool exists = !name.empty() && fs::exists(target, ec);
        if (name.empty()) ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "Enter a file name.");
        else if (exists) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s.lens already exists and will be replaced.", name.c_str());
        else ImGui::TextDisabled("%s.lens", name.c_str());

        ImGui::BeginDisabled(name.empty());
        if ((ImGui::Button(exists ? "Overwrite" : "Save") || (enter && !name.empty())) && SaveTo(s, target))
            ImGui::CloseCurrentPopup();
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // ---- Open ---------------------------------------------------------------------------------
    if (g_openOpen) { ImGui::OpenPopup("Open lens"); g_openOpen = false; }
    ImGui::SetNextWindowSize(ImVec2(460, 360), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Open lens", nullptr)) {
        if (!g_dialogError.empty()) ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "%s", g_dialogError.c_str());
        ImGui::BeginChild("fileList", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders);
        auto section = [&](const char* title, const fs::path& dir, const char* ext) {
            ImGui::SeparatorText(title);
            const std::vector<fs::path> files = ListFiles(dir, ext);
            if (files.empty()) ImGui::TextDisabled("No %s files in %s", ext, dir.string().c_str());
            for (const fs::path& f : files) {
                if (ImGui::Selectable(f.stem().string().c_str())) {
                    std::string err;
                    if (LoadFrom(s, f, err)) { g_dialogError.clear(); ImGui::CloseCurrentPopup(); }
                    else g_dialogError = f.filename().string() + ": " + err;
                }
            }
        };
        section("Your lenses", UserLensDirectory(), ".lens");
        section("Presets", PresetDirectory(), ".lens");
        section("Prescription tables (.csv, imported)", PrescriptionDirectory(), ".csv");
        section("Your prescription tables (.csv)", UserLensDirectory(), ".csv");
        ImGui::EndChild();
        if (ImGui::Button("Cancel")) { g_dialogError.clear(); ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
}

}
