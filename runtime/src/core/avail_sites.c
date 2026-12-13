/* avail_sites — O(1) add/del dual-index event book-keeping.
 *
 * See avail_sites.h for the design rationale. The implementation is a
 * straight C port of kmos's Fortran avail_sites(proc, k, switch) array
 * (kmos-main/kmos/fortran_src/base.mpy:88-302), differing only in:
 *
 * 1. 0-indexed (Fortran was 1-indexed; we use -1 for "not enrolled"
 *    where Fortran used 0).
 * 2. Two separate flat allocations (`site_at`, `slot_of`) with explicit
 *    `proc * n_sites + …` strides instead of a Fortran 3-D allocatable.
 * 3. We carry per-proc rates and a cum_rates running-sum here, where
 *    kmos has those in a sibling `accum_rates[]` array. Same data,
 *    one struct.
 *
 * No internal allocations after setup. All the per-step
 * book-keeping is in-place pointer arithmetic.
 */

#include "avail_sites.h"
#ifdef PYLATKMC_OBSERVE
#include "proclist.h"
#endif

#include <assert.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#ifdef PYLATKMC_INCREMENTAL
#include <stdio.h>
#endif
#include <stdlib.h>
#include <string.h>

/* In units of 2^-1074 a binary64 rate is below 2^2098. Both the
 * process count and site count are positive int32, adding at most 62 bits. */
_Static_assert(FLT_RADIX == 2 && DBL_MANT_DIG == 53 && DBL_MAX_EXP == 1024 &&
               DBL_MIN_EXP == -1021, "binary64 rates required");
enum { MAX_WORDS = (2098 + 62 + 63) / 64 };

typedef struct {
    uint64_t mantissa;
    int exponent;
} RateParts;

struct AvailSites {
    int32_t  n_procs;
    int32_t  n_sites;

    /* Dense list of enrolled sites per proc.
     * Indexed as site_at[proc * n_sites + k] for k in [0, n_sites_per_proc[proc]). */
    int32_t *site_at;

    /* Reverse map: slot_of[proc * n_sites + site] = k or -1 if not enrolled. */
    int32_t *slot_of;

    /* Per-proc enrolment count. */
    int32_t *n_sites_per_proc;

    /* Per-proc rate constant, set by avail_sites_set_rate. */
    double  *rates;

    RateParts *parts;
    uint64_t *prefixes;  /* little-endian integer prefix sums in units of 2^unit */
    int unit, words, dirty;
    double total;        /* rounded once for the clock */

#ifdef PYLATKMC_OBSERVE
    uint32_t *writes;   /* neighbour codes written by each process */
    uint32_t *frozen;   /* neighbour codes reaching z < 2 from each anchor */
#endif

#ifdef PYLATKMC_INCREMENTAL
    /* Per-site index: [n_sites * AVAIL_SITES_MAX_PER_SITE] and [n_sites]. */
    int32_t *site_procs;
    uint8_t *n_at_site;
#endif
};

static inline size_t pair_idx(const AvailSites *as, int32_t proc, int32_t key)
{
    return (size_t)proc * (size_t)as->n_sites + (size_t)key;
}

int avail_sites_alloc(AvailSites **out, int32_t n_procs, int32_t n_sites)
{
    if (!out || n_procs <= 0 || n_sites <= 0) return -EINVAL;
    *out = NULL;

    AvailSites *as = calloc(1, sizeof *as);
    if (!as) return -ENOMEM;

    as->n_procs = n_procs;
    as->n_sites = n_sites;

    size_t pair = (size_t)n_procs * (size_t)n_sites;
    as->site_at          = malloc(pair * sizeof *as->site_at);
    as->slot_of          = malloc(pair * sizeof *as->slot_of);
    as->n_sites_per_proc = calloc((size_t)n_procs, sizeof *as->n_sites_per_proc);
    as->rates            = calloc((size_t)n_procs, sizeof *as->rates);
    as->parts            = calloc((size_t)n_procs, sizeof *as->parts);
    as->prefixes         = calloc((size_t)n_procs + 1, MAX_WORDS * sizeof *as->prefixes);
    as->dirty = 1;

    if (!as->site_at || !as->slot_of || !as->n_sites_per_proc
        || !as->rates || !as->parts || !as->prefixes) {
        avail_sites_free(as);
        return -ENOMEM;
    }

#ifdef PYLATKMC_INCREMENTAL
    as->site_procs = malloc((size_t)n_sites * AVAIL_SITES_MAX_PER_SITE * sizeof *as->site_procs);
    as->n_at_site  = calloc((size_t)n_sites, sizeof *as->n_at_site);
    if (!as->site_procs || !as->n_at_site) {
        avail_sites_free(as);
        return -ENOMEM;
    }
#endif

    /* slot_of starts as -1 everywhere (no site enrolled for any proc). */
    for (size_t i = 0; i < pair; ++i) as->slot_of[i] = -1;
    /* site_at content is undefined while not enrolled; clear for cleanliness. */
    memset(as->site_at, 0, pair * sizeof *as->site_at);

    *out = as;
    return 0;
}

