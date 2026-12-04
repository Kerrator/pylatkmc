/* _incremental_test_driver -- ctypes driver for the incremental-rebuild tests.
 *
 * Wires lattice, state, avail_sites, active_filter and KmcContext the way
 * runtime/src/mpi/replica.c does, but without MPI, so Python can drive
 * kmc_step_once / kmc_run on a real .kmcinit and a fixture proclist.
 *
 * NOT a production component. Lives in tests/ to make that clear.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "active_filter.h"
#include "avail_sites.h"
#include "kmc.h"
#include "rng.h"
#include "state.h"
#include "../io/initconfig.h"

#include "proclist.h"

#ifdef PYLATKMC_INCREMENTAL
#include "incremental.h"
#endif

typedef struct {
    Lattice       lat;
    State         st;
    AvailSites   *as;
    ActiveFilter *af;
    Rng           rng;
    KmcRunConfig  cfg;
    KmcContext    ctx;
    int32_t      *queue;
    uint8_t      *seen;
} TestSim;

void inc_test_close(TestSim *sim)
{
    if (!sim) return;
    free(sim->queue);
    free(sim->seen);
#ifdef PYLATKMC_INCREMENTAL
    incremental_free(sim->ctx.inc);
#endif
    avail_sites_free(sim->as);
    active_filter_free(sim->af);
    state_free(&sim->st);
    lattice_free(&sim->lat);
    free(sim);
}

TestSim *inc_test_open(const char *kmcinit, double T_K, double phi_eV,
                       uint64_t seed, uint64_t removal_every)
{
    TestSim *sim = calloc(1, sizeof *sim);
    if (!sim) return NULL;
    if (initconfig_load(kmcinit, &sim->lat, &sim->st, INITCONFIG_VAC_CAPACITY_ALL) != 0) {
        free(sim);
        return NULL;
    }
    int32_t n = sim->lat.n_sites;
    sim->queue = malloc((size_t)n * sizeof *sim->queue);
    sim->seen  = malloc((size_t)n * sizeof *sim->seen);
    if (!sim->queue || !sim->seen
        || lattice_build_coord_table(&sim->lat) != 0
        || avail_sites_alloc(&sim->as, pylatkmc_n_procs, n) != 0
        || active_filter_alloc(&sim->af, n, 12) != 0) {
        inc_test_close(sim);
        return NULL;
    }
    active_filter_compute_static(sim->af, &sim->lat);
    for (int32_t p = 0; p < pylatkmc_n_procs; ++p)
        avail_sites_set_rate(sim->as, p, rateconst_eval(pylatkmc_rate_table[p], T_K, phi_eV));
    rng_seed(&sim->rng, seed, 0);

    sim->cfg.detached_removal_every = removal_every;
    sim->ctx.lat = &sim->lat;
    sim->ctx.st  = &sim->st;
    sim->ctx.as  = sim->as;
    sim->ctx.af  = sim->af;
    sim->ctx.rng = &sim->rng;
    sim->ctx.cfg = &sim->cfg;
    sim->ctx.temperature_K = T_K;
    sim->ctx.overpotential_phi_eV = phi_eV;
    sim->ctx.detach_queue = sim->queue;
    sim->ctx.detach_seen  = sim->seen;
    return sim;
}

int inc_test_step(TestSim *sim)
{
    return kmc_step_once(&sim->ctx, NULL, NULL, NULL);
}

int inc_test_draw(TestSim *sim, int32_t *proc, int32_t *site, double *dt)
{
    return kmc_step_once(&sim->ctx, proc, site, dt);
}

/* kmc_run (so detached removal runs) up to `max_steps` in total. */
int inc_test_run(TestSim *sim, uint64_t max_steps)
{
    sim->cfg.max_steps = max_steps;
    return kmc_run(&sim->ctx);
}

/* The table as it stands: out[site * n_procs + proc] = 1 if enrolled. */
void inc_test_table(const TestSim *sim, uint8_t *out)
{
    int32_t P = pylatkmc_n_procs;
    memset(out, 0, (size_t)P * (size_t)sim->lat.n_sites);
    for (int32_t p = 0; p < P; ++p)
        for (int32_t k = 0; k < avail_sites_count(sim->as, p); ++k)
            out[(size_t)avail_sites_site_at(sim->as, p, k) * (size_t)P + (size_t)p] = 1;
}

