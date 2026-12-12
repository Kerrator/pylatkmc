/* Integer action ledger for NiCr slabs. Only checkpoint() walks the graph. */
#include "parting.h"
#ifdef PYLATKMC_OBSERVE
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "events_base.h"
#include "parting_manifest.h"

typedef struct {
    int ni, cr, initial_cr;
    uint64_t cleanup_step;
    int cleanup_cr;
    int open, attached_ni, attached_cr;
    int dissolved[SP_COUNT], removed[SP_COUNT], net[SP_COUNT];
} Layer;

struct Parting {
    const Lattice *lat;
    const InputConfig *cfg;
    Observe *obs;
    FILE *fp, *snapshots;
    unsigned char *packed;
    uint64_t offset;
    StateAction *undo;
    size_t used;
    KmcTime before_time;
    Layer *layers;
    int *queue;
    uint8_t *seen;
    int area, top, threshold, blocked, next_target;
    int proc, site, chemical, in_event, started_above, event_above, bottom, failed;
    int bottom_wet, bottom_attached;
    KmcTime next;
    uint64_t high_repeats;
    uint64_t rejects;
};

/* One BFS seeded at the actual ceiling (void) or z=0 (either metal).
 * Use the periodic 1NN graph, including seam edges, for both. */
static void flood(Parting *p, const State *st, int empty)
{
    const Lattice *lat = p->lat;
    int seed = empty ? lat->n_layers - 1 : 0;
    int tail = 0;
    memset(p->seen, 0, lat->n_sites);
    for (int s = 0; s < lat->n_sites; ++s) {
        if (lat->layer_index[s] == seed && (st->species[s] == SP_VACANT) == empty) {
            p->seen[s] = 1;
            p->queue[tail++] = s;
        }
    }
    for (int i = 0; i < tail; ++i) {
        int s = p->queue[i];
        Layer *l = &p->layers[lat->layer_index[s]];
        if (empty) ++l->open;
        else if (st->species[s] == SP_NI) ++l->attached_ni;
        else ++l->attached_cr;
        for (int j = lat->nn1_offsets[s]; j < lat->nn1_offsets[s+1]; ++j) {
            int t = lat->nn1_indices[j];
            if (!p->seen[t] && (st->species[t] == SP_VACANT) == empty) {
                p->seen[t] = 1;
                p->queue[tail++] = t;
            }
        }
    }
}

static int depleted(const Layer *l, int delta)
{
    return l->initial_cr && 4LL * (l->cr + delta) <= 3LL * l->initial_cr;
}

/* Little-endian pairs: 00 vacancy, 01 Ni, 10 Cr. The containing
 * checkpoint supplies the index's kind, step and full-precision time. */
static void snapshot(Parting *p, const uint8_t *species, const char *key)
{
    size_t n = ((size_t)p->lat->n_sites + 3) / 4;
    memset(p->packed, 0, n);
    for (int i = 0; i < p->lat->n_sites; ++i) {
        int sp = species[i];
        if (sp != SP_VACANT && sp != SP_NI && sp != SP_CR) {
            p->failed = -EINVAL;
            return;
        }
        unsigned code = sp == SP_CR ? 2 : sp == SP_NI;
        p->packed[i / 4] |= code << (2 * (i % 4));
    }
    char hex[65];
    if (parting_snapshot_hash(p->packed, n, hex) ||
        fwrite(p->packed, 1, n, p->snapshots) != n) {
        p->failed = -EIO;
        return;
    }
    fprintf(p->fp, ",\"%s\":{\"offset\":%" PRIu64 ",\"sha256\":\"%s\"}", key, p->offset, hex);
    p->offset += n;
}