void avail_sites_free(AvailSites *as)
{
    if (!as) return;
    free(as->site_at);
    free(as->slot_of);
    free(as->n_sites_per_proc);
    free(as->rates);
    free(as->parts);
    free(as->prefixes);
#ifdef PYLATKMC_OBSERVE
    free(as->writes);
    free(as->frozen);
#endif
#ifdef PYLATKMC_INCREMENTAL
    free(as->site_procs);
    free(as->n_at_site);
#endif
    free(as);
}

void avail_sites_set_rate(AvailSites *as, int32_t proc, double rate)
{
    if (!as || proc < 0 || proc >= as->n_procs) return;
    as->dirty = 1;
    as->total = NAN;
    as->rates[proc] = rate;
}

void avail_sites_clear(AvailSites *as)
{
    if (!as) return;
    /* Reset slot_of to -1 only for currently-enrolled (proc, site) pairs.
     * For typical workloads (fraction enrolled ≪ 1) this is much cheaper
     * than memset'ing the entire n_procs * n_sites table.
     *
     * We walk site_at[] up to n_sites_per_proc[proc] to find the enrolled
     * sites, then clear their slot_of entries.
     */
    for (int32_t p = 0; p < as->n_procs; ++p) {
        int32_t n = as->n_sites_per_proc[p];
        for (int32_t k = 0; k < n; ++k) {
            int32_t s = as->site_at[pair_idx(as, p, k)];
            as->slot_of[pair_idx(as, p, s)] = -1;
#ifdef PYLATKMC_INCREMENTAL
            as->n_at_site[s] = 0;
#endif
        }
        as->n_sites_per_proc[p] = 0;
    }
    as->total = 0.0;
}

#ifdef PYLATKMC_OBSERVE
int avail_sites_freeze_base(AvailSites *as, const Lattice *lat)
{
    _Static_assert(N_NEIGHBOUR_CODES <= 32, "widen the write mask");
    if (lat->n_layers < 3 || as->n_procs != pylatkmc_n_procs) return -EINVAL;
    as->writes = calloc(as->n_procs, sizeof *as->writes);
    as->frozen = calloc(as->n_sites, sizeof *as->frozen);
    if (!as->writes || !as->frozen) return -ENOMEM;

    /* Reuse the generated action lists. No process numbering, direction
     * assumptions or special cases for swaps and multi-site events. */
    int32_t row[N_NEIGHBOUR_CODES];
    for (int c = 0; c < N_NEIGHBOUR_CODES; ++c) row[c] = c;
    Lattice identity = {.coord_table = row};
    for (int p = 0; p < as->n_procs; ++p) {
        State probe = {.probe_writes = &as->writes[p]};
        pylatkmc_apply_table[p](&probe, &identity, 0);
        if (!as->writes[p]) return -EINVAL;
    }
    for (int s = 0; s < as->n_sites; ++s) {
        for (int c = 0; c < N_NEIGHBOUR_CODES; ++c) {
            int t = lattice_coord_at(lat, s, (NeighbourCode)c);
            if (t >= 0 && t < lat->n_sites && lat->layer_index[t] < 2)
                as->frozen[s] |= UINT32_C(1) << c;
        }
    }
    return 0;
}
#endif