double inc_test_r_tot(const TestSim *sim) { return avail_sites_r_tot(sim->as); }

/* Full rebuild of the current state, into the table and into `out`. */
void inc_test_full_rebuild(TestSim *sim, uint8_t *out)
{
    active_filter_rescan(sim->af, &sim->lat, &sim->st);
    avail_sites_clear(sim->as);
    for (int32_t i = 0; i < active_filter_n_active(sim->af); ++i)
        touchup_a(&sim->lat, &sim->st, sim->as, active_filter_site_at(sim->af, i));
    avail_sites_refresh_cum_rates(sim->as);
    inc_test_table(sim, out);
}

/* Write one site through state_apply_actions, so the vacancy list follows. */
int inc_test_set_species(TestSim *sim, int32_t site, uint8_t species)
{
    uint8_t before = sim->st.species[site];
    if (before == species) return 0;
    StateAction a = { site, before, species };
    return state_apply_actions(&sim->st, &a, 1, 0);
}

int32_t         inc_test_n_sites(const TestSim *sim)     { return sim->lat.n_sites; }
int32_t         inc_test_n_procs(void)                   { return pylatkmc_n_procs; }
const uint8_t  *inc_test_species(const TestSim *sim)     { return sim->st.species; }
const int32_t  *inc_test_coord_table(const TestSim *sim) { return sim->lat.coord_table; }
const Lattice  *inc_test_lattice(const TestSim *sim)     { return &sim->lat; }
uint64_t        inc_test_steps(const TestSim *sim)       { return sim->st.step; }

uint64_t inc_test_n_detached_removed(const TestSim *sim)
{
    uint64_t total = 0;
    for (int i = 0; i < 4; ++i) total += sim->st.n_detached_removed[i];
    return total;
}

#ifdef PYLATKMC_INCREMENTAL
#include "changed_sites.h"

void inc_test_mark_changed(TestSim *sim, int32_t site)
{
    changed_sites_add(sim->st.changed, site);
}

int32_t inc_test_changed(const TestSim *sim, int32_t *out)
{
    const int32_t *sites = NULL;
    int32_t n = changed_sites_get(sim->st.changed, &sites);
    for (int32_t i = 0; i < n; ++i) out[i] = sites[i];
    return n;
}
#endif

#ifdef PYLATKMC_INCREMENTAL_ORACLE
uint64_t inc_test_oracle_checks(const TestSim *sim)
{
    return incremental_oracle_checks(sim->ctx.inc);
}

uint64_t inc_test_oracle_failures(const TestSim *sim)
{
    return incremental_oracle_failures(sim->ctx.inc);
}

/* Deliberate damage, for the oracle to find. */
void inc_test_add_pair(TestSim *sim, int32_t proc, int32_t site)
{
    avail_sites_add(sim->as, proc, site);
}

void inc_test_del_pair(TestSim *sim, int32_t proc, int32_t site)
{
    avail_sites_del(sim->as, proc, site);
}

void inc_test_clear_table(TestSim *sim) { avail_sites_clear(sim->as); }

void inc_test_set_rate(TestSim *sim, int32_t proc, double rate)
{
    avail_sites_set_rate(sim->as, proc, rate);
}

/* Stages 1-4 of a step and no event: the table, the active set and r_tot then
 * belong to the current state, so damage done next is all the oracle sees. */
int inc_test_settle(TestSim *sim)
{
    if (!sim->ctx.inc) {
        int rc = incremental_start(&sim->ctx.inc, &sim->lat, &sim->st, sim->as, sim->af);
        if (rc != 0) return rc;
    } else {
        incremental_update(sim->ctx.inc, &sim->lat, &sim->st, sim->as, sim->af);
    }
    changed_sites_clear(sim->st.changed);
    avail_sites_refresh_cum_rates(sim->as);
    return 0;
}

/* One check, on the prefix sums of the table as it stands. */
int inc_test_oracle(TestSim *sim)
{
    avail_sites_refresh_cum_rates(sim->as);
    return incremental_oracle(sim->ctx.inc, &sim->lat, &sim->st, sim->as, sim->af);
}

Incremental *inc_test_inc(const TestSim *sim) { return sim->ctx.inc; }

void inc_test_forget_changes(TestSim *sim) { changed_sites_clear(sim->st.changed); }
#endif
