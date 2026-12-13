/* observe -- off-by-default observation hooks. See observe.h.
 * Empty unless PYLATKMC_OBSERVE is defined. */
#include "observe.h"

#ifdef PYLATKMC_OBSERVE

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../io/xyz_writer.h"

/* The channel tables at the end of proclist.h are compiled only here. */
#define PYLATKMC_OBSERVE_TABLES
#include "proclist.h"

#ifndef PYLATKMC_N_CHANNELS
#error "proclist.h has no observation channel table: regenerate it with the current pylatkmc-gen (out-of-repo generators must pass the Process list to _build_proclist_h)"
#endif

struct Observe {
    int       event_counts;
    uint64_t  fc_count;
    double    fc_hz;
    uint64_t  fc_next;      /* next target index k (1-based) */
    uint64_t  fc_written;

    uint64_t  counts[PYLATKMC_N_CHANNELS > 0 ? PYLATKMC_N_CHANNELS : 1];

    /* Fixed-clock staging (see observe_before_event): the pre-event state of
     * the current step, copied once a target falls before a draw's time, and
     * written only when the step's event is accepted. */
    int32_t   n_sites;
    uint8_t  *pre_species;  /* n_sites, allocated when fc_count > 0 */
    uint64_t  pre_step;
    KmcTime   pre_time_s;
    KmcTime   draw_time_s;  /* event time of the latest draw this step */
    int       staged;

    FILE     *counts_fp;    /* event_counts.csv */
    FILE     *clock_fp;     /* fixed_clock.csv */
    XyzWriter xyz;          /* fixed_clock.xyz */
};

/* 0 if fp took every write so far and flushes; else -EIO. */
static int stream_ok(FILE *fp)
{
    if (!fp) return 0;
    if (fflush(fp) != 0 || ferror(fp)) return -EIO;
    return 0;
}

/* Flush-checks and closes *fpp; 0 or -EIO. */
static int stream_close(FILE **fpp)
{
    if (!*fpp) return 0;
    int rc = stream_ok(*fpp);
    if (fclose(*fpp) != 0) rc = -EIO;
    *fpp = NULL;
    return rc;
}

static int open_stream(FILE **fpp, const char *dir, const char *name)
{
    char path[1024];
    int n = snprintf(path, sizeof path, "%s/%s", dir, name);
    if (n < 0 || n >= (int)sizeof path) return -EINVAL;
    *fpp = fopen(path, "w");
    return *fpp ? 0 : -EIO;
}

static void write_counts_row(Observe *o, const char *sample, double target_s, const State *st)
{
    fprintf(o->counts_fp, "%s,%.17g,%llu,%.17g", sample, target_s,
            (unsigned long long)st->step, st->time_s);
    for (int c = 0; c < PYLATKMC_N_CHANNELS; ++c)
        fprintf(o->counts_fp, ",%llu", (unsigned long long)o->counts[c]);
    fputc('\n', o->counts_fp);
}

