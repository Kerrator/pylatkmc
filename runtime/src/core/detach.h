#ifndef LATKMC_DETACH_H
#define LATKMC_DETACH_H

#include <stdint.h>

#include "events_base.h"
#include "lattice.h"
#include "state.h"

/* Detached-atom removal (INI physics.detached_removal_every).
 *
 * Flood-fills over occupied 1NN links (any species), seeded from every
 * occupied site with layer_index == 0. Every occupied site not reached is
 * detached from the slab and is set to SP_VACANT through state_apply_actions
 * (one action per site, so species / vac_list / vac_idx_of stay in sync).
 * Each removal is ADDED to removed_by_species[species].
 *
 * Caller owns the scratch buffers: queue[n_sites], seen[n_sites]. Does not
 * touch time_s, step, the RNG or unwrapped_xyz.
 *
 * If no bottom-layer site is occupied, nothing is removed, 0 is returned and
 * a warning is printed on stderr (once per process).
 *
 * Returns the number of sites removed, or -EINVAL (nothing mutated) on bad
 * arguments, a detached site with a species code >= SP_COUNT, or a vacancy
 * list too small to hold the removals. */
int32_t state_remove_detached(State *st, const Lattice *lat,
                              int32_t *queue, uint8_t *seen,
                              uint64_t removed_by_species[SP_COUNT]);

#endif /* LATKMC_DETACH_H */