/* Zero target/next denotes "not applicable" internally. Output null for both. */
static void checkpoint(Parting *p, const State *st, const char *kind,
                       double target, int has_next, int attack)
{
    const Lattice *lat = p->lat;
    FILE *fp = p->fp;
    int depth = 0, floating = 0, above = 0, bottom_access = 0, dissolved = 0;
    for (int z = p->top; z >= 2 && depleted(&p->layers[z], 0); --z) ++depth;
    for (int z = 0; z < lat->n_layers; ++z) {
        Layer *l = &p->layers[z];
        l->open = l->attached_ni = l->attached_cr = 0;
    }
    flood(p, st, 1);
    int wet = 0;
    if (attack)
        for (int j = lat->nn1_offsets[p->site]; j < lat->nn1_offsets[p->site+1]; ++j)
            wet |= p->seen[lat->nn1_indices[j]];
    flood(p, st, 0);

    fprintf(fp, "{\"schema\":3,\"kind\":\"%s\",\"step\":%" PRIu64 ",\"time_s\":%.17g,"
            "\"time_lo_s\":%.17g,\"high_repeats\":%" PRIu64 ",\"target_s\":",
            kind, st->step, st->time_s, st->time_lo_s, p->high_repeats);
    if (target) fprintf(fp, "%.17g", target); else fputs("null", fp);
    fputs(",\"next_s\":", fp);
    if (has_next) fprintf(fp, "%.17g,\"next_lo_s\":%.17g", p->next.hi, p->next.lo);
    else fputs("null,\"next_lo_s\":null", fp);
    if (p->snapshots) {
        snapshot(p, st->species, "snapshot");
        /* Cleanup can create a hit that the event alone did not predict.
         * Recover its pre-event state in the spent flood buffer. No
         * scan or packed copy is needed on non-crossing cleanup steps. */
        if (!strcmp(kind, "cleanup_hit")) {
            memcpy(p->seen, st->species, lat->n_sites);
            for (size_t j = p->used; j > 0; --j) {
                StateAction a = p->undo[j-1];
                p->seen[a.site] = a.before;
            }
            fprintf(fp, ",\"before_time_s\":%.17g,\"before_time_lo_s\":%.17g",
                    p->before_time.hi, p->before_time.lo);
            snapshot(p, p->seen, "before_snapshot");
        }
    }
    if (!strncmp(kind, "cleanup_", 8)) {
        fputs(",\"cleanup_cr\":[", fp);
        for (int z = 0; z < lat->n_layers; ++z) {
            Layer *l = &p->layers[z];
            fprintf(fp, "%s%d", z ? "," : "", l->cleanup_step == st->step ? l->cleanup_cr : 0);
        }
        fputc(']', fp);
    }
    if (attack) {
        p->bottom_wet = wet;
        p->bottom_attached = p->seen[p->site];
    }
    if (attack || !strcmp(kind, "bottom"))
        fprintf(fp, ",\"wet_before\":%d,\"attached_before\":%d", p->bottom_wet, p->bottom_attached);
    if (p->site >= 0 && !target)
        fprintf(fp, ",\"proc\":%d,\"site\":%d", p->proc, p->site);
    fprintf(fp, ",\"depth\":%d,\"rejects\":%" PRIu64 ",\"channels\":{", depth, p->rejects);
    observe_write_channels(p->obs, fp);
    fputs("},\"layers\":[", fp);
    for (int z = 0; z < lat->n_layers; ++z) {
        Layer *l = &p->layers[z];
        if (z >= 2) { above += l->ni; floating += l->ni - l->attached_ni; }
        if (z <= 2 && l->open) bottom_access = 1;
        dissolved += l->dissolved[SP_CR];
        fprintf(fp, "%s[%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]", z ? "," : "",
                l->ni, l->cr, p->area - l->ni - l->cr, l->open, l->attached_ni, l->attached_cr,
                l->dissolved[SP_NI], l->dissolved[SP_CR], l->removed[SP_NI], l->removed[SP_CR],
                l->net[SP_NI], l->net[SP_CR]);
    }
    fprintf(fp, "],\"dissolved_cr\":%d,\"bottom_access\":%d,\"breakup\":%d}\n",
            dissolved, bottom_access, 10LL * floating > above);
    if (ferror(fp)) p->failed = -EIO;
}

