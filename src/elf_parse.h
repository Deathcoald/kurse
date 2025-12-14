#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct ElfSegment {
    uint64_t vaddr;
    uint64_t offset;
    uint64_t filesz;
    uint64_t memsz;
    uint32_t flags;
};

struct ElfMeta {
    bool is64 = false;
    uint64_t entry = 0;

    std::vector<ElfSegment> segments;     
    std::vector<std::string> dt_needed; 

    uint64_t image_size = 0;
};

class ElfParser {
public:
    bool parse(int fd, const std::string &path, ElfMeta &meta) noexcept;
};
