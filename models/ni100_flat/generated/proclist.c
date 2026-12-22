/* proclist.c — GENERATED from ni100_flat.kmcspec.toml.
 *
 * DO NOT EDIT. Regenerate with `pylatkmc-gen build ni100_flat.kmcspec.toml`.
 *
 * This file is the heart of the pylatkmc v2 pattern-DB runtime: it
 * bundles the per-model Process catalogue (translated from the curated
 * FCC family CSV) into a single C compilation unit consumed by the
 * runtime backbone in `runtime/src/core/`.
 *
 * Contents (in order):
 *   1. enum { P_<name>, ..., N_PROCS }      — Process IDs
 *   2. static const RateConst rate_table[]   — per-proc {prefactor_Hz, Ea_eV}.
 *      The Arrhenius rate is computed by the runtime at startup from the
 *      *runtime* temperature (physics.temperature_K), NOT baked here. The
 *      prefactor is the per-family Vineyard ν₀ (style=htst) or the global
 *      k0 = 1.000e+13 Hz fallback. Spec reference T = 500.0 K.
 *   3. static HopOutcome apply_actions_<name>(...)  — one per Process
 *      (calls state_apply_actions on a StateAction[] from each Process's
 *      actions list)
 *   4. static const ApplyFn apply_table[N_PROCS]    — dispatch table
 *   5. void touchup_a(lat, st, as, site)            — decision tree
 *
 * The runtime calls `touchup_a(...)` for each active site in
 * active_filter to enrol firing Processes via avail_sites_add. After
 * BKL selects (proc, site), the runtime calls apply_table[proc](st, lat,
 * site) to apply the actions atomically.
 */
#include <stdint.h>

#include "events_base.h"     /* SP_VACANT, SP_NI, SP_FE, SP_CR */
#include "coord_codes.h"     /* NeighbourCode enum, N_NEIGHBOUR_CODES */
#include "lattice.h"         /* struct Lattice */
#include "state.h"           /* struct State, StateAction, state_apply_actions */
#include "avail_sites.h"     /* AvailSites, avail_sites_add */

