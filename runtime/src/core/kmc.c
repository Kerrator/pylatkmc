/* kmc.c — pylatkmc v0.2 main step loop (pattern-DB pipeline).
 *
 * Per-step algorithm:
 *
 *   1. active_filter_rescan(af, lat, st)
 *      → marks every vacant site, every 1NN of vacant, and every static
 *        (geometry-derived) low-coordination site
 *
 *   2. avail_sites_clear(as)
 *      → wipes all enrolments from the previous step (rates stay)
 *
 *   3. for i in [0, active_filter_n_active(af)):
 *          touchup_a(lat, st, as, active_filter_site_at(af, i))
 *      → the generated decision tree calls avail_sites_add for every
 *        eligible Process at each active site
 *
 *   4. avail_sites_refresh_cum_rates(as)
 *      → recomputes cum_rates[] = running sum of rates[p] * n_sites_per_proc[p]
 *
 *   5. r_tot = avail_sites_r_tot(as); if r_tot == 0 → trapped (-ENODATA)
 *
 *   6. Draw an integer ticket and select (proc, site)
 *
 *   7. Draw r2 in (0, 1) and add -log(r2)/r_tot to dt
 *
 *   8. apply_event(ctx, proc, site)
 *      → calls apply_table[proc](st, lat, site) → HopOutcome
 *      → updates st->unwrapped_xyz for the moved vacancy (single-vacancy
 *        hop heuristic: only when v_origin and v_dest are both valid and
 *        the slot identity is preserved)
 *
 *      If state_apply_actions rejects the event (a `before` mismatch, or
 *      the vacancy list is full) nothing is recorded: the (proc, site) is
 *      deleted from this step's table and 4-8 run again on what is left,
 *      with fresh draws. dt adds -log(r2)/r_tot of every draw, each over
 *      the rates still in the table, so the wait is Exp(allowed rate), as in
 *      the neck veto; r_tot is that of the accepted draw. An emptied table is
 *      a trap (-ENODATA). The removal lasts this step only (incremental
 *      builds: incremental_reject).
 *
 *   9. step++, time += dt; record stats
 *
 * In incremental builds (PYLATKMC_INCREMENTAL) 1-3 are a full build on the
 * first step only. Each later step instead updates the active set from the
 * sites changed since the last one, deletes the enrolments of the anchors
 * whose reach holds one of them (K), and runs touchup_a on the active anchors
 * in K (incremental.h). 4-9 are the same. Oracle builds
 * (PYLATKMC_INCREMENTAL_ORACLE) compare with a separate full rebuild after 5,
 * before the RNG draws, and stop on a mismatch.
 *
 * kmc_run then, only if detached_removal_every = K > 0 and step % K == 0,
 * calls state_remove_detached (detach.c) before the step's sample output.
 * No time, step or RNG change; the next kmc_step_once picks the new
 * vacancies up, so no rate refresh is needed: in its full rescan (stage 1),
 * or, in incremental builds, from the changed-site set that the removals
 * fill through state_apply_actions.
 * With K > 0 on a model generated without the hop landing-site gate (no
 * PYLATKMC_HOP_MIN_FINAL_COORDINATION in proclist.h), kmc_run prints one
 * stderr warning at its start; the run itself is unchanged.
 *
 * The generated `proclist.c` provides:
 *   - touchup_a() — the decision tree
 *   - apply_table[] — dispatch from proc id to apply function
 *   - rate_table[] — per-proc Arrhenius rates (consumed by replica.c at
 *     startup to seed avail_sites_set_rate)
 */
#include "kmc.h"

#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../io/xyz_writer.h"
#include "../io/pykmc_out.h"
#include "detach.h"
#ifdef PYLATKMC_OBSERVE
#include "parting.h"
#endif

/* The generated proclist.h declares apply_table, rate_table, touchup_a,
 * pylatkmc_n_procs, etc. */
#include "proclist.h"

/* Min-image displacement on one axis. */
static inline double min_image(double d, double L) {
    if (d >  0.5 * L) return d - L;
    if (d < -0.5 * L) return d + L;
    return d;
}

/* MSD heuristic counter — log on first multi-vacancy concerted event. */
static int g_msd_warning_emitted = 0;

/* Log on first rejected event. */
static int g_reject_warning_emitted = 0;

/* Apply the selected Process at the given anchor site, updating
 * unwrapped_xyz where possible. Returns 0, or the state_apply_actions error
 * if the event was rejected, in which case nothing is counted or moved. */