static void release(Parting *p)
{
    free(p->undo);
    free(p->packed);
    free(p->queue);
    free(p->seen);
    free(p->layers);
    free(p);
}

int parting_open(State *st, const Lattice *lat, const InputConfig *cfg,
                 Observe *obs, const char *dir)
{
    int nz = lat->n_layers;
    if (nz < 4 || nz > 128 || lat->n_sites % nz || !obs) return -EINVAL;
    Parting *p = calloc(1, sizeof *p);
    if (!p) return -ENOMEM;
    p->cfg = cfg;
    p->lat = lat;
    p->obs = obs;
    p->site = -1;
    p->area = lat->n_sites / nz;
    p->layers = calloc(nz, sizeof *p->layers);
    p->queue = malloc((size_t)lat->n_sites * sizeof *p->queue);
    p->seen = malloc(lat->n_sites);
    if (!p->layers || !p->queue || !p->seen) { release(p); return -ENOMEM; }
    for (int s = 0; s < lat->n_sites; ++s) {
        int z = lat->layer_index[s];
        int sp = st->species[s];
        if (z != s / p->area || (z < 2 && sp != SP_NI) ||
            (sp != SP_NI && sp != SP_CR && sp != SP_VACANT)) goto invalid;
        Layer *l = &p->layers[z];
        l->cr += sp == SP_CR;
        l->ni += sp == SP_NI;
        if (sp != SP_VACANT) p->top = z;
    }
    if (p->top < 2 || p->top >= nz - 1) goto invalid;
    for (int z = 0; z <= p->top; ++z) {
        Layer *l = &p->layers[z];
        if (l->ni + l->cr != p->area) goto invalid;
        l->initial_cr = l->cr;
    }
    p->threshold = (46 * (p->top - 1) + 99) / 100;
    p->blocked = p->threshold;
    char path[1024];
    if (snprintf(path, sizeof path, "%s/parting.jsonl", dir) >= (int)sizeof path) goto invalid;
    p->fp = fopen(path, "wx");
    if (!p->fp) { release(p); return -EIO; }
    if (cfg->snapshots) {
        if (cfg->detached_removal_every)
            p->undo = calloc((size_t)lat->n_sites * 2, sizeof *p->undo);
        p->packed = malloc(((size_t)lat->n_sites + 3) / 4);
        snprintf(path, sizeof path, "%s/snapshots.bin", dir);
        p->snapshots = fopen(path, "wbx");
        if (!p->packed || !p->snapshots || (cfg->detached_removal_every && !p->undo)) {
            if (p->snapshots) fclose(p->snapshots);
            fclose(p->fp);
            release(p);
            return -EIO;
        }
    }
    st->parting = p;
    checkpoint(p, st, "zero", 0, 0, 0);
    return p->failed;
invalid:
    release(p);
    return -EINVAL;
}

void parting_selection(Parting *p, KmcTime next, int proc, int site, int chemical)
{
    p->next = next;
    p->proc = proc;
    p->site = site;
    p->chemical = chemical;
    p->in_event = 1;
    p->started_above = !p->blocked;
}

void parting_reject(Parting *p)
{
    p->in_event = 0;
    ++p->rejects;
    p->site = -1;
}

/* Only the top threshold planes matter to first passage. Changing a site
 * changes at most one term of the blocked-plane count. */
static void update(Parting *p, const StateAction *a, int sign)
{
    int z = p->lat->layer_index[a->site];
    Layer *l = &p->layers[z];
    int dc = sign * ((a->after == SP_CR) - (a->before == SP_CR));
    if (z <= p->top && z > p->top - p->threshold)
        p->blocked += depleted(l, 0) - depleted(l, dc);
    l->cr += dc;
    l->ni += sign * ((a->after == SP_NI) - (a->before == SP_NI));
}

