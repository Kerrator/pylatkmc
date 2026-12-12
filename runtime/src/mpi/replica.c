#include "replica.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <mpi.h>

#include "kmc.h"
#ifdef PYLATKMC_OBSERVE
#include "parting.h"
#include "parting_manifest.h"
#endif
#include "lattice.h"
#include "state.h"
#include "avail_sites.h"
#include "active_filter.h"
#include "rng.h"
#include "events_base.h"
#include "../io/initconfig.h"
#include "../io/xyz_writer.h"
#include "../io/pykmc_out.h"

/* The generated proclist.h provides pylatkmc_n_procs and pylatkmc_rate_table. */
#include "proclist.h"

#ifdef PYLATKMC_INCREMENTAL
/* PYLATKMC_BUILD_HASH; written by CMake, included by absolute path. */
#include PYLATKMC_BUILD_INFO_HEADER
#ifdef PYLATKMC_REPLAY_ORDER
#define PYLATKMC_REBUILD_MODE "incremental_replay_order"
#else
#define PYLATKMC_REBUILD_MODE "incremental"
#endif

#ifdef PYLATKMC_OBSERVE
void replica_print_identity(void)
{
    printf("%s %s %s\n", PARTING_MODEL, PYLATKMC_BUILD_HASH, PYLATKMC_REBUILD_MODE);
}
#endif

static void write_rebuild_metadata(FILE *fp)
{
    fprintf(fp, ",\n  \"rebuild_mode\": \"" PYLATKMC_REBUILD_MODE "\",\n"
                "  \"build_hash\": \"%s\"", PYLATKMC_BUILD_HASH);
}
#endif

/* FCC bulk 1NN coordination. Sites with fewer 1NN are static-active in
 * the active_filter (surface, edge, corner). Hardcoded for FCC; if/when
 * we add BCC/HCP we'll plumb this through ModelSpec. */
#define PYLATKMC_FCC_BULK_NN1   12

_Static_assert(sizeof(((ReplicaStats *)0)->n_detached_removed)
               == SP_COUNT * sizeof(uint64_t),
               "ReplicaStats.n_detached_removed must have SP_COUNT entries");

/* Total atoms removed as detached, over all species. */
static unsigned long long detached_total(const uint64_t *n_det)
{
    unsigned long long total = 0;
    for (int i = 0; i < SP_COUNT; ++i) total += (unsigned long long)n_det[i];
    return total;
}

static int ensure_dir(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) return 0;
    if (mkdir(path, 0755) == 0) return 0;
    if (errno == EEXIST) return 0;
    return -errno;
}

/* Delete <dir>/<name>, left by an earlier run. A file that is not there is fine. */
static int remove_stale(const char *dir, const char *name) {
    char path[600];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (unlink(path) == 0 || errno == ENOENT) return 0;
    return -errno;
}

int replica_init(ReplicaContext *rep, const InputConfig *cfg, int rank, int nranks)
{
    if (!rep || !cfg) return -EINVAL;
    memset(rep, 0, sizeof(*rep));
    rep->rank   = rank;
    rep->nranks = nranks;
    rep->stats.rank = rank;
    snprintf(rep->out_dir, sizeof(rep->out_dir),
             "%s/replica_%04d", cfg->output_root, rank);
    int rc = ensure_dir(cfg->output_root); if (rc != 0 && rc != -EEXIST) return rc;
#ifdef PYLATKMC_OBSERVE
    /* An analysis run must own a fresh directory, even when XYZ is off. */
    if (cfg->parting) {
        if (mkdir(rep->out_dir, 0755)) return -errno;
        return 0;
    }
#endif
    /* Both summaries are written only at the end of a run. Delete an earlier
     * run's now, or it would read as this run's result if this one fails. The
     * aggregate goes first, so it is gone even if this rank's folder is bad. */
    int agg_rc = 0;
    if (rank == 0) agg_rc = remove_stale(cfg->output_root, "aggregate_summary.json");
    rc     = ensure_dir(rep->out_dir);     if (rc != 0 && rc != -EEXIST) return rc;
    rc = remove_stale(rep->out_dir, "summary.json");
    return agg_rc != 0 ? agg_rc : rc;
}

