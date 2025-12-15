#include <iostream>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <elf.h>
#include <chrono>
#include <set>

#include "elf_parse.h"
#include "memory_manager.h"
#include "dep_resolver.h"
#include "cache_manager.h"
#include "perf_monitor.h"
#include "reloc_optimizer.h"
#include <cstring>

using namespace std;

[[noreturn]]
static void fallback_to_ld(const char* target, char** argv, char** envp) {
    const char* ld = "/lib64/ld-linux-x86-64.so.2";

    std::vector<char*> new_argv;
    new_argv.push_back(const_cast<char*>(ld));
    new_argv.push_back(const_cast<char*>(target));

    for (int i = 2; argv[i]; i++)
        new_argv.push_back(argv[i]);

    new_argv.push_back(nullptr);

    execve(ld, new_argv.data(), envp);
    perror("execve fallback failed");
    _exit(127);
}



enum class LogLevel {
    ERROR = 0,
    WARN,
    INFO,
    DEBUG
};

static bool verbose = false;
static LogLevel log_level = LogLevel::ERROR;

#define LOG(lvl, msg) \
    do { \
        if (verbose && log_level >= lvl) { \
            cerr << msg << endl; \
        } \
    } while (0)

double run_ld(const std::string& path) {
    auto start = chrono::high_resolution_clock::now();
    std::string cmd = "/lib64/ld-linux-x86-64.so.2 " + path + " > /dev/null 2>&1";
    system(cmd.c_str());
    auto end = chrono::high_resolution_clock::now();
    return chrono::duration<double, std::milli>(end - start).count();
}

int main(int argc, char **argv){

    if (argc < 2) {
        cerr << "Usage: fastelf-loader "
                "[--deps-graph] "
                "[--profile] "
                "[--verbose] "
                "[--log-level=debug|info|warn|error] "
                "[--compare-with-ld] <exe>\n";
        return 1;
    }

    bool show_dep_graph = false;
    bool compare_ld = false;
    bool profile = false;
    string target_path;

    for (int i = 1; i < argc; i++) {
        string arg = argv[i];

        if (arg == "--deps-graph") {
            show_dep_graph = true;
        }
        else if (arg == "--compare-with-ld") {
            compare_ld = true;
        }
        else if (arg == "--profile") {
            profile = true;
        }
        else if (arg == "--verbose") {
            verbose = true;
            log_level = LogLevel::INFO;
        }
        else if (arg.rfind("--log-level=", 0) == 0) {
            verbose = true;
            string lvl = arg.substr(strlen("--log-level="));

            if (lvl == "debug") log_level = LogLevel::DEBUG;
            else if (lvl == "info") log_level = LogLevel::INFO;
            else if (lvl == "warn") log_level = LogLevel::WARN;
            else if (lvl == "error") log_level = LogLevel::ERROR;
            else {
                cerr << "Unknown log level: " << lvl << endl;
                return 1;
            }
        }
        else {
            target_path = arg;
        }
    }

    if (target_path.empty()) {
        cerr << "Executable path not specified\n";
        return 1;
    }

    int fd = open(target_path.c_str(), O_RDONLY);
    if (fd < 0) {
        perror("open");
        fallback_to_ld(target_path.c_str(), argv, environ);
    }


    ElfParser parser;
    MemoryManager mem;
    DepResolver deps;
    CacheManager cache;
    PerfMonitor pm;
    RelocOptimizer reloc;

    ElfMeta meta;
    string cachefile = target_path + ".fastelf.cache";

    pm.start();
    if (cache.load(cachefile, meta)) {
        LOG(LogLevel::INFO, "[cache] metadata loaded");
    } else {
        if (!parser.parse(fd, target_path, meta)) {
            cerr << "[ERR] ELF parse failed\n";
            close(fd);
            fallback_to_ld(target_path.c_str(), argv, environ);
        }

        cache.save(cachefile, meta);
        LOG(LogLevel::INFO, "[parse] metadata parsed and cached");
    }
    double t_parse = pm.elapsed_ms();

    if (show_dep_graph) {
        set<string> visited;
        for (auto &lib : meta.dt_needed) {
            deps.scan_elf_deps(lib, visited);
        }

        vector<string> all_deps(visited.begin(), visited.end());
        LOG(LogLevel::INFO, "[deps] prefetching dependencies");
        deps.load_async(all_deps);

        cout << "=== Dependency Graph ===\n";
        for (auto &lib : meta.dt_needed) {
            string root = deps.resolve_lib_path(lib);
            cout << deps.build_dep_graph(root) << endl;
        }
    }


    pm.start();
    void *base = mem.reserve(meta.image_size + 0x1000);
    double t_reserve = pm.elapsed_ms();

    if (base == MAP_FAILED) {
        cerr << "[ERR] reserve failed\n";
        close(fd);
        fallback_to_ld(target_path.c_str(), argv, environ);
    }


    LOG(LogLevel::DEBUG, "[mem] reserved base=" << base);

    pm.start();
    for (auto& seg : meta.segments) {
        int prot = 0;
        if (seg.flags & PF_R) prot |= PROT_READ;
        if (seg.flags & PF_W) prot |= PROT_WRITE;
        if (seg.flags & PF_X) prot |= PROT_EXEC;

        LOG(LogLevel::DEBUG,
            "[map] vaddr=0x" << hex << seg.vaddr
            << " filesz=" << dec << seg.filesz
            << " memsz=" << seg.memsz);

        if (!mem.map_segment(
            fd,
            base,
            seg.vaddr,
            seg.offset,
            seg.filesz,
            seg.memsz,
            prot
        )) {
            cerr << "[ERR] map_segment failed\n";
            close(fd);
            fallback_to_ld(target_path.c_str(), argv, environ);
        }
    }
    double t_map = pm.elapsed_ms();

    pm.start();
    auto handles = deps.load_async(meta.dt_needed);
    for (auto h : handles) {
        if (!h) {
            cerr << "[ERR] dependency load failed\n";
            close(fd);
            fallback_to_ld(target_path.c_str(), argv, environ);
        }
    }

    double t_deps = pm.elapsed_ms();

    reloc.optimize(meta);

    if (profile) {
        cout << "\n=== Performance ===\n";
        cout << "[parse]   " << pm.ascii_bar(t_parse)   << " (" << t_parse   << " ms)\n";
        cout << "[reserve] " << pm.ascii_bar(t_reserve) << " (" << t_reserve << " ms)\n";
        cout << "[map]     " << pm.ascii_bar(t_map)     << " (" << t_map     << " ms)\n";
        cout << "[deps]    " << pm.ascii_bar(t_deps)    << " (" << t_deps    << " ms)\n";
    }

    double total_ms = t_parse + t_reserve + t_map + t_deps;

    if (compare_ld) {
        double ld_ms = run_ld(target_path);
        cout << "\n=== Compare with system ld.so ===\n";
        cout << "[ld.so]    " << ld_ms    << " ms\n";
        cout << "[fastelf]  " << total_ms << " ms\n";
        cout << "[gain]     " << ((ld_ms - total_ms) / ld_ms) * 100.0 << "%\n";
    }
    cout << "[stats ms] " << total_ms << endl;

    close(fd);
    return 0;
}
