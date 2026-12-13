/* Test-only driver for runtime/src/core/observe.c (test_observe_runtime.py).
 *
 * Compiled with -DPYLATKMC_OBSERVE, observe.c and xyz_writer.c against a
 * generated proclist.h. Drives the observe API on a one-atom lattice whose
 * clock and step the test sets directly, so fixed-clock edge cases (exact
 * ties, a target already passed) are reachable without a KMC run.
 * DRV_N_PROCS defines pylatkmc_n_procs (normally from proclist.c), so a
 * mismatch with the header's channel table can be built on purpose. */
#include <stdint.h>
#include <string.h>

#include "observe.h"
#include "lattice.h"
#include "state.h"

#ifndef DRV_N_PROCS
#error "define DRV_N_PROCS"
#endif

const int32_t pylatkmc_n_procs = DRV_N_PROCS;

static float   positions[3] = {1.0f, 2.0f, 3.0f};
static uint8_t species[1]   = {1};
static Lattice lat;
static State   st;
static Observe *obs;

int drv_open(const char *dir, uint64_t event_counts, uint64_t count, double hz)
{
    memset(&lat, 0, sizeof lat);
    memset(&st, 0, sizeof st);
    lat.n_sites = 1;
    lat.cell[0] = lat.cell[1] = lat.cell[2] = 10.0f;
    lat.positions = positions;
    species[0] = 1;
    st.species = species;
    ObserveConfig cfg = {
        .out_dir = dir, .event_counts = event_counts,
        .fixed_clock_count = count, .fixed_clock_hz = hz, .temperature_K = 300.0,
    };
    obs = NULL;
    return observe_open(&obs, &cfg, &lat);
}

int drv_is_open(void) { return obs != NULL; }

int drv_before(double time_s, uint64_t step, double next_time_s)
{
    st.time_s = time_s;
    st.step = step;
    return observe_before_event(obs, &st, (KmcTime){next_time_s, 0});
}

void drv_set_species(uint8_t sp) { species[0] = sp; }

int drv_after(int32_t proc) { return observe_after_event(obs, &st, proc); }

uint64_t drv_total(void) { return observe_total_events(obs); }

int drv_close(double time_s, uint64_t step)
{
    st.time_s = time_s;
    st.step = step;
    int rc = observe_close(obs, &st);
    observe_free(obs);
    obs = NULL;
    return rc;
}