void avail_sites_add(AvailSites *as, int32_t proc, int32_t site)
{
    if (!as || proc < 0 || proc >= as->n_procs) return;
    if (site < 0 || site >= as->n_sites) return;

#ifdef PYLATKMC_OBSERVE
    if (as->frozen && (as->frozen[site] & as->writes[proc])) return;
#endif
    /* It's a programming error to add a pair that's already enrolled; assert
     * in debug builds, no-op in release for safety. */
    assert(as->slot_of[pair_idx(as, proc, site)] == -1
           && "avail_sites_add: (proc, site) already enrolled");
    if (as->slot_of[pair_idx(as, proc, site)] != -1) return;

#ifdef PYLATKMC_INCREMENTAL
    uint8_t at_site = as->n_at_site[site];
    if (at_site >= AVAIL_SITES_MAX_PER_SITE) {
        fprintf(stderr,
                "[avail_sites] per-site enrolment index overflow at site %d: "
                "%d Processes enrolled, and adding Process %d passes the limit "
                "AVAIL_SITES_MAX_PER_SITE = %d; stopping\n",
                (int)site, (int)at_site, (int)proc, AVAIL_SITES_MAX_PER_SITE);
        abort();
    }
    as->site_procs[(size_t)site * AVAIL_SITES_MAX_PER_SITE + at_site] = proc;
    as->n_at_site[site] = (uint8_t)(at_site + 1);
#endif

    int32_t k = as->n_sites_per_proc[proc];
    as->site_at[pair_idx(as, proc, k)] = site;
    as->slot_of[pair_idx(as, proc, site)] = k;
    as->n_sites_per_proc[proc] = k + 1;
}

void avail_sites_del(AvailSites *as, int32_t proc, int32_t site)
{
    if (!as || proc < 0 || proc >= as->n_procs) return;
    if (site < 0 || site >= as->n_sites) return;

    int32_t k = as->slot_of[pair_idx(as, proc, site)];
    assert(k >= 0 && "avail_sites_del: (proc, site) not enrolled");
    if (k < 0) return;

    int32_t last = as->n_sites_per_proc[proc] - 1;
    if (k != last) {
        /* Move the last entry into the freed slot. */
        int32_t moved_site = as->site_at[pair_idx(as, proc, last)];
        as->site_at[pair_idx(as, proc, k)] = moved_site;
        as->slot_of[pair_idx(as, proc, moved_site)] = k;
    }
    /* Mark our slot vacant; whoever moved into it is already pointed at by slot_of. */
    as->slot_of[pair_idx(as, proc, site)] = -1;
    as->n_sites_per_proc[proc] = last;
#ifdef PYLATKMC_INCREMENTAL
    int32_t *procs = as->site_procs + (size_t)site * AVAIL_SITES_MAX_PER_SITE;
    for (int32_t j = as->n_at_site[site] - 1; j >= 0; --j) {
        if (procs[j] == proc) {
            procs[j] = procs[--as->n_at_site[site]];    /* swap-last */
            break;
        }
    }
#endif
}

#ifdef PYLATKMC_INCREMENTAL
int32_t avail_sites_del_site(AvailSites *as, int32_t site)
{
    if (!as || site < 0 || site >= as->n_sites) return 0;
    const int32_t *procs = as->site_procs + (size_t)site * AVAIL_SITES_MAX_PER_SITE;
    int32_t n = as->n_at_site[site];
    /* From the back, so each del pops the last entry. */
    for (int32_t j = n - 1; j >= 0; --j) avail_sites_del(as, procs[j], site);
    return n;
}

int32_t avail_sites_count_at_site(const AvailSites *as, int32_t site)
{
    if (!as || site < 0 || site >= as->n_sites) return 0;
    return as->n_at_site[site];
}

int32_t avail_sites_proc_at_site(const AvailSites *as, int32_t site, int32_t j)
{
    if (!as || site < 0 || site >= as->n_sites) return -1;
    if (j < 0 || j >= as->n_at_site[site]) return -1;
    return as->site_procs[(size_t)site * AVAIL_SITES_MAX_PER_SITE + (size_t)j];
}
#endif

/* Store each positive rate as an odd integer times a power of two. Removing
 * trailing zeros also handles subnormals without a special exponent case.
 * All processes share the smallest such power, independent of enrolment. */
