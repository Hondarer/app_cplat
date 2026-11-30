#ifndef BENCH_TIMER_INJECT_H
#define BENCH_TIMER_INJECT_H

#include <cplat/clock/monotonic_time.h>
#ifdef __cplusplus
extern "C"
{
#endif
    int test_bench_elapsed_ns(const cplat_monotonic_time *start, const cplat_monotonic_time *end, uint64_t *output);
#ifdef __cplusplus
}
#endif

#endif /* BENCH_TIMER_INJECT_H */
