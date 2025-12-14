#include "elf_parse.h"

#include <sys/stat.h>
#include <sys/mman.h>
#include <unistd.h>
#include <elf.h>
#include <cstring>
#include <vector>
#include <algorithm>

bool ElfParser::parse(int fd, const std::string &, ElfMeta &meta) noexcept {
    struct stat st{};
    if (fstat(fd, &st) == -1)
        return false;

    size_t fsize = st.st_size;
    size_t headmap = std::min<size_t>(fsize, 0x10000);

    void* map = mmap(nullptr, headmap, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map == MAP_FAILED)
        return false;

    unsigned char* ident = static_cast<unsigned char*>(map);
    if (memcmp(ident, ELFMAG, SELFMAG) != 0) {
        munmap(map, headmap);
        return false;
    }

    if (ident[EI_CLASS] != ELFCLASS64) {
        munmap(map, headmap);
        return false;
    }

    meta.is64 = true;

    Elf64_Ehdr eh{};
    memcpy(&eh, map, sizeof(eh));
    meta.entry = eh.e_entry;

    std::vector<Elf64_Phdr> phdrs(eh.e_phnum);
    if (pread(fd, phdrs.data(),
              eh.e_phnum * sizeof(Elf64_Phdr),
              eh.e_phoff) < 0) {
        munmap(map, headmap);
        return false;
    }

    uint64_t max_end = 0;

    for (const auto &ph : phdrs) {

        if (ph.p_type == PT_LOAD) {
            ElfSegment seg{};
            seg.vaddr  = ph.p_vaddr;
            seg.offset = ph.p_offset;
            seg.filesz = ph.p_filesz;
            seg.memsz  = ph.p_memsz;
            seg.flags  = ph.p_flags;

            meta.segments.push_back(seg);

            uint64_t end = ph.p_vaddr + ph.p_memsz;
            if (end > max_end)
                max_end = end;
        }

        else if (ph.p_type == PT_DYNAMIC && ph.p_filesz > 0) {
            std::vector<Elf64_Dyn> dyns(ph.p_filesz / sizeof(Elf64_Dyn));
            pread(fd, dyns.data(), ph.p_filesz, ph.p_offset);

            uint64_t strtab_off = 0;

            for (const auto &d : dyns) {
                if (d.d_tag == DT_STRTAB) {
                    uint64_t v = d.d_un.d_ptr;
                    for (const auto &p2 : phdrs) {
                        if (p2.p_type == PT_LOAD &&
                            v >= p2.p_vaddr &&
                            v < p2.p_vaddr + p2.p_filesz) {
                            strtab_off = p2.p_offset + (v - p2.p_vaddr);
                            break;
                        }
                    }
                }
            }

            if (!strtab_off)
                continue;

            for (const auto &d : dyns) {
                if (d.d_tag == DT_NEEDED) {
                    char buf[256]{};
                    pread(fd, buf, sizeof(buf) - 1,
                          strtab_off + d.d_un.d_val);
                    meta.dt_needed.emplace_back(buf);
                }
            }
        }
    }

    meta.image_size = (max_end + 0xfff) & ~0xfffULL;

    munmap(map, headmap);
    return true;
}