static void prepare_rates(AvailSites *as)
{
    int low = DBL_MAX_EXP, high = DBL_MIN_EXP - DBL_MANT_DIG;
    for (int32_t p = 0; p < as->n_procs; ++p) {
        double rate = as->rates[p];
        if (!isfinite(rate) || rate < 0) {
            as->total = NAN;
            return;
        }
        RateParts *r = &as->parts[p];
        r->mantissa = 0;
        if (!rate) continue;
        int exponent;
        uint64_t m = (uint64_t)ldexp(frexp(rate, &exponent), DBL_MANT_DIG);
        int zeros = __builtin_ctzll(m);
        r->mantissa = m >> zeros;
        r->exponent = exponent - DBL_MANT_DIG + zeros;
        if (r->exponent < low) low = r->exponent;
        if (exponent > high) high = exponent;
    }
    as->unit = low;
    as->words = high > low ? (high - low + 62 + 63) / 64 : 1;
    /* A wider stride can put an old sum inside prefix zero. */
    memset(as->prefixes, 0, as->words * sizeof *as->prefixes);
    as->dirty = 0;
}

/* Prefix zero precedes process 0. Only use the limbs needed by this model. */
static uint64_t *prefix(const AvailSites *as, int32_t end)
{
    return as->prefixes + (size_t)end * as->words;
}

static int bit_length(const uint64_t *a, int n)
{
    while (n && !a[n - 1]) --n;
    return n ? 64 * n - __builtin_clzll(a[n - 1]) : 0;
}

/* Low word of a >> shift, with implicit zero extension. */
static uint64_t shifted(const uint64_t *a, int n, int shift)
{
    int i = shift / 64, b = shift % 64;
    if (i >= n) return 0;
    uint64_t word = a[i] >> b;
    if (b && i + 1 < n) word |= a[i + 1] << (64 - b);
    return word;
}

/* Round once to nearest, ties to even, for the exponential clock only.
 * All discarded bits participate, even for rates many limbs apart. */
static double rounded(const AvailSites *as, const uint64_t *a)
{
    int shift = bit_length(a, as->words) - DBL_MANT_DIG;
    if (shift <= 0) return ldexp((double)a[0], as->unit);
    uint64_t top = shifted(a, as->words, shift);
    int guard = shift - 1;
    if ((a[guard / 64] >> (guard % 64)) & 1) {
        uint64_t sticky = a[guard / 64] & ((UINT64_C(1) << (guard % 64)) - 1);
        for (int i = 0; i < guard / 64; ++i) sticky |= a[i];
        if (sticky || (top & 1)) ++top;
    }
    return ldexp((double)top, as->unit + shift);
}

void avail_sites_refresh_cum_rates(AvailSites *as)
{
    if (!as) return;
    if (as->dirty) {
        prepare_rates(as);
        if (as->dirty) return;  /* invalid rate, including an inactive one */
    }
    for (int32_t p = 0; p < as->n_procs; ++p) {
        uint64_t *sum = prefix(as, p + 1);
        memcpy(sum, prefix(as, p), as->words * sizeof *sum);
        RateParts r = as->parts[p];
        if (!r.mantissa || !as->n_sites_per_proc[p]) continue;
        int shift = r.exponent - as->unit;
        int i = shift / 64, b = shift % 64;
        /* The product fits in 84 bits. Add its low shifted limb first,
         * then propagate the remaining product and carry together. */
        __uint128_t product = (__uint128_t)r.mantissa * as->n_sites_per_proc[p];
        __uint128_t add = (__uint128_t)sum[i] + ((uint64_t)product << b);
        sum[i++] = (uint64_t)add;
        __uint128_t carry = (product >> (64 - b)) + (add >> 64);
        while (carry) {
            if (i >= as->words) {
                as->total = NAN;
                return;
            }
            carry += sum[i];
            sum[i++] = (uint64_t)carry;
            carry >>= 64;
        }
    }
    as->total = rounded(as, prefix(as, as->n_procs));
}

double avail_sites_r_tot(const AvailSites *as)
{
    return as ? as->total : 0.0;
}

static int less(const uint64_t *a, const uint64_t *b, int n)
{
    while (n--) {
        if (a[n] != b[n]) return a[n] < b[n];
    }
    return 0;
}

