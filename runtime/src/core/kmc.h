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
#ifdef PYLATKMC_OBSERVE
#include "observe.h"

/* run.stop_rule (PYLATKMC_OBSERVE builds). MAX_TIME (default): stop before the
 * first step that starts at or past max_time_s. SAMPLE_AFTER_MAX_TIME: keep
 * stepping until the first native sample step (step % sample_every == 0) at or
 * past max_time_s, so the last trajkmc.xyz frame lies beyond the horizon; needs
 * sample_every > 0 and max_time_s > 0, else kmc_run returns -EINVAL. max_steps
 * still caps both. */
typedef enum {
    KMC_STOP_MAX_TIME = 0,
    KMC_STOP_SAMPLE_AFTER_MAX_TIME = 1,
} KmcStopRule;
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

#ifdef PYLATKMC_OBSERVE
    /* Appended last: earlier fields keep their offsets. A KmcStopRule; any
     * other value makes kmc_run return -EINVAL. */
    int         stop_rule;
#endif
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

#ifdef PYLATKMC_OBSERVE
    /* Appended last: earlier fields keep their offsets. NULL = not observing.
     * Opened and closed by the caller (observe_open / observe_close);
     * kmc_step_once and kmc_run only call its hooks. */
    Observe          *obs;
#endif
} KmcContext;

/* One rejection-free step:
 *   1. active_filter_rescan(af, lat, st)
 *   2. avail_sites_clear(as)
 *   3. for each active site: touchup_a(lat, st, as, site)
 *   4. avail_sites_refresh_cum_rates(as)
 *   5. avail_sites_select(as, rng, rng_next_u64, &proc, &site)
 *   6. draw dt = -log(rng_next_open(rng))/r_tot; advance the candidate
 *      (time_s, time_lo_s) by TwoSum, publishing only on acceptance
 *   7. apply_table[proc](st, lat, site) → HopOutcome
 *   8. update unwrapped_xyz for the moved vacancy (single-vacancy hop heuristic)
 *
 * With PYLATKMC_INCREMENTAL, steps 1-3 run in full on the first call only;
 * later calls re-match just the anchors whose reach holds a site changed
 * since the last call (incremental.h).
 *
 * An event rejected at 7 is deleted from this step's table and 4-7 run again
 * with fresh draws: one step, whose dt adds the waits of all its draws (so
 * the wait is Exp of the allowed rate) and whose r_tot is the accepted draw's.
 *
 * Writes (proc, site, dt) to the out parameters if non-NULL. Returns
 * 0 on success, -ENODATA if trapped (r_tot <= 0, at once or after every
 * event left was rejected; no step or time is added), -ERANGE on invalid rates,
 * overflow or a nonadvancing clock,
 * or -EINVAL on bad args.
 * Incremental startup also returns -EINVAL for an asymmetric 1NN list.
 * A failed allocation during incremental startup or for the oracle's
 * reference table or pair lists returns -ENOMEM.
 * An oracle mismatch or an enrolled site missing from the replay traversal
 * returns -EILSEQ.
 *
 * With PYLATKMC_OBSERVE and ctx->obs set, observe_before_event runs after each
 * selection and before each apply attempt (it stages the pre-event state for
 * fixed-clock snapshots), and observe_after_event once after an accepted step
 * (writes those snapshots with the accepted event's time, then counts the
 * channel). A rejected draw is never counted or written. Their errors (-EIO,
 * -ERANGE, -EINVAL) are returned. They read state only and draw no random
 * numbers.
 */
int kmc_step_once(KmcContext *ctx,
                  int32_t *out_proc, int32_t *out_site, double *out_dt);

/* Run until max_steps or max_time_s; emits trajectory + step log as
 * configured. If cfg->detached_removal_every = K > 0, after every step whose
 * number is a multiple of K (and before that step's sample output) atoms not
 * connected to the bottom layer are removed (state_remove_detached); a
 * negative return from it aborts the run with that code. With K > 0 and no
 * PYLATKMC_HOP_MIN_FINAL_COORDINATION in proclist.h (an ungated model), one
 * warning is printed on stderr at the start of the run.
 *
 * PYLATKMC_OBSERVE builds also honour cfg->stop_rule (KmcStopRule), and with
 * ctx->obs set write an observation row at each sample step and flush-check
 * trajkmc.xyz and pykmc.out there and at the end (-EIO on failure). */
int kmc_run(KmcContext *ctx);

#ifdef PYLATKMC_OBSERVE
/* 0, or -EINVAL (with a stderr line) if cfg->stop_rule is not a KmcStopRule
 * or is sample_after_max_time without sample_every > 0 and max_time_s > 0.
 * replica_run calls it before observe_open, so a bad rule creates no
 * observation file; kmc_run calls it again. */
int kmc_check_stop_rule(const KmcRunConfig *cfg);
#endif

#endif /* LATKMC_KMC_H */
