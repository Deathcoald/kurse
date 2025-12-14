#pragma once
#include "elf_parse.h"
#include <string>
#include <cstdint>

class CacheManager {
public:
    bool load(const std::string &path, ElfMeta &m) noexcept;
    bool save(const std::string &path, const ElfMeta &m) noexcept;

private:
    static constexpr uint32_t MAGIC = 0x46454C46;
    static constexpr uint32_t VERSION = 1;

    uint32_t crc32(const uint8_t* data, size_t size) noexcept;
};
