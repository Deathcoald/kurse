#include "cache_manager.h"
#include <cstdio>
#include <vector>
#include <cstring>

using namespace std;

uint32_t CacheManager::crc32(const uint8_t* data, size_t size) noexcept {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j)
            crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
    }
    return ~crc;
}

bool CacheManager::save(const string &path, const ElfMeta &m) noexcept {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;

    fwrite(&MAGIC, sizeof(MAGIC), 1, f);
    fwrite(&VERSION, sizeof(VERSION), 1, f);

    vector<uint8_t> payload;

    auto push = [&](const void* p, size_t sz) {
        const uint8_t* b = static_cast<const uint8_t*>(p);
        payload.insert(payload.end(), b, b + sz);
    };

    push(&m.is64, 1);
    push(&m.entry, sizeof(m.entry));
    push(&m.image_size, sizeof(m.image_size));

    uint64_t n = m.dt_needed.size();
    push(&n, sizeof(n));

    for (auto &s : m.dt_needed) {
        uint64_t len = s.size();
        push(&len, sizeof(len));
        push(s.data(), len);
    }

    uint32_t checksum = crc32(payload.data(), payload.size());

    fwrite(&checksum, sizeof(checksum), 1, f);
    fwrite(payload.data(), payload.size(), 1, f);

    fclose(f);
    return true;
}

bool CacheManager::load(const string &path, ElfMeta &m) noexcept {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;

    uint32_t magic = 0, version = 0;
    fread(&magic, sizeof(magic), 1, f);
    fread(&version, sizeof(version), 1, f);

    if (magic != MAGIC || version != VERSION) {
        fclose(f);
        return false;
    }

    uint32_t stored_crc;
    fread(&stored_crc, sizeof(stored_crc), 1, f);

    fseek(f, 0, SEEK_END);
    long end = ftell(f);
    long payload_pos = sizeof(MAGIC) + sizeof(VERSION) + sizeof(stored_crc);
    long payload_size = end - payload_pos;

    fseek(f, payload_pos, SEEK_SET);

    vector<uint8_t> payload(payload_size);
    fread(payload.data(), payload_size, 1, f);
    fclose(f);

    if (crc32(payload.data(), payload.size()) != stored_crc)
        return false;

    const uint8_t* p = payload.data();

    memcpy(&m.is64, p, 1); p += 1;
    memcpy(&m.entry, p, sizeof(m.entry)); p += sizeof(m.entry);
    memcpy(&m.image_size, p, sizeof(m.image_size)); p += sizeof(m.image_size);

    uint64_t n;
    memcpy(&n, p, sizeof(n)); p += sizeof(n);
    m.dt_needed.resize(n);

    for (uint64_t i = 0; i < n; i++) {
        uint64_t len;
        memcpy(&len, p, sizeof(len)); p += sizeof(len);
        m.dt_needed[i].assign((const char*)p, len);
        p += len;
    }

    return true;
}
