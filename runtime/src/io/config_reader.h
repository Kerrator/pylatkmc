#ifndef LATKMC_CONFIG_READER_H
#define LATKMC_CONFIG_READER_H

#include <stdint.h>
#include <stddef.h>

/* INI-style input file for one run. See the input.ini under any
 * examples/ subdirectory. Minimal parser (no deps): [section] and key = value. */

typedef struct {
    /* [run] */
    uint64_t max_steps;
    double   max_time_s;
    uint64_t sample_every;
    uint64_t summary_every;
    uint64_t base_seed;

    /* [paths] */
    char     ratetable_path[512];    /* DEPRECATED/unused: v0.2 loaded a baked .kmcrt
                                      * rate cube here. In v0.3 rates are compiled into the
                                      * generated proclist (prefactor+Ea) and evaluated at
                                      * runtime T, so the runtime never reads this. Parsed
                                      * only so existing .ini files don't warn; remove with
                                      * the example .ini files in a future cleanup. */
    char     initconfig_path[512];
    char     output_root[512];       /* default: "./output" */

    /* [physics] */
    double   temperature_K;          /* runtime Arrhenius T; rates computed from it at startup */
    double   overpotential_phi_eV;   /* electrochemical overpotential term Phi (eV); 0 = thermal only.
                                      * Subtracted from the bare barrier of electrochemical
                                      * (dissolution) Processes at startup: k = nu_E*exp(-(Ea-Phi)/kT). */
    double   dissolution_prefactor_Hz; /* optional nu_E override (Hz); 0 = use the baked value. */
    uint64_t max_dissolution_events; /* extra vacancy-list capacity to budget for dissolution events
                                      * (each dissolution is +1 vacancy). 0 = default slack only
                                      * (4). Saturating: the list holds at most n_sites, so any
                                      * value >= n_sites - n_vac_initial (incl. >= 2^31) sizes it
                                      * to every site; it never wraps. */
    uint64_t detached_removal_every; /* every K steps, remove atoms not 1NN-connected to the bottom
                                      * layer (detach.h). 0 = off (default). When on, the vacancy
                                      * list is sized to n_sites, so max_dissolution_events no
                                      * longer caps dissolution. */

    /* [validation] */
    char     rng_replay_path[512];   /* optional; empty if unused */

#ifdef PYLATKMC_OBSERVE
    /* Appended last so earlier fields keep their offsets. All default off;
     * see runtime/src/core/observe.h. In builds without PYLATKMC_OBSERVE
     * these keys are unknown keys: warned about and ignored. With it they are
     * parsed strictly: a value that is not wholly a number of the right kind
     * (event_counts 0 or 1; fixed_clock_count a non-negative integer that
     * fits in 64 bits, no sign; fixed_clock_hz a finite number) fails
     * input_config_load with -EINVAL, and so do any other [observe] key (a
     * misspelling such as observe.event_count) and any section.key of 128
     * or more characters, which set_key cannot hold. */
    uint64_t observe_event_counts;      /* [observe] event_counts (0/1) */
    uint64_t observe_fixed_clock_count; /* [observe] fixed_clock_count */
    double   observe_fixed_clock_hz;    /* [observe] fixed_clock_hz */
    int write_log, write_xyz, frozen_base, parting, snapshots;
    int n_targets;
    double targets[256];
    const char *input_path;
    const char *binary_path;
    int      stop_rule;                 /* [run] stop_rule: a KmcStopRule (kmc.h); any other
                                         * value fails input_config_load (-EINVAL) */
#endif
} InputConfig;

int input_config_load(InputConfig *out, const char *path);

#endif /* LATKMC_CONFIG_READER_H */
