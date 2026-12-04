#ifndef LATKMC_KMC_H
#define LATKMC_KMC_H

#include <stdint.h>

#include "lattice.h"
#include "state.h"
#include "rng.h"
#include "avail_sites.h"
#include "active_filter.h"
#ifdef PYLATKMC_INCREMENTAL
#include "incremental.h"
#endif

/* Per-run config (paths, step caps). Same shape as M1; just the meaning
 * of which paths are read changed (no .kmcrt anymore). */
typedef struct {
    uint64_t max_steps;
    double   max_time_s;        /* 0 means no cap */
    uint64_t sample_every;      /* emit trajectory + step-log every N steps */
    uint64_t summary_every;     /* flush summary.json every N steps (0 = end only) */
    uint64_t detached_removal_every; /* remove detached atoms every N steps (0 = off) */

    const char *out_dir;
    const char *traj_path;
    const char *log_path;
    const char *summary_path;

    /* Hook for cross-validation; currently unused. */
    const char *rng_replay_path;
} KmcRunConfig;

/* Per-run context. Shapes for v0.2 (pattern-DB):
 *   - lat: lattice + coord_table (built once at startup)
 *   - st:  per-replica state (species, vac_list, time, step, MSD)
 *   - as:  avail_sites index (cleared and rebuilt every step)
 *   - af:  active_filter (re-scanned every step)
 *   - rng: per-replica RNG
 *   - temperature_K: the runtime Arrhenius temperature. Per-proc rates are
 *     computed at startup as prefactor_Hz * exp(-Ea_eV/(kB*T)) from this T
 *     (rateconst_eval in proclist.h) — NOT baked at codegen. One binary, any T.
 */
typedef struct {
    const Lattice    *lat;
    State            *st;
    AvailSites       *as;
    ActiveFilter     *af;
    Rng              *rng;
    const KmcRunConfig *cfg;
    double            temperature_K;
    double            overpotential_phi_eV;  /* electrochemical overpotential Phi (eV); 0 = thermal */

    /* Scratch for state_remove_detached, [n_sites] each. Allocated by the
     * caller only when cfg->detached_removal_every > 0; NULL otherwise. */
    int32_t          *detach_queue;
    uint8_t          *detach_seen;

#ifdef PYLATKMC_INCREMENTAL
    /* Initially NULL. Created on the first step and released by its caller. */
    Incremental      *inc;
#endif
} KmcContext;

/* One rejection-free step:
 *   1. active_filter_rescan(af, lat, st)
 *   2. avail_sites_clear(as)
 *   3. for each active site: touchup_a(lat, st, as, site)
 *   4. avail_sites_refresh_cum_rates(as)
 *   5. draw r1, r2; dt = -log(r2)/r_tot; target = r1*r_tot
 *   6. avail_sites_select(as, target, &proc, &site)
 *   7. apply_table[proc](st, lat, site) → HopOutcome
 *   8. update unwrapped_xyz for the moved vacancy (single-vacancy hop heuristic)
 *
 * With PYLATKMC_INCREMENTAL, steps 1-3 run in full on the first call only;
 * later calls re-match just the anchors whose reach holds a site changed
 * since the last call (incremental.h).
 *
 * An event rejected at 7 is deleted from this step's table and 4-7 run again
 * with fresh r1, r2: one step, whose dt adds the waits of all its draws (so
 * the wait is Exp of the allowed rate) and whose r_tot is the accepted draw's.
 *
 * Writes (proc, site, dt) to the out parameters if non-NULL. Returns
 * 0 on success, -ENODATA if trapped (r_tot <= 0, at once or after every
 * event left was rejected; no step or time is added), or -EINVAL on bad args.
 * Incremental startup also returns -EINVAL for an asymmetric 1NN list.
 * A failed allocation during incremental startup or for the oracle's
 * reference table or pair lists returns -ENOMEM.
 * An oracle mismatch or an enrolled site missing from the replay traversal
 * returns -EILSEQ.
 */
int kmc_step_once(KmcContext *ctx,
                  int32_t *out_proc, int32_t *out_site, double *out_dt);

/* Run until max_steps or max_time_s; emits trajectory + step log as
 * configured. If cfg->detached_removal_every = K > 0, after every step whose
 * number is a multiple of K (and before that step's sample output) atoms not
 * connected to the bottom layer are removed (state_remove_detached); a
 * negative return from it aborts the run with that code. With K > 0 and no
 * PYLATKMC_HOP_MIN_FINAL_COORDINATION in proclist.h (an ungated model), one
 * warning is printed on stderr at the start of the run. */
int kmc_run(KmcContext *ctx);

#endif /* LATKMC_KMC_H */