int observe_open(Observe **out, const ObserveConfig *cfg, const Lattice *lat)
{
    if (!out || !cfg || !lat || !cfg->out_dir) return -EINVAL;
    *out = NULL;
    if (cfg->fixed_clock_count > 0
        && !(cfg->fixed_clock_hz > 0.0 && isfinite(cfg->fixed_clock_hz))) {
        fprintf(stderr, "observe: observe.fixed_clock_hz must be > 0 when "
                        "observe.fixed_clock_count > 0, got %.6g\n", cfg->fixed_clock_hz);
        return -EINVAL;
    }
    if (cfg->event_counts == 0 && cfg->fixed_clock_count == 0) return 0;
    if (PYLATKMC_N_PROC_CHANNELS != pylatkmc_n_procs) {
        fprintf(stderr, "observe: proclist.h channel table has %d entries, "
                        "proclist.c has %d Processes: regenerate both together\n",
                (int)PYLATKMC_N_PROC_CHANNELS, (int)pylatkmc_n_procs);
        return -EINVAL;
    }

    Observe *o = calloc(1, sizeof *o);
    if (!o) return -ENOMEM;
    o->event_counts = cfg->event_counts != 0;
    o->fc_count     = cfg->fixed_clock_count;
    o->fc_hz        = cfg->fixed_clock_hz;
    o->fc_next      = 1;
    o->n_sites      = lat->n_sites;

    int rc = 0;
    if (o->fc_count > 0) {
        o->pre_species = malloc(lat->n_sites > 0 ? (size_t)lat->n_sites : 1);
        if (!o->pre_species) { free(o); return -ENOMEM; }
    }
    if (o->event_counts) {
        rc = open_stream(&o->counts_fp, cfg->out_dir, "event_counts.csv");
        if (rc == 0) {
            fputs("sample,target_s,step,event_time_s", o->counts_fp);
            for (int c = 0; c < PYLATKMC_N_CHANNELS; ++c)
                fprintf(o->counts_fp, ",%s", pylatkmc_channel_names[c]);
            fputc('\n', o->counts_fp);
            rc = stream_ok(o->counts_fp);
        }
    }
    if (rc == 0 && o->fc_count > 0) {
        rc = open_stream(&o->clock_fp, cfg->out_dir, "fixed_clock.csv");
        if (rc == 0) {
            fputs("target_s,state_step,state_since_s,next_event_s\n", o->clock_fp);
            rc = stream_ok(o->clock_fp);
        }
        if (rc == 0 && !cfg->suppress_xyz) {
            char path[1024];
            int n = snprintf(path, sizeof path, "%s/fixed_clock.xyz", cfg->out_dir);
            if (n < 0 || n >= (int)sizeof path) rc = -EINVAL;
            else if (xyz_open(&o->xyz, path, lat, cfg->temperature_K) != 0) rc = -EIO;
        }
    }
    if (rc != 0) {
        fprintf(stderr, "observe: cannot open the observation files in %s: %d\n",
                cfg->out_dir, rc);
        observe_free(o);
        return rc;
    }
    *out = o;
    return 0;
}

int observe_before_event(Observe *o, const State *st, KmcTime next_time_s)
{
    if (!o) return 0;
    /* Called before every apply attempt of a step: a rejected draw leaves the
     * state as it was, so the state seen here is the step's pre-event state
     * whichever draw is accepted. Nothing is written here; the latest draw's
     * time is kept, and observe_after_event writes the snapshots with the
     * accepted event's time. A step that ends in a trap writes nothing. */
    o->draw_time_s = next_time_s;
    if (o->staged || o->fc_next > o->fc_count) return 0;
    double target = (double)o->fc_next / o->fc_hz;
    /* The state holds over [st->time_s, next_time_s). At an exact tie
     * (target == next_time_s) the event is applied first. */
    if (kmc_time_vs_target(next_time_s, target) <= 0) return 0;
    if (kmc_time_vs_target(state_time(st), target) > 0) {
        fprintf(stderr, "observe: fixed-clock target %.17g s already passed "
                        "(state time %.17g s)\n", target, st->time_s);
        return -ERANGE;
    }
    memcpy(o->pre_species, st->species, (size_t)o->n_sites);
    o->pre_step   = st->step;
    o->pre_time_s = state_time(st);
    o->staged     = 1;
    return 0;
}

/* Writes every staged target before the accepted event's time (the latest
 * draw's), from the copied pre-event state. */
static int write_staged(Observe *o, const State *st)
{
    State pre = *st;          /* shallow: only species, step and time differ */
    pre.species = o->pre_species;
    pre.step    = o->pre_step;
    pre.time_s  = o->pre_time_s.hi;
    pre.time_lo_s = o->pre_time_s.lo;
    o->staged = 0;
    while (o->fc_next <= o->fc_count) {
        double target = (double)o->fc_next / o->fc_hz;
        if (kmc_time_vs_target(o->draw_time_s, target) <= 0) break;
        if (o->xyz.fp && xyz_write_frame(&o->xyz, &pre) != 0) return -EIO;
        fprintf(o->clock_fp, "%.17g,%llu,%.17g,%.17g\n", target,
                (unsigned long long)pre.step, pre.time_s, o->draw_time_s.hi);
        if (o->counts_fp) write_counts_row(o, "fixed", target, &pre);
        if (stream_ok(o->xyz.fp) || stream_ok(o->clock_fp) || stream_ok(o->counts_fp))
            return -EIO;
        ++o->fc_next;
        ++o->fc_written;
    }
    return 0;
}