/* 0, or -EIO if summary.json cannot be opened or any write to it (the
 * "observe" object included) or its final flush fails. */
static int write_per_rank_summary(const char *path, const ReplicaContext *rep,
                                    const Lattice *lat, const State *st,
                                    double T_K, const InputConfig *cfg
#ifdef PYLATKMC_INCREMENTAL_ORACLE
                                    , const Incremental *inc
#endif
#ifdef PYLATKMC_OBSERVE
                                    , const Observe *obs
#endif
                                    )
{
    FILE *fp = fopen(path, "w");
    if (!fp) {
        fprintf(stderr, "[rank %d] cannot open %s\n", rep->rank, path);
        return -EIO;
    }
    const ReplicaStats *s = &rep->stats;
    fprintf(fp,
            "{\n"
            "  \"rank\": %d,\n"
            "  \"n_sites\": %d,\n"
            "  \"n_vac\": %d,\n"
            "  \"temperature_K\": %.3f,\n"
            "  \"base_seed\": %llu,\n"
            "  \"n_steps\": %llu,\n"
            "  \"total_time_s\": %.9e,\n"
            "  \"mean_msd_A2\": %.6e,\n"
            "  \"n_dissolution\": %llu,\n",
            rep->rank, lat->n_sites, st->n_vac, T_K,
            (unsigned long long)cfg->base_seed,
            (unsigned long long)s->n_steps, s->total_time_s,
            s->mean_msd_A2, (unsigned long long)s->n_dissolution);
    /* Detached-removal keys only when the option is on, so an option-off
     * summary.json is byte-identical to one written before the option. */
    if (cfg->detached_removal_every > 0) {
        fprintf(fp,
                "  \"n_detached_removed\": %llu,\n"
                "  \"n_detached_removed_Ni\": %llu,\n"
                "  \"n_detached_removed_Fe\": %llu,\n"
                "  \"n_detached_removed_Cr\": %llu,\n",
                detached_total(s->n_detached_removed),
                (unsigned long long)s->n_detached_removed[SP_NI],
                (unsigned long long)s->n_detached_removed[SP_FE],
                (unsigned long long)s->n_detached_removed[SP_CR]);
    }
#ifdef PYLATKMC_OBSERVE
    /* Only when something non-default is set, so a keys-off summary.json is
     * byte-identical to a build without PYLATKMC_OBSERVE. */
    if (cfg->stop_rule == KMC_STOP_SAMPLE_AFTER_MAX_TIME)
        fputs("  \"stop_rule\": \"sample_after_max_time\",\n", fp);
    if (cfg->parting) fputs("  \"parting_schema\": 3,\n", fp);
    observe_write_summary(obs, fp);
#endif
    fprintf(fp,
            "  \"run_rc\": %d,\n"
#ifdef PYLATKMC_INCREMENTAL
            "  \"n_procs\": %d",
#else
            "  \"n_procs\": %d\n}\n",
#endif
            s->run_rc, (int)pylatkmc_n_procs);
#ifdef PYLATKMC_INCREMENTAL
    write_rebuild_metadata(fp);
#ifdef PYLATKMC_INCREMENTAL_ORACLE
    fprintf(fp, ",\n  \"oracle_checks\": %llu,\n  \"oracle_failures\": %llu",
            (unsigned long long)incremental_oracle_checks(inc),
            (unsigned long long)incremental_oracle_failures(inc));
#endif
    fputs("\n}\n", fp);
#endif
    /* A short write (a full disk, say) is sticky in ferror or shows at the
     * flush in fclose. */
    int write_failed = ferror(fp);
    if (fclose(fp) != 0) write_failed = 1;
    if (write_failed) {
        fprintf(stderr, "[rank %d] writing %s failed\n", rep->rank, path);
        return -EIO;
    }
    return 0;
}

/* Setup + kmc_run. Every early return below is a setup failure; replica_run
 * records whatever this returns in rep->stats.run_rc. */
