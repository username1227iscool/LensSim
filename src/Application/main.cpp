#include "Application/Application.h"
#include "Core/Log/Log.h"
#include <exception>

int main() {
    ls::Log::Init();
    try {
        ls::Application app(1600, 900, "Lens Simulator");
        return app.Run();
    } catch (const std::exception& e) {
        LS_ERROR("Fatal: {}", e.what());
        return 1;
    }
}