enum {
    P_surface_1nn_inplane__nv1_0_nv2_0__nn1_px__ni,
    P_surface_1nn_inplane__nv1_0_nv2_0__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_0_nv2_0__nn1_py__ni,
    P_surface_1nn_inplane__nv1_0_nv2_0__nn1_my__ni,
    P_surface_1nn_inplane__nv1_0_nv2_1__nn1_px__ni,
    P_surface_1nn_inplane__nv1_0_nv2_1__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_0_nv2_1__nn1_py__ni,
    P_surface_1nn_inplane__nv1_0_nv2_1__nn1_my__ni,
    P_surface_1nn_inplane__nv1_0_nv2_2__nn1_px__ni,
    P_surface_1nn_inplane__nv1_0_nv2_2__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_0_nv2_2__nn1_py__ni,
    P_surface_1nn_inplane__nv1_0_nv2_2__nn1_my__ni,
    P_surface_1nn_inplane__nv1_0_nv2_3__nn1_px__ni,
    P_surface_1nn_inplane__nv1_0_nv2_3__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_0_nv2_3__nn1_py__ni,
    P_surface_1nn_inplane__nv1_0_nv2_3__nn1_my__ni,
    P_surface_1nn_inplane__nv1_1_nv2_0__nn1_px__ni,
    P_surface_1nn_inplane__nv1_1_nv2_0__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_1_nv2_0__nn1_py__ni,
    P_surface_1nn_inplane__nv1_1_nv2_0__nn1_my__ni,
    P_surface_1nn_inplane__nv1_1_nv2_1__nn1_px__ni,
    P_surface_1nn_inplane__nv1_1_nv2_1__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_1_nv2_1__nn1_py__ni,
    P_surface_1nn_inplane__nv1_1_nv2_1__nn1_my__ni,
    P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni,
    P_surface_1nn_inplane__nv1_1_nv2_2__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_1_nv2_2__nn1_py__ni,
    P_surface_1nn_inplane__nv1_1_nv2_2__nn1_my__ni,
    P_surface_1nn_inplane__nv1_1_nv2_3__nn1_px__ni,
    P_surface_1nn_inplane__nv1_1_nv2_3__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_1_nv2_3__nn1_py__ni,
    P_surface_1nn_inplane__nv1_1_nv2_3__nn1_my__ni,
    P_surface_1nn_inplane__nv1_2_nv2_0__nn1_px__ni,
    P_surface_1nn_inplane__nv1_2_nv2_0__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_2_nv2_0__nn1_py__ni,
    P_surface_1nn_inplane__nv1_2_nv2_0__nn1_my__ni,
    P_surface_1nn_inplane__nv1_2_nv2_1__nn1_px__ni,
    P_surface_1nn_inplane__nv1_2_nv2_1__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_2_nv2_1__nn1_py__ni,
    P_surface_1nn_inplane__nv1_2_nv2_1__nn1_my__ni,
    P_surface_1nn_inplane__nv1_2_nv2_2__nn1_px__ni,
    P_surface_1nn_inplane__nv1_2_nv2_2__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_2_nv2_2__nn1_py__ni,
    P_surface_1nn_inplane__nv1_2_nv2_2__nn1_my__ni,
    P_surface_1nn_inplane__nv1_2_nv2_3__nn1_px__ni,
    P_surface_1nn_inplane__nv1_2_nv2_3__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_2_nv2_3__nn1_py__ni,
    P_surface_1nn_inplane__nv1_2_nv2_3__nn1_my__ni,
    P_surface_1nn_inplane__nv1_3_nv2_0__nn1_px__ni,
    P_surface_1nn_inplane__nv1_3_nv2_0__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_3_nv2_0__nn1_py__ni,
    P_surface_1nn_inplane__nv1_3_nv2_0__nn1_my__ni,
    P_surface_1nn_inplane__nv1_3_nv2_1__nn1_px__ni,
    P_surface_1nn_inplane__nv1_3_nv2_1__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_3_nv2_1__nn1_py__ni,
    P_surface_1nn_inplane__nv1_3_nv2_1__nn1_my__ni,
    P_surface_1nn_inplane__nv1_3_nv2_2__nn1_px__ni,
    P_surface_1nn_inplane__nv1_3_nv2_2__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_3_nv2_2__nn1_py__ni,
    P_surface_1nn_inplane__nv1_3_nv2_2__nn1_my__ni,
    P_surface_1nn_inplane__nv1_3_nv2_3__nn1_px__ni,
    P_surface_1nn_inplane__nv1_3_nv2_3__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_3_nv2_3__nn1_py__ni,
    P_surface_1nn_inplane__nv1_3_nv2_3__nn1_my__ni,
    P_surface_1nn_inplane__nv1_3_nv2_4__nn1_px__ni,
    P_surface_1nn_inplane__nv1_3_nv2_4__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_3_nv2_4__nn1_py__ni,
    P_surface_1nn_inplane__nv1_3_nv2_4__nn1_my__ni,
    P_surface_1nn_inplane__nv1_4_nv2_0__nn1_px__ni,
    P_surface_1nn_inplane__nv1_4_nv2_0__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_4_nv2_0__nn1_py__ni,
    P_surface_1nn_inplane__nv1_4_nv2_0__nn1_my__ni,
    P_surface_1nn_inplane__nv1_4_nv2_1__nn1_px__ni,
    P_surface_1nn_inplane__nv1_4_nv2_1__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_4_nv2_1__nn1_py__ni,
    P_surface_1nn_inplane__nv1_4_nv2_1__nn1_my__ni,
    P_surface_1nn_inplane__nv1_4_nv2_2__nn1_px__ni,
    P_surface_1nn_inplane__nv1_4_nv2_2__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_4_nv2_2__nn1_py__ni,
    P_surface_1nn_inplane__nv1_4_nv2_2__nn1_my__ni,
    P_surface_1nn_inplane__nv1_4_nv2_3__nn1_px__ni,
    P_surface_1nn_inplane__nv1_4_nv2_3__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_4_nv2_3__nn1_py__ni,
    P_surface_1nn_inplane__nv1_4_nv2_3__nn1_my__ni,
    P_surface_1nn_inplane__nv1_4_nv2_4__nn1_px__ni,
    P_surface_1nn_inplane__nv1_4_nv2_4__nn1_mx__ni,
    P_surface_1nn_inplane__nv1_4_nv2_4__nn1_py__ni,
    P_surface_1nn_inplane__nv1_4_nv2_4__nn1_my__ni,
    N_PROCS
};

typedef struct { double prefactor_Hz; double Ea_eV; int32_t is_electrochemical; int32_t _pad; } RateConst;
_Static_assert(sizeof(RateConst) == 24, "RateConst layout drift vs proclist.h");
static const RateConst rate_table[N_PROCS] = {
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.016652, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.016652, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.016652, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.016652, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.744886, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.744886, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.744886, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.744886, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.704985, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.704985, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.704985, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.704985, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.542741, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.542741, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.542741, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.542741, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.645644, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.645644, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.645644, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.645644, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.861801, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.861801, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.861801, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.861801, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.818640, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.818640, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.818640, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.818640, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.933076, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.933076, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.933076, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.933076, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.459258, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.459258, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.459258, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.459258, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.563119, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.563119, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.563119, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.563119, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.661529, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.661529, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.661529, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.661529, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.683615, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.683615, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.683615, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.683615, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.305965, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.305965, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.305965, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.305965, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.256501, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.256501, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.256501, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.256501, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.325098, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.325098, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.325098, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.325098, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.434463, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.434463, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.434463, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.434463, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.699130, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.699130, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.699130, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.699130, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.210636, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.210636, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.210636, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.210636, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.166569, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.166569, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.166569, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.166569, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.219400, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.219400, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.219400, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.219400, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.335112, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.335112, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.335112, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.335112, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.552506, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.552506, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.552506, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.552506, .is_electrochemical = 0, ._pad = 0 },
};

