/* proclist.c — GENERATED from nicr_sharedhop_cr_mehl001_m3x120.kmcspec.toml.
 *
 * DO NOT EDIT. Regenerate from the repo root with `python tools/gen_mapped_hop_model.py models/nicr_sharedhop_cr_mehl001_m3x120/nicr_sharedhop_cr_mehl001_m3x120.kmcspec.toml --hop hop_cr=Ni,Cr --dissolver Cr`; NOT pylatkmc-gen.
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
 *      k0 = 1.000e+13 Hz fallback. Spec reference T = 623.0 K.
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
    P_hop_cr__nv1_1__nn1_px__ni,
    P_hop_cr__nv1_1__nn1_mx__ni,
    P_hop_cr__nv1_1__nn1_py__ni,
    P_hop_cr__nv1_1__nn1_my__ni,
    P_hop_cr__nv1_1__nn1_up_pp__ni,
    P_hop_cr__nv1_1__nn1_up_pm__ni,
    P_hop_cr__nv1_1__nn1_up_mp__ni,
    P_hop_cr__nv1_1__nn1_up_mm__ni,
    P_hop_cr__nv1_1__nn1_down_pp__ni,
    P_hop_cr__nv1_1__nn1_down_pm__ni,
    P_hop_cr__nv1_1__nn1_down_mp__ni,
    P_hop_cr__nv1_1__nn1_down_mm__ni,
    P_hop_cr__nv1_2__nn1_px__ni,
    P_hop_cr__nv1_2__nn1_mx__ni,
    P_hop_cr__nv1_2__nn1_py__ni,
    P_hop_cr__nv1_2__nn1_my__ni,
    P_hop_cr__nv1_2__nn1_up_pp__ni,
    P_hop_cr__nv1_2__nn1_up_pm__ni,
    P_hop_cr__nv1_2__nn1_up_mp__ni,
    P_hop_cr__nv1_2__nn1_up_mm__ni,
    P_hop_cr__nv1_2__nn1_down_pp__ni,
    P_hop_cr__nv1_2__nn1_down_pm__ni,
    P_hop_cr__nv1_2__nn1_down_mp__ni,
    P_hop_cr__nv1_2__nn1_down_mm__ni,
    P_hop_cr__nv1_3__nn1_px__ni,
    P_hop_cr__nv1_3__nn1_mx__ni,
    P_hop_cr__nv1_3__nn1_py__ni,
    P_hop_cr__nv1_3__nn1_my__ni,
    P_hop_cr__nv1_3__nn1_up_pp__ni,
    P_hop_cr__nv1_3__nn1_up_pm__ni,
    P_hop_cr__nv1_3__nn1_up_mp__ni,
    P_hop_cr__nv1_3__nn1_up_mm__ni,
    P_hop_cr__nv1_3__nn1_down_pp__ni,
    P_hop_cr__nv1_3__nn1_down_pm__ni,
    P_hop_cr__nv1_3__nn1_down_mp__ni,
    P_hop_cr__nv1_3__nn1_down_mm__ni,
    P_hop_cr__nv1_4__nn1_px__ni,
    P_hop_cr__nv1_4__nn1_mx__ni,
    P_hop_cr__nv1_4__nn1_py__ni,
    P_hop_cr__nv1_4__nn1_my__ni,
    P_hop_cr__nv1_4__nn1_up_pp__ni,
    P_hop_cr__nv1_4__nn1_up_pm__ni,
    P_hop_cr__nv1_4__nn1_up_mp__ni,
    P_hop_cr__nv1_4__nn1_up_mm__ni,
    P_hop_cr__nv1_4__nn1_down_pp__ni,
    P_hop_cr__nv1_4__nn1_down_pm__ni,
    P_hop_cr__nv1_4__nn1_down_mp__ni,
    P_hop_cr__nv1_4__nn1_down_mm__ni,
    P_hop_cr__nv1_5__nn1_px__ni,
    P_hop_cr__nv1_5__nn1_mx__ni,
    P_hop_cr__nv1_5__nn1_py__ni,
    P_hop_cr__nv1_5__nn1_my__ni,
    P_hop_cr__nv1_5__nn1_up_pp__ni,
    P_hop_cr__nv1_5__nn1_up_pm__ni,
    P_hop_cr__nv1_5__nn1_up_mp__ni,
    P_hop_cr__nv1_5__nn1_up_mm__ni,
    P_hop_cr__nv1_5__nn1_down_pp__ni,
    P_hop_cr__nv1_5__nn1_down_pm__ni,
    P_hop_cr__nv1_5__nn1_down_mp__ni,
    P_hop_cr__nv1_5__nn1_down_mm__ni,
    P_hop_cr__nv1_6__nn1_px__ni,
    P_hop_cr__nv1_6__nn1_mx__ni,
    P_hop_cr__nv1_6__nn1_py__ni,
    P_hop_cr__nv1_6__nn1_my__ni,
    P_hop_cr__nv1_6__nn1_up_pp__ni,
    P_hop_cr__nv1_6__nn1_up_pm__ni,
    P_hop_cr__nv1_6__nn1_up_mp__ni,
    P_hop_cr__nv1_6__nn1_up_mm__ni,
    P_hop_cr__nv1_6__nn1_down_pp__ni,
    P_hop_cr__nv1_6__nn1_down_pm__ni,
    P_hop_cr__nv1_6__nn1_down_mp__ni,
    P_hop_cr__nv1_6__nn1_down_mm__ni,
    P_hop_cr__nv1_7__nn1_px__ni,
    P_hop_cr__nv1_7__nn1_mx__ni,
    P_hop_cr__nv1_7__nn1_py__ni,
    P_hop_cr__nv1_7__nn1_my__ni,
    P_hop_cr__nv1_7__nn1_up_pp__ni,
    P_hop_cr__nv1_7__nn1_up_pm__ni,
    P_hop_cr__nv1_7__nn1_up_mp__ni,
    P_hop_cr__nv1_7__nn1_up_mm__ni,
    P_hop_cr__nv1_7__nn1_down_pp__ni,
    P_hop_cr__nv1_7__nn1_down_pm__ni,
    P_hop_cr__nv1_7__nn1_down_mp__ni,
    P_hop_cr__nv1_7__nn1_down_mm__ni,
    P_hop_cr__nv1_8__nn1_px__ni,
    P_hop_cr__nv1_8__nn1_mx__ni,
    P_hop_cr__nv1_8__nn1_py__ni,
    P_hop_cr__nv1_8__nn1_my__ni,
    P_hop_cr__nv1_8__nn1_up_pp__ni,
    P_hop_cr__nv1_8__nn1_up_pm__ni,
    P_hop_cr__nv1_8__nn1_up_mp__ni,
    P_hop_cr__nv1_8__nn1_up_mm__ni,
    P_hop_cr__nv1_8__nn1_down_pp__ni,
    P_hop_cr__nv1_8__nn1_down_pm__ni,
    P_hop_cr__nv1_8__nn1_down_mp__ni,
    P_hop_cr__nv1_8__nn1_down_mm__ni,
    P_hop_cr__nv1_9__nn1_px__ni,
    P_hop_cr__nv1_9__nn1_mx__ni,
    P_hop_cr__nv1_9__nn1_py__ni,
    P_hop_cr__nv1_9__nn1_my__ni,
    P_hop_cr__nv1_9__nn1_up_pp__ni,
    P_hop_cr__nv1_9__nn1_up_pm__ni,
    P_hop_cr__nv1_9__nn1_up_mp__ni,
    P_hop_cr__nv1_9__nn1_up_mm__ni,
    P_hop_cr__nv1_9__nn1_down_pp__ni,
    P_hop_cr__nv1_9__nn1_down_pm__ni,
    P_hop_cr__nv1_9__nn1_down_mp__ni,
    P_hop_cr__nv1_9__nn1_down_mm__ni,
    P_hop_cr__nv1_10__nn1_px__ni,
    P_hop_cr__nv1_10__nn1_mx__ni,
    P_hop_cr__nv1_10__nn1_py__ni,
    P_hop_cr__nv1_10__nn1_my__ni,
    P_hop_cr__nv1_10__nn1_up_pp__ni,
    P_hop_cr__nv1_10__nn1_up_pm__ni,
    P_hop_cr__nv1_10__nn1_up_mp__ni,
    P_hop_cr__nv1_10__nn1_up_mm__ni,
    P_hop_cr__nv1_10__nn1_down_pp__ni,
    P_hop_cr__nv1_10__nn1_down_pm__ni,
    P_hop_cr__nv1_10__nn1_down_mp__ni,
    P_hop_cr__nv1_10__nn1_down_mm__ni,
    P_hop_cr__nv1_11__nn1_px__ni,
    P_hop_cr__nv1_11__nn1_mx__ni,
    P_hop_cr__nv1_11__nn1_py__ni,
    P_hop_cr__nv1_11__nn1_my__ni,
    P_hop_cr__nv1_11__nn1_up_pp__ni,
    P_hop_cr__nv1_11__nn1_up_pm__ni,
    P_hop_cr__nv1_11__nn1_up_mp__ni,
    P_hop_cr__nv1_11__nn1_up_mm__ni,
    P_hop_cr__nv1_11__nn1_down_pp__ni,
    P_hop_cr__nv1_11__nn1_down_pm__ni,
    P_hop_cr__nv1_11__nn1_down_mp__ni,
    P_hop_cr__nv1_11__nn1_down_mm__ni,
    P_hop_cr__nv1_1__nn1_px__cr,
    P_hop_cr__nv1_1__nn1_mx__cr,
    P_hop_cr__nv1_1__nn1_py__cr,
    P_hop_cr__nv1_1__nn1_my__cr,
    P_hop_cr__nv1_1__nn1_up_pp__cr,
    P_hop_cr__nv1_1__nn1_up_pm__cr,
    P_hop_cr__nv1_1__nn1_up_mp__cr,
    P_hop_cr__nv1_1__nn1_up_mm__cr,
    P_hop_cr__nv1_1__nn1_down_pp__cr,
    P_hop_cr__nv1_1__nn1_down_pm__cr,
    P_hop_cr__nv1_1__nn1_down_mp__cr,
    P_hop_cr__nv1_1__nn1_down_mm__cr,
    P_hop_cr__nv1_2__nn1_px__cr,
    P_hop_cr__nv1_2__nn1_mx__cr,
    P_hop_cr__nv1_2__nn1_py__cr,
    P_hop_cr__nv1_2__nn1_my__cr,
    P_hop_cr__nv1_2__nn1_up_pp__cr,
    P_hop_cr__nv1_2__nn1_up_pm__cr,
    P_hop_cr__nv1_2__nn1_up_mp__cr,
    P_hop_cr__nv1_2__nn1_up_mm__cr,
    P_hop_cr__nv1_2__nn1_down_pp__cr,
    P_hop_cr__nv1_2__nn1_down_pm__cr,
    P_hop_cr__nv1_2__nn1_down_mp__cr,
    P_hop_cr__nv1_2__nn1_down_mm__cr,
    P_hop_cr__nv1_3__nn1_px__cr,
    P_hop_cr__nv1_3__nn1_mx__cr,
    P_hop_cr__nv1_3__nn1_py__cr,
    P_hop_cr__nv1_3__nn1_my__cr,
    P_hop_cr__nv1_3__nn1_up_pp__cr,
    P_hop_cr__nv1_3__nn1_up_pm__cr,
    P_hop_cr__nv1_3__nn1_up_mp__cr,
    P_hop_cr__nv1_3__nn1_up_mm__cr,
    P_hop_cr__nv1_3__nn1_down_pp__cr,
    P_hop_cr__nv1_3__nn1_down_pm__cr,
    P_hop_cr__nv1_3__nn1_down_mp__cr,
    P_hop_cr__nv1_3__nn1_down_mm__cr,
    P_hop_cr__nv1_4__nn1_px__cr,
    P_hop_cr__nv1_4__nn1_mx__cr,
    P_hop_cr__nv1_4__nn1_py__cr,
    P_hop_cr__nv1_4__nn1_my__cr,
    P_hop_cr__nv1_4__nn1_up_pp__cr,
    P_hop_cr__nv1_4__nn1_up_pm__cr,
    P_hop_cr__nv1_4__nn1_up_mp__cr,
    P_hop_cr__nv1_4__nn1_up_mm__cr,
    P_hop_cr__nv1_4__nn1_down_pp__cr,
    P_hop_cr__nv1_4__nn1_down_pm__cr,
    P_hop_cr__nv1_4__nn1_down_mp__cr,
    P_hop_cr__nv1_4__nn1_down_mm__cr,
    P_hop_cr__nv1_5__nn1_px__cr,
    P_hop_cr__nv1_5__nn1_mx__cr,
    P_hop_cr__nv1_5__nn1_py__cr,
    P_hop_cr__nv1_5__nn1_my__cr,
    P_hop_cr__nv1_5__nn1_up_pp__cr,
    P_hop_cr__nv1_5__nn1_up_pm__cr,
    P_hop_cr__nv1_5__nn1_up_mp__cr,
    P_hop_cr__nv1_5__nn1_up_mm__cr,
    P_hop_cr__nv1_5__nn1_down_pp__cr,
    P_hop_cr__nv1_5__nn1_down_pm__cr,
    P_hop_cr__nv1_5__nn1_down_mp__cr,
    P_hop_cr__nv1_5__nn1_down_mm__cr,
    P_hop_cr__nv1_6__nn1_px__cr,
    P_hop_cr__nv1_6__nn1_mx__cr,
    P_hop_cr__nv1_6__nn1_py__cr,
    P_hop_cr__nv1_6__nn1_my__cr,
    P_hop_cr__nv1_6__nn1_up_pp__cr,
    P_hop_cr__nv1_6__nn1_up_pm__cr,
    P_hop_cr__nv1_6__nn1_up_mp__cr,
    P_hop_cr__nv1_6__nn1_up_mm__cr,
    P_hop_cr__nv1_6__nn1_down_pp__cr,
    P_hop_cr__nv1_6__nn1_down_pm__cr,
    P_hop_cr__nv1_6__nn1_down_mp__cr,
    P_hop_cr__nv1_6__nn1_down_mm__cr,
    P_hop_cr__nv1_7__nn1_px__cr,
    P_hop_cr__nv1_7__nn1_mx__cr,
    P_hop_cr__nv1_7__nn1_py__cr,
    P_hop_cr__nv1_7__nn1_my__cr,
    P_hop_cr__nv1_7__nn1_up_pp__cr,
    P_hop_cr__nv1_7__nn1_up_pm__cr,
    P_hop_cr__nv1_7__nn1_up_mp__cr,
    P_hop_cr__nv1_7__nn1_up_mm__cr,
    P_hop_cr__nv1_7__nn1_down_pp__cr,
    P_hop_cr__nv1_7__nn1_down_pm__cr,
    P_hop_cr__nv1_7__nn1_down_mp__cr,
    P_hop_cr__nv1_7__nn1_down_mm__cr,
    P_hop_cr__nv1_8__nn1_px__cr,
    P_hop_cr__nv1_8__nn1_mx__cr,
    P_hop_cr__nv1_8__nn1_py__cr,
    P_hop_cr__nv1_8__nn1_my__cr,
    P_hop_cr__nv1_8__nn1_up_pp__cr,
    P_hop_cr__nv1_8__nn1_up_pm__cr,
    P_hop_cr__nv1_8__nn1_up_mp__cr,
    P_hop_cr__nv1_8__nn1_up_mm__cr,
    P_hop_cr__nv1_8__nn1_down_pp__cr,
    P_hop_cr__nv1_8__nn1_down_pm__cr,
    P_hop_cr__nv1_8__nn1_down_mp__cr,
    P_hop_cr__nv1_8__nn1_down_mm__cr,
    P_hop_cr__nv1_9__nn1_px__cr,
    P_hop_cr__nv1_9__nn1_mx__cr,
    P_hop_cr__nv1_9__nn1_py__cr,
    P_hop_cr__nv1_9__nn1_my__cr,
    P_hop_cr__nv1_9__nn1_up_pp__cr,
    P_hop_cr__nv1_9__nn1_up_pm__cr,
    P_hop_cr__nv1_9__nn1_up_mp__cr,
    P_hop_cr__nv1_9__nn1_up_mm__cr,
    P_hop_cr__nv1_9__nn1_down_pp__cr,
    P_hop_cr__nv1_9__nn1_down_pm__cr,
    P_hop_cr__nv1_9__nn1_down_mp__cr,
    P_hop_cr__nv1_9__nn1_down_mm__cr,
    P_hop_cr__nv1_10__nn1_px__cr,
    P_hop_cr__nv1_10__nn1_mx__cr,
    P_hop_cr__nv1_10__nn1_py__cr,
    P_hop_cr__nv1_10__nn1_my__cr,
    P_hop_cr__nv1_10__nn1_up_pp__cr,
    P_hop_cr__nv1_10__nn1_up_pm__cr,
    P_hop_cr__nv1_10__nn1_up_mp__cr,
    P_hop_cr__nv1_10__nn1_up_mm__cr,
    P_hop_cr__nv1_10__nn1_down_pp__cr,
    P_hop_cr__nv1_10__nn1_down_pm__cr,
    P_hop_cr__nv1_10__nn1_down_mp__cr,
    P_hop_cr__nv1_10__nn1_down_mm__cr,
    P_hop_cr__nv1_11__nn1_px__cr,
    P_hop_cr__nv1_11__nn1_mx__cr,
    P_hop_cr__nv1_11__nn1_py__cr,
    P_hop_cr__nv1_11__nn1_my__cr,
    P_hop_cr__nv1_11__nn1_up_pp__cr,
    P_hop_cr__nv1_11__nn1_up_pm__cr,
    P_hop_cr__nv1_11__nn1_up_mp__cr,
    P_hop_cr__nv1_11__nn1_up_mm__cr,
    P_hop_cr__nv1_11__nn1_down_pp__cr,
    P_hop_cr__nv1_11__nn1_down_pm__cr,
    P_hop_cr__nv1_11__nn1_down_mp__cr,
    P_hop_cr__nv1_11__nn1_down_mm__cr,
    P_dissolution__cr__ni1,
    P_dissolution__cr__cr1,
    P_dissolution__cr__ni2,
    P_dissolution__cr__ni1_cr1,
    P_dissolution__cr__cr2,
    P_dissolution__cr__ni3,
    P_dissolution__cr__ni2_cr1,
    P_dissolution__cr__ni1_cr2,
    P_dissolution__cr__cr3,
    P_dissolution__cr__ni4,
    P_dissolution__cr__ni3_cr1,
    P_dissolution__cr__ni2_cr2,
    P_dissolution__cr__ni1_cr3,
    P_dissolution__cr__cr4,
    P_dissolution__cr__ni5,
    P_dissolution__cr__ni4_cr1,
    P_dissolution__cr__ni3_cr2,
    P_dissolution__cr__ni2_cr3,
    P_dissolution__cr__ni1_cr4,
    P_dissolution__cr__cr5,
    P_dissolution__cr__ni6,
    P_dissolution__cr__ni5_cr1,
    P_dissolution__cr__ni4_cr2,
    P_dissolution__cr__ni3_cr3,
    P_dissolution__cr__ni2_cr4,
    P_dissolution__cr__ni1_cr5,
    P_dissolution__cr__cr6,
    P_dissolution__cr__ni7,
    P_dissolution__cr__ni6_cr1,
    P_dissolution__cr__ni5_cr2,
    P_dissolution__cr__ni4_cr3,
    P_dissolution__cr__ni3_cr4,
    P_dissolution__cr__ni2_cr5,
    P_dissolution__cr__ni1_cr6,
    P_dissolution__cr__cr7,
    P_dissolution__cr__ni8,
    P_dissolution__cr__ni7_cr1,
    P_dissolution__cr__ni6_cr2,
    P_dissolution__cr__ni5_cr3,
    P_dissolution__cr__ni4_cr4,
    P_dissolution__cr__ni3_cr5,
    P_dissolution__cr__ni2_cr6,
    P_dissolution__cr__ni1_cr7,
    P_dissolution__cr__cr8,
    P_dissolution__cr__ni9,
    P_dissolution__cr__ni8_cr1,
    P_dissolution__cr__ni7_cr2,
    P_dissolution__cr__ni6_cr3,
    P_dissolution__cr__ni5_cr4,
    P_dissolution__cr__ni4_cr5,
    P_dissolution__cr__ni3_cr6,
    P_dissolution__cr__ni2_cr7,
    P_dissolution__cr__ni1_cr8,
    P_dissolution__cr__cr9,
    P_surface_exchange__ni_top_cr_below__nn1_down_pp,
    P_surface_exchange__ni_top_cr_below__nn1_down_pm,
    P_surface_exchange__ni_top_cr_below__nn1_down_mp,
    P_surface_exchange__ni_top_cr_below__nn1_down_mm,
    P_surface_exchange__cr_top_ni_below__nn1_down_pp,
    P_surface_exchange__cr_top_ni_below__nn1_down_pm,
    P_surface_exchange__cr_top_ni_below__nn1_down_mp,
    P_surface_exchange__cr_top_ni_below__nn1_down_mm,
    N_PROCS
};

typedef struct { double prefactor_Hz; double Ea_eV; int32_t is_electrochemical; int32_t _pad; } RateConst;
_Static_assert(sizeof(RateConst) == 24, "RateConst layout drift vs proclist.h");
static const RateConst rate_table[N_PROCS] = {
    [P_hop_cr__nv1_1__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_1__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.864000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_2__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.542000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_3__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_4__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.898000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_5__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.576000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_6__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.254000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_7__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.932000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_8__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.532070, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_9__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.354660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_10__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_px__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_mx__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_py__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_my__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_up_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_pp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_pm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_mp__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_cr__nv1_11__nn1_down_mm__cr] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.220000, .is_electrochemical = 0, ._pad = 0 },
    [P_dissolution__cr__ni1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.453780, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.475110, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.907560, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.928890, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.950220, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.361340, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.382670, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.404000, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.425330, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.815120, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni3_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.836450, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2_cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.857780, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.879110, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.900440, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.268900, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni4_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.290230, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni3_cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.311560, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2_cr3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.332890, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.354220, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.375550, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.722680, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni5_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.744010, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni4_cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.765340, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni3_cr3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.786670, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2_cr4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.808000, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.829330, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.850660, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.176460, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni6_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.197790, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni5_cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.219120, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni4_cr3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.240450, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni3_cr4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.261780, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2_cr5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.283110, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.304440, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.325770, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni8] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.630240, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni7_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.651570, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni6_cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.672900, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni5_cr3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.694230, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni4_cr4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.715560, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni3_cr5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.736890, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2_cr6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.758220, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.779550, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr8] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.800880, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni9] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.084020, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni8_cr1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.105350, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni7_cr2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.126680, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni6_cr3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.148010, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni5_cr4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.169340, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni4_cr5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.190670, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni3_cr6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.212000, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni2_cr7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.233330, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__ni1_cr8] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.254660, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__cr__cr9] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 4.275990, .is_electrochemical = 1, ._pad = 0 },
    [P_surface_exchange__ni_top_cr_below__nn1_down_pp] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_exchange__ni_top_cr_below__nn1_down_pm] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_exchange__ni_top_cr_below__nn1_down_mp] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_exchange__ni_top_cr_below__nn1_down_mm] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_exchange__cr_top_ni_below__nn1_down_pp] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_exchange__cr_top_ni_below__nn1_down_pm] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_exchange__cr_top_ni_below__nn1_down_mp] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
    [P_surface_exchange__cr_top_ni_below__nn1_down_mm] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.200000, .is_electrochemical = 0, ._pad = 0 },
};

typedef struct { int v_origin; int v_dest; } HopOutcome;
typedef HopOutcome (*ApplyFn)(State *st, const Lattice *lat, int site);

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_1__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_2__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_3__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_4__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_5__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_6__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_7__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_8__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_9__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_10__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_px__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_mx__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_py__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_my__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_up_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_pp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_pm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_mp__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_cr__nv1_11__nn1_down_mm__cr(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_dissolution__cr__ni1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni3_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2_cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni4_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni3_cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2_cr3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni5_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni4_cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni3_cr3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2_cr4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni6_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni5_cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni4_cr3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni3_cr4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2_cr5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni8(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni7_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni6_cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni5_cr3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni4_cr4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni3_cr5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2_cr6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr8(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni9(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni8_cr1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni7_cr2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni6_cr3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni5_cr4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni4_cr5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni3_cr6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni2_cr7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__ni1_cr8(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__cr__cr9(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_CR, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__ni_top_cr_below__nn1_down_pp(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_NI, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_CR, .after = SP_NI },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__ni_top_cr_below__nn1_down_pm(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_NI, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_CR, .after = SP_NI },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__ni_top_cr_below__nn1_down_mp(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_NI, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_CR, .after = SP_NI },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__ni_top_cr_below__nn1_down_mm(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_NI, .after = SP_CR },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_CR, .after = SP_NI },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__cr_top_ni_below__nn1_down_pp(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_CR, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_CR },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__cr_top_ni_below__nn1_down_pm(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_CR, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_CR },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__cr_top_ni_below__nn1_down_mp(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_CR, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_CR },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_surface_exchange__cr_top_ni_below__nn1_down_mm(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_CR, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_CR },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static const ApplyFn apply_table[N_PROCS] = {
    [P_hop_cr__nv1_1__nn1_px__ni] = apply_actions_hop_cr__nv1_1__nn1_px__ni,
    [P_hop_cr__nv1_1__nn1_mx__ni] = apply_actions_hop_cr__nv1_1__nn1_mx__ni,
    [P_hop_cr__nv1_1__nn1_py__ni] = apply_actions_hop_cr__nv1_1__nn1_py__ni,
    [P_hop_cr__nv1_1__nn1_my__ni] = apply_actions_hop_cr__nv1_1__nn1_my__ni,
    [P_hop_cr__nv1_1__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_1__nn1_up_pp__ni,
    [P_hop_cr__nv1_1__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_1__nn1_up_pm__ni,
    [P_hop_cr__nv1_1__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_1__nn1_up_mp__ni,
    [P_hop_cr__nv1_1__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_1__nn1_up_mm__ni,
    [P_hop_cr__nv1_1__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_1__nn1_down_pp__ni,
    [P_hop_cr__nv1_1__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_1__nn1_down_pm__ni,
    [P_hop_cr__nv1_1__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_1__nn1_down_mp__ni,
    [P_hop_cr__nv1_1__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_1__nn1_down_mm__ni,
    [P_hop_cr__nv1_2__nn1_px__ni] = apply_actions_hop_cr__nv1_2__nn1_px__ni,
    [P_hop_cr__nv1_2__nn1_mx__ni] = apply_actions_hop_cr__nv1_2__nn1_mx__ni,
    [P_hop_cr__nv1_2__nn1_py__ni] = apply_actions_hop_cr__nv1_2__nn1_py__ni,
    [P_hop_cr__nv1_2__nn1_my__ni] = apply_actions_hop_cr__nv1_2__nn1_my__ni,
    [P_hop_cr__nv1_2__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_2__nn1_up_pp__ni,
    [P_hop_cr__nv1_2__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_2__nn1_up_pm__ni,
    [P_hop_cr__nv1_2__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_2__nn1_up_mp__ni,
    [P_hop_cr__nv1_2__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_2__nn1_up_mm__ni,
    [P_hop_cr__nv1_2__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_2__nn1_down_pp__ni,
    [P_hop_cr__nv1_2__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_2__nn1_down_pm__ni,
    [P_hop_cr__nv1_2__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_2__nn1_down_mp__ni,
    [P_hop_cr__nv1_2__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_2__nn1_down_mm__ni,
    [P_hop_cr__nv1_3__nn1_px__ni] = apply_actions_hop_cr__nv1_3__nn1_px__ni,
    [P_hop_cr__nv1_3__nn1_mx__ni] = apply_actions_hop_cr__nv1_3__nn1_mx__ni,
    [P_hop_cr__nv1_3__nn1_py__ni] = apply_actions_hop_cr__nv1_3__nn1_py__ni,
    [P_hop_cr__nv1_3__nn1_my__ni] = apply_actions_hop_cr__nv1_3__nn1_my__ni,
    [P_hop_cr__nv1_3__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_3__nn1_up_pp__ni,
    [P_hop_cr__nv1_3__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_3__nn1_up_pm__ni,
    [P_hop_cr__nv1_3__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_3__nn1_up_mp__ni,
    [P_hop_cr__nv1_3__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_3__nn1_up_mm__ni,
    [P_hop_cr__nv1_3__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_3__nn1_down_pp__ni,
    [P_hop_cr__nv1_3__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_3__nn1_down_pm__ni,
    [P_hop_cr__nv1_3__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_3__nn1_down_mp__ni,
    [P_hop_cr__nv1_3__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_3__nn1_down_mm__ni,
    [P_hop_cr__nv1_4__nn1_px__ni] = apply_actions_hop_cr__nv1_4__nn1_px__ni,
    [P_hop_cr__nv1_4__nn1_mx__ni] = apply_actions_hop_cr__nv1_4__nn1_mx__ni,
    [P_hop_cr__nv1_4__nn1_py__ni] = apply_actions_hop_cr__nv1_4__nn1_py__ni,
    [P_hop_cr__nv1_4__nn1_my__ni] = apply_actions_hop_cr__nv1_4__nn1_my__ni,
    [P_hop_cr__nv1_4__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_4__nn1_up_pp__ni,
    [P_hop_cr__nv1_4__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_4__nn1_up_pm__ni,
    [P_hop_cr__nv1_4__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_4__nn1_up_mp__ni,
    [P_hop_cr__nv1_4__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_4__nn1_up_mm__ni,
    [P_hop_cr__nv1_4__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_4__nn1_down_pp__ni,
    [P_hop_cr__nv1_4__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_4__nn1_down_pm__ni,
    [P_hop_cr__nv1_4__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_4__nn1_down_mp__ni,
    [P_hop_cr__nv1_4__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_4__nn1_down_mm__ni,
    [P_hop_cr__nv1_5__nn1_px__ni] = apply_actions_hop_cr__nv1_5__nn1_px__ni,
    [P_hop_cr__nv1_5__nn1_mx__ni] = apply_actions_hop_cr__nv1_5__nn1_mx__ni,
    [P_hop_cr__nv1_5__nn1_py__ni] = apply_actions_hop_cr__nv1_5__nn1_py__ni,
    [P_hop_cr__nv1_5__nn1_my__ni] = apply_actions_hop_cr__nv1_5__nn1_my__ni,
    [P_hop_cr__nv1_5__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_5__nn1_up_pp__ni,
    [P_hop_cr__nv1_5__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_5__nn1_up_pm__ni,
    [P_hop_cr__nv1_5__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_5__nn1_up_mp__ni,
    [P_hop_cr__nv1_5__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_5__nn1_up_mm__ni,
    [P_hop_cr__nv1_5__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_5__nn1_down_pp__ni,
    [P_hop_cr__nv1_5__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_5__nn1_down_pm__ni,
    [P_hop_cr__nv1_5__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_5__nn1_down_mp__ni,
    [P_hop_cr__nv1_5__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_5__nn1_down_mm__ni,
    [P_hop_cr__nv1_6__nn1_px__ni] = apply_actions_hop_cr__nv1_6__nn1_px__ni,
    [P_hop_cr__nv1_6__nn1_mx__ni] = apply_actions_hop_cr__nv1_6__nn1_mx__ni,
    [P_hop_cr__nv1_6__nn1_py__ni] = apply_actions_hop_cr__nv1_6__nn1_py__ni,
    [P_hop_cr__nv1_6__nn1_my__ni] = apply_actions_hop_cr__nv1_6__nn1_my__ni,
    [P_hop_cr__nv1_6__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_6__nn1_up_pp__ni,
    [P_hop_cr__nv1_6__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_6__nn1_up_pm__ni,
    [P_hop_cr__nv1_6__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_6__nn1_up_mp__ni,
    [P_hop_cr__nv1_6__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_6__nn1_up_mm__ni,
    [P_hop_cr__nv1_6__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_6__nn1_down_pp__ni,
    [P_hop_cr__nv1_6__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_6__nn1_down_pm__ni,
    [P_hop_cr__nv1_6__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_6__nn1_down_mp__ni,
    [P_hop_cr__nv1_6__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_6__nn1_down_mm__ni,
    [P_hop_cr__nv1_7__nn1_px__ni] = apply_actions_hop_cr__nv1_7__nn1_px__ni,
    [P_hop_cr__nv1_7__nn1_mx__ni] = apply_actions_hop_cr__nv1_7__nn1_mx__ni,
    [P_hop_cr__nv1_7__nn1_py__ni] = apply_actions_hop_cr__nv1_7__nn1_py__ni,
    [P_hop_cr__nv1_7__nn1_my__ni] = apply_actions_hop_cr__nv1_7__nn1_my__ni,
    [P_hop_cr__nv1_7__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_7__nn1_up_pp__ni,
    [P_hop_cr__nv1_7__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_7__nn1_up_pm__ni,
    [P_hop_cr__nv1_7__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_7__nn1_up_mp__ni,
    [P_hop_cr__nv1_7__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_7__nn1_up_mm__ni,
    [P_hop_cr__nv1_7__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_7__nn1_down_pp__ni,
    [P_hop_cr__nv1_7__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_7__nn1_down_pm__ni,
    [P_hop_cr__nv1_7__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_7__nn1_down_mp__ni,
    [P_hop_cr__nv1_7__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_7__nn1_down_mm__ni,
    [P_hop_cr__nv1_8__nn1_px__ni] = apply_actions_hop_cr__nv1_8__nn1_px__ni,
    [P_hop_cr__nv1_8__nn1_mx__ni] = apply_actions_hop_cr__nv1_8__nn1_mx__ni,
    [P_hop_cr__nv1_8__nn1_py__ni] = apply_actions_hop_cr__nv1_8__nn1_py__ni,
    [P_hop_cr__nv1_8__nn1_my__ni] = apply_actions_hop_cr__nv1_8__nn1_my__ni,
    [P_hop_cr__nv1_8__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_8__nn1_up_pp__ni,
    [P_hop_cr__nv1_8__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_8__nn1_up_pm__ni,
    [P_hop_cr__nv1_8__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_8__nn1_up_mp__ni,
    [P_hop_cr__nv1_8__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_8__nn1_up_mm__ni,
    [P_hop_cr__nv1_8__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_8__nn1_down_pp__ni,
    [P_hop_cr__nv1_8__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_8__nn1_down_pm__ni,
    [P_hop_cr__nv1_8__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_8__nn1_down_mp__ni,
    [P_hop_cr__nv1_8__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_8__nn1_down_mm__ni,
    [P_hop_cr__nv1_9__nn1_px__ni] = apply_actions_hop_cr__nv1_9__nn1_px__ni,
    [P_hop_cr__nv1_9__nn1_mx__ni] = apply_actions_hop_cr__nv1_9__nn1_mx__ni,
    [P_hop_cr__nv1_9__nn1_py__ni] = apply_actions_hop_cr__nv1_9__nn1_py__ni,
    [P_hop_cr__nv1_9__nn1_my__ni] = apply_actions_hop_cr__nv1_9__nn1_my__ni,
    [P_hop_cr__nv1_9__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_9__nn1_up_pp__ni,
    [P_hop_cr__nv1_9__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_9__nn1_up_pm__ni,
    [P_hop_cr__nv1_9__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_9__nn1_up_mp__ni,
    [P_hop_cr__nv1_9__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_9__nn1_up_mm__ni,
    [P_hop_cr__nv1_9__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_9__nn1_down_pp__ni,
    [P_hop_cr__nv1_9__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_9__nn1_down_pm__ni,
    [P_hop_cr__nv1_9__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_9__nn1_down_mp__ni,
    [P_hop_cr__nv1_9__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_9__nn1_down_mm__ni,
    [P_hop_cr__nv1_10__nn1_px__ni] = apply_actions_hop_cr__nv1_10__nn1_px__ni,
    [P_hop_cr__nv1_10__nn1_mx__ni] = apply_actions_hop_cr__nv1_10__nn1_mx__ni,
    [P_hop_cr__nv1_10__nn1_py__ni] = apply_actions_hop_cr__nv1_10__nn1_py__ni,
    [P_hop_cr__nv1_10__nn1_my__ni] = apply_actions_hop_cr__nv1_10__nn1_my__ni,
    [P_hop_cr__nv1_10__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_10__nn1_up_pp__ni,
    [P_hop_cr__nv1_10__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_10__nn1_up_pm__ni,
    [P_hop_cr__nv1_10__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_10__nn1_up_mp__ni,
    [P_hop_cr__nv1_10__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_10__nn1_up_mm__ni,
    [P_hop_cr__nv1_10__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_10__nn1_down_pp__ni,
    [P_hop_cr__nv1_10__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_10__nn1_down_pm__ni,
    [P_hop_cr__nv1_10__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_10__nn1_down_mp__ni,
    [P_hop_cr__nv1_10__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_10__nn1_down_mm__ni,
    [P_hop_cr__nv1_11__nn1_px__ni] = apply_actions_hop_cr__nv1_11__nn1_px__ni,
    [P_hop_cr__nv1_11__nn1_mx__ni] = apply_actions_hop_cr__nv1_11__nn1_mx__ni,
    [P_hop_cr__nv1_11__nn1_py__ni] = apply_actions_hop_cr__nv1_11__nn1_py__ni,
    [P_hop_cr__nv1_11__nn1_my__ni] = apply_actions_hop_cr__nv1_11__nn1_my__ni,
    [P_hop_cr__nv1_11__nn1_up_pp__ni] = apply_actions_hop_cr__nv1_11__nn1_up_pp__ni,
    [P_hop_cr__nv1_11__nn1_up_pm__ni] = apply_actions_hop_cr__nv1_11__nn1_up_pm__ni,
    [P_hop_cr__nv1_11__nn1_up_mp__ni] = apply_actions_hop_cr__nv1_11__nn1_up_mp__ni,
    [P_hop_cr__nv1_11__nn1_up_mm__ni] = apply_actions_hop_cr__nv1_11__nn1_up_mm__ni,
    [P_hop_cr__nv1_11__nn1_down_pp__ni] = apply_actions_hop_cr__nv1_11__nn1_down_pp__ni,
    [P_hop_cr__nv1_11__nn1_down_pm__ni] = apply_actions_hop_cr__nv1_11__nn1_down_pm__ni,
    [P_hop_cr__nv1_11__nn1_down_mp__ni] = apply_actions_hop_cr__nv1_11__nn1_down_mp__ni,
    [P_hop_cr__nv1_11__nn1_down_mm__ni] = apply_actions_hop_cr__nv1_11__nn1_down_mm__ni,
    [P_hop_cr__nv1_1__nn1_px__cr] = apply_actions_hop_cr__nv1_1__nn1_px__cr,
    [P_hop_cr__nv1_1__nn1_mx__cr] = apply_actions_hop_cr__nv1_1__nn1_mx__cr,
    [P_hop_cr__nv1_1__nn1_py__cr] = apply_actions_hop_cr__nv1_1__nn1_py__cr,
    [P_hop_cr__nv1_1__nn1_my__cr] = apply_actions_hop_cr__nv1_1__nn1_my__cr,
    [P_hop_cr__nv1_1__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_1__nn1_up_pp__cr,
    [P_hop_cr__nv1_1__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_1__nn1_up_pm__cr,
    [P_hop_cr__nv1_1__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_1__nn1_up_mp__cr,
    [P_hop_cr__nv1_1__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_1__nn1_up_mm__cr,
    [P_hop_cr__nv1_1__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_1__nn1_down_pp__cr,
    [P_hop_cr__nv1_1__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_1__nn1_down_pm__cr,
    [P_hop_cr__nv1_1__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_1__nn1_down_mp__cr,
    [P_hop_cr__nv1_1__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_1__nn1_down_mm__cr,
    [P_hop_cr__nv1_2__nn1_px__cr] = apply_actions_hop_cr__nv1_2__nn1_px__cr,
    [P_hop_cr__nv1_2__nn1_mx__cr] = apply_actions_hop_cr__nv1_2__nn1_mx__cr,
    [P_hop_cr__nv1_2__nn1_py__cr] = apply_actions_hop_cr__nv1_2__nn1_py__cr,
    [P_hop_cr__nv1_2__nn1_my__cr] = apply_actions_hop_cr__nv1_2__nn1_my__cr,
    [P_hop_cr__nv1_2__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_2__nn1_up_pp__cr,
    [P_hop_cr__nv1_2__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_2__nn1_up_pm__cr,
    [P_hop_cr__nv1_2__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_2__nn1_up_mp__cr,
    [P_hop_cr__nv1_2__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_2__nn1_up_mm__cr,
    [P_hop_cr__nv1_2__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_2__nn1_down_pp__cr,
    [P_hop_cr__nv1_2__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_2__nn1_down_pm__cr,
    [P_hop_cr__nv1_2__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_2__nn1_down_mp__cr,
    [P_hop_cr__nv1_2__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_2__nn1_down_mm__cr,
    [P_hop_cr__nv1_3__nn1_px__cr] = apply_actions_hop_cr__nv1_3__nn1_px__cr,
    [P_hop_cr__nv1_3__nn1_mx__cr] = apply_actions_hop_cr__nv1_3__nn1_mx__cr,
    [P_hop_cr__nv1_3__nn1_py__cr] = apply_actions_hop_cr__nv1_3__nn1_py__cr,
    [P_hop_cr__nv1_3__nn1_my__cr] = apply_actions_hop_cr__nv1_3__nn1_my__cr,
    [P_hop_cr__nv1_3__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_3__nn1_up_pp__cr,
    [P_hop_cr__nv1_3__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_3__nn1_up_pm__cr,
    [P_hop_cr__nv1_3__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_3__nn1_up_mp__cr,
    [P_hop_cr__nv1_3__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_3__nn1_up_mm__cr,
    [P_hop_cr__nv1_3__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_3__nn1_down_pp__cr,
    [P_hop_cr__nv1_3__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_3__nn1_down_pm__cr,
    [P_hop_cr__nv1_3__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_3__nn1_down_mp__cr,
    [P_hop_cr__nv1_3__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_3__nn1_down_mm__cr,
    [P_hop_cr__nv1_4__nn1_px__cr] = apply_actions_hop_cr__nv1_4__nn1_px__cr,
    [P_hop_cr__nv1_4__nn1_mx__cr] = apply_actions_hop_cr__nv1_4__nn1_mx__cr,
    [P_hop_cr__nv1_4__nn1_py__cr] = apply_actions_hop_cr__nv1_4__nn1_py__cr,
    [P_hop_cr__nv1_4__nn1_my__cr] = apply_actions_hop_cr__nv1_4__nn1_my__cr,
    [P_hop_cr__nv1_4__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_4__nn1_up_pp__cr,
    [P_hop_cr__nv1_4__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_4__nn1_up_pm__cr,
    [P_hop_cr__nv1_4__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_4__nn1_up_mp__cr,
    [P_hop_cr__nv1_4__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_4__nn1_up_mm__cr,
    [P_hop_cr__nv1_4__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_4__nn1_down_pp__cr,
    [P_hop_cr__nv1_4__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_4__nn1_down_pm__cr,
    [P_hop_cr__nv1_4__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_4__nn1_down_mp__cr,
    [P_hop_cr__nv1_4__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_4__nn1_down_mm__cr,
    [P_hop_cr__nv1_5__nn1_px__cr] = apply_actions_hop_cr__nv1_5__nn1_px__cr,
    [P_hop_cr__nv1_5__nn1_mx__cr] = apply_actions_hop_cr__nv1_5__nn1_mx__cr,
    [P_hop_cr__nv1_5__nn1_py__cr] = apply_actions_hop_cr__nv1_5__nn1_py__cr,
    [P_hop_cr__nv1_5__nn1_my__cr] = apply_actions_hop_cr__nv1_5__nn1_my__cr,
    [P_hop_cr__nv1_5__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_5__nn1_up_pp__cr,
    [P_hop_cr__nv1_5__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_5__nn1_up_pm__cr,
    [P_hop_cr__nv1_5__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_5__nn1_up_mp__cr,
    [P_hop_cr__nv1_5__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_5__nn1_up_mm__cr,
    [P_hop_cr__nv1_5__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_5__nn1_down_pp__cr,
    [P_hop_cr__nv1_5__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_5__nn1_down_pm__cr,
    [P_hop_cr__nv1_5__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_5__nn1_down_mp__cr,
    [P_hop_cr__nv1_5__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_5__nn1_down_mm__cr,
    [P_hop_cr__nv1_6__nn1_px__cr] = apply_actions_hop_cr__nv1_6__nn1_px__cr,
    [P_hop_cr__nv1_6__nn1_mx__cr] = apply_actions_hop_cr__nv1_6__nn1_mx__cr,
    [P_hop_cr__nv1_6__nn1_py__cr] = apply_actions_hop_cr__nv1_6__nn1_py__cr,
    [P_hop_cr__nv1_6__nn1_my__cr] = apply_actions_hop_cr__nv1_6__nn1_my__cr,
    [P_hop_cr__nv1_6__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_6__nn1_up_pp__cr,
    [P_hop_cr__nv1_6__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_6__nn1_up_pm__cr,
    [P_hop_cr__nv1_6__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_6__nn1_up_mp__cr,
    [P_hop_cr__nv1_6__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_6__nn1_up_mm__cr,
    [P_hop_cr__nv1_6__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_6__nn1_down_pp__cr,
    [P_hop_cr__nv1_6__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_6__nn1_down_pm__cr,
    [P_hop_cr__nv1_6__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_6__nn1_down_mp__cr,
    [P_hop_cr__nv1_6__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_6__nn1_down_mm__cr,
    [P_hop_cr__nv1_7__nn1_px__cr] = apply_actions_hop_cr__nv1_7__nn1_px__cr,
    [P_hop_cr__nv1_7__nn1_mx__cr] = apply_actions_hop_cr__nv1_7__nn1_mx__cr,
    [P_hop_cr__nv1_7__nn1_py__cr] = apply_actions_hop_cr__nv1_7__nn1_py__cr,
    [P_hop_cr__nv1_7__nn1_my__cr] = apply_actions_hop_cr__nv1_7__nn1_my__cr,
    [P_hop_cr__nv1_7__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_7__nn1_up_pp__cr,
    [P_hop_cr__nv1_7__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_7__nn1_up_pm__cr,
    [P_hop_cr__nv1_7__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_7__nn1_up_mp__cr,
    [P_hop_cr__nv1_7__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_7__nn1_up_mm__cr,
    [P_hop_cr__nv1_7__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_7__nn1_down_pp__cr,
    [P_hop_cr__nv1_7__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_7__nn1_down_pm__cr,
    [P_hop_cr__nv1_7__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_7__nn1_down_mp__cr,
    [P_hop_cr__nv1_7__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_7__nn1_down_mm__cr,
    [P_hop_cr__nv1_8__nn1_px__cr] = apply_actions_hop_cr__nv1_8__nn1_px__cr,
    [P_hop_cr__nv1_8__nn1_mx__cr] = apply_actions_hop_cr__nv1_8__nn1_mx__cr,
    [P_hop_cr__nv1_8__nn1_py__cr] = apply_actions_hop_cr__nv1_8__nn1_py__cr,
    [P_hop_cr__nv1_8__nn1_my__cr] = apply_actions_hop_cr__nv1_8__nn1_my__cr,
    [P_hop_cr__nv1_8__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_8__nn1_up_pp__cr,
    [P_hop_cr__nv1_8__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_8__nn1_up_pm__cr,
    [P_hop_cr__nv1_8__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_8__nn1_up_mp__cr,
    [P_hop_cr__nv1_8__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_8__nn1_up_mm__cr,
    [P_hop_cr__nv1_8__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_8__nn1_down_pp__cr,
    [P_hop_cr__nv1_8__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_8__nn1_down_pm__cr,
    [P_hop_cr__nv1_8__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_8__nn1_down_mp__cr,
    [P_hop_cr__nv1_8__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_8__nn1_down_mm__cr,
    [P_hop_cr__nv1_9__nn1_px__cr] = apply_actions_hop_cr__nv1_9__nn1_px__cr,
    [P_hop_cr__nv1_9__nn1_mx__cr] = apply_actions_hop_cr__nv1_9__nn1_mx__cr,
    [P_hop_cr__nv1_9__nn1_py__cr] = apply_actions_hop_cr__nv1_9__nn1_py__cr,
    [P_hop_cr__nv1_9__nn1_my__cr] = apply_actions_hop_cr__nv1_9__nn1_my__cr,
    [P_hop_cr__nv1_9__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_9__nn1_up_pp__cr,
    [P_hop_cr__nv1_9__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_9__nn1_up_pm__cr,
    [P_hop_cr__nv1_9__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_9__nn1_up_mp__cr,
    [P_hop_cr__nv1_9__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_9__nn1_up_mm__cr,
    [P_hop_cr__nv1_9__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_9__nn1_down_pp__cr,
    [P_hop_cr__nv1_9__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_9__nn1_down_pm__cr,
    [P_hop_cr__nv1_9__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_9__nn1_down_mp__cr,
    [P_hop_cr__nv1_9__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_9__nn1_down_mm__cr,
    [P_hop_cr__nv1_10__nn1_px__cr] = apply_actions_hop_cr__nv1_10__nn1_px__cr,
    [P_hop_cr__nv1_10__nn1_mx__cr] = apply_actions_hop_cr__nv1_10__nn1_mx__cr,
    [P_hop_cr__nv1_10__nn1_py__cr] = apply_actions_hop_cr__nv1_10__nn1_py__cr,
    [P_hop_cr__nv1_10__nn1_my__cr] = apply_actions_hop_cr__nv1_10__nn1_my__cr,
    [P_hop_cr__nv1_10__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_10__nn1_up_pp__cr,
    [P_hop_cr__nv1_10__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_10__nn1_up_pm__cr,
    [P_hop_cr__nv1_10__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_10__nn1_up_mp__cr,
    [P_hop_cr__nv1_10__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_10__nn1_up_mm__cr,
    [P_hop_cr__nv1_10__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_10__nn1_down_pp__cr,
    [P_hop_cr__nv1_10__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_10__nn1_down_pm__cr,
    [P_hop_cr__nv1_10__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_10__nn1_down_mp__cr,
    [P_hop_cr__nv1_10__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_10__nn1_down_mm__cr,
    [P_hop_cr__nv1_11__nn1_px__cr] = apply_actions_hop_cr__nv1_11__nn1_px__cr,
    [P_hop_cr__nv1_11__nn1_mx__cr] = apply_actions_hop_cr__nv1_11__nn1_mx__cr,
    [P_hop_cr__nv1_11__nn1_py__cr] = apply_actions_hop_cr__nv1_11__nn1_py__cr,
    [P_hop_cr__nv1_11__nn1_my__cr] = apply_actions_hop_cr__nv1_11__nn1_my__cr,
    [P_hop_cr__nv1_11__nn1_up_pp__cr] = apply_actions_hop_cr__nv1_11__nn1_up_pp__cr,
    [P_hop_cr__nv1_11__nn1_up_pm__cr] = apply_actions_hop_cr__nv1_11__nn1_up_pm__cr,
    [P_hop_cr__nv1_11__nn1_up_mp__cr] = apply_actions_hop_cr__nv1_11__nn1_up_mp__cr,
    [P_hop_cr__nv1_11__nn1_up_mm__cr] = apply_actions_hop_cr__nv1_11__nn1_up_mm__cr,
    [P_hop_cr__nv1_11__nn1_down_pp__cr] = apply_actions_hop_cr__nv1_11__nn1_down_pp__cr,
    [P_hop_cr__nv1_11__nn1_down_pm__cr] = apply_actions_hop_cr__nv1_11__nn1_down_pm__cr,
    [P_hop_cr__nv1_11__nn1_down_mp__cr] = apply_actions_hop_cr__nv1_11__nn1_down_mp__cr,
    [P_hop_cr__nv1_11__nn1_down_mm__cr] = apply_actions_hop_cr__nv1_11__nn1_down_mm__cr,
    [P_dissolution__cr__ni1] = apply_actions_dissolution__cr__ni1,
    [P_dissolution__cr__cr1] = apply_actions_dissolution__cr__cr1,
    [P_dissolution__cr__ni2] = apply_actions_dissolution__cr__ni2,
    [P_dissolution__cr__ni1_cr1] = apply_actions_dissolution__cr__ni1_cr1,
    [P_dissolution__cr__cr2] = apply_actions_dissolution__cr__cr2,
    [P_dissolution__cr__ni3] = apply_actions_dissolution__cr__ni3,
    [P_dissolution__cr__ni2_cr1] = apply_actions_dissolution__cr__ni2_cr1,
    [P_dissolution__cr__ni1_cr2] = apply_actions_dissolution__cr__ni1_cr2,
    [P_dissolution__cr__cr3] = apply_actions_dissolution__cr__cr3,
    [P_dissolution__cr__ni4] = apply_actions_dissolution__cr__ni4,
    [P_dissolution__cr__ni3_cr1] = apply_actions_dissolution__cr__ni3_cr1,
    [P_dissolution__cr__ni2_cr2] = apply_actions_dissolution__cr__ni2_cr2,
    [P_dissolution__cr__ni1_cr3] = apply_actions_dissolution__cr__ni1_cr3,
    [P_dissolution__cr__cr4] = apply_actions_dissolution__cr__cr4,
    [P_dissolution__cr__ni5] = apply_actions_dissolution__cr__ni5,
    [P_dissolution__cr__ni4_cr1] = apply_actions_dissolution__cr__ni4_cr1,
    [P_dissolution__cr__ni3_cr2] = apply_actions_dissolution__cr__ni3_cr2,
    [P_dissolution__cr__ni2_cr3] = apply_actions_dissolution__cr__ni2_cr3,
    [P_dissolution__cr__ni1_cr4] = apply_actions_dissolution__cr__ni1_cr4,
    [P_dissolution__cr__cr5] = apply_actions_dissolution__cr__cr5,
    [P_dissolution__cr__ni6] = apply_actions_dissolution__cr__ni6,
    [P_dissolution__cr__ni5_cr1] = apply_actions_dissolution__cr__ni5_cr1,
    [P_dissolution__cr__ni4_cr2] = apply_actions_dissolution__cr__ni4_cr2,
    [P_dissolution__cr__ni3_cr3] = apply_actions_dissolution__cr__ni3_cr3,
    [P_dissolution__cr__ni2_cr4] = apply_actions_dissolution__cr__ni2_cr4,
    [P_dissolution__cr__ni1_cr5] = apply_actions_dissolution__cr__ni1_cr5,
    [P_dissolution__cr__cr6] = apply_actions_dissolution__cr__cr6,
    [P_dissolution__cr__ni7] = apply_actions_dissolution__cr__ni7,
    [P_dissolution__cr__ni6_cr1] = apply_actions_dissolution__cr__ni6_cr1,
    [P_dissolution__cr__ni5_cr2] = apply_actions_dissolution__cr__ni5_cr2,
    [P_dissolution__cr__ni4_cr3] = apply_actions_dissolution__cr__ni4_cr3,
    [P_dissolution__cr__ni3_cr4] = apply_actions_dissolution__cr__ni3_cr4,
    [P_dissolution__cr__ni2_cr5] = apply_actions_dissolution__cr__ni2_cr5,
    [P_dissolution__cr__ni1_cr6] = apply_actions_dissolution__cr__ni1_cr6,
    [P_dissolution__cr__cr7] = apply_actions_dissolution__cr__cr7,
    [P_dissolution__cr__ni8] = apply_actions_dissolution__cr__ni8,
    [P_dissolution__cr__ni7_cr1] = apply_actions_dissolution__cr__ni7_cr1,
    [P_dissolution__cr__ni6_cr2] = apply_actions_dissolution__cr__ni6_cr2,
    [P_dissolution__cr__ni5_cr3] = apply_actions_dissolution__cr__ni5_cr3,
    [P_dissolution__cr__ni4_cr4] = apply_actions_dissolution__cr__ni4_cr4,
    [P_dissolution__cr__ni3_cr5] = apply_actions_dissolution__cr__ni3_cr5,
    [P_dissolution__cr__ni2_cr6] = apply_actions_dissolution__cr__ni2_cr6,
    [P_dissolution__cr__ni1_cr7] = apply_actions_dissolution__cr__ni1_cr7,
    [P_dissolution__cr__cr8] = apply_actions_dissolution__cr__cr8,
    [P_dissolution__cr__ni9] = apply_actions_dissolution__cr__ni9,
    [P_dissolution__cr__ni8_cr1] = apply_actions_dissolution__cr__ni8_cr1,
    [P_dissolution__cr__ni7_cr2] = apply_actions_dissolution__cr__ni7_cr2,
    [P_dissolution__cr__ni6_cr3] = apply_actions_dissolution__cr__ni6_cr3,
    [P_dissolution__cr__ni5_cr4] = apply_actions_dissolution__cr__ni5_cr4,
    [P_dissolution__cr__ni4_cr5] = apply_actions_dissolution__cr__ni4_cr5,
    [P_dissolution__cr__ni3_cr6] = apply_actions_dissolution__cr__ni3_cr6,
    [P_dissolution__cr__ni2_cr7] = apply_actions_dissolution__cr__ni2_cr7,
    [P_dissolution__cr__ni1_cr8] = apply_actions_dissolution__cr__ni1_cr8,
    [P_dissolution__cr__cr9] = apply_actions_dissolution__cr__cr9,
    [P_surface_exchange__ni_top_cr_below__nn1_down_pp] = apply_actions_surface_exchange__ni_top_cr_below__nn1_down_pp,
    [P_surface_exchange__ni_top_cr_below__nn1_down_pm] = apply_actions_surface_exchange__ni_top_cr_below__nn1_down_pm,
    [P_surface_exchange__ni_top_cr_below__nn1_down_mp] = apply_actions_surface_exchange__ni_top_cr_below__nn1_down_mp,
    [P_surface_exchange__ni_top_cr_below__nn1_down_mm] = apply_actions_surface_exchange__ni_top_cr_below__nn1_down_mm,
    [P_surface_exchange__cr_top_ni_below__nn1_down_pp] = apply_actions_surface_exchange__cr_top_ni_below__nn1_down_pp,
    [P_surface_exchange__cr_top_ni_below__nn1_down_pm] = apply_actions_surface_exchange__cr_top_ni_below__nn1_down_pm,
    [P_surface_exchange__cr_top_ni_below__nn1_down_mp] = apply_actions_surface_exchange__cr_top_ni_below__nn1_down_mp,
    [P_surface_exchange__cr_top_ni_below__nn1_down_mm] = apply_actions_surface_exchange__cr_top_ni_below__nn1_down_mm,
};

void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {
    switch (st->species[site]) {
        case SP_CR:
            {
                /* hoisted anchor counts for op=ge gates: computed once per anchor */
                int nr_1nn_vacant_at_anchor = -1;  /* sentinel: stub-site mover → no match */
                {
                    int _m = site;
                    if (_m >= 0 && _m < lat->n_sites) {
                        nr_1nn_vacant_at_anchor = 0;
                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_anchor++;
                        }
                    }
                }
                {
                    /* shell-count loops for bucket-key gating */
                    int nr_1nn_cr_at_anchor = -1;  /* sentinel: stub-site mover → no match */
                    {
                        int _m = site;
                        if (_m >= 0 && _m < lat->n_sites) {
                            nr_1nn_cr_at_anchor = 0;
                            for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                if (st->species[lat->nn1_indices[_i]] == SP_CR) nr_1nn_cr_at_anchor++;
                            }
                        }
                    }
                    int nr_1nn_ni_at_anchor = -1;  /* sentinel: stub-site mover → no match */
                    {
                        int _m = site;
                        if (_m >= 0 && _m < lat->n_sites) {
                            nr_1nn_ni_at_anchor = 0;
                            for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                if (st->species[lat->nn1_indices[_i]] == SP_NI) nr_1nn_ni_at_anchor++;
                            }
                        }
                    }
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr2, site);
                    if (nr_1nn_cr_at_anchor == 3 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr3, site);
                    if (nr_1nn_cr_at_anchor == 4 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr4, site);
                    if (nr_1nn_cr_at_anchor == 5 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr5, site);
                    if (nr_1nn_cr_at_anchor == 6 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr6, site);
                    if (nr_1nn_cr_at_anchor == 7 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr7, site);
                    if (nr_1nn_cr_at_anchor == 8 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr8, site);
                    if (nr_1nn_cr_at_anchor == 9 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__cr__cr9, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr2, site);
                    if (nr_1nn_cr_at_anchor == 3 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr3, site);
                    if (nr_1nn_cr_at_anchor == 4 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr4, site);
                    if (nr_1nn_cr_at_anchor == 5 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr5, site);
                    if (nr_1nn_cr_at_anchor == 6 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr6, site);
                    if (nr_1nn_cr_at_anchor == 7 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr7, site);
                    if (nr_1nn_cr_at_anchor == 8 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__cr__ni1_cr8, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2_cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2_cr2, site);
                    if (nr_1nn_cr_at_anchor == 3 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2_cr3, site);
                    if (nr_1nn_cr_at_anchor == 4 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2_cr4, site);
                    if (nr_1nn_cr_at_anchor == 5 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2_cr5, site);
                    if (nr_1nn_cr_at_anchor == 6 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2_cr6, site);
                    if (nr_1nn_cr_at_anchor == 7 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__cr__ni2_cr7, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__cr__ni3, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__cr__ni3_cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__cr__ni3_cr2, site);
                    if (nr_1nn_cr_at_anchor == 3 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__cr__ni3_cr3, site);
                    if (nr_1nn_cr_at_anchor == 4 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__cr__ni3_cr4, site);
                    if (nr_1nn_cr_at_anchor == 5 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__cr__ni3_cr5, site);
                    if (nr_1nn_cr_at_anchor == 6 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__cr__ni3_cr6, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__cr__ni4, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__cr__ni4_cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__cr__ni4_cr2, site);
                    if (nr_1nn_cr_at_anchor == 3 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__cr__ni4_cr3, site);
                    if (nr_1nn_cr_at_anchor == 4 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__cr__ni4_cr4, site);
                    if (nr_1nn_cr_at_anchor == 5 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__cr__ni4_cr5, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__cr__ni5, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__cr__ni5_cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__cr__ni5_cr2, site);
                    if (nr_1nn_cr_at_anchor == 3 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__cr__ni5_cr3, site);
                    if (nr_1nn_cr_at_anchor == 4 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__cr__ni5_cr4, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__cr__ni6, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__cr__ni6_cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__cr__ni6_cr2, site);
                    if (nr_1nn_cr_at_anchor == 3 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__cr__ni6_cr3, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 7) avail_sites_add(as, P_dissolution__cr__ni7, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 7) avail_sites_add(as, P_dissolution__cr__ni7_cr1, site);
                    if (nr_1nn_cr_at_anchor == 2 && nr_1nn_ni_at_anchor == 7) avail_sites_add(as, P_dissolution__cr__ni7_cr2, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 8) avail_sites_add(as, P_dissolution__cr__ni8, site);
                    if (nr_1nn_cr_at_anchor == 1 && nr_1nn_ni_at_anchor == 8) avail_sites_add(as, P_dissolution__cr__ni8_cr1, site);
                    if (nr_1nn_cr_at_anchor == 0 && nr_1nn_ni_at_anchor == 9) avail_sites_add(as, P_dissolution__cr__ni9, site);
                }
                if (nr_1nn_vacant_at_anchor >= 1) {
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP]]) {
                        case SP_NI:
                            avail_sites_add(as, P_surface_exchange__cr_top_ni_below__nn1_down_pp, site);
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM]]) {
                        case SP_NI:
                            avail_sites_add(as, P_surface_exchange__cr_top_ni_below__nn1_down_pm, site);
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP]]) {
                        case SP_NI:
                            avail_sites_add(as, P_surface_exchange__cr_top_ni_below__nn1_down_mp, site);
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM]]) {
                        case SP_NI:
                            avail_sites_add(as, P_surface_exchange__cr_top_ni_below__nn1_down_mm, site);
                            break;
                        default: break;
                    }
                }
            }
            break;
        case SP_NI:
            {
                /* hoisted anchor counts for op=ge gates: computed once per anchor */
                int nr_1nn_vacant_at_anchor = -1;  /* sentinel: stub-site mover → no match */
                {
                    int _m = site;
                    if (_m >= 0 && _m < lat->n_sites) {
                        nr_1nn_vacant_at_anchor = 0;
                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_anchor++;
                        }
                    }
                }
                if (nr_1nn_vacant_at_anchor >= 1) {
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP]]) {
                        case SP_CR:
                            avail_sites_add(as, P_surface_exchange__ni_top_cr_below__nn1_down_pp, site);
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM]]) {
                        case SP_CR:
                            avail_sites_add(as, P_surface_exchange__ni_top_cr_below__nn1_down_pm, site);
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP]]) {
                        case SP_CR:
                            avail_sites_add(as, P_surface_exchange__ni_top_cr_below__nn1_down_mp, site);
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM]]) {
                        case SP_CR:
                            avail_sites_add(as, P_surface_exchange__ni_top_cr_below__nn1_down_mm, site);
                            break;
                        default: break;
                    }
                }
            }
            break;
        case SP_VACANT:
            {
                /* hoisted anchor counts for op=ge gates: computed once per anchor */
                int nr_1nn_occupied_at_anchor = -1;  /* sentinel: stub-site mover → no match */
                {
                    int _m = site;
                    if (_m >= 0 && _m < lat->n_sites) {
                        nr_1nn_occupied_at_anchor = 0;
                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                            const int _sp = st->species[lat->nn1_indices[_i]];
                            if (_sp != SP_VACANT && _sp < SP_COUNT) nr_1nn_occupied_at_anchor++;
                        }
                    }
                }
                if (nr_1nn_occupied_at_anchor >= 2) {
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_pp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_pp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_pp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_pp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_pp__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_pp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_pp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_pp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_pp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_pp__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_pm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_pm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_pm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_pm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_pm__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_pm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_pm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_pm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_pm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_pm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_pm__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_mp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_mp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_mp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_mp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_mp__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_mp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_mp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_mp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_mp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_mp__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_mm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_mm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_mm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_mm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_mm__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_up_mm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_up_mm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_up_mm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_up_mm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_up_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_up_mm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_up_mm__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY]]) {
                        case SP_CR:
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
                                if (nr_1nn_vacant_at_nn1_py == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_py__cr, site);
                                if (nr_1nn_vacant_at_nn1_py == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_py__cr, site);
                            }
                            break;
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
                                if (nr_1nn_vacant_at_nn1_py == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_py__ni, site);
                                if (nr_1nn_vacant_at_nn1_py == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_py__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX]]) {
                        case SP_CR:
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
                                if (nr_1nn_vacant_at_nn1_px == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_px__cr, site);
                                if (nr_1nn_vacant_at_nn1_px == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_px__cr, site);
                            }
                            break;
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
                                if (nr_1nn_vacant_at_nn1_px == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_px__ni, site);
                                if (nr_1nn_vacant_at_nn1_px == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_px__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY]]) {
                        case SP_CR:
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
                                if (nr_1nn_vacant_at_nn1_my == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_my__cr, site);
                                if (nr_1nn_vacant_at_nn1_my == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_my__cr, site);
                            }
                            break;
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
                                if (nr_1nn_vacant_at_nn1_my == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_my__ni, site);
                                if (nr_1nn_vacant_at_nn1_my == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_my__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX]]) {
                        case SP_CR:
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
                                if (nr_1nn_vacant_at_nn1_mx == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_mx__cr, site);
                                if (nr_1nn_vacant_at_nn1_mx == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_mx__cr, site);
                            }
                            break;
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
                                if (nr_1nn_vacant_at_nn1_mx == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_mx__ni, site);
                                if (nr_1nn_vacant_at_nn1_mx == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_mx__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_pp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_pp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_pp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_pp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_pp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_pp__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_pp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_pp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_pp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_pp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_pp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_pp__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_pm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_pm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_pm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_pm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_pm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_pm__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_pm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_pm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_pm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_pm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_pm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_pm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_pm__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_mp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_mp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_mp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_mp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_mp__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_mp__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_mp = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_mp = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_mp++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_mp == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_mp__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mp == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_mp__ni, site);
                            }
                            break;
                        default: break;
                    }
                    switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM]]) {
                        case SP_CR:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_mm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_mm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_mm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_mm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_mm__cr, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_mm__cr, site);
                            }
                            break;
                        case SP_NI:
                            {
                                /* shell-count loops for bucket-key gating */
                                int nr_1nn_vacant_at_nn1_down_mm = -1;  /* sentinel: stub-site mover → no match */
                                {
                                    int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM];
                                    if (_m >= 0 && _m < lat->n_sites) {
                                        nr_1nn_vacant_at_nn1_down_mm = 0;
                                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                                            if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_1nn_vacant_at_nn1_down_mm++;
                                        }
                                    }
                                }
                                if (nr_1nn_vacant_at_nn1_down_mm == 10) avail_sites_add(as, P_hop_cr__nv1_10__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 11) avail_sites_add(as, P_hop_cr__nv1_11__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 1) avail_sites_add(as, P_hop_cr__nv1_1__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 2) avail_sites_add(as, P_hop_cr__nv1_2__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 3) avail_sites_add(as, P_hop_cr__nv1_3__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 4) avail_sites_add(as, P_hop_cr__nv1_4__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 5) avail_sites_add(as, P_hop_cr__nv1_5__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 6) avail_sites_add(as, P_hop_cr__nv1_6__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 7) avail_sites_add(as, P_hop_cr__nv1_7__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 8) avail_sites_add(as, P_hop_cr__nv1_8__nn1_down_mm__ni, site);
                                if (nr_1nn_vacant_at_nn1_down_mm == 9) avail_sites_add(as, P_hop_cr__nv1_9__nn1_down_mm__ni, site);
                            }
                            break;
                        default: break;
                    }
                }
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