static int replica_setup_and_run(ReplicaContext *rep, const InputConfig *cfg)
{
    Lattice       lat = {0};
    State         st  = {0};
    AvailSites   *as  = NULL;
    ActiveFilter *af  = NULL;
    Rng           rng = {0};

    /* Detached removal can vacate any site, so it sizes the vacancy list to
     * n_sites (which also lifts the max_dissolution_events cap). A budget at
     * or past INT32_MAX saturates to the same "every site" request instead of
     * wrapping to a small or negative int32 (which would leave 4 slots);
     * initconfig_load clamps any smaller budget to n_sites too. */
    int32_t extra_vac =
        (cfg->detached_removal_every > 0
         || cfg->max_dissolution_events >= (uint64_t)INITCONFIG_VAC_CAPACITY_ALL)
            ? INITCONFIG_VAC_CAPACITY_ALL
            : (int32_t)cfg->max_dissolution_events;
    int rc = initconfig_load(cfg->initconfig_path, &lat, &st, extra_vac);
    if (rc != 0) {
        fprintf(stderr, "[rank %d] initconfig_load(%s) failed: %d\n",
                rep->rank, cfg->initconfig_path, rc);
        return rc == -ENODATA ? -EIO : rc;  /* -ENODATA means a trap */
    }

    /* Build the per-site NeighbourCode lookup table once at startup. */
    rc = lattice_build_coord_table(&lat);
    if (rc != 0) {
        fprintf(stderr, "[rank %d] lattice_build_coord_table failed: %d\n",
                rep->rank, rc);
        state_free(&st); lattice_free(&lat);
        return rc;
    }

    /* Allocate avail_sites with N_PROCS from the generated proclist. */
    rc = avail_sites_alloc(&as, pylatkmc_n_procs, lat.n_sites);
    if (rc != 0) {
        fprintf(stderr, "[rank %d] avail_sites_alloc failed: %d\n", rep->rank, rc);
        state_free(&st); lattice_free(&lat);
        return rc;
    }
#ifdef PYLATKMC_OBSERVE
    if (cfg->frozen_base) {
        st.frozen_base = 1;
        rc = avail_sites_freeze_base(as, &lat);
        if (rc) {
            avail_sites_free(as); state_free(&st); lattice_free(&lat);
            return rc;
        }
    }
#endif
    /* Seed per-proc rates from the generated rate_table. The table stores
     * {prefactor_Hz, Ea_eV, is_electrochemical}; the rate is computed HERE from
     * the runtime temperature (cfg->temperature_K) and overpotential
     * (cfg->overpotential_phi_eV), so one binary runs at any (T, Phi). For
     * electrochemical (dissolution) Processes, an optional runtime nu_E
     * override (cfg->dissolution_prefactor_Hz > 0) replaces the baked prefactor
     * without recompiling. */
    for (int32_t p = 0; p < pylatkmc_n_procs; ++p) {
        RateConst rc_p = pylatkmc_rate_table[p];
        if (rc_p.is_electrochemical && cfg->dissolution_prefactor_Hz > 0.0)
            rc_p.prefactor_Hz = cfg->dissolution_prefactor_Hz;
        avail_sites_set_rate(as, p,
            rateconst_eval(rc_p, cfg->temperature_K, cfg->overpotential_phi_eV));
    }

    /* Allocate active_filter and precompute the static (geometry) mask. */
    rc = active_filter_alloc(&af, lat.n_sites, PYLATKMC_FCC_BULK_NN1);
    if (rc != 0) {
        fprintf(stderr, "[rank %d] active_filter_alloc failed: %d\n", rep->rank, rc);
        avail_sites_free(as); state_free(&st); lattice_free(&lat);
        return rc;
    }
    active_filter_compute_static(af, &lat);

    /* Scratch for detached removal; only allocated when the option is on. */
    int32_t *detach_queue = NULL;
    uint8_t *detach_seen  = NULL;
    if (cfg->detached_removal_every > 0) {
        detach_queue = malloc((size_t)lat.n_sites * sizeof *detach_queue);
        detach_seen  = malloc((size_t)lat.n_sites * sizeof *detach_seen);
        if (!detach_queue || !detach_seen) {
            fprintf(stderr, "[rank %d] detached-removal scratch alloc failed\n", rep->rank);
            free(detach_queue); free(detach_seen);
            active_filter_free(af); avail_sites_free(as); state_free(&st); lattice_free(&lat);
            return -ENOMEM;
        }
    }

    rng_seed(&rng, cfg->base_seed, (uint32_t)rep->rank);

    char traj_path[600], log_path[600], summary_path[600];
    snprintf(traj_path,    sizeof traj_path,    "%s/trajkmc.xyz",  rep->out_dir);
    snprintf(log_path,     sizeof log_path,     "%s/pykmc.out",    rep->out_dir);
    snprintf(summary_path, sizeof summary_path, "%s/summary.json", rep->out_dir);

    KmcRunConfig run_cfg = {
        .max_steps     = cfg->max_steps,
        .max_time_s    = cfg->max_time_s,
        .sample_every  = cfg->sample_every,
        .summary_every = cfg->summary_every,
        .detached_removal_every = cfg->detached_removal_every,
        .out_dir       = rep->out_dir,
        .traj_path     = traj_path,
        .log_path      = log_path,
        .summary_path  = summary_path,
        .rng_replay_path = (cfg->rng_replay_path[0] ? cfg->rng_replay_path : NULL),
#ifdef PYLATKMC_OBSERVE
        .stop_rule     = cfg->stop_rule,
#endif
    };
    KmcContext ctx = {
        .lat = &lat, .st = &st, .as = as, .af = af, .rng = &rng,
        .cfg = &run_cfg, .temperature_K = cfg->temperature_K,
        .overpotential_phi_eV = cfg->overpotential_phi_eV,
        .detach_queue = detach_queue, .detach_seen = detach_seen,
    };

    printf("[rank %d] run: %d sites, %d vacancies, T=%.1f K, max_steps=%llu, n_procs=%d\n",
           rep->rank, lat.n_sites, st.n_vac, cfg->temperature_K,
           (unsigned long long)cfg->max_steps, (int)pylatkmc_n_procs);
    if (cfg->detached_removal_every > 0)
        printf("[rank %d] detached removal every %llu steps\n",
               rep->rank, (unsigned long long)cfg->detached_removal_every);

#ifdef PYLATKMC_OBSERVE
    if (!cfg->write_log) run_cfg.log_path = NULL;
    if (!cfg->write_xyz) run_cfg.traj_path = NULL;
    /* Observation streams (all keys off: ctx.obs stays NULL, no files). */
    ObserveConfig obs_cfg = {
        .out_dir           = rep->out_dir,
        .event_counts      = cfg->observe_event_counts || cfg->parting,
        .suppress_xyz      = !cfg->write_xyz,
        .fixed_clock_count = cfg->observe_fixed_clock_count,
        .fixed_clock_hz    = cfg->observe_fixed_clock_hz,
        .temperature_K     = cfg->temperature_K,
    };
    /* A bad stop rule fails before observe_open creates any file. */
    int run_rc = kmc_check_stop_rule(&run_cfg);
    if (run_rc == 0) run_rc = observe_open(&ctx.obs, &obs_cfg, &lat);
    PartingIdentity identity = {0};
    if (!run_rc && cfg->parting)
        run_rc = parting_identify(&identity, cfg, &lat, &st);
    if (!run_rc && cfg->parting)
        run_rc = parting_open(&st, &lat, cfg, ctx.obs, rep->out_dir);
    if (run_rc == 0) run_rc = kmc_run(&ctx);
    int part_rc = parting_close(&st, run_rc);
    if (part_rc && (!run_rc || run_rc == -ENODATA)) run_rc = part_rc;
    /* Final "stop" row and closes; a failed close fails the run, a trapped
     * one (-ENODATA, which exits 0) included. */
    int obs_close_rc = observe_close(ctx.obs, &st);
    if (obs_close_rc != 0 && (run_rc == 0 || run_rc == -ENODATA)) {
        fprintf(stderr, "[rank %d] closing the observation files failed: run_rc %d -> %d\n",
                rep->rank, run_rc, obs_close_rc);
        run_rc = obs_close_rc;
    }
#else
    int run_rc = kmc_run(&ctx);
#endif

    /* Compute mean MSD across vacancies. */
    double msd_sum_A2 = 0.0;
    for (int32_t v = 0; v < st.n_vac; ++v) {
        double dx = st.unwrapped_xyz[3 * v + 0];
        double dy = st.unwrapped_xyz[3 * v + 1];
        double dz = st.unwrapped_xyz[3 * v + 2];
        msd_sum_A2 += dx * dx + dy * dy + dz * dz;
    }
    rep->stats.n_steps       = st.step;
    rep->stats.total_time_s  = st.time_s;
    rep->stats.mean_msd_A2   = (st.n_vac > 0) ? (msd_sum_A2 / (double)st.n_vac) : 0.0;
    rep->stats.run_rc        = run_rc;
    rep->stats.n_dissolution = st.n_dissolution;
    memcpy(rep->stats.n_detached_removed, st.n_detached_removed,
           sizeof rep->stats.n_detached_removed);
    /* motif_counts / direction_counts are zeroed (cube-era fields, kept for
     * MPI-ABI compatibility but no longer populated in v0.2). */

#if defined(PYLATKMC_INCREMENTAL_ORACLE) && defined(PYLATKMC_OBSERVE)
    int sum_rc = write_per_rank_summary(summary_path, rep, &lat, &st, cfg->temperature_K,
                                        cfg, ctx.inc, ctx.obs);
#elif defined(PYLATKMC_INCREMENTAL_ORACLE)
    int sum_rc = write_per_rank_summary(summary_path, rep, &lat, &st, cfg->temperature_K,
                                        cfg, ctx.inc);
#elif defined(PYLATKMC_OBSERVE)
    int sum_rc = write_per_rank_summary(summary_path, rep, &lat, &st, cfg->temperature_K,
                                        cfg, ctx.obs);
#else
    int sum_rc = write_per_rank_summary(summary_path, rep, &lat, &st, cfg->temperature_K,
                                        cfg);
#endif
    /* A lost summary.json fails the replica, a trapped one (-ENODATA, which
     * exits 0) included; the file, if any, still holds the run's own run_rc. */
    if (sum_rc != 0 && (run_rc == 0 || run_rc == -ENODATA)) run_rc = sum_rc;
#ifdef PYLATKMC_OBSERVE
    if (identity.ready && !sum_rc &&
        parting_manifest(&identity, cfg, rep->out_dir, rep->rank, run_rc, PYLATKMC_BUILD_HASH))
        run_rc = -EIO;
    observe_free(ctx.obs);
#endif
#ifdef PYLATKMC_INCREMENTAL
    incremental_free(ctx.inc);
#endif

    free(detach_queue);
    free(detach_seen);
    active_filter_free(af);
    avail_sites_free(as);
    state_free(&st);
    lattice_free(&lat);
    return run_rc;
}