typedef struct { int v_origin; int v_dest; } HopOutcome;
typedef HopOutcome (*ApplyFn)(State *st, const Lattice *lat, int site);

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static const ApplyFn apply_table[N_PROCS] = {
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_0__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_0__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_1__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_1__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_2__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_2__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_0_nv2_3__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_0_nv2_3__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_0__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_0__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_1__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_1__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_1_nv2_3__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_1_nv2_3__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_0__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_0__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_1__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_1__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_2__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_2__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_2_nv2_3__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_2_nv2_3__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_0__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_0__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_1__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_1__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_2__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_2__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_3__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_3__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_3_nv2_4__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_3_nv2_4__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_0__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_0__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_1__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_1__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_2__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_2__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_3__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_3__nn1_my__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_px__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_px__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_mx__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_mx__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_py__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_py__ni,
    [P_surface_1nn_inplane__nv1_4_nv2_4__nn1_my__ni] = apply_actions_surface_1nn_inplane__nv1_4_nv2_4__nn1_my__ni,
};

void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {
    switch (st->species[site]) {
        case SP_VACANT:
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY]]) {
                case SP_NI:
                    {
                        /* shell-count loops for bucket-key gating */
                        int nr_1nn_vacant_at_nn1_py = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_1nn_vacant_at_nn1_py = 0;
                                for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_py++;
                                }
                            }
                        }
                        int nr_2nn_vacant_at_nn1_py = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_2nn_vacant_at_nn1_py = 0;
                                for (int _i = lat->nn2_offsets[_m]; _i < lat->nn2_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn2_indices[_i]] == SP_VACANT) nr_2nn_vacant_at_nn1_py++;
                                }
                            }
                        }
                        if (nr_1nn_vacant_at_nn1_py == 0 && nr_2nn_vacant_at_nn1_py == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_0__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 0 && nr_2nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_1__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 0 && nr_2nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_2__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 0 && nr_2nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_3__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 1 && nr_2nn_vacant_at_nn1_py == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_0__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 1 && nr_2nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_1__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 1 && nr_2nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_2__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 1 && nr_2nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_3__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 2 && nr_2nn_vacant_at_nn1_py == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_0__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 2 && nr_2nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_1__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 2 && nr_2nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_2__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 2 && nr_2nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_3__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 3 && nr_2nn_vacant_at_nn1_py == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_0__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 3 && nr_2nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_1__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 3 && nr_2nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_2__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 3 && nr_2nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_3__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 3 && nr_2nn_vacant_at_nn1_py == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_4__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 4 && nr_2nn_vacant_at_nn1_py == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_0__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 4 && nr_2nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_1__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 4 && nr_2nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_2__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 4 && nr_2nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_3__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 4 && nr_2nn_vacant_at_nn1_py == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_4__nn1_py__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX]]) {
                case SP_NI:
                    {
                        /* shell-count loops for bucket-key gating */
                        int nr_1nn_vacant_at_nn1_px = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_1nn_vacant_at_nn1_px = 0;
                                for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_px++;
                                }
                            }
                        }
                        int nr_2nn_vacant_at_nn1_px = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_2nn_vacant_at_nn1_px = 0;
                                for (int _i = lat->nn2_offsets[_m]; _i < lat->nn2_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn2_indices[_i]] == SP_VACANT) nr_2nn_vacant_at_nn1_px++;
                                }
                            }
                        }
                        if (nr_1nn_vacant_at_nn1_px == 0 && nr_2nn_vacant_at_nn1_px == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_0__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 0 && nr_2nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_1__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 0 && nr_2nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_2__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 0 && nr_2nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_3__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 1 && nr_2nn_vacant_at_nn1_px == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_0__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 1 && nr_2nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_1__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 1 && nr_2nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 1 && nr_2nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_3__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 2 && nr_2nn_vacant_at_nn1_px == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_0__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 2 && nr_2nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_1__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 2 && nr_2nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_2__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 2 && nr_2nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_3__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 3 && nr_2nn_vacant_at_nn1_px == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_0__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 3 && nr_2nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_1__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 3 && nr_2nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_2__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 3 && nr_2nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_3__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 3 && nr_2nn_vacant_at_nn1_px == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_4__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 4 && nr_2nn_vacant_at_nn1_px == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_0__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 4 && nr_2nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_1__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 4 && nr_2nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_2__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 4 && nr_2nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_3__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 4 && nr_2nn_vacant_at_nn1_px == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_4__nn1_px__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY]]) {
                case SP_NI:
                    {
                        /* shell-count loops for bucket-key gating */
                        int nr_1nn_vacant_at_nn1_my = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_1nn_vacant_at_nn1_my = 0;
                                for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_my++;
                                }
                            }
                        }
                        int nr_2nn_vacant_at_nn1_my = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_2nn_vacant_at_nn1_my = 0;
                                for (int _i = lat->nn2_offsets[_m]; _i < lat->nn2_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn2_indices[_i]] == SP_VACANT) nr_2nn_vacant_at_nn1_my++;
                                }
                            }
                        }
                        if (nr_1nn_vacant_at_nn1_my == 0 && nr_2nn_vacant_at_nn1_my == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_0__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 0 && nr_2nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_1__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 0 && nr_2nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_2__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 0 && nr_2nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_3__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 1 && nr_2nn_vacant_at_nn1_my == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_0__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 1 && nr_2nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_1__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 1 && nr_2nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_2__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 1 && nr_2nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_3__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 2 && nr_2nn_vacant_at_nn1_my == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_0__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 2 && nr_2nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_1__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 2 && nr_2nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_2__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 2 && nr_2nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_3__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 3 && nr_2nn_vacant_at_nn1_my == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_0__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 3 && nr_2nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_1__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 3 && nr_2nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_2__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 3 && nr_2nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_3__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 3 && nr_2nn_vacant_at_nn1_my == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_4__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 4 && nr_2nn_vacant_at_nn1_my == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_0__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 4 && nr_2nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_1__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 4 && nr_2nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_2__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 4 && nr_2nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_3__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 4 && nr_2nn_vacant_at_nn1_my == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_4__nn1_my__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX]]) {
                case SP_NI:
                    {
                        /* shell-count loops for bucket-key gating */
                        int nr_1nn_vacant_at_nn1_mx = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_1nn_vacant_at_nn1_mx = 0;
                                for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_mx++;
                                }
                            }
                        }
                        int nr_2nn_vacant_at_nn1_mx = -1;  /* sentinel: stub-site mover → no match */
                        {
                            int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX];
                            if (_m >= 0 && _m < lat->n_sites) {
                                nr_2nn_vacant_at_nn1_mx = 0;
                                for (int _i = lat->nn2_offsets[_m]; _i < lat->nn2_offsets[_m + 1]; ++_i) {
                                    if (st->species[lat->nn2_indices[_i]] == SP_VACANT) nr_2nn_vacant_at_nn1_mx++;
                                }
                            }
                        }
                        if (nr_1nn_vacant_at_nn1_mx == 0 && nr_2nn_vacant_at_nn1_mx == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_0__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 0 && nr_2nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_1__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 0 && nr_2nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_2__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 0 && nr_2nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_0_nv2_3__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 1 && nr_2nn_vacant_at_nn1_mx == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_0__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 1 && nr_2nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_1__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 1 && nr_2nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_2__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 1 && nr_2nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_1_nv2_3__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 2 && nr_2nn_vacant_at_nn1_mx == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_0__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 2 && nr_2nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_1__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 2 && nr_2nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_2__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 2 && nr_2nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_2_nv2_3__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 3 && nr_2nn_vacant_at_nn1_mx == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_0__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 3 && nr_2nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_1__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 3 && nr_2nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_2__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 3 && nr_2nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_3__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 3 && nr_2nn_vacant_at_nn1_mx == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_3_nv2_4__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 4 && nr_2nn_vacant_at_nn1_mx == 0) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_0__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 4 && nr_2nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_1__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 4 && nr_2nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_2__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 4 && nr_2nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_3__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 4 && nr_2nn_vacant_at_nn1_mx == 4) avail_sites_add(as, P_surface_1nn_inplane__nv1_4_nv2_4__nn1_mx__ni, site);
                    }
                    break;
                default: break;
            }
            break;
        default: break;
    }
}


/* ---- Public linkage (mirrored in proclist.h) ----
 *
 * The internal `rate_table` / `apply_table` are file-static. The runtime
 * accesses them through these `pylatkmc_*` aliases, decoupling the
 * call site from the static-storage symbols.
 */
const int32_t pylatkmc_n_procs = (int32_t)N_PROCS;
const RateConst *const pylatkmc_rate_table = rate_table;
const ApplyFn   *const pylatkmc_apply_table = apply_table;
