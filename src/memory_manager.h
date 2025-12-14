#pragma once
#include <cstdint>

class MemoryManager {
public:
    void* reserve(uint64_t image_size) noexcept;

    bool map_segment(
        int fd,
        void* base,
        uint64_t vaddr,
        uint64_t file_offset,
        uint64_t filesz,
        uint64_t memsz,
        int prot
    ) noexcept;
};
