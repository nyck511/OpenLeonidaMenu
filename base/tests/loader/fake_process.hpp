#pragma once

#include "ol_loader/read_probe.hpp"
#include <cstdint>

#include <functional>
#include <optional>
#include <span>

namespace fake_process {
extern std::function<bool(uint64_t, std::span<uint8_t>)> read;
extern std::function<void(const char *)> log;
extern std::optional<ol::loader::ReadState> forcedReadState;
extern ol::loader::ReadState headerReadState;
} // namespace fake_process
