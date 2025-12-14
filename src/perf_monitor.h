#pragma once
#include <chrono>
#include <string>

using namespace std;

struct PerfMonitor {
    using clockt = chrono::high_resolution_clock;
    clockt::time_point t0;
    void start(){ t0 = clockt::now(); }
    double elapsed_ms() const {
        return chrono::duration<double,milli>(clockt::now() - t0).count();
    }
    string ascii_bar(double ms) {
    int len = (int)(ms * 5); 
    return string(len, '|');
}
};