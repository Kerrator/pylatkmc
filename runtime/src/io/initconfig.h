#ifndef LATKMC_INITCONFIG_H
#define LATKMC_INITCONFIG_H

#include "lattice.h"
#include "state.h"

/* Binary initial-config (.kmcinit) layout:
 *   u8[8]   magic = "KMCICv01"
 *   u32     header_bytes
 *   u8[H]   JSON header (UTF-8):
 *             {"version":1, "n_sites":N, "n_layers":L, "cell":[Lx,Ly,Lz],
 *              "nn_dist":D, "n_elements":E, "element_names":[...]}
 *   packed payload:
 *     f32[N*3]  positions
 *     i8[N]     layer_index
 *     u8[N]     site_class
 *     u8[N]     initial_species
 *     i32[N+1]  nn1_offsets
 *     i32[M1]   nn1_indices       (M1 = nn1_offsets[N])
 *     u8[M1]    nn1_dir_family
 *     i32[N+1]  nn2_offsets
 *     i32[M2]   nn2_indices
 *     u8[M2]    nn2_dir_family
 *
 * C mmaps the file PROT_READ; Lattice and initial species pointers alias into
 * the mapping.
 */

/* Loads lattice topology AND initial species array. Caller owns State's
 * dynamic buffers (vac_list, vac_idx_of, unwrapped_ijk); initial species are
 * copied from the mmap into st->species so the state is freely mutable.
 *
 * `extra_vac_capacity` budgets additional vacancy-list slots on top of the
 * initial vacancy count. Conservative hop/exchange events keep n_vac constant,
 * but non-conservative dissolution events grow it by +1 each; pass the run's
 * max_dissolution_events here so state_apply_actions doesn't reject dissolutions
 * once n_vac would exceed n_vac_max. A small default slack is always applied.
 *
 * The list is never larger than n_sites: a budget with n_vac_initial +
 * extra_vac_capacity > n_sites gets exactly n_sites. Passing
 * INITCONFIG_VAC_CAPACITY_ALL (INT32_MAX) asks for that explicitly (every site
 * may become vacant); detached-atom removal uses it, and replica.c saturates a
 * physics.max_dissolution_events at or past INT32_MAX to it, so the sentinel
 * and a huge budget mean the same thing and a uint64 budget never wraps. */
#define INITCONFIG_VAC_CAPACITY_ALL INT32_MAX

int initconfig_load(const char *path, Lattice *lat_out, State *st_out,
                    int32_t extra_vac_capacity);

#endif /* LATKMC_INITCONFIG_H */
