/* Exhaustively compare full and frozen enrollment on a deliberately defective
 * slab. Determine the expected mask by actually firing each mobile event on
 * a scratch state and checking which base bytes changed. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "initconfig.h"
#include "proclist.h"

int main(int argc, char **argv)
{
    assert(argc == 2);
    State st = {0};
    Lattice lat = {0};
    assert(!initconfig_load(argv[1], &lat, &st, INITCONFIG_VAC_CAPACITY_ALL));
    assert(!lattice_build_coord_table(&lat));
    int n = lat.n_sites;
    uint8_t *initial = malloc(n);
    assert(initial);
    for (int i = 0; i < n; ++i) {
        unsigned v = (unsigned)i * 2654435761u;
        initial[i] = st.species[i] = (v >> 30) < 2 ? 0 : (v >> 30) == 2 ? 1 : 3;
    }
    AvailSites *mobile, *fixed;
    assert(!avail_sites_alloc(&mobile, pylatkmc_n_procs, n));
    assert(!avail_sites_alloc(&fixed, pylatkmc_n_procs, n));
    assert(!avail_sites_freeze_base(fixed, &lat));
    for (int i = 0; i < n; ++i) {
        touchup_a(&lat, &st, mobile, i);
        touchup_a(&lat, &st, fixed, i);
    }
    int blocked[4] = {0};
    int allowed = 0;
    for (int p = 0; p < pylatkmc_n_procs; ++p) {
        int k = 0;
        for (int j = 0; j < avail_sites_count(mobile, p); ++j) {
            int site = avail_sites_site_at(mobile, p, j);
            memcpy(st.species, initial, n);
            st.n_vac = 0;
            for (int i = 0; i < n; ++i) {
                st.vac_idx_of[i] = -1;
                if (!initial[i]) {
                    st.vac_idx_of[i] = st.n_vac;
                    st.vac_list[st.n_vac++] = i;
                }
            }
            HopOutcome hop = pylatkmc_apply_table[p](&st, &lat, site);
            assert(st.last_apply_rc == 0);
            int modifies_base = 0;
            for (int i = 0; i < n; ++i)
                if (lat.layer_index[i] < 2 && st.species[i] != initial[i]) modifies_base = 1;
            if (modifies_base) {
                if (pylatkmc_rate_table[p].is_electrochemical) ++blocked[0];
                else if (hop.v_origin < 0) ++blocked[1];
                else if (lat.layer_index[hop.v_origin] < 2 && lat.layer_index[hop.v_dest] >= 2)
                    ++blocked[2];
                else if (lat.layer_index[hop.v_dest] < 2 && lat.layer_index[hop.v_origin] >= 2)
                    ++blocked[3];
            } else {
                assert(avail_sites_site_at(fixed, p, k) == site);
                ++k;
                ++allowed;
            }
        }
        assert(avail_sites_count(fixed, p) == k);
    }
    printf("retained %d, blocked dissolution %d, exchange %d, hop in %d, hop out %d\n",
           allowed, blocked[0], blocked[1], blocked[2], blocked[3]);
    assert(allowed && blocked[0] && blocked[1] && blocked[2] && blocked[3]);
    avail_sites_free(mobile);
    avail_sites_free(fixed);
    free(initial);
    state_free(&st);
    lattice_free(&lat);
    return 0;
}
