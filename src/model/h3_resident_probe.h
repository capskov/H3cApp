/* Isolated GXS resident pressure diagnostic; inactive without GXS_TRACE. */
#pragma once
#include "h3_gpu.h"
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static inline int h3_resident_probe(h3_gpu *gpu, const char *phase, int block, int ignored) {
    (void)ignored;
    const char *start = getenv("GXS_SWAP_BASE_PAGES");
    if (!getenv("GXS_TRACE") || !start) return 0;
    vm_statistics64_data_t vm = {0};
    mach_msg_type_number_t n = HOST_VM_INFO64_COUNT;
    mach_port_t host = mach_host_self();
    kern_return_t rc = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&vm, &n);
    mach_port_deallocate(mach_task_self(), host);
    if (rc != KERN_SUCCESS) {
        fprintf(stderr, "GXS_PROBE unable to read Swap counters: %d\n", rc);
        return 1;
    }
    unsigned long long base = strtoull(start, NULL, 10);
    unsigned long long delta = vm.swapouts >= base ?
        (vm.swapouts - base) * vm_kernel_page_size : 0;
    struct task_vm_info task = {0};
    n = TASK_VM_INFO_COUNT;
    (void)task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&task, &n);
    h3_gpu_stats s = {0};
    if (gpu) h3_gpu_get_stats(gpu, &s);
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const int stop = delta >= 128ULL * 1024 * 1024;
    fprintf(stderr, "GXS_PROBE ts=%.6f phase=%s index=%d swap=%llu wired_pages=%u compressor_pages=%u external_pages=%u page_size=%lu footprint=%llu metal=%llu tracked_live=%llu tracked_peak=%llu tracked_total=%llu submissions=%llu stop=%d\n",
        (double)now.tv_sec + (double)now.tv_nsec / 1e9, phase, block,
        delta, vm.wire_count, vm.compressor_page_count, vm.external_page_count,
        (unsigned long)vm_kernel_page_size, (unsigned long long)task.phys_footprint,
        (unsigned long long)h3_probe_metal_bytes(gpu),
        (unsigned long long)s.live_bytes, (unsigned long long)s.peak_live_bytes,
        (unsigned long long)s.allocated_bytes, (unsigned long long)s.submissions, stop);
    return stop;
}
static inline void h3_resident_probe_pace(unsigned index) {
    const char *s = getenv("GXS_PACE_MS");
    int ms = s ? atoi(s) : 0;
    if (getenv("GXS_TRACE") && ms > 0 && ms <= 500 && (index + 1) % 2 == 0) {
        struct timespec wait = {0, (long)ms * 1000000L};
        nanosleep(&wait, NULL);
    }
}