/* a -= b, for a >= b. */
static void subtract(uint64_t *a, const uint64_t *b, int n)
{
    uint64_t borrow = 0;
    for (int i = 0; i < n; ++i) {
        __uint128_t diff = (__uint128_t)a[i] - b[i] - borrow;
        a[i] = (uint64_t)diff;
        borrow = diff >> 127;
    }
}

int avail_sites_select(const AvailSites *as, Rng *rng, uint64_t (*next)(Rng *),
                       int32_t *out_proc, int32_t *out_site)
{
    if (!as || !rng || !next || !out_proc || !out_site) return -EINVAL;
    if (!isfinite(as->total)) return -ERANGE;
    if (!as->total) return -ENODATA;

    /* Ticket stream v1: bit_length(total - 1) low bits, low word first.
     * Retry the entire ticket on rejection. A singleton uses no words. */
    const uint64_t *total = prefix(as, as->n_procs);
    uint64_t ticket[MAX_WORDS] = {0};
    uint64_t one[MAX_WORDS] = {1};
    memcpy(ticket, total, as->words * sizeof *ticket);
    subtract(ticket, one, as->words);
    int bits = bit_length(ticket, as->words);
    int n = (bits + 63) / 64;
    do {
        for (int i = 0; i < n; ++i) ticket[i] = next(rng);
        if (bits % 64) ticket[n - 1] &= (UINT64_C(1) << (bits % 64)) - 1;
    } while (!less(ticket, total, as->words));

    int32_t lo = 0, hi = as->n_procs - 1;
    while (lo < hi) {
        int32_t mid = lo + (hi - lo) / 2;
        if (less(ticket, prefix(as, mid + 1), as->words)) hi = mid;
        else lo = mid + 1;
    }
    subtract(ticket, prefix(as, lo), as->words);
    RateParts r = as->parts[lo];
    if (!r.mantissa) return -ERANGE;
    /* After removing the rate's power of two, the residual is strictly
     * below count * mantissa (at most 84 bits). */
    int shift = r.exponent - as->unit;
    __uint128_t residual = shifted(ticket, as->words, shift);
    residual |= (__uint128_t)shifted(ticket, as->words, shift + 64) << 64;
    __uint128_t slot = residual / r.mantissa;
    if (slot >= (uint32_t)as->n_sites_per_proc[lo]) return -ERANGE;
    *out_proc = lo;
    *out_site = as->site_at[pair_idx(as, lo, (int32_t)slot)];
    return 0;
}

#ifdef PYLATKMC_REPLAY_ORDER
int32_t avail_sites_slot_of(const AvailSites *as, int32_t proc, int32_t site)
{
    if (!as || proc < 0 || proc >= as->n_procs || site < 0 || site >= as->n_sites)
        return -1;
    return as->slot_of[pair_idx(as, proc, site)];
}
#endif

int32_t avail_sites_n_procs(const AvailSites *as)   { return as ? as->n_procs : 0; }
int32_t avail_sites_n_sites(const AvailSites *as)   { return as ? as->n_sites : 0; }

int32_t avail_sites_count(const AvailSites *as, int32_t proc)
{
    if (!as || proc < 0 || proc >= as->n_procs) return 0;
    return as->n_sites_per_proc[proc];
}

int32_t avail_sites_is_enrolled(const AvailSites *as, int32_t proc, int32_t site)
{
    if (!as) return -1;
    if (proc < 0 || proc >= as->n_procs) return -1;
    if (site < 0 || site >= as->n_sites) return -1;
    return (as->slot_of[pair_idx(as, proc, site)] >= 0) ? 1 : 0;
}

int32_t avail_sites_site_at(const AvailSites *as, int32_t proc, int32_t k)
{
    if (!as || proc < 0 || proc >= as->n_procs) return -1;
    if (k < 0 || k >= as->n_sites_per_proc[proc]) return -1;
    return as->site_at[pair_idx(as, proc, k)];
}

double avail_sites_rate(const AvailSites *as, int32_t proc)
{
    if (!as || proc < 0 || proc >= as->n_procs) return 0.0;
    return as->rates[proc];
}

double avail_sites_cum_rate(const AvailSites *as, int32_t proc)
{
    if (!as || proc < 0 || proc >= as->n_procs) return 0.0;
    if (!isfinite(as->total) || !as->total) return as->total;
    return rounded(as, prefix(as, proc + 1));
}
