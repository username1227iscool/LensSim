#pragma once
// Thin wrapper over spdlog. Console + lenssimulator.log (useful in Dist builds with no console).
#include <spdlog/spdlog.h>

namespace ls::Log {
void Init();
}

#define LS_TRACE(...) ::spdlog::trace(__VA_ARGS__)
#define LS_DEBUG(...) ::spdlog::debug(__VA_ARGS__)
#define LS_INFO(...)  ::spdlog::info(__VA_ARGS__)
#define LS_WARN(...)  ::spdlog::warn(__VA_ARGS__)
#define LS_ERROR(...) ::spdlog::error(__VA_ARGS__)