int replica_run(ReplicaContext *rep, const InputConfig *cfg)
{
    if (!rep || !cfg) return -EINVAL;
    int rc = replica_setup_and_run(rep, cfg);
    /* Setup failures return before the stats are filled in, and a run_rc left
     * at 0 would count the replica as a success in replica_aggregate. */
    rep->stats.run_rc = rc;
    return rc;
}

/* Small helper — mean and sample std over an array. */
static void mean_std(const double *x, int n, double *mean, double *std) {
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += x[i];
    double m = (n > 0) ? s / n : 0.0;
    double v = 0.0;
    for (int i = 0; i < n; ++i) { double d = x[i] - m; v += d * d; }
    double sd = (n > 1) ? sqrt(v / (n - 1)) : 0.0;
    *mean = m; *std = sd;
}

int replica_aggregate(ReplicaContext *rep, const InputConfig *cfg)
{
    if (!rep || !cfg) return -EINVAL;

    ReplicaStats *gathered = NULL;
    if (rep->rank == 0) {
        gathered = calloc((size_t)rep->nranks, sizeof *gathered);
        if (!gathered) return -ENOMEM;
    }

    /* All ranks have an identical struct layout — gather as MPI_BYTE. */
    int rc = MPI_Gather(&rep->stats, (int)sizeof(ReplicaStats), MPI_BYTE,
                        gathered,     (int)sizeof(ReplicaStats), MPI_BYTE,
                        0, MPI_COMM_WORLD);
    if (rc != MPI_SUCCESS) {
        free(gathered);
        return -EIO;
    }

    if (rep->rank != 0) { free(gathered); return 0; }

    /* Rank 0: write the aggregate summary. */
    int N = rep->nranks;
    double *times = malloc((size_t)N * sizeof *times);
    double *msds  = malloc((size_t)N * sizeof *msds);
    double *steps = malloc((size_t)N * sizeof *steps);
    if (!times || !msds || !steps) {
        free(times); free(msds); free(steps); free(gathered);
        return -ENOMEM;
    }
    int n_success = 0, n_failed = 0;
    unsigned long long total_dissolution = 0;
    unsigned long long total_detached = 0;
    for (int i = 0; i < N; ++i) {
        times[i] = gathered[i].total_time_s;
        msds[i]  = gathered[i].mean_msd_A2;
        steps[i] = (double)gathered[i].n_steps;
        total_dissolution += (unsigned long long)gathered[i].n_dissolution;
        total_detached    += detached_total(gathered[i].n_detached_removed);
        if (gathered[i].run_rc == 0) n_success++;
        else                          n_failed++;
    }
    double t_mean, t_std, m_mean, m_std, s_mean, s_std;
    mean_std(times, N, &t_mean, &t_std);
    mean_std(msds,  N, &m_mean, &m_std);
    mean_std(steps, N, &s_mean, &s_std);

    char agg_path[600];
    snprintf(agg_path, sizeof agg_path, "%s/aggregate_summary.json", cfg->output_root);
    FILE *fp = fopen(agg_path, "w");
    if (!fp) {
        free(times); free(msds); free(steps); free(gathered);
        return -errno;
    }
    fprintf(fp,
            "{\n"
            "  \"n_replicas\": %d,\n"
            "  \"n_success\": %d,\n"
            "  \"n_failed\": %d,\n"
            "  \"base_seed\": %llu,\n"
            "  \"temperature_K\": %.3f,\n"
            "  \"n_procs\": %d,\n"
            "  \"n_steps_mean\": %.1f,\n"
            "  \"n_steps_std\":  %.1f,\n"
            "  \"total_time_s_mean\": %.9e,\n"
            "  \"total_time_s_std\":  %.9e,\n"
            "  \"mean_msd_A2_mean\":  %.6e,\n"
            "  \"mean_msd_A2_std\":   %.6e,\n"
            "  \"total_dissolution\": %llu,\n",
            N, n_success, n_failed,
            (unsigned long long)cfg->base_seed, cfg->temperature_K,
            (int)pylatkmc_n_procs,
            s_mean, s_std, t_mean, t_std, m_mean, m_std,
            total_dissolution);
    /* Detached-removal keys only when the option is on (option-off file unchanged). */
    int detached_on = (cfg->detached_removal_every > 0);
    if (detached_on)
        fprintf(fp, "  \"total_detached_removed\": %llu,\n", total_detached);

#ifdef PYLATKMC_OBSERVE
    if (cfg->parting) fputs("  \"parting_schema\": 3,\n", fp);
#endif
    fputs("  \"replicas\": [\n", fp);
    for (int i = 0; i < N; ++i) {
        fprintf(fp,
                "    {\"rank\": %d, \"run_rc\": %d, \"n_steps\": %llu, "
                "\"total_time_s\": %.9e, \"mean_msd_A2\": %.6e, "
                "\"n_dissolution\": %llu",
                gathered[i].rank, gathered[i].run_rc,
                (unsigned long long)gathered[i].n_steps,
                gathered[i].total_time_s, gathered[i].mean_msd_A2,
                (unsigned long long)gathered[i].n_dissolution);
        if (detached_on)
            fprintf(fp, ", \"n_detached_removed\": %llu",
                    detached_total(gathered[i].n_detached_removed));
        fprintf(fp, "}%s\n", (i == N - 1) ? "" : ",");
    }
#ifdef PYLATKMC_INCREMENTAL
    fputs("  ]", fp);
    write_rebuild_metadata(fp);
    fputs("\n}\n", fp);
#else
    fputs("  ]\n}\n", fp);
#endif
    /* A short write (a full disk, say) shows at the flush in fclose. */
    int write_failed = ferror(fp);
    if (fclose(fp) != 0) write_failed = 1;
    free(times); free(msds); free(steps); free(gathered);
    if (write_failed) {
        fprintf(stderr, "[rank 0] writing %s failed\n", agg_path);
        return -EIO;
    }

    printf("[rank 0] wrote %s  (n=%d, %d ok / %d failed)\n",
           agg_path, N, n_success, n_failed);
    return 0;
}
