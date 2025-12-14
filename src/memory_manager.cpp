#include "memory_manager.h"

#include <sys/mman.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <iostream>

using namespace std;

void* MemoryManager::reserve(uint64_t image_size) noexcept {
    const uint64_t page = 0x1000;
    image_size = (image_size + page - 1) & ~(page - 1);

    void* p = mmap(
        nullptr,
        image_size,
        PROT_NONE,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );

    if (p == MAP_FAILED) {
        perror("mmap reserve");
        return MAP_FAILED;
    }

    return p;
}

bool MemoryManager::map_segment(
    int fd,
    void* base,
    uint64_t vaddr,
    uint64_t file_offset,
    uint64_t filesz,
    uint64_t memsz,
    int prot
) noexcept
{
    const uint64_t page = 0x1000;

    uint64_t seg_start = vaddr & ~(page - 1);
    uint64_t seg_end   = (vaddr + memsz + page - 1) & ~(page - 1);
    uint64_t seg_size  = seg_end - seg_start;

    uint64_t file_off  = file_offset & ~(page - 1);
    uint64_t off_delta = file_offset - file_off;

    if (filesz > 0) {
        size_t map_size = filesz + off_delta;

        void* addr = mmap(
            (char*)base + seg_start,
            map_size,
            prot,
            MAP_PRIVATE | MAP_FIXED,
            fd,
            file_off
        );

        if (addr == MAP_FAILED) {
            cerr << "[mem] mmap segment failed: " << strerror(errno) << "\n";
            return false;
        }
    }

    if (memsz > filesz) {
        uint64_t bss_start = vaddr + filesz;
        uint64_t bss_size  = memsz - filesz;

        uint64_t bss_page_start = bss_start & ~(page - 1);
        uint64_t bss_page_end   = (bss_start + bss_size + page - 1) & ~(page - 1);
        uint64_t bss_map_size   = bss_page_end - bss_page_start;

        void* zbss = mmap(
            (char*)base + bss_page_start,
            bss_map_size,
            prot,
            MAP_PRIVATE | MAP_FIXED | MAP_ANONYMOUS,
            -1,
            0
        );

        if (zbss == MAP_FAILED) {
            cerr << "[mem] mmap bss failed: " << strerror(errno) << "\n";
            return false;
        }
    }

    return true;
}