static int apply_event(KmcContext *ctx, int32_t proc, int32_t site)
{
    State *st = ctx->st;
    const Lattice *lat = ctx->lat;

    /* Dispatch through the generated apply_table; it builds a StateAction[]
     * from the Process's actions and calls state_apply_actions internally. */
    st->last_apply_rc = 0;
    HopOutcome ho = pylatkmc_apply_table[proc](st, lat, site);
    if (st->last_apply_rc != 0) return st->last_apply_rc;

    /* Count non-conservative dissolution events (an atom left the lattice). */
    if (pylatkmc_rate_table[proc].is_electrochemical) st->n_dissolution++;

    /* Single-vacancy hop heuristic: if v_origin and v_dest are both valid,
     * the vacancy that was at v_origin moved to v_dest. Update its
     * unwrapped_xyz slot accordingly.
     *
     * After state_apply_actions, the moved vacancy occupies the slot that
     * was last appended to vac_list (which equals st->vac_idx_of[v_dest]).
     * The OLD slot (where v_origin used to be) is now repurposed. To keep
     * MSD coherent, we copy the old displacement to the new slot before
     * adding the hop's delta. */
    /* Second guard after the rejection return above: a HopOutcome can name
     * the stub n_sites, for which vac_idx_of and positions have no slot. */
    if (ho.v_origin >= 0 && ho.v_origin < lat->n_sites &&
        ho.v_dest >= 0 && ho.v_dest < lat->n_sites) {
        int32_t new_idx = st->vac_idx_of[ho.v_dest];
        if (new_idx >= 0 && new_idx < st->n_vac) {
            /* Compute Cartesian delta from v_origin to v_dest with PBC. */
            double ox = lat->positions[3 * ho.v_origin + 0];
            double oy = lat->positions[3 * ho.v_origin + 1];
            double oz = lat->positions[3 * ho.v_origin + 2];
            double tx = lat->positions[3 * ho.v_dest   + 0];
            double ty = lat->positions[3 * ho.v_dest   + 1];
            double tz = lat->positions[3 * ho.v_dest   + 2];
            double dx = min_image(tx - ox, (double)lat->cell[0]);
            double dy = min_image(ty - oy, (double)lat->cell[1]);
            double dz = min_image(tz - oz, (double)lat->cell[2]);
            /* Note: state_apply_actions doesn't preserve unwrapped_xyz slot
             * identity across the swap — the new slot for v_dest may be
             * uninitialised. For a 1-vacancy system, n_vac stays at 1, the
             * old slot 0 is reassigned to v_dest, and the displacement
             * accumulator continues. For multi-vacancy systems, slot
             * identity may shuffle (swap-last) and MSD correctness
             * requires per-vacancy IDs (deferred to v0.3). */
            st->unwrapped_xyz[3 * new_idx + 0] += dx;
            st->unwrapped_xyz[3 * new_idx + 1] += dy;
            st->unwrapped_xyz[3 * new_idx + 2] += dz;
        }
    } else if (!g_msd_warning_emitted) {
        fprintf(stderr,
            "[kmc] note: process %d is not a single-vacancy hop "
            "(v_origin=%d, v_dest=%d); MSD will be approximate. "
            "(This warning fires once.)\n",
            proc, ho.v_origin, ho.v_dest);
        g_msd_warning_emitted = 1;
    }
    return 0;
}

_Static_assert(FLT_RADIX == 2 && DBL_MANT_DIG == 53 && DBL_MAX_EXP == 1024 &&
               FLT_EVAL_METHOD == 0, "KMC clock requires binary64 evaluation");
#ifdef __FAST_MATH__
#error "KMC TwoSum requires strict floating-point arithmetic"
#endif

static KmcTime two_sum(double left, double right)
{
    double sum = left + right;
    double part = sum - left;
    double error = (left - (sum - part)) + (right - part);
    return (KmcTime){sum, error};
}

static KmcTime add_wait(KmcTime time, double wait)
{
    KmcTime sum = two_sum(time.hi, wait);
    return two_sum(sum.hi, sum.lo + time.lo);
}