int observe_after_event(Observe *o, const State *st, int32_t proc)
{
    if (!o) return 0;
    if (proc < 0 || proc >= PYLATKMC_N_PROC_CHANNELS) return -EINVAL;
    if (o->staged) {
        int rc = write_staged(o, st);  /* "fixed" rows carry the pre-event counts */
        if (rc != 0) return rc;
    }
    ++o->counts[pylatkmc_proc_channel[proc]];
    return 0;
}

int observe_sample(Observe *o, const State *st)
{
    if (!o || !o->counts_fp) return 0;
    write_counts_row(o, "native", st->time_s, st);
    return stream_ok(o->counts_fp);
}

int observe_close(Observe *o, const State *st)
{
    if (!o) return 0;
    int rc = 0;
    /* No later draw is needed to resolve a target exactly at stop. */
    if (st && o->fc_next <= o->fc_count &&
        kmc_time_vs_target(state_time(st), (double)o->fc_next / o->fc_hz) == 0) {
        if (o->xyz.fp && xyz_write_frame(&o->xyz, st)) rc = -EIO;
        fprintf(o->clock_fp, "%.17g,%llu,%.17g,\n", st->time_s,
                (unsigned long long)st->step, st->time_s);
        if (o->counts_fp) write_counts_row(o, "fixed", st->time_s, st);
        ++o->fc_written;
    }
    if (o->counts_fp && st) write_counts_row(o, "stop", st->time_s, st);
    if (stream_close(&o->counts_fp)) rc = -EIO;
    if (stream_close(&o->clock_fp))  rc = -EIO;
    if (stream_close(&o->xyz.fp))    rc = -EIO;
    return rc;
}

uint64_t observe_total_events(const Observe *o)
{
    uint64_t total = 0;
    if (!o) return 0;
    for (int c = 0; c < PYLATKMC_N_CHANNELS; ++c) total += o->counts[c];
    return total;
}

void observe_write_summary(const Observe *o, FILE *fp)
{
    if (!o || !fp) return;
    fprintf(fp,
            "  \"observe\": {\n"
            "    \"event_counts\": %d,\n"
            "    \"fixed_clock_count\": %llu,\n"
            "    \"fixed_clock_hz\": %.17g,\n"
            "    \"fixed_clock_written\": %llu,\n"
            "    \"n_channels\": %d,\n"
            "    \"channel_counts\": {",
            o->event_counts, (unsigned long long)o->fc_count,
            o->fc_count > 0 ? o->fc_hz : 0.0,
            (unsigned long long)o->fc_written, (int)PYLATKMC_N_CHANNELS);
    observe_write_channels(o, fp);
    fprintf(fp, "},\n    \"total_events\": %llu\n  },\n",
            (unsigned long long)observe_total_events(o));
}

void observe_write_channels(const Observe *o, FILE *fp)
{
    for (int c = 0; c < PYLATKMC_N_CHANNELS; ++c)
        fprintf(fp, "%s\"%s\": %llu", c ? ", " : "", pylatkmc_channel_names[c],
                (unsigned long long)o->counts[c]);
}

void observe_free(Observe *o)
{
    if (!o) return;
    if (o->counts_fp) fclose(o->counts_fp);
    if (o->clock_fp)  fclose(o->clock_fp);
    if (o->xyz.fp)    fclose(o->xyz.fp);
    free(o->pre_species);
    free(o);
}

#endif /* PYLATKMC_OBSERVE */
