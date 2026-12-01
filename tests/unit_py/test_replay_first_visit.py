"""Compare every replay slot to the full rescan on a graph with aliased 1NNs."""

import ctypes
from itertools import permutations
from pathlib import Path

from ._incremental_helpers import B1, FIXTURES, RUNTIME, shared_lib, write_1nn_only_template


def test_first_visit_for_every_process_subset_and_vacancy_order(tmp_path: Path) -> None:
    source = tmp_path / "slots.c"
    source.write_text("""
#include <string.h>
#include "incremental.h"
#include "events_base.h"

/* The test sets the synthetic process membership explicitly after startup. */
void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {
    (void)lat; (void)st; (void)as; (void)site;
}

int compare_slots(int n_vac, const int32_t *vacancies, unsigned members,
                  int32_t *expected, int32_t *actual) {
    enum { N = 7 };
    /* 0 and 6 are static at threshold 3. The 1--2 edge visits the same
     * destination twice, with another destination between its occurrences. */
    int32_t offsets[] = {0, 1, 5, 9, 12, 15, 18, 20};
    int32_t neighbors[] = {1, 4,2,0,2, 3,1,5,1, 6,2,4, 5,3,1, 4,2,6, 3,5};
    int32_t coords[N * N_NEIGHBOUR_CODES] = {0};
    Lattice lat = {.n_sites = N, .nn1_offsets = offsets, .nn1_indices = neighbors,
                   .coord_table = coords};
    State st = {0};
    ActiveFilter *af = NULL;
    AvailSites *as = NULL;
    Incremental *inc = NULL;
    int result = -1;
    if (state_alloc(&st, N, N) || active_filter_alloc(&af, N, 3) ||
        avail_sites_alloc(&as, 1, N)) goto cleanup;
    memset(st.species, SP_NI, N);
    st.n_vac = n_vac;
    for (int i = 0; i < n_vac; ++i) {
        int32_t s = vacancies[i];
        st.species[s] = SP_VACANT;
        st.vac_list[i] = s;
        st.vac_idx_of[s] = i;
    }
    active_filter_compute_static(af, &lat);
    if (incremental_start(&inc, &lat, &st, as, af)) goto cleanup;

    /* Obtain the reference directly from the full rebuild's active list. */
    active_filter_rescan(af, &lat, &st);
    int n = 0;
    for (int i = 0; i < active_filter_n_active(af); ++i) {
        int32_t s = active_filter_site_at(af, i);
        if (members & (1u << s)) expected[n++] = s;
    }
    for (int i = n; i > 0; --i) avail_sites_add(as, 0, expected[i - 1]);
    for (int i = 0; i < n; ++i) {
        actual[i] = avail_sites_site_at(as, 0, i);
        if (incremental_replay_site(inc, &lat, &st, af, as, 0, &actual[i])) goto cleanup;
    }
    result = n;
cleanup:
    incremental_free(inc);
    avail_sites_free(as);
    active_filter_free(af);
    state_free(&st);
    return result;
}
""")
    header = write_1nn_only_template(tmp_path)
    sources = [
        RUNTIME / "core" / f"{name}.c"
        for name in (
            "active_filter",
            "avail_sites",
            "changed_sites",
            "incremental",
            "state",
        )
    ]
    library = shared_lib(
        tmp_path,
        "slots",
        [*sources, source],
        "-DPYLATKMC_INCREMENTAL",
        "-DPYLATKMC_REPLAY_ORDER",
        f'-DPT_REACH_TEMPLATE_HEADER="{header}"',
        include=(FIXTURES / B1 / "generated",),
    )
    compare = ctypes.CDLL(str(library)).compare_slots
    ptr = ctypes.POINTER(ctypes.c_int32)
    compare.argtypes = [ctypes.c_int, ptr, ctypes.c_uint, ptr, ptr]
    compare.restype = ctypes.c_int
    array = ctypes.c_int32 * 7
    expected, actual = array(), array()
    for order in [(), (1,), *permutations((1, 2, 4)), *permutations((0, 3, 6))]:
        for members in range(1 << 7):
            n = compare(len(order), array(*order), members, expected, actual)
            assert n >= 0 and actual[:n] == expected[:n], (order, members)
