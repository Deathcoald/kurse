#pragma once
#include "elf_parse.h"

class RelocOptimizer {
public:
    void optimize(const ElfMeta &m) noexcept;
};
