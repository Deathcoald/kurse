#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <set>

using namespace std;

class DepResolver {
public:
    vector<void*> load_async(const vector<string> &libs) noexcept;

    string build_dep_graph(const string &root);

    void scan_elf_deps(const string &path, set<string> &visited);

    unordered_map<string, vector<string>> dependencies;
    
    string resolve_lib_path(const string &name) const;


private:
    string find_library_path(const string &libname);
};
