#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

class HalMemory {
 public:
  using PsramBuffer = std::unique_ptr<uint8_t[]>;
  static inline bool psramAvailable = true;
  static PsramBuffer allocatePsram(size_t bytes) {
    return psramAvailable ? std::make_unique<uint8_t[]>(bytes) : nullptr;
  }
};
