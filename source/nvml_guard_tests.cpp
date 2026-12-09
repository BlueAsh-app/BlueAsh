// dlssgpu::guarded: a hardware fault inside the guarded call does not end the process; the call reports false and
// NVML stays off for the run. Run at -O2 too (the resume must survive optimization).
#include "dlss_gpu.h"
#include <cassert>
#include <cstdio>
#include <thread>
static volatile int* volatile nowhere=nullptr; // volatile pointer: the compiler cannot see the null and drop the store
int main(){
    int sum=0;assert(dlssgpu::guarded([&]{sum=41;}));assert(sum==41&&!dlssgpu::dead);
    bool ok=true;std::thread t([&]{ok=dlssgpu::guarded([&]{*nowhere=1;});});t.join(); // access violation on a worker thread
    assert(!ok&&dlssgpu::dead);
    assert(!dlssgpu::guarded([&]{sum=99;})&&sum==41); // NVML is left alone afterwards
    assert(!dlssgpu::Nvml().read().ok);
    std::puts("nvml guard tests passed");}
