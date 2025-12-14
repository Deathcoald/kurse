#include "dep_resolver.h"
#include <future>
#include <dlfcn.h>
#include <link.h>
#include <iostream>
#include <sstream>
#include <functional>
#include <fcntl.h>
#include <unistd.h>
#include <elf.h>
#include <vector>
#include <string>
#include <set>
#include <filesystem>

using namespace std;
namespace fs = std::filesystem;

vector<void*> DepResolver::load_async(const vector<string> &libs) noexcept {
    vector<future<void*>> futs;

    for (auto &lib : libs) {
        futs.push_back(async(launch::async, [this, lib]() -> void* {
            cerr << "[dep] dlopen: " << lib << "\n";
            void *h = dlopen(lib.c_str(), RTLD_LAZY | RTLD_LOCAL);
            if (!h) {
                cerr << "[dep] dlopen failed: " << dlerror() << "\n";
            } else {
                set<string> visited;
                scan_elf_deps(lib, visited);
            }
            return h;
        }));
    }

    vector<void*> out; out.reserve(futs.size());
    for (auto &f : futs) out.push_back(f.get());
    return out;
}

string DepResolver::build_dep_graph(const string &root) {
    ostringstream out;
    function<void(const string&, int)> dfs;
    dfs = [&](const string &path, int depth) {
        out << string(depth * 2, ' ') << path << "\n";
        auto it = dependencies.find(path);
        if (it != dependencies.end()) {
            for (auto &dep : it->second) dfs(dep, depth + 1);
        }
    };
    dfs(root, 0);
    return out.str();
}

string DepResolver::resolve_lib_path(const string &name) const {
    const vector<string> search_paths = {
        "/lib64/",
        "/usr/lib64/",
        "/lib/x86_64-linux-gnu/",
        "/usr/lib/x86_64-linux-gnu/"
    };

    for (auto &p : search_paths) {
        fs::path full = fs::path(p) / name;
        if (fs::exists(full))
            return full.string();
    }

    return name;
}


void DepResolver::scan_elf_deps(const string &path, set<string> &visited) {
    string real_path = resolve_lib_path(path);
    if (visited.count(real_path)) return;
    visited.insert(real_path);

    int fd = open(real_path.c_str(), O_RDONLY);
    if (fd < 0) return;

    Elf64_Ehdr ehdr;
    pread(fd, &ehdr, sizeof(ehdr), 0);

    for (int i = 0; i < ehdr.e_phnum; i++) {
        Elf64_Phdr phdr;
        pread(fd, &phdr, sizeof(phdr), ehdr.e_phoff + i * sizeof(phdr));
        if (phdr.p_type != PT_DYNAMIC) continue;

        vector<Elf64_Dyn> dyns(phdr.p_filesz / sizeof(Elf64_Dyn));
        pread(fd, dyns.data(), phdr.p_filesz, phdr.p_offset);

        Elf64_Off strtab_off = 0;
        size_t strtab_size = 0;
        for (auto &d : dyns) {
            if (d.d_tag == DT_STRTAB) strtab_off = d.d_un.d_ptr;
            if (d.d_tag == DT_STRSZ) strtab_size = d.d_un.d_val;
        }
        if (!strtab_off || !strtab_size) break;

        vector<char> dynstr(strtab_size);
        pread(fd, dynstr.data(), strtab_size, strtab_off);

        vector<string> needed;
        for (auto &d : dyns)
            if (d.d_tag == DT_NEEDED) {
                string name = dynstr.data() + d.d_un.d_val;
                string full = resolve_lib_path(name);
                needed.push_back(full);
            }

        dependencies[real_path] = needed;

        for (auto &dep : needed)
            scan_elf_deps(dep, visited);

        break;
    }

    close(fd);
}
