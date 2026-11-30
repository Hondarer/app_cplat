#ifndef _IN_TEST_SRC
    #include "bench_timer.c"
#endif
#include "bench_timer.inject.h"
int test_bench_elapsed_ns(const cplat_monotonic_time *start, const cplat_monotonic_time *end, uint64_t *output)
{
    return elapsed_ns(start, end, output);
}
