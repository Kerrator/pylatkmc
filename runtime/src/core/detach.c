/* detach.c — remove atoms that are not connected to the bottom layer.
 *
 * See detach.h. Called from kmc_run every detached_removal_every steps, after
 * the step's event and before that step's sample output. */
#include "detach.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(((State *)0)->n_detached_removed)
               == SP_COUNT * sizeof(uint64_t),
               "State.n_detached_removed must have SP_COUNT entries");

static int g_empty_anchor_warned = 0;

int32_t state_remove_detached(State *st, const Lattice *lat,
                              int32_t *queue, uint8_t *seen,
                              uint64_t removed_by_species[SP_COUNT])
{
    if (!st || !lat || !queue || !seen || !removed_by_species) return -EINVAL;
    if (!st->species || !lat->layer_index || !lat->nn1_offsets) return -EINVAL;

    int32_t n_sites = lat->n_sites;
    int32_t head = 0;
    int32_t tail = 0;

    memset(seen, 0, (size_t)n_sites);

    /* Seed: every occupied bottom-layer site. */
    for (int32_t s = 0; s < n_sites; ++s) {
        if ((lat->layer_index[s] == 0
#ifdef PYLATKMC_OBSERVE
            || (st->frozen_base && lat->layer_index[s] == 1)
#endif
            ) && st->species[s] != SP_VACANT) {
            seen[s] = 1;
            queue[tail++] = s;
        }
    }
    if (tail == 0) {
        if (!g_empty_anchor_warned) {
            fprintf(stderr,
                    "[detach] warning: no occupied site in the bottom layer "
                    "(layer_index 0); detached removal skipped. "
                    "(This warning fires once.)\n");
            g_empty_anchor_warned = 1;
        }
        return 0;
    }

    /* Breadth-first flood fill over occupied 1NN links. */
    while (head < tail) {
        int32_t s = queue[head++];
        for (int32_t e = lat->nn1_offsets[s]; e < lat->nn1_offsets[s + 1]; ++e) {
            int32_t t = lat->nn1_indices[e];
            if (!seen[t] && st->species[t] != SP_VACANT) {
                seen[t] = 1;
                queue[tail++] = t;
            }
        }
    }

    /* Validate before mutating anything. */
    int32_t n_detached = 0;
    for (int32_t s = 0; s < n_sites; ++s) {
        uint8_t sp = st->species[s];
        if (seen[s] || sp == SP_VACANT) continue;
        if (sp >= SP_COUNT) return -EINVAL;
        n_detached++;
    }
    if (n_detached == 0) return 0;
    if (n_detached > st->n_vac_max - st->n_vac) return -EINVAL;

    /* Remove. */
    for (int32_t s = 0; s < n_sites; ++s) {
        uint8_t sp = st->species[s];
        if (seen[s] || sp == SP_VACANT) continue;
        StateAction a = { s, sp, (uint8_t)SP_VACANT };
        int rc = state_apply_actions(st, &a, 1, (uint8_t)SP_VACANT);
        if (rc != 0) return rc;
        removed_by_species[sp]++;
    }
    return n_detached;
}