int kmc_step_once(KmcContext *ctx,
                  int32_t *out_proc, int32_t *out_site, double *out_dt)
{
    if (!ctx || !ctx->lat || !ctx->st || !ctx->as || !ctx->af || !ctx->rng)
        return -EINVAL;

#ifdef PYLATKMC_INCREMENTAL
    /* 1-3, incremental: a full build on the first step, then only the anchors
     * reached by the sites changed since the last step. */
    if (!ctx->inc) {
        int inc_rc = incremental_start(&ctx->inc, ctx->lat, ctx->st, ctx->as, ctx->af);
        if (inc_rc != 0) return inc_rc;
    } else {
        incremental_update(ctx->inc, ctx->lat, ctx->st, ctx->as, ctx->af);
    }
    /* Consumed. The set now collects this step's event and the detached
     * removal that may follow it. */
    changed_sites_clear(ctx->st->changed);
#else
    /* 1. Rescan the active set. */
    active_filter_rescan(ctx->af, ctx->lat, ctx->st);

    /* 2. Wipe last step's enrolments. */
    avail_sites_clear(ctx->as);

    /* 3. Touchup at every active site. The generated touchup_a() walks
     * the decision tree and calls avail_sites_add(as, P_<name>, site)
     * for every eligible Process. */
    int32_t n_active = active_filter_n_active(ctx->af);
    for (int32_t i = 0; i < n_active; ++i) {
        int32_t s = active_filter_site_at(ctx->af, i);
        touchup_a(ctx->lat, ctx->st, ctx->as, s);
    }
#endif

    /* 4. Refresh cum_rates. */
    avail_sites_refresh_cum_rates(ctx->as);

    /* 5. Total rate. */
    double r_tot = avail_sites_r_tot(ctx->as);
    if (!isfinite(r_tot)) return -ERANGE;
#ifdef PYLATKMC_INCREMENTAL_ORACLE
    /* After the update and before the RNG draws, and before the trap test so
     * that a wrongly empty table is a failure rather than a trap: an empty
     * table is checked whatever the cadence. */
    if (r_tot <= 0.0 || ctx->st->step % (uint64_t)PYLATKMC_ORACLE_EVERY == 0) {
        int oracle_rc = incremental_oracle(ctx->inc, ctx->lat, ctx->st, ctx->as, ctx->af);
        if (oracle_rc != 0) return oracle_rc;
    }
#endif
    if (r_tot <= 0.0) return -ENODATA;

    KmcTime elapsed = {0};
    KmcTime event_time = state_time(ctx->st);
    int32_t proc = -1, site = -1;
    for (;;) {
        /* 6. Draw an exact process and site ticket. */
        int rc = avail_sites_select(ctx->as, ctx->rng, rng_next_u64, &proc, &site);
        if (rc != 0) return rc;

        /* 7. Draw a fresh wait after ticket rejection sampling. */
        double dt = -log(rng_next_open(ctx->rng)) / r_tot;
        KmcTime next_time = add_wait(event_time, dt);
        if (!(dt > 0.0) || !isfinite(next_time.hi) || !isfinite(next_time.lo)
            || kmc_time_compare(next_time, event_time) <= 0) {
            fprintf(stderr, "kmc_step_once: clock failed to advance at step %llu "
                    "(time=%.17g, residual=%.17g, wait=%.17g)\n",
                    (unsigned long long)ctx->st->step, event_time.hi, event_time.lo, dt);
            return -ERANGE;
        }
        elapsed = add_wait(elapsed, dt);
        event_time = next_time;

#ifdef PYLATKMC_REPLAY_ORDER
        rc = incremental_replay_site(ctx->inc, ctx->lat, ctx->st, ctx->af,
                                     ctx->as, proc, &site);
        if (rc != 0) return rc;
#endif

#ifdef PYLATKMC_OBSERVE
        /* Stages the pre-event state for fixed-clock snapshots due before this
         * draw's time; they are written only once a draw is accepted. */
        if (ctx->st->parting)
            parting_selection(ctx->st->parting, event_time, proc, site,
                              pylatkmc_rate_table[proc].is_electrochemical);
        rc = observe_before_event(ctx->obs, ctx->st, event_time);
        if (rc != 0) return rc;
#endif

        /* 8. Apply. */
        if (apply_event(ctx, proc, site) == 0) break;

#ifdef PYLATKMC_OBSERVE
        if (ctx->st->parting) parting_reject(ctx->st->parting);
#endif
        /* Rejected: take it out of the table and draw the step again. Each
         * pass removes one enrolment, so the loop ends. */
        if (!g_reject_warning_emitted) {
            fprintf(stderr,
                "[kmc] note: process %d at site %d was rejected (species mismatch, "
                "or vacancy list full: see physics.max_dissolution_events); removed "
                "from the step's table and redrawn. (This warning fires once.)\n",
                proc, site);
            g_reject_warning_emitted = 1;
        }
        avail_sites_del(ctx->as, proc, site);
#ifdef PYLATKMC_INCREMENTAL
        /* The next update must enrol it again, as a full rebuild would. */
        rc = incremental_reject(ctx->inc, ctx->st, proc, site);
        if (rc != 0) return rc;
#endif
        avail_sites_refresh_cum_rates(ctx->as);
        r_tot = avail_sites_r_tot(ctx->as);
        if (!isfinite(r_tot)) return -ERANGE;
        if (r_tot <= 0.0) return -ENODATA;
    }

    /* 9. Tick. */
    ctx->st->time_s = event_time.hi;
    ctx->st->time_lo_s = event_time.lo;
    ctx->st->step   += 1;

#ifdef PYLATKMC_OBSERVE
    /* The accepted event only: its staged snapshots, then one count, before
     * any detached removal. */
    if (ctx->st->parting) parting_end_event(ctx->st->parting);
    int obs_rc = observe_after_event(ctx->obs, ctx->st, proc);
    if (obs_rc != 0) return obs_rc;
#endif

    if (out_proc) *out_proc = proc;
    if (out_site) *out_site = site;
    if (out_dt)   *out_dt   = elapsed.hi;
    return 0;
}