void parting_actions(Parting *p, const State *st, const StateAction *actions, int n)
{
    int event = p->in_event;
    if (event) {
        while (p->next_target < p->cfg->n_targets &&
               kmc_time_vs_target(p->next, p->cfg->targets[p->next_target]) > 0)
            checkpoint(p, st, "target", p->cfg->targets[p->next_target++], 1, 0);

        /* Checkpoint z=2 attacks until the first wet, attached loss.
         * A dry first attack cannot stand in for that later outcome. */
        p->bottom = p->chemical && st->species[p->site] == SP_CR &&
                    p->lat->layer_index[p->site] == 2 &&
                    !(p->bottom_wet && p->bottom_attached);
        if (p->bottom) checkpoint(p, st, "before_bottom", 0, 1, 1);
    }
    if (p->undo && (st->step + event) % p->cfg->detached_removal_every == 0) {
        if (event) {
            p->used = 0;
            p->before_time = state_time(st);
        }
        if (p->used + n > (size_t)p->lat->n_sites * 2) {
            p->failed = -EOVERFLOW;
            return;
        }
        memcpy(p->undo + p->used, actions, (size_t)n * sizeof *actions);
        p->used += n;
    }
    int was_blocked = p->blocked;
    for (int i = 0; i < n; ++i) update(p, &actions[i], 1);
    if (event && ((was_blocked == 0) != (p->blocked == 0))) {
        /* Restore the small ledger for the pre-crossing snapshot only.
         * The lattice itself has not yet been changed. */
        for (int i = n-1; i >= 0; --i) update(p, &actions[i], -1);
        checkpoint(p, st, "before_crossing", 0, 1, 0);
        for (int i = 0; i < n; ++i) update(p, &actions[i], 1);
    }
    if (event && p->next.hi == st->time_s) ++p->high_repeats;
    for (int i = 0; i < n; ++i) {
        const StateAction *a = &actions[i];
        Layer *l = &p->layers[p->lat->layer_index[a->site]];
        if (!event) {
            ++l->removed[a->before];
            if (a->before == SP_CR) {
                if (l->cleanup_step != st->step) l->cleanup_cr = 0;
                l->cleanup_step = st->step;
                ++l->cleanup_cr;
            }
        } else if (p->chemical) ++l->dissolved[a->before];
        else {
            --l->net[a->before];
            ++l->net[a->after];
        }
    }
}

/* Called before detached removal to separate its one-site actions from
 * chemistry. Post-step checkpoints see the completed cleanup. */
void parting_end_event(Parting *p)
{
    p->event_above = !p->blocked;
    p->in_event = 0;
}

int parting_after_step(Parting *p, const State *st)
{
    /* Removal can only increase depletion. A recross can be cancelled
     * within this step, in which case its pre-event record still exists. */
    if (p->event_above != (p->blocked == 0))
        checkpoint(p, st, p->started_above ? "cleanup_restored" : "cleanup_hit", 0, 0, 0);
    else if (p->started_above != p->event_above)
        checkpoint(p, st, p->blocked ? "recross" : "hit", 0, 0, 0);
    if (p->bottom) checkpoint(p, st, "bottom", 0, 0, 0);
    p->bottom = 0;
    if (st->step % p->cfg->sample_every == 0) checkpoint(p, st, "native", 0, 0, 0);
    p->site = -1;
    return p->failed;
}

int parting_close(State *st, int run_rc)
{
    Parting *p = st->parting;
    if (!p) return 0;
    if (p->next_target < p->cfg->n_targets &&
        kmc_time_vs_target(state_time(st), p->cfg->targets[p->next_target]) == 0)
        checkpoint(p, st, "target", p->cfg->targets[p->next_target++], 0, 0);
    checkpoint(p, st, "stop", 0, 0, 0);
    int rc = p->failed;
    if (p->snapshots && fclose(p->snapshots)) rc = -EIO;
    if (fclose(p->fp)) rc = -EIO;
    if (!rc && (!run_rc || run_rc == -ENODATA) && p->next_target != p->cfg->n_targets) {
        fprintf(stderr, "parting: stop before target %.17g s\n", p->cfg->targets[p->next_target]);
        rc = run_rc ? run_rc : -ERANGE;
    }
    release(p);
    st->parting = NULL;
    return rc;
}
#endif
