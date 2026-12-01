/* _incremental_internals -- incremental.c, opened up for its tests.
 *
 * A test library compiles this file in place of incremental.c. It adds access
 * to the private context and makes the oracle's two allocations fail on
 * demand.
 *
 * NOT a production component. Lives in tests/ to make that clear.
 */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

#include "avail_sites.h"

enum { FAIL_NONE, FAIL_SECOND_TABLE, FAIL_PAIR_LISTS };
static int g_fail = FAIL_NONE;

static int test_table_alloc(AvailSites **out, int32_t n_procs, int32_t n_sites)
{
    if (g_fail == FAIL_SECOND_TABLE) return -ENOMEM;
    return avail_sites_alloc(out, n_procs, n_sites);
}

static void *test_realloc(void *p, size_t size)
{
    if (g_fail == FAIL_PAIR_LISTS) return NULL;
    return realloc(p, size);
}

#define avail_sites_alloc test_table_alloc
#define realloc test_realloc
#include "incremental.c"
#undef avail_sites_alloc
#undef realloc

void inc_test_fail_alloc(int which) { g_fail = which; }

void inc_test_flip_active(Incremental *inc, int32_t site) { inc->act[site] ^= 1; }

/* The next set's stamp wraps to 0, and every mark holds the value that a wrap
 * without a reset would then use. */
void inc_test_before_stamp_wrap(Incremental *inc)
{
    for (int32_t s = 0; s < inc->n_sites; ++s) inc->mark[s] = 1;
    inc->stamp = UINT32_MAX;
}
