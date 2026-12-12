#ifndef LATKMC_OBSERVE_H
#define LATKMC_OBSERVE_H

/* observe -- off-by-default observation hooks (CMake PYLATKMC_OBSERVE).
 *
 * Empty unless PYLATKMC_OBSERVE is defined. An OFF build compiles nothing
 * from this module, so its binary is identical to one built without it.
 *
 * Per replica, under the replica directory, and only for the INI keys that
 * are set (all default off):
 *
 *   observe.event_counts = 1
 *       event_counts.csv: "sample,target_s,step,event_time_s,<channel...>",
 *       one cumulative count per observation channel (proclist.h channel
 *       table). Rows: "fixed" at each fixed-clock target (counts of the
 *       pre-event state), "native" at each sample_every step (after that
 *       step's detached removal, like trajkmc.xyz), "stop" once at the end.
 *   observe.fixed_clock_count = N > 0, observe.fixed_clock_hz = f > 0
 *       targets t_k = k / f, k = 1..N. fixed_clock.xyz gets the
 *       configuration that holds at t_k (the state before the first event
 *       whose time exceeds t_k; at an exact tie the event is applied first),
 *       fixed_clock.csv gets "target_s,state_step,state_since_s,next_event_s".
 *       Frames keep the state's own clock (time= in the xyz header).
 *
 * Observation reads state only: no RNG draw, rate or state change, so
 * trajkmc.xyz and pykmc.out are byte-identical with and without it.
 * Channel counts increment once per successful step, so their sum is
 * st->step (for a run that starts at step 0). A draw that state_apply_actions
 * rejects (kmc_step_once removes it and draws again) is neither counted nor
 * seen in a fixed-clock row. event_counts.csv has no initial *native* row:
 * native rows start at step sample_every, and every count before the first
 * row is zero. A "fixed" row can still have step 0: a target that falls
 * before the first event is the initial state (pre.step 0, all counts 0).
 *
 * Errors: -EINVAL for a bad configuration or a proclist.h whose channel
 * table does not match pylatkmc_n_procs; -ENOMEM; -EIO for any failed open,
 * write, flush or close of an observation stream; -ERANGE if a fixed-clock
 * target lies before the current state's time (a target already passed).
 * A trap (-ENODATA) does not mask -EIO: a failed observe_close, or a native
 * stream that fails its end-of-run flush check, turns a trapped run into
 * -EIO (replica.c, kmc_run), which exits 1. */

#include <stdint.h>
#include <stdio.h>

#ifdef PYLATKMC_OBSERVE

#include "lattice.h"
#include "state.h"

typedef struct Observe Observe;

typedef struct {
    const char *out_dir;            /* replica directory; files go here */
    uint64_t    event_counts;       /* nonzero: write event_counts.csv */
    uint64_t    fixed_clock_count;  /* 0 = no fixed-clock snapshots */
    double      fixed_clock_hz;     /* required > 0 when fixed_clock_count > 0 */
    double      temperature_K;      /* fixed_clock.xyz header */
    int suppress_xyz;               /* also suppress fixed_clock.xyz */
} ObserveConfig;

/* Opens the enabled streams and writes their headers. With nothing enabled,
 * sets *out = NULL and returns 0 (no file is created). */
int  observe_open(Observe **out, const ObserveConfig *cfg, const Lattice *lat);

/* Before each apply attempt of a step (every draw of kmc_step_once's redraw
 * loop): st is the current (pre-event) state, unchanged by rejected draws, and
 * next_time_s the time the drawn event would happen. Writes nothing: if a
 * target t_k < next_time_s is due, it copies the pre-event state, and keeps
 * next_time_s as the latest draw's time. -ERANGE if a due target lies before
 * st->time_s. NULL obs: no-op. */
int  observe_before_event(Observe *obs, const State *st, KmcTime next_time_s);

/* After a successful (accepted) step that applied Process `proc`, st the state
 * after it. First writes every due target t_k below the accepted draw's time
 * from the copied pre-event state (so a rejected draw never shows in the
 * fixed-clock files: next_event_s is the accepted event's time, and a step
 * that ends in a trap writes no snapshot), then counts `proc`. NULL obs:
 * no-op. */
int  observe_after_event(Observe *obs, const State *st, int32_t proc);

/* At a native sample step (after trajkmc.xyz / pykmc.out). NULL obs: no-op. */
int  observe_sample(Observe *obs, const State *st);

/* Writes the "stop" row for the final state and closes every stream. The
 * counts stay readable for observe_write_summary. NULL obs: no-op. */
int  observe_close(Observe *obs, const State *st);

/* Writes just the members of the channel_counts object. */
void observe_write_channels(const Observe *obs, FILE *fp);
/* Writes the observe member of summary.json. */
void observe_write_summary(const Observe *obs, FILE *fp);

/* Sum of all channel counts (== successful steps observed). */
uint64_t observe_total_events(const Observe *obs);

/* Closes anything still open (no stop row) and frees. NULL: no-op. */
void observe_free(Observe *obs);

#endif /* PYLATKMC_OBSERVE */
#endif /* LATKMC_OBSERVE_H */