#ifdef PYLATKMC_OBSERVE
/* Nonzero if a native output stream lost a write or cannot flush. */
static int native_stream_failed(FILE *fp)
{
    return fp && (fflush(fp) != 0 || ferror(fp));
}
#endif

#ifdef PYLATKMC_OBSERVE
int kmc_check_stop_rule(const KmcRunConfig *cfg)
{
    if (!cfg) return -EINVAL;
    if (cfg->stop_rule != KMC_STOP_MAX_TIME && cfg->stop_rule != KMC_STOP_SAMPLE_AFTER_MAX_TIME) {
        fprintf(stderr, "kmc_run: unknown run.stop_rule (%d)\n", cfg->stop_rule);
        return -EINVAL;
    }
    if (cfg->stop_rule == KMC_STOP_SAMPLE_AFTER_MAX_TIME
        && (cfg->sample_every == 0 || !(cfg->max_time_s > 0.0))) {
        fprintf(stderr, "kmc_run: run.stop_rule = sample_after_max_time needs "
                        "run.sample_every > 0 and run.max_time_s > 0\n");
        return -EINVAL;
    }
    return 0;
}
#endif

int kmc_run(KmcContext *ctx)
{
    if (!ctx || !ctx->cfg) return -EINVAL;
    const KmcRunConfig *cfg = ctx->cfg;

#ifdef PYLATKMC_OBSERVE
    int stop_rc = kmc_check_stop_rule(cfg);  /* replica_run checked it already */
    if (stop_rc != 0) return stop_rc;
#endif

#ifndef PYLATKMC_HOP_MIN_FINAL_COORDINATION
    /* proclist.h defines this macro only when every hop carries the landing-
     * site gate (spec rate_data.hop_min_final_coordination > 0). Without it,
     * hops land atoms with no occupied neighbour and removal deletes them.
     * The gate is necessary, not sufficient: a gated hop can still cut off a
     * whole piece, and removal deletes it even if it would have rejoined.
     * Tests match the message's prefix, up to "evaporates the slab". */
    if (cfg->detached_removal_every > 0)
        fprintf(stderr,
            "[kmc] warning: detached removal on an ungated model evaporates the slab; "
            "set rate_data.hop_min_final_coordination = 1 in the model spec and "
            "regenerate (proclist.h then defines PYLATKMC_HOP_MIN_FINAL_COORDINATION). "
            "The gate is necessary, not sufficient: a gated model can still lose "
            "large pieces that would have rejoined. Production runs leave removal off\n");
#endif

    XyzWriter       xyz = {0};
    PykmcOutWriter  out_log = {0};
    int rc;

    if (cfg->traj_path && cfg->traj_path[0]) {
        rc = xyz_open(&xyz, cfg->traj_path, ctx->lat, ctx->temperature_K);
        if (rc != 0) {
            fprintf(stderr, "kmc_run: xyz_open(%s) failed: %d\n", cfg->traj_path, rc);
            return rc == -ENODATA ? -EIO : rc;  /* -ENODATA means a trap */
        }
    }
    if (cfg->log_path && cfg->log_path[0]) {
        rc = pykmc_out_open(&out_log, cfg->log_path, cfg->detached_removal_every > 0);
        if (rc != 0) {
            fprintf(stderr, "kmc_run: pykmc_out_open(%s) failed: %d\n", cfg->log_path, rc);
            xyz_close(&xyz);
            return rc == -ENODATA ? -EIO : rc;
        }
    }

    /* Emit the t=0 frame before any step. */
    if (xyz.fp) xyz_write_frame(&xyz, ctx->st);

    int last_rc = 0;
    while (ctx->st->step < cfg->max_steps) {
#ifdef PYLATKMC_OBSERVE
        /* sample_after_max_time: past the horizon, stop only at a native
         * sample step, so the last frame written lies beyond max_time_s. */
        if (cfg->max_time_s > 0 && kmc_time_vs_target(state_time(ctx->st), cfg->max_time_s) >= 0
            && (cfg->stop_rule != KMC_STOP_SAMPLE_AFTER_MAX_TIME
                || ctx->st->step % cfg->sample_every == 0)) break;
#else
        if (cfg->max_time_s > 0 && kmc_time_vs_target(state_time(ctx->st), cfg->max_time_s) >= 0) break;
#endif

        int32_t proc_done = -1, site_done = -1;
        double  dt_done   = 0.0;
        int step_rc = kmc_step_once(ctx, &proc_done, &site_done, &dt_done);
        if (step_rc == -ENODATA) {
            fprintf(stderr, "kmc_run: trapped at step %llu\n",
                    (unsigned long long)ctx->st->step);
            last_rc = -ENODATA;
            break;
        }
        if (step_rc != 0) { last_rc = step_rc; break; }

        if (cfg->detached_removal_every > 0
            && (ctx->st->step % cfg->detached_removal_every) == 0) {
            int32_t n_removed = state_remove_detached(ctx->st, ctx->lat,
                                                      ctx->detach_queue,
                                                      ctx->detach_seen,
                                                      ctx->st->n_detached_removed);
            if (n_removed < 0) {
                fprintf(stderr, "kmc_run: detached removal failed at step %llu: %d\n",
                        (unsigned long long)ctx->st->step, (int)n_removed);
                last_rc = (int)n_removed;
                break;
            }
        }

#ifdef PYLATKMC_OBSERVE
        if (ctx->st->parting) {
            last_rc = parting_after_step(ctx->st->parting, ctx->st);
            if (last_rc) break;
        }
#endif
        if (cfg->sample_every > 0 && (ctx->st->step % cfg->sample_every) == 0) {
            if (xyz.fp) xyz_write_frame(&xyz, ctx->st);
            if (out_log.fp) {
                /* The rate the event was selected with (avail_sites), so a
                 * physics.dissolution_prefactor_Hz override shows here too;
                 * without one it equals rateconst_eval of the baked entry. */
                double k_event = (proc_done >= 0) ? avail_sites_rate(ctx->as, proc_done) : 0.0;
                double Ea_eV   = (proc_done >= 0) ? pylatkmc_rate_table[proc_done].Ea_eV : 0.0;
                pykmc_out_write_row(&out_log,
                                     ctx->st->step, ctx->st->time_s, dt_done,
                                     ctx->st->n_vac,
                                     avail_sites_r_tot(ctx->as),
                                     k_event, Ea_eV,
                                     proc_done, site_done,
                                     (cfg->detached_removal_every > 0)
                                         ? ctx->st->n_detached_removed : NULL);
            }
#ifdef PYLATKMC_OBSERVE
            if (ctx->obs) {
                int obs_rc = observe_sample(ctx->obs, ctx->st);
                if (obs_rc == 0 && (native_stream_failed(xyz.fp)
                                    || native_stream_failed(out_log.fp)))
                    obs_rc = -EIO;
                if (obs_rc != 0) { last_rc = obs_rc; break; }
            }
#endif
        }
    }

    /* Lost native output (trajkmc.xyz, pykmc.out) fails the run in every
     * build, observing or not: a write that failed is sticky in ferror, and
     * buffered rows show only at the flush in fclose. -EIO replaces -ENODATA as
     * it replaces 0; any other failure keeps its own code. */
    int xyz_rc = xyz_close(&xyz);
    int log_rc = pykmc_out_close(&out_log);
    if ((xyz_rc != 0 || log_rc != 0) && (last_rc == 0 || last_rc == -ENODATA)) {
        fprintf(stderr, "kmc_run: writing %s failed\n",
                xyz_rc != 0 ? cfg->traj_path : cfg->log_path);
        last_rc = -EIO;
    }
    return last_rc;
}
