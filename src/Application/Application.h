#pragma once
#include "UI/Panels/Panels.h"

struct GLFWwindow;

namespace ls {
class Application {
public:
    Application(int width, int height, const char* title);
    ~Application();
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    int Run();

private:
    GLFWwindow* m_window = nullptr;
    ui::PanelState m_panels;
};
}
