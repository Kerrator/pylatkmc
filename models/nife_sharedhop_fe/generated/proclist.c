/* proclist.c — GENERATED from nife_sharedhop_fe.kmcspec.toml.
 *
 * DO NOT EDIT. Regenerate from the repo root with `python tools/gen_mapped_hop_model.py models/nife_sharedhop_fe/nife_sharedhop_fe.kmcspec.toml --hop hop_fe=Ni,Fe --dissolver Fe`; NOT pylatkmc-gen.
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
    P_hop_fe__nv1_1__nn1_px__ni,
    P_hop_fe__nv1_1__nn1_mx__ni,
    P_hop_fe__nv1_1__nn1_py__ni,
    P_hop_fe__nv1_1__nn1_my__ni,
    P_hop_fe__nv1_1__nn1_up_pp__ni,
    P_hop_fe__nv1_1__nn1_up_pm__ni,
    P_hop_fe__nv1_1__nn1_up_mp__ni,
    P_hop_fe__nv1_1__nn1_up_mm__ni,
    P_hop_fe__nv1_1__nn1_down_pp__ni,
    P_hop_fe__nv1_1__nn1_down_pm__ni,
    P_hop_fe__nv1_1__nn1_down_mp__ni,
    P_hop_fe__nv1_1__nn1_down_mm__ni,
    P_hop_fe__nv1_2__nn1_px__ni,
    P_hop_fe__nv1_2__nn1_mx__ni,
    P_hop_fe__nv1_2__nn1_py__ni,
    P_hop_fe__nv1_2__nn1_my__ni,
    P_hop_fe__nv1_2__nn1_up_pp__ni,
    P_hop_fe__nv1_2__nn1_up_pm__ni,
    P_hop_fe__nv1_2__nn1_up_mp__ni,
    P_hop_fe__nv1_2__nn1_up_mm__ni,
    P_hop_fe__nv1_2__nn1_down_pp__ni,
    P_hop_fe__nv1_2__nn1_down_pm__ni,
    P_hop_fe__nv1_2__nn1_down_mp__ni,
    P_hop_fe__nv1_2__nn1_down_mm__ni,
    P_hop_fe__nv1_3__nn1_px__ni,
    P_hop_fe__nv1_3__nn1_mx__ni,
    P_hop_fe__nv1_3__nn1_py__ni,
    P_hop_fe__nv1_3__nn1_my__ni,
    P_hop_fe__nv1_3__nn1_up_pp__ni,
    P_hop_fe__nv1_3__nn1_up_pm__ni,
    P_hop_fe__nv1_3__nn1_up_mp__ni,
    P_hop_fe__nv1_3__nn1_up_mm__ni,
    P_hop_fe__nv1_3__nn1_down_pp__ni,
    P_hop_fe__nv1_3__nn1_down_pm__ni,
    P_hop_fe__nv1_3__nn1_down_mp__ni,
    P_hop_fe__nv1_3__nn1_down_mm__ni,
    P_hop_fe__nv1_4__nn1_px__ni,
    P_hop_fe__nv1_4__nn1_mx__ni,
    P_hop_fe__nv1_4__nn1_py__ni,
    P_hop_fe__nv1_4__nn1_my__ni,
    P_hop_fe__nv1_4__nn1_up_pp__ni,
    P_hop_fe__nv1_4__nn1_up_pm__ni,
    P_hop_fe__nv1_4__nn1_up_mp__ni,
    P_hop_fe__nv1_4__nn1_up_mm__ni,
    P_hop_fe__nv1_4__nn1_down_pp__ni,
    P_hop_fe__nv1_4__nn1_down_pm__ni,
    P_hop_fe__nv1_4__nn1_down_mp__ni,
    P_hop_fe__nv1_4__nn1_down_mm__ni,
    P_hop_fe__nv1_5__nn1_px__ni,
    P_hop_fe__nv1_5__nn1_mx__ni,
    P_hop_fe__nv1_5__nn1_py__ni,
    P_hop_fe__nv1_5__nn1_my__ni,
    P_hop_fe__nv1_5__nn1_up_pp__ni,
    P_hop_fe__nv1_5__nn1_up_pm__ni,
    P_hop_fe__nv1_5__nn1_up_mp__ni,
    P_hop_fe__nv1_5__nn1_up_mm__ni,
    P_hop_fe__nv1_5__nn1_down_pp__ni,
    P_hop_fe__nv1_5__nn1_down_pm__ni,
    P_hop_fe__nv1_5__nn1_down_mp__ni,
    P_hop_fe__nv1_5__nn1_down_mm__ni,
    P_hop_fe__nv1_6__nn1_px__ni,
    P_hop_fe__nv1_6__nn1_mx__ni,
    P_hop_fe__nv1_6__nn1_py__ni,
    P_hop_fe__nv1_6__nn1_my__ni,
    P_hop_fe__nv1_6__nn1_up_pp__ni,
    P_hop_fe__nv1_6__nn1_up_pm__ni,
    P_hop_fe__nv1_6__nn1_up_mp__ni,
    P_hop_fe__nv1_6__nn1_up_mm__ni,
    P_hop_fe__nv1_6__nn1_down_pp__ni,
    P_hop_fe__nv1_6__nn1_down_pm__ni,
    P_hop_fe__nv1_6__nn1_down_mp__ni,
    P_hop_fe__nv1_6__nn1_down_mm__ni,
    P_hop_fe__nv1_7__nn1_px__ni,
    P_hop_fe__nv1_7__nn1_mx__ni,
    P_hop_fe__nv1_7__nn1_py__ni,
    P_hop_fe__nv1_7__nn1_my__ni,
    P_hop_fe__nv1_7__nn1_up_pp__ni,
    P_hop_fe__nv1_7__nn1_up_pm__ni,
    P_hop_fe__nv1_7__nn1_up_mp__ni,
    P_hop_fe__nv1_7__nn1_up_mm__ni,
    P_hop_fe__nv1_7__nn1_down_pp__ni,
    P_hop_fe__nv1_7__nn1_down_pm__ni,
    P_hop_fe__nv1_7__nn1_down_mp__ni,
    P_hop_fe__nv1_7__nn1_down_mm__ni,
    P_hop_fe__nv1_8__nn1_px__ni,
    P_hop_fe__nv1_8__nn1_mx__ni,
    P_hop_fe__nv1_8__nn1_py__ni,
    P_hop_fe__nv1_8__nn1_my__ni,
    P_hop_fe__nv1_8__nn1_up_pp__ni,
    P_hop_fe__nv1_8__nn1_up_pm__ni,
    P_hop_fe__nv1_8__nn1_up_mp__ni,
    P_hop_fe__nv1_8__nn1_up_mm__ni,
    P_hop_fe__nv1_8__nn1_down_pp__ni,
    P_hop_fe__nv1_8__nn1_down_pm__ni,
    P_hop_fe__nv1_8__nn1_down_mp__ni,
    P_hop_fe__nv1_8__nn1_down_mm__ni,
    P_hop_fe__nv1_9__nn1_px__ni,
    P_hop_fe__nv1_9__nn1_mx__ni,
    P_hop_fe__nv1_9__nn1_py__ni,
    P_hop_fe__nv1_9__nn1_my__ni,
    P_hop_fe__nv1_9__nn1_up_pp__ni,
    P_hop_fe__nv1_9__nn1_up_pm__ni,
    P_hop_fe__nv1_9__nn1_up_mp__ni,
    P_hop_fe__nv1_9__nn1_up_mm__ni,
    P_hop_fe__nv1_9__nn1_down_pp__ni,
    P_hop_fe__nv1_9__nn1_down_pm__ni,
    P_hop_fe__nv1_9__nn1_down_mp__ni,
    P_hop_fe__nv1_9__nn1_down_mm__ni,
    P_hop_fe__nv1_10__nn1_px__ni,
    P_hop_fe__nv1_10__nn1_mx__ni,
    P_hop_fe__nv1_10__nn1_py__ni,
    P_hop_fe__nv1_10__nn1_my__ni,
    P_hop_fe__nv1_10__nn1_up_pp__ni,
    P_hop_fe__nv1_10__nn1_up_pm__ni,
    P_hop_fe__nv1_10__nn1_up_mp__ni,
    P_hop_fe__nv1_10__nn1_up_mm__ni,
    P_hop_fe__nv1_10__nn1_down_pp__ni,
    P_hop_fe__nv1_10__nn1_down_pm__ni,
    P_hop_fe__nv1_10__nn1_down_mp__ni,
    P_hop_fe__nv1_10__nn1_down_mm__ni,
    P_hop_fe__nv1_11__nn1_px__ni,
    P_hop_fe__nv1_11__nn1_mx__ni,
    P_hop_fe__nv1_11__nn1_py__ni,
    P_hop_fe__nv1_11__nn1_my__ni,
    P_hop_fe__nv1_11__nn1_up_pp__ni,
    P_hop_fe__nv1_11__nn1_up_pm__ni,
    P_hop_fe__nv1_11__nn1_up_mp__ni,
    P_hop_fe__nv1_11__nn1_up_mm__ni,
    P_hop_fe__nv1_11__nn1_down_pp__ni,
    P_hop_fe__nv1_11__nn1_down_pm__ni,
    P_hop_fe__nv1_11__nn1_down_mp__ni,
    P_hop_fe__nv1_11__nn1_down_mm__ni,
    P_hop_fe__nv1_1__nn1_px__fe,
    P_hop_fe__nv1_1__nn1_mx__fe,
    P_hop_fe__nv1_1__nn1_py__fe,
    P_hop_fe__nv1_1__nn1_my__fe,
    P_hop_fe__nv1_1__nn1_up_pp__fe,
    P_hop_fe__nv1_1__nn1_up_pm__fe,
    P_hop_fe__nv1_1__nn1_up_mp__fe,
    P_hop_fe__nv1_1__nn1_up_mm__fe,
    P_hop_fe__nv1_1__nn1_down_pp__fe,
    P_hop_fe__nv1_1__nn1_down_pm__fe,
    P_hop_fe__nv1_1__nn1_down_mp__fe,
    P_hop_fe__nv1_1__nn1_down_mm__fe,
    P_hop_fe__nv1_2__nn1_px__fe,
    P_hop_fe__nv1_2__nn1_mx__fe,
    P_hop_fe__nv1_2__nn1_py__fe,
    P_hop_fe__nv1_2__nn1_my__fe,
    P_hop_fe__nv1_2__nn1_up_pp__fe,
    P_hop_fe__nv1_2__nn1_up_pm__fe,
    P_hop_fe__nv1_2__nn1_up_mp__fe,
    P_hop_fe__nv1_2__nn1_up_mm__fe,
    P_hop_fe__nv1_2__nn1_down_pp__fe,
    P_hop_fe__nv1_2__nn1_down_pm__fe,
    P_hop_fe__nv1_2__nn1_down_mp__fe,
    P_hop_fe__nv1_2__nn1_down_mm__fe,
    P_hop_fe__nv1_3__nn1_px__fe,
    P_hop_fe__nv1_3__nn1_mx__fe,
    P_hop_fe__nv1_3__nn1_py__fe,
    P_hop_fe__nv1_3__nn1_my__fe,
    P_hop_fe__nv1_3__nn1_up_pp__fe,
    P_hop_fe__nv1_3__nn1_up_pm__fe,
    P_hop_fe__nv1_3__nn1_up_mp__fe,
    P_hop_fe__nv1_3__nn1_up_mm__fe,
    P_hop_fe__nv1_3__nn1_down_pp__fe,
    P_hop_fe__nv1_3__nn1_down_pm__fe,
    P_hop_fe__nv1_3__nn1_down_mp__fe,
    P_hop_fe__nv1_3__nn1_down_mm__fe,
    P_hop_fe__nv1_4__nn1_px__fe,
    P_hop_fe__nv1_4__nn1_mx__fe,
    P_hop_fe__nv1_4__nn1_py__fe,
    P_hop_fe__nv1_4__nn1_my__fe,
    P_hop_fe__nv1_4__nn1_up_pp__fe,
    P_hop_fe__nv1_4__nn1_up_pm__fe,
    P_hop_fe__nv1_4__nn1_up_mp__fe,
    P_hop_fe__nv1_4__nn1_up_mm__fe,
    P_hop_fe__nv1_4__nn1_down_pp__fe,
    P_hop_fe__nv1_4__nn1_down_pm__fe,
    P_hop_fe__nv1_4__nn1_down_mp__fe,
    P_hop_fe__nv1_4__nn1_down_mm__fe,
    P_hop_fe__nv1_5__nn1_px__fe,
    P_hop_fe__nv1_5__nn1_mx__fe,
    P_hop_fe__nv1_5__nn1_py__fe,
    P_hop_fe__nv1_5__nn1_my__fe,
    P_hop_fe__nv1_5__nn1_up_pp__fe,
    P_hop_fe__nv1_5__nn1_up_pm__fe,
    P_hop_fe__nv1_5__nn1_up_mp__fe,
    P_hop_fe__nv1_5__nn1_up_mm__fe,
    P_hop_fe__nv1_5__nn1_down_pp__fe,
    P_hop_fe__nv1_5__nn1_down_pm__fe,
    P_hop_fe__nv1_5__nn1_down_mp__fe,
    P_hop_fe__nv1_5__nn1_down_mm__fe,
    P_hop_fe__nv1_6__nn1_px__fe,
    P_hop_fe__nv1_6__nn1_mx__fe,
    P_hop_fe__nv1_6__nn1_py__fe,
    P_hop_fe__nv1_6__nn1_my__fe,
    P_hop_fe__nv1_6__nn1_up_pp__fe,
    P_hop_fe__nv1_6__nn1_up_pm__fe,
    P_hop_fe__nv1_6__nn1_up_mp__fe,
    P_hop_fe__nv1_6__nn1_up_mm__fe,
    P_hop_fe__nv1_6__nn1_down_pp__fe,
    P_hop_fe__nv1_6__nn1_down_pm__fe,
    P_hop_fe__nv1_6__nn1_down_mp__fe,
    P_hop_fe__nv1_6__nn1_down_mm__fe,
    P_hop_fe__nv1_7__nn1_px__fe,
    P_hop_fe__nv1_7__nn1_mx__fe,
    P_hop_fe__nv1_7__nn1_py__fe,
    P_hop_fe__nv1_7__nn1_my__fe,
    P_hop_fe__nv1_7__nn1_up_pp__fe,
    P_hop_fe__nv1_7__nn1_up_pm__fe,
    P_hop_fe__nv1_7__nn1_up_mp__fe,
    P_hop_fe__nv1_7__nn1_up_mm__fe,
    P_hop_fe__nv1_7__nn1_down_pp__fe,
    P_hop_fe__nv1_7__nn1_down_pm__fe,
    P_hop_fe__nv1_7__nn1_down_mp__fe,
    P_hop_fe__nv1_7__nn1_down_mm__fe,
    P_hop_fe__nv1_8__nn1_px__fe,
    P_hop_fe__nv1_8__nn1_mx__fe,
    P_hop_fe__nv1_8__nn1_py__fe,
    P_hop_fe__nv1_8__nn1_my__fe,
    P_hop_fe__nv1_8__nn1_up_pp__fe,
    P_hop_fe__nv1_8__nn1_up_pm__fe,
    P_hop_fe__nv1_8__nn1_up_mp__fe,
    P_hop_fe__nv1_8__nn1_up_mm__fe,
    P_hop_fe__nv1_8__nn1_down_pp__fe,
    P_hop_fe__nv1_8__nn1_down_pm__fe,
    P_hop_fe__nv1_8__nn1_down_mp__fe,
    P_hop_fe__nv1_8__nn1_down_mm__fe,
    P_hop_fe__nv1_9__nn1_px__fe,
    P_hop_fe__nv1_9__nn1_mx__fe,
    P_hop_fe__nv1_9__nn1_py__fe,
    P_hop_fe__nv1_9__nn1_my__fe,
    P_hop_fe__nv1_9__nn1_up_pp__fe,
    P_hop_fe__nv1_9__nn1_up_pm__fe,
    P_hop_fe__nv1_9__nn1_up_mp__fe,
    P_hop_fe__nv1_9__nn1_up_mm__fe,
    P_hop_fe__nv1_9__nn1_down_pp__fe,
    P_hop_fe__nv1_9__nn1_down_pm__fe,
    P_hop_fe__nv1_9__nn1_down_mp__fe,
    P_hop_fe__nv1_9__nn1_down_mm__fe,
    P_hop_fe__nv1_10__nn1_px__fe,
    P_hop_fe__nv1_10__nn1_mx__fe,
    P_hop_fe__nv1_10__nn1_py__fe,
    P_hop_fe__nv1_10__nn1_my__fe,
    P_hop_fe__nv1_10__nn1_up_pp__fe,
    P_hop_fe__nv1_10__nn1_up_pm__fe,
    P_hop_fe__nv1_10__nn1_up_mp__fe,
    P_hop_fe__nv1_10__nn1_up_mm__fe,
    P_hop_fe__nv1_10__nn1_down_pp__fe,
    P_hop_fe__nv1_10__nn1_down_pm__fe,
    P_hop_fe__nv1_10__nn1_down_mp__fe,
    P_hop_fe__nv1_10__nn1_down_mm__fe,
    P_hop_fe__nv1_11__nn1_px__fe,
    P_hop_fe__nv1_11__nn1_mx__fe,
    P_hop_fe__nv1_11__nn1_py__fe,
    P_hop_fe__nv1_11__nn1_my__fe,
    P_hop_fe__nv1_11__nn1_up_pp__fe,
    P_hop_fe__nv1_11__nn1_up_pm__fe,
    P_hop_fe__nv1_11__nn1_up_mp__fe,
    P_hop_fe__nv1_11__nn1_up_mm__fe,
    P_hop_fe__nv1_11__nn1_down_pp__fe,
    P_hop_fe__nv1_11__nn1_down_pm__fe,
    P_hop_fe__nv1_11__nn1_down_mp__fe,
    P_hop_fe__nv1_11__nn1_down_mm__fe,
    P_dissolution__fe__ni1,
    P_dissolution__fe__fe1,
    P_dissolution__fe__ni2,
    P_dissolution__fe__ni1_fe1,
    P_dissolution__fe__fe2,
    P_dissolution__fe__ni3,
    P_dissolution__fe__ni2_fe1,
    P_dissolution__fe__ni1_fe2,
    P_dissolution__fe__fe3,
    P_dissolution__fe__ni4,
    P_dissolution__fe__ni3_fe1,
    P_dissolution__fe__ni2_fe2,
    P_dissolution__fe__ni1_fe3,
    P_dissolution__fe__fe4,
    P_dissolution__fe__ni5,
    P_dissolution__fe__ni4_fe1,
    P_dissolution__fe__ni3_fe2,
    P_dissolution__fe__ni2_fe3,
    P_dissolution__fe__ni1_fe4,
    P_dissolution__fe__fe5,
    P_dissolution__fe__ni6,
    P_dissolution__fe__ni5_fe1,
    P_dissolution__fe__ni4_fe2,
    P_dissolution__fe__ni3_fe3,
    P_dissolution__fe__ni2_fe4,
    P_dissolution__fe__ni1_fe5,
    P_dissolution__fe__fe6,
    P_dissolution__fe__ni7,
    P_dissolution__fe__ni6_fe1,
    P_dissolution__fe__ni5_fe2,
    P_dissolution__fe__ni4_fe3,
    P_dissolution__fe__ni3_fe4,
    P_dissolution__fe__ni2_fe5,
    P_dissolution__fe__ni1_fe6,
    P_dissolution__fe__fe7,
    P_dissolution__fe__ni8,
    P_dissolution__fe__ni7_fe1,
    P_dissolution__fe__ni6_fe2,
    P_dissolution__fe__ni5_fe3,
    P_dissolution__fe__ni4_fe4,
    P_dissolution__fe__ni3_fe5,
    P_dissolution__fe__ni2_fe6,
    P_dissolution__fe__ni1_fe7,
    P_dissolution__fe__fe8,
    P_dissolution__fe__ni9,
    P_dissolution__fe__ni8_fe1,
    P_dissolution__fe__ni7_fe2,
    P_dissolution__fe__ni6_fe3,
    P_dissolution__fe__ni5_fe4,
    P_dissolution__fe__ni4_fe5,
    P_dissolution__fe__ni3_fe6,
    P_dissolution__fe__ni2_fe7,
    P_dissolution__fe__ni1_fe8,
    P_dissolution__fe__fe9,
    N_PROCS
};

typedef struct { double prefactor_Hz; double Ea_eV; int32_t is_electrochemical; int32_t _pad; } RateConst;
_Static_assert(sizeof(RateConst) == 24, "RateConst layout drift vs proclist.h");
static const RateConst rate_table[N_PROCS] = {
    [P_hop_fe__nv1_1__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_px__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_mx__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_py__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_my__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_pp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_pm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_mp__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_mm__ni] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_1__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.489720, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_2__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 2.182210, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_3__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.874700, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_4__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.567190, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_5__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 1.259680, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_6__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.952170, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_7__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.644660, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_8__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.337150, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_9__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.029640, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_10__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_px__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_mx__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_py__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_my__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_up_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_pp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_pm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_mp__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_hop_fe__nv1_11__nn1_down_mm__fe] = { .prefactor_Hz = 1.0000000000e+13, .Ea_eV = 0.000000, .is_electrochemical = 0, ._pad = 0 },
    [P_dissolution__fe__ni1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.363570, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.333880, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.727140, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.697450, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 0.667760, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.090710, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.061020, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.031330, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.001640, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.454280, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni3_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.424590, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2_fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.394900, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.365210, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.335520, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.817850, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni4_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.788160, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni3_fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.758470, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2_fe3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.728780, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.699090, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 1.669400, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.181420, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni5_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.151730, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni4_fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.122040, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni3_fe3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.092350, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2_fe4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.062660, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.032970, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.003280, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.544990, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni6_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.515300, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni5_fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.485610, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni4_fe3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.455920, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni3_fe4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.426230, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2_fe5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.396540, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.366850, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.337160, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni8] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.908560, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni7_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.878870, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni6_fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.849180, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni5_fe3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.819490, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni4_fe4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.789800, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni3_fe5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.760110, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2_fe6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.730420, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.700730, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe8] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 2.671040, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni9] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.272130, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni8_fe1] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.242440, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni7_fe2] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.212750, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni6_fe3] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.183060, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni5_fe4] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.153370, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni4_fe5] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.123680, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni3_fe6] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.093990, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni2_fe7] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.064300, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__ni1_fe8] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.034610, .is_electrochemical = 1, ._pad = 0 },
    [P_dissolution__fe__fe9] = { .prefactor_Hz = 1.0000000000e+04, .Ea_eV = 3.004920, .is_electrochemical = 1, ._pad = 0 },
};

typedef struct { int v_origin; int v_dest; } HopOutcome;
typedef HopOutcome (*ApplyFn)(State *st, const Lattice *lat, int site);

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_px__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_mx__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_py__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_my__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_pp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_pm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_mp__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_mm__ni(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_NI, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_1__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_2__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_3__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_4__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_5__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_6__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_7__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_8__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_9__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_10__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_px__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_mx__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_py__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_my__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_up_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_pp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_pm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_mp__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_hop_fe__nv1_11__nn1_down_mm__fe(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[2] = {
        { .site = site, .before = SP_VACANT, .after = SP_FE },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM], .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){ .v_origin = acts[0].site, .v_dest = acts[1].site };
}

static HopOutcome apply_actions_dissolution__fe__ni1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni3_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2_fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni4_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni3_fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2_fe3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni5_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni4_fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni3_fe3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2_fe4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni6_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni5_fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni4_fe3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni3_fe4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2_fe5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni8(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni7_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni6_fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni5_fe3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni4_fe4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni3_fe5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2_fe6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe8(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni9(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni8_fe1(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni7_fe2(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni6_fe3(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni5_fe4(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni4_fe5(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni3_fe6(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni2_fe7(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__ni1_fe8(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static HopOutcome apply_actions_dissolution__fe__fe9(State *st, const Lattice *lat, int site) {
    (void)lat;
    StateAction acts[1] = {
        { .site = site, .before = SP_FE, .after = SP_VACANT },
    };
    (void)state_apply_actions(st, acts, 1, SP_VACANT);
    return (HopOutcome){ .v_origin = -1, .v_dest = -1 };
}

static const ApplyFn apply_table[N_PROCS] = {
    [P_hop_fe__nv1_1__nn1_px__ni] = apply_actions_hop_fe__nv1_1__nn1_px__ni,
    [P_hop_fe__nv1_1__nn1_mx__ni] = apply_actions_hop_fe__nv1_1__nn1_mx__ni,
    [P_hop_fe__nv1_1__nn1_py__ni] = apply_actions_hop_fe__nv1_1__nn1_py__ni,
    [P_hop_fe__nv1_1__nn1_my__ni] = apply_actions_hop_fe__nv1_1__nn1_my__ni,
    [P_hop_fe__nv1_1__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_1__nn1_up_pp__ni,
    [P_hop_fe__nv1_1__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_1__nn1_up_pm__ni,
    [P_hop_fe__nv1_1__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_1__nn1_up_mp__ni,
    [P_hop_fe__nv1_1__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_1__nn1_up_mm__ni,
    [P_hop_fe__nv1_1__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_1__nn1_down_pp__ni,
    [P_hop_fe__nv1_1__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_1__nn1_down_pm__ni,
    [P_hop_fe__nv1_1__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_1__nn1_down_mp__ni,
    [P_hop_fe__nv1_1__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_1__nn1_down_mm__ni,
    [P_hop_fe__nv1_2__nn1_px__ni] = apply_actions_hop_fe__nv1_2__nn1_px__ni,
    [P_hop_fe__nv1_2__nn1_mx__ni] = apply_actions_hop_fe__nv1_2__nn1_mx__ni,
    [P_hop_fe__nv1_2__nn1_py__ni] = apply_actions_hop_fe__nv1_2__nn1_py__ni,
    [P_hop_fe__nv1_2__nn1_my__ni] = apply_actions_hop_fe__nv1_2__nn1_my__ni,
    [P_hop_fe__nv1_2__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_2__nn1_up_pp__ni,
    [P_hop_fe__nv1_2__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_2__nn1_up_pm__ni,
    [P_hop_fe__nv1_2__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_2__nn1_up_mp__ni,
    [P_hop_fe__nv1_2__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_2__nn1_up_mm__ni,
    [P_hop_fe__nv1_2__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_2__nn1_down_pp__ni,
    [P_hop_fe__nv1_2__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_2__nn1_down_pm__ni,
    [P_hop_fe__nv1_2__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_2__nn1_down_mp__ni,
    [P_hop_fe__nv1_2__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_2__nn1_down_mm__ni,
    [P_hop_fe__nv1_3__nn1_px__ni] = apply_actions_hop_fe__nv1_3__nn1_px__ni,
    [P_hop_fe__nv1_3__nn1_mx__ni] = apply_actions_hop_fe__nv1_3__nn1_mx__ni,
    [P_hop_fe__nv1_3__nn1_py__ni] = apply_actions_hop_fe__nv1_3__nn1_py__ni,
    [P_hop_fe__nv1_3__nn1_my__ni] = apply_actions_hop_fe__nv1_3__nn1_my__ni,
    [P_hop_fe__nv1_3__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_3__nn1_up_pp__ni,
    [P_hop_fe__nv1_3__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_3__nn1_up_pm__ni,
    [P_hop_fe__nv1_3__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_3__nn1_up_mp__ni,
    [P_hop_fe__nv1_3__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_3__nn1_up_mm__ni,
    [P_hop_fe__nv1_3__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_3__nn1_down_pp__ni,
    [P_hop_fe__nv1_3__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_3__nn1_down_pm__ni,
    [P_hop_fe__nv1_3__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_3__nn1_down_mp__ni,
    [P_hop_fe__nv1_3__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_3__nn1_down_mm__ni,
    [P_hop_fe__nv1_4__nn1_px__ni] = apply_actions_hop_fe__nv1_4__nn1_px__ni,
    [P_hop_fe__nv1_4__nn1_mx__ni] = apply_actions_hop_fe__nv1_4__nn1_mx__ni,
    [P_hop_fe__nv1_4__nn1_py__ni] = apply_actions_hop_fe__nv1_4__nn1_py__ni,
    [P_hop_fe__nv1_4__nn1_my__ni] = apply_actions_hop_fe__nv1_4__nn1_my__ni,
    [P_hop_fe__nv1_4__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_4__nn1_up_pp__ni,
    [P_hop_fe__nv1_4__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_4__nn1_up_pm__ni,
    [P_hop_fe__nv1_4__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_4__nn1_up_mp__ni,
    [P_hop_fe__nv1_4__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_4__nn1_up_mm__ni,
    [P_hop_fe__nv1_4__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_4__nn1_down_pp__ni,
    [P_hop_fe__nv1_4__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_4__nn1_down_pm__ni,
    [P_hop_fe__nv1_4__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_4__nn1_down_mp__ni,
    [P_hop_fe__nv1_4__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_4__nn1_down_mm__ni,
    [P_hop_fe__nv1_5__nn1_px__ni] = apply_actions_hop_fe__nv1_5__nn1_px__ni,
    [P_hop_fe__nv1_5__nn1_mx__ni] = apply_actions_hop_fe__nv1_5__nn1_mx__ni,
    [P_hop_fe__nv1_5__nn1_py__ni] = apply_actions_hop_fe__nv1_5__nn1_py__ni,
    [P_hop_fe__nv1_5__nn1_my__ni] = apply_actions_hop_fe__nv1_5__nn1_my__ni,
    [P_hop_fe__nv1_5__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_5__nn1_up_pp__ni,
    [P_hop_fe__nv1_5__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_5__nn1_up_pm__ni,
    [P_hop_fe__nv1_5__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_5__nn1_up_mp__ni,
    [P_hop_fe__nv1_5__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_5__nn1_up_mm__ni,
    [P_hop_fe__nv1_5__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_5__nn1_down_pp__ni,
    [P_hop_fe__nv1_5__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_5__nn1_down_pm__ni,
    [P_hop_fe__nv1_5__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_5__nn1_down_mp__ni,
    [P_hop_fe__nv1_5__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_5__nn1_down_mm__ni,
    [P_hop_fe__nv1_6__nn1_px__ni] = apply_actions_hop_fe__nv1_6__nn1_px__ni,
    [P_hop_fe__nv1_6__nn1_mx__ni] = apply_actions_hop_fe__nv1_6__nn1_mx__ni,
    [P_hop_fe__nv1_6__nn1_py__ni] = apply_actions_hop_fe__nv1_6__nn1_py__ni,
    [P_hop_fe__nv1_6__nn1_my__ni] = apply_actions_hop_fe__nv1_6__nn1_my__ni,
    [P_hop_fe__nv1_6__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_6__nn1_up_pp__ni,
    [P_hop_fe__nv1_6__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_6__nn1_up_pm__ni,
    [P_hop_fe__nv1_6__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_6__nn1_up_mp__ni,
    [P_hop_fe__nv1_6__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_6__nn1_up_mm__ni,
    [P_hop_fe__nv1_6__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_6__nn1_down_pp__ni,
    [P_hop_fe__nv1_6__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_6__nn1_down_pm__ni,
    [P_hop_fe__nv1_6__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_6__nn1_down_mp__ni,
    [P_hop_fe__nv1_6__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_6__nn1_down_mm__ni,
    [P_hop_fe__nv1_7__nn1_px__ni] = apply_actions_hop_fe__nv1_7__nn1_px__ni,
    [P_hop_fe__nv1_7__nn1_mx__ni] = apply_actions_hop_fe__nv1_7__nn1_mx__ni,
    [P_hop_fe__nv1_7__nn1_py__ni] = apply_actions_hop_fe__nv1_7__nn1_py__ni,
    [P_hop_fe__nv1_7__nn1_my__ni] = apply_actions_hop_fe__nv1_7__nn1_my__ni,
    [P_hop_fe__nv1_7__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_7__nn1_up_pp__ni,
    [P_hop_fe__nv1_7__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_7__nn1_up_pm__ni,
    [P_hop_fe__nv1_7__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_7__nn1_up_mp__ni,
    [P_hop_fe__nv1_7__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_7__nn1_up_mm__ni,
    [P_hop_fe__nv1_7__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_7__nn1_down_pp__ni,
    [P_hop_fe__nv1_7__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_7__nn1_down_pm__ni,
    [P_hop_fe__nv1_7__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_7__nn1_down_mp__ni,
    [P_hop_fe__nv1_7__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_7__nn1_down_mm__ni,
    [P_hop_fe__nv1_8__nn1_px__ni] = apply_actions_hop_fe__nv1_8__nn1_px__ni,
    [P_hop_fe__nv1_8__nn1_mx__ni] = apply_actions_hop_fe__nv1_8__nn1_mx__ni,
    [P_hop_fe__nv1_8__nn1_py__ni] = apply_actions_hop_fe__nv1_8__nn1_py__ni,
    [P_hop_fe__nv1_8__nn1_my__ni] = apply_actions_hop_fe__nv1_8__nn1_my__ni,
    [P_hop_fe__nv1_8__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_8__nn1_up_pp__ni,
    [P_hop_fe__nv1_8__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_8__nn1_up_pm__ni,
    [P_hop_fe__nv1_8__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_8__nn1_up_mp__ni,
    [P_hop_fe__nv1_8__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_8__nn1_up_mm__ni,
    [P_hop_fe__nv1_8__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_8__nn1_down_pp__ni,
    [P_hop_fe__nv1_8__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_8__nn1_down_pm__ni,
    [P_hop_fe__nv1_8__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_8__nn1_down_mp__ni,
    [P_hop_fe__nv1_8__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_8__nn1_down_mm__ni,
    [P_hop_fe__nv1_9__nn1_px__ni] = apply_actions_hop_fe__nv1_9__nn1_px__ni,
    [P_hop_fe__nv1_9__nn1_mx__ni] = apply_actions_hop_fe__nv1_9__nn1_mx__ni,
    [P_hop_fe__nv1_9__nn1_py__ni] = apply_actions_hop_fe__nv1_9__nn1_py__ni,
    [P_hop_fe__nv1_9__nn1_my__ni] = apply_actions_hop_fe__nv1_9__nn1_my__ni,
    [P_hop_fe__nv1_9__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_9__nn1_up_pp__ni,
    [P_hop_fe__nv1_9__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_9__nn1_up_pm__ni,
    [P_hop_fe__nv1_9__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_9__nn1_up_mp__ni,
    [P_hop_fe__nv1_9__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_9__nn1_up_mm__ni,
    [P_hop_fe__nv1_9__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_9__nn1_down_pp__ni,
    [P_hop_fe__nv1_9__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_9__nn1_down_pm__ni,
    [P_hop_fe__nv1_9__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_9__nn1_down_mp__ni,
    [P_hop_fe__nv1_9__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_9__nn1_down_mm__ni,
    [P_hop_fe__nv1_10__nn1_px__ni] = apply_actions_hop_fe__nv1_10__nn1_px__ni,
    [P_hop_fe__nv1_10__nn1_mx__ni] = apply_actions_hop_fe__nv1_10__nn1_mx__ni,
    [P_hop_fe__nv1_10__nn1_py__ni] = apply_actions_hop_fe__nv1_10__nn1_py__ni,
    [P_hop_fe__nv1_10__nn1_my__ni] = apply_actions_hop_fe__nv1_10__nn1_my__ni,
    [P_hop_fe__nv1_10__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_10__nn1_up_pp__ni,
    [P_hop_fe__nv1_10__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_10__nn1_up_pm__ni,
    [P_hop_fe__nv1_10__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_10__nn1_up_mp__ni,
    [P_hop_fe__nv1_10__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_10__nn1_up_mm__ni,
    [P_hop_fe__nv1_10__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_10__nn1_down_pp__ni,
    [P_hop_fe__nv1_10__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_10__nn1_down_pm__ni,
    [P_hop_fe__nv1_10__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_10__nn1_down_mp__ni,
    [P_hop_fe__nv1_10__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_10__nn1_down_mm__ni,
    [P_hop_fe__nv1_11__nn1_px__ni] = apply_actions_hop_fe__nv1_11__nn1_px__ni,
    [P_hop_fe__nv1_11__nn1_mx__ni] = apply_actions_hop_fe__nv1_11__nn1_mx__ni,
    [P_hop_fe__nv1_11__nn1_py__ni] = apply_actions_hop_fe__nv1_11__nn1_py__ni,
    [P_hop_fe__nv1_11__nn1_my__ni] = apply_actions_hop_fe__nv1_11__nn1_my__ni,
    [P_hop_fe__nv1_11__nn1_up_pp__ni] = apply_actions_hop_fe__nv1_11__nn1_up_pp__ni,
    [P_hop_fe__nv1_11__nn1_up_pm__ni] = apply_actions_hop_fe__nv1_11__nn1_up_pm__ni,
    [P_hop_fe__nv1_11__nn1_up_mp__ni] = apply_actions_hop_fe__nv1_11__nn1_up_mp__ni,
    [P_hop_fe__nv1_11__nn1_up_mm__ni] = apply_actions_hop_fe__nv1_11__nn1_up_mm__ni,
    [P_hop_fe__nv1_11__nn1_down_pp__ni] = apply_actions_hop_fe__nv1_11__nn1_down_pp__ni,
    [P_hop_fe__nv1_11__nn1_down_pm__ni] = apply_actions_hop_fe__nv1_11__nn1_down_pm__ni,
    [P_hop_fe__nv1_11__nn1_down_mp__ni] = apply_actions_hop_fe__nv1_11__nn1_down_mp__ni,
    [P_hop_fe__nv1_11__nn1_down_mm__ni] = apply_actions_hop_fe__nv1_11__nn1_down_mm__ni,
    [P_hop_fe__nv1_1__nn1_px__fe] = apply_actions_hop_fe__nv1_1__nn1_px__fe,
    [P_hop_fe__nv1_1__nn1_mx__fe] = apply_actions_hop_fe__nv1_1__nn1_mx__fe,
    [P_hop_fe__nv1_1__nn1_py__fe] = apply_actions_hop_fe__nv1_1__nn1_py__fe,
    [P_hop_fe__nv1_1__nn1_my__fe] = apply_actions_hop_fe__nv1_1__nn1_my__fe,
    [P_hop_fe__nv1_1__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_1__nn1_up_pp__fe,
    [P_hop_fe__nv1_1__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_1__nn1_up_pm__fe,
    [P_hop_fe__nv1_1__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_1__nn1_up_mp__fe,
    [P_hop_fe__nv1_1__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_1__nn1_up_mm__fe,
    [P_hop_fe__nv1_1__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_1__nn1_down_pp__fe,
    [P_hop_fe__nv1_1__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_1__nn1_down_pm__fe,
    [P_hop_fe__nv1_1__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_1__nn1_down_mp__fe,
    [P_hop_fe__nv1_1__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_1__nn1_down_mm__fe,
    [P_hop_fe__nv1_2__nn1_px__fe] = apply_actions_hop_fe__nv1_2__nn1_px__fe,
    [P_hop_fe__nv1_2__nn1_mx__fe] = apply_actions_hop_fe__nv1_2__nn1_mx__fe,
    [P_hop_fe__nv1_2__nn1_py__fe] = apply_actions_hop_fe__nv1_2__nn1_py__fe,
    [P_hop_fe__nv1_2__nn1_my__fe] = apply_actions_hop_fe__nv1_2__nn1_my__fe,
    [P_hop_fe__nv1_2__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_2__nn1_up_pp__fe,
    [P_hop_fe__nv1_2__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_2__nn1_up_pm__fe,
    [P_hop_fe__nv1_2__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_2__nn1_up_mp__fe,
    [P_hop_fe__nv1_2__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_2__nn1_up_mm__fe,
    [P_hop_fe__nv1_2__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_2__nn1_down_pp__fe,
    [P_hop_fe__nv1_2__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_2__nn1_down_pm__fe,
    [P_hop_fe__nv1_2__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_2__nn1_down_mp__fe,
    [P_hop_fe__nv1_2__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_2__nn1_down_mm__fe,
    [P_hop_fe__nv1_3__nn1_px__fe] = apply_actions_hop_fe__nv1_3__nn1_px__fe,
    [P_hop_fe__nv1_3__nn1_mx__fe] = apply_actions_hop_fe__nv1_3__nn1_mx__fe,
    [P_hop_fe__nv1_3__nn1_py__fe] = apply_actions_hop_fe__nv1_3__nn1_py__fe,
    [P_hop_fe__nv1_3__nn1_my__fe] = apply_actions_hop_fe__nv1_3__nn1_my__fe,
    [P_hop_fe__nv1_3__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_3__nn1_up_pp__fe,
    [P_hop_fe__nv1_3__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_3__nn1_up_pm__fe,
    [P_hop_fe__nv1_3__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_3__nn1_up_mp__fe,
    [P_hop_fe__nv1_3__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_3__nn1_up_mm__fe,
    [P_hop_fe__nv1_3__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_3__nn1_down_pp__fe,
    [P_hop_fe__nv1_3__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_3__nn1_down_pm__fe,
    [P_hop_fe__nv1_3__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_3__nn1_down_mp__fe,
    [P_hop_fe__nv1_3__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_3__nn1_down_mm__fe,
    [P_hop_fe__nv1_4__nn1_px__fe] = apply_actions_hop_fe__nv1_4__nn1_px__fe,
    [P_hop_fe__nv1_4__nn1_mx__fe] = apply_actions_hop_fe__nv1_4__nn1_mx__fe,
    [P_hop_fe__nv1_4__nn1_py__fe] = apply_actions_hop_fe__nv1_4__nn1_py__fe,
    [P_hop_fe__nv1_4__nn1_my__fe] = apply_actions_hop_fe__nv1_4__nn1_my__fe,
    [P_hop_fe__nv1_4__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_4__nn1_up_pp__fe,
    [P_hop_fe__nv1_4__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_4__nn1_up_pm__fe,
    [P_hop_fe__nv1_4__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_4__nn1_up_mp__fe,
    [P_hop_fe__nv1_4__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_4__nn1_up_mm__fe,
    [P_hop_fe__nv1_4__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_4__nn1_down_pp__fe,
    [P_hop_fe__nv1_4__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_4__nn1_down_pm__fe,
    [P_hop_fe__nv1_4__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_4__nn1_down_mp__fe,
    [P_hop_fe__nv1_4__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_4__nn1_down_mm__fe,
    [P_hop_fe__nv1_5__nn1_px__fe] = apply_actions_hop_fe__nv1_5__nn1_px__fe,
    [P_hop_fe__nv1_5__nn1_mx__fe] = apply_actions_hop_fe__nv1_5__nn1_mx__fe,
    [P_hop_fe__nv1_5__nn1_py__fe] = apply_actions_hop_fe__nv1_5__nn1_py__fe,
    [P_hop_fe__nv1_5__nn1_my__fe] = apply_actions_hop_fe__nv1_5__nn1_my__fe,
    [P_hop_fe__nv1_5__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_5__nn1_up_pp__fe,
    [P_hop_fe__nv1_5__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_5__nn1_up_pm__fe,
    [P_hop_fe__nv1_5__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_5__nn1_up_mp__fe,
    [P_hop_fe__nv1_5__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_5__nn1_up_mm__fe,
    [P_hop_fe__nv1_5__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_5__nn1_down_pp__fe,
    [P_hop_fe__nv1_5__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_5__nn1_down_pm__fe,
    [P_hop_fe__nv1_5__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_5__nn1_down_mp__fe,
    [P_hop_fe__nv1_5__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_5__nn1_down_mm__fe,
    [P_hop_fe__nv1_6__nn1_px__fe] = apply_actions_hop_fe__nv1_6__nn1_px__fe,
    [P_hop_fe__nv1_6__nn1_mx__fe] = apply_actions_hop_fe__nv1_6__nn1_mx__fe,
    [P_hop_fe__nv1_6__nn1_py__fe] = apply_actions_hop_fe__nv1_6__nn1_py__fe,
    [P_hop_fe__nv1_6__nn1_my__fe] = apply_actions_hop_fe__nv1_6__nn1_my__fe,
    [P_hop_fe__nv1_6__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_6__nn1_up_pp__fe,
    [P_hop_fe__nv1_6__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_6__nn1_up_pm__fe,
    [P_hop_fe__nv1_6__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_6__nn1_up_mp__fe,
    [P_hop_fe__nv1_6__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_6__nn1_up_mm__fe,
    [P_hop_fe__nv1_6__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_6__nn1_down_pp__fe,
    [P_hop_fe__nv1_6__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_6__nn1_down_pm__fe,
    [P_hop_fe__nv1_6__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_6__nn1_down_mp__fe,
    [P_hop_fe__nv1_6__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_6__nn1_down_mm__fe,
    [P_hop_fe__nv1_7__nn1_px__fe] = apply_actions_hop_fe__nv1_7__nn1_px__fe,
    [P_hop_fe__nv1_7__nn1_mx__fe] = apply_actions_hop_fe__nv1_7__nn1_mx__fe,
    [P_hop_fe__nv1_7__nn1_py__fe] = apply_actions_hop_fe__nv1_7__nn1_py__fe,
    [P_hop_fe__nv1_7__nn1_my__fe] = apply_actions_hop_fe__nv1_7__nn1_my__fe,
    [P_hop_fe__nv1_7__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_7__nn1_up_pp__fe,
    [P_hop_fe__nv1_7__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_7__nn1_up_pm__fe,
    [P_hop_fe__nv1_7__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_7__nn1_up_mp__fe,
    [P_hop_fe__nv1_7__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_7__nn1_up_mm__fe,
    [P_hop_fe__nv1_7__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_7__nn1_down_pp__fe,
    [P_hop_fe__nv1_7__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_7__nn1_down_pm__fe,
    [P_hop_fe__nv1_7__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_7__nn1_down_mp__fe,
    [P_hop_fe__nv1_7__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_7__nn1_down_mm__fe,
    [P_hop_fe__nv1_8__nn1_px__fe] = apply_actions_hop_fe__nv1_8__nn1_px__fe,
    [P_hop_fe__nv1_8__nn1_mx__fe] = apply_actions_hop_fe__nv1_8__nn1_mx__fe,
    [P_hop_fe__nv1_8__nn1_py__fe] = apply_actions_hop_fe__nv1_8__nn1_py__fe,
    [P_hop_fe__nv1_8__nn1_my__fe] = apply_actions_hop_fe__nv1_8__nn1_my__fe,
    [P_hop_fe__nv1_8__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_8__nn1_up_pp__fe,
    [P_hop_fe__nv1_8__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_8__nn1_up_pm__fe,
    [P_hop_fe__nv1_8__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_8__nn1_up_mp__fe,
    [P_hop_fe__nv1_8__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_8__nn1_up_mm__fe,
    [P_hop_fe__nv1_8__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_8__nn1_down_pp__fe,
    [P_hop_fe__nv1_8__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_8__nn1_down_pm__fe,
    [P_hop_fe__nv1_8__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_8__nn1_down_mp__fe,
    [P_hop_fe__nv1_8__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_8__nn1_down_mm__fe,
    [P_hop_fe__nv1_9__nn1_px__fe] = apply_actions_hop_fe__nv1_9__nn1_px__fe,
    [P_hop_fe__nv1_9__nn1_mx__fe] = apply_actions_hop_fe__nv1_9__nn1_mx__fe,
    [P_hop_fe__nv1_9__nn1_py__fe] = apply_actions_hop_fe__nv1_9__nn1_py__fe,
    [P_hop_fe__nv1_9__nn1_my__fe] = apply_actions_hop_fe__nv1_9__nn1_my__fe,
    [P_hop_fe__nv1_9__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_9__nn1_up_pp__fe,
    [P_hop_fe__nv1_9__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_9__nn1_up_pm__fe,
    [P_hop_fe__nv1_9__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_9__nn1_up_mp__fe,
    [P_hop_fe__nv1_9__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_9__nn1_up_mm__fe,
    [P_hop_fe__nv1_9__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_9__nn1_down_pp__fe,
    [P_hop_fe__nv1_9__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_9__nn1_down_pm__fe,
    [P_hop_fe__nv1_9__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_9__nn1_down_mp__fe,
    [P_hop_fe__nv1_9__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_9__nn1_down_mm__fe,
    [P_hop_fe__nv1_10__nn1_px__fe] = apply_actions_hop_fe__nv1_10__nn1_px__fe,
    [P_hop_fe__nv1_10__nn1_mx__fe] = apply_actions_hop_fe__nv1_10__nn1_mx__fe,
    [P_hop_fe__nv1_10__nn1_py__fe] = apply_actions_hop_fe__nv1_10__nn1_py__fe,
    [P_hop_fe__nv1_10__nn1_my__fe] = apply_actions_hop_fe__nv1_10__nn1_my__fe,
    [P_hop_fe__nv1_10__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_10__nn1_up_pp__fe,
    [P_hop_fe__nv1_10__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_10__nn1_up_pm__fe,
    [P_hop_fe__nv1_10__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_10__nn1_up_mp__fe,
    [P_hop_fe__nv1_10__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_10__nn1_up_mm__fe,
    [P_hop_fe__nv1_10__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_10__nn1_down_pp__fe,
    [P_hop_fe__nv1_10__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_10__nn1_down_pm__fe,
    [P_hop_fe__nv1_10__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_10__nn1_down_mp__fe,
    [P_hop_fe__nv1_10__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_10__nn1_down_mm__fe,
    [P_hop_fe__nv1_11__nn1_px__fe] = apply_actions_hop_fe__nv1_11__nn1_px__fe,
    [P_hop_fe__nv1_11__nn1_mx__fe] = apply_actions_hop_fe__nv1_11__nn1_mx__fe,
    [P_hop_fe__nv1_11__nn1_py__fe] = apply_actions_hop_fe__nv1_11__nn1_py__fe,
    [P_hop_fe__nv1_11__nn1_my__fe] = apply_actions_hop_fe__nv1_11__nn1_my__fe,
    [P_hop_fe__nv1_11__nn1_up_pp__fe] = apply_actions_hop_fe__nv1_11__nn1_up_pp__fe,
    [P_hop_fe__nv1_11__nn1_up_pm__fe] = apply_actions_hop_fe__nv1_11__nn1_up_pm__fe,
    [P_hop_fe__nv1_11__nn1_up_mp__fe] = apply_actions_hop_fe__nv1_11__nn1_up_mp__fe,
    [P_hop_fe__nv1_11__nn1_up_mm__fe] = apply_actions_hop_fe__nv1_11__nn1_up_mm__fe,
    [P_hop_fe__nv1_11__nn1_down_pp__fe] = apply_actions_hop_fe__nv1_11__nn1_down_pp__fe,
    [P_hop_fe__nv1_11__nn1_down_pm__fe] = apply_actions_hop_fe__nv1_11__nn1_down_pm__fe,
    [P_hop_fe__nv1_11__nn1_down_mp__fe] = apply_actions_hop_fe__nv1_11__nn1_down_mp__fe,
    [P_hop_fe__nv1_11__nn1_down_mm__fe] = apply_actions_hop_fe__nv1_11__nn1_down_mm__fe,
    [P_dissolution__fe__ni1] = apply_actions_dissolution__fe__ni1,
    [P_dissolution__fe__fe1] = apply_actions_dissolution__fe__fe1,
    [P_dissolution__fe__ni2] = apply_actions_dissolution__fe__ni2,
    [P_dissolution__fe__ni1_fe1] = apply_actions_dissolution__fe__ni1_fe1,
    [P_dissolution__fe__fe2] = apply_actions_dissolution__fe__fe2,
    [P_dissolution__fe__ni3] = apply_actions_dissolution__fe__ni3,
    [P_dissolution__fe__ni2_fe1] = apply_actions_dissolution__fe__ni2_fe1,
    [P_dissolution__fe__ni1_fe2] = apply_actions_dissolution__fe__ni1_fe2,
    [P_dissolution__fe__fe3] = apply_actions_dissolution__fe__fe3,
    [P_dissolution__fe__ni4] = apply_actions_dissolution__fe__ni4,
    [P_dissolution__fe__ni3_fe1] = apply_actions_dissolution__fe__ni3_fe1,
    [P_dissolution__fe__ni2_fe2] = apply_actions_dissolution__fe__ni2_fe2,
    [P_dissolution__fe__ni1_fe3] = apply_actions_dissolution__fe__ni1_fe3,
    [P_dissolution__fe__fe4] = apply_actions_dissolution__fe__fe4,
    [P_dissolution__fe__ni5] = apply_actions_dissolution__fe__ni5,
    [P_dissolution__fe__ni4_fe1] = apply_actions_dissolution__fe__ni4_fe1,
    [P_dissolution__fe__ni3_fe2] = apply_actions_dissolution__fe__ni3_fe2,
    [P_dissolution__fe__ni2_fe3] = apply_actions_dissolution__fe__ni2_fe3,
    [P_dissolution__fe__ni1_fe4] = apply_actions_dissolution__fe__ni1_fe4,
    [P_dissolution__fe__fe5] = apply_actions_dissolution__fe__fe5,
    [P_dissolution__fe__ni6] = apply_actions_dissolution__fe__ni6,
    [P_dissolution__fe__ni5_fe1] = apply_actions_dissolution__fe__ni5_fe1,
    [P_dissolution__fe__ni4_fe2] = apply_actions_dissolution__fe__ni4_fe2,
    [P_dissolution__fe__ni3_fe3] = apply_actions_dissolution__fe__ni3_fe3,
    [P_dissolution__fe__ni2_fe4] = apply_actions_dissolution__fe__ni2_fe4,
    [P_dissolution__fe__ni1_fe5] = apply_actions_dissolution__fe__ni1_fe5,
    [P_dissolution__fe__fe6] = apply_actions_dissolution__fe__fe6,
    [P_dissolution__fe__ni7] = apply_actions_dissolution__fe__ni7,
    [P_dissolution__fe__ni6_fe1] = apply_actions_dissolution__fe__ni6_fe1,
    [P_dissolution__fe__ni5_fe2] = apply_actions_dissolution__fe__ni5_fe2,
    [P_dissolution__fe__ni4_fe3] = apply_actions_dissolution__fe__ni4_fe3,
    [P_dissolution__fe__ni3_fe4] = apply_actions_dissolution__fe__ni3_fe4,
    [P_dissolution__fe__ni2_fe5] = apply_actions_dissolution__fe__ni2_fe5,
    [P_dissolution__fe__ni1_fe6] = apply_actions_dissolution__fe__ni1_fe6,
    [P_dissolution__fe__fe7] = apply_actions_dissolution__fe__fe7,
    [P_dissolution__fe__ni8] = apply_actions_dissolution__fe__ni8,
    [P_dissolution__fe__ni7_fe1] = apply_actions_dissolution__fe__ni7_fe1,
    [P_dissolution__fe__ni6_fe2] = apply_actions_dissolution__fe__ni6_fe2,
    [P_dissolution__fe__ni5_fe3] = apply_actions_dissolution__fe__ni5_fe3,
    [P_dissolution__fe__ni4_fe4] = apply_actions_dissolution__fe__ni4_fe4,
    [P_dissolution__fe__ni3_fe5] = apply_actions_dissolution__fe__ni3_fe5,
    [P_dissolution__fe__ni2_fe6] = apply_actions_dissolution__fe__ni2_fe6,
    [P_dissolution__fe__ni1_fe7] = apply_actions_dissolution__fe__ni1_fe7,
    [P_dissolution__fe__fe8] = apply_actions_dissolution__fe__fe8,
    [P_dissolution__fe__ni9] = apply_actions_dissolution__fe__ni9,
    [P_dissolution__fe__ni8_fe1] = apply_actions_dissolution__fe__ni8_fe1,
    [P_dissolution__fe__ni7_fe2] = apply_actions_dissolution__fe__ni7_fe2,
    [P_dissolution__fe__ni6_fe3] = apply_actions_dissolution__fe__ni6_fe3,
    [P_dissolution__fe__ni5_fe4] = apply_actions_dissolution__fe__ni5_fe4,
    [P_dissolution__fe__ni4_fe5] = apply_actions_dissolution__fe__ni4_fe5,
    [P_dissolution__fe__ni3_fe6] = apply_actions_dissolution__fe__ni3_fe6,
    [P_dissolution__fe__ni2_fe7] = apply_actions_dissolution__fe__ni2_fe7,
    [P_dissolution__fe__ni1_fe8] = apply_actions_dissolution__fe__ni1_fe8,
    [P_dissolution__fe__fe9] = apply_actions_dissolution__fe__fe9,
};

void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {
    switch (st->species[site]) {
        case SP_FE:
            {
                /* shell-count loops for bucket-key gating */
                int nr_1nn_fe_at_anchor = -1;  /* sentinel: stub-site mover → no match */
                {
                    int _m = site;
                    if (_m >= 0 && _m < lat->n_sites) {
                        nr_1nn_fe_at_anchor = 0;
                        for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {
                            if (st->species[lat->nn1_indices[_i]] == SP_FE) nr_1nn_fe_at_anchor++;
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
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe2, site);
                if (nr_1nn_fe_at_anchor == 3 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe3, site);
                if (nr_1nn_fe_at_anchor == 4 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe4, site);
                if (nr_1nn_fe_at_anchor == 5 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe5, site);
                if (nr_1nn_fe_at_anchor == 6 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe6, site);
                if (nr_1nn_fe_at_anchor == 7 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe7, site);
                if (nr_1nn_fe_at_anchor == 8 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe8, site);
                if (nr_1nn_fe_at_anchor == 9 && nr_1nn_ni_at_anchor == 0) avail_sites_add(as, P_dissolution__fe__fe9, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe2, site);
                if (nr_1nn_fe_at_anchor == 3 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe3, site);
                if (nr_1nn_fe_at_anchor == 4 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe4, site);
                if (nr_1nn_fe_at_anchor == 5 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe5, site);
                if (nr_1nn_fe_at_anchor == 6 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe6, site);
                if (nr_1nn_fe_at_anchor == 7 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe7, site);
                if (nr_1nn_fe_at_anchor == 8 && nr_1nn_ni_at_anchor == 1) avail_sites_add(as, P_dissolution__fe__ni1_fe8, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2_fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2_fe2, site);
                if (nr_1nn_fe_at_anchor == 3 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2_fe3, site);
                if (nr_1nn_fe_at_anchor == 4 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2_fe4, site);
                if (nr_1nn_fe_at_anchor == 5 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2_fe5, site);
                if (nr_1nn_fe_at_anchor == 6 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2_fe6, site);
                if (nr_1nn_fe_at_anchor == 7 && nr_1nn_ni_at_anchor == 2) avail_sites_add(as, P_dissolution__fe__ni2_fe7, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__fe__ni3, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__fe__ni3_fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__fe__ni3_fe2, site);
                if (nr_1nn_fe_at_anchor == 3 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__fe__ni3_fe3, site);
                if (nr_1nn_fe_at_anchor == 4 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__fe__ni3_fe4, site);
                if (nr_1nn_fe_at_anchor == 5 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__fe__ni3_fe5, site);
                if (nr_1nn_fe_at_anchor == 6 && nr_1nn_ni_at_anchor == 3) avail_sites_add(as, P_dissolution__fe__ni3_fe6, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__fe__ni4, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__fe__ni4_fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__fe__ni4_fe2, site);
                if (nr_1nn_fe_at_anchor == 3 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__fe__ni4_fe3, site);
                if (nr_1nn_fe_at_anchor == 4 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__fe__ni4_fe4, site);
                if (nr_1nn_fe_at_anchor == 5 && nr_1nn_ni_at_anchor == 4) avail_sites_add(as, P_dissolution__fe__ni4_fe5, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__fe__ni5, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__fe__ni5_fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__fe__ni5_fe2, site);
                if (nr_1nn_fe_at_anchor == 3 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__fe__ni5_fe3, site);
                if (nr_1nn_fe_at_anchor == 4 && nr_1nn_ni_at_anchor == 5) avail_sites_add(as, P_dissolution__fe__ni5_fe4, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__fe__ni6, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__fe__ni6_fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__fe__ni6_fe2, site);
                if (nr_1nn_fe_at_anchor == 3 && nr_1nn_ni_at_anchor == 6) avail_sites_add(as, P_dissolution__fe__ni6_fe3, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 7) avail_sites_add(as, P_dissolution__fe__ni7, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 7) avail_sites_add(as, P_dissolution__fe__ni7_fe1, site);
                if (nr_1nn_fe_at_anchor == 2 && nr_1nn_ni_at_anchor == 7) avail_sites_add(as, P_dissolution__fe__ni7_fe2, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 8) avail_sites_add(as, P_dissolution__fe__ni8, site);
                if (nr_1nn_fe_at_anchor == 1 && nr_1nn_ni_at_anchor == 8) avail_sites_add(as, P_dissolution__fe__ni8_fe1, site);
                if (nr_1nn_fe_at_anchor == 0 && nr_1nn_ni_at_anchor == 9) avail_sites_add(as, P_dissolution__fe__ni9, site);
            }
            break;
        case SP_VACANT:
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PP]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_up_pp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_pp__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_up_pp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_pp__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_PM]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_up_pm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_pm__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_up_pm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_pm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_pm__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MP]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_up_mp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_mp__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_up_mp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_mp__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_UP_MM]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_up_mm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_mm__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_up_mm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_up_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_up_mm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_up_mm__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PY]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_py == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_py__fe, site);
                        if (nr_1nn_vacant_at_nn1_py == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_py__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_py == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_py__ni, site);
                        if (nr_1nn_vacant_at_nn1_py == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_py__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_px == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_px__fe, site);
                        if (nr_1nn_vacant_at_nn1_px == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_px__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_px == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_px__ni, site);
                        if (nr_1nn_vacant_at_nn1_px == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_px__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MY]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_my == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_my__fe, site);
                        if (nr_1nn_vacant_at_nn1_my == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_my__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_my == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_my__ni, site);
                        if (nr_1nn_vacant_at_nn1_my == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_my__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_MX]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_mx == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_mx__fe, site);
                        if (nr_1nn_vacant_at_nn1_mx == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_mx__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_mx == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_mx__ni, site);
                        if (nr_1nn_vacant_at_nn1_mx == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_mx__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PP]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_down_pp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_pp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_pp__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_down_pp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_pp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_pp__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_PM]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_down_pm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_pm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_pm__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_down_pm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_pm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_pm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_pm__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MP]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_down_mp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_mp__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_mp__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_down_mp == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_mp__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mp == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_mp__ni, site);
                    }
                    break;
                default: break;
            }
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_DOWN_MM]]) {
                case SP_FE:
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
                        if (nr_1nn_vacant_at_nn1_down_mm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_mm__fe, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_mm__fe, site);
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
                        if (nr_1nn_vacant_at_nn1_down_mm == 10) avail_sites_add(as, P_hop_fe__nv1_10__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 11) avail_sites_add(as, P_hop_fe__nv1_11__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 1) avail_sites_add(as, P_hop_fe__nv1_1__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 2) avail_sites_add(as, P_hop_fe__nv1_2__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 3) avail_sites_add(as, P_hop_fe__nv1_3__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 4) avail_sites_add(as, P_hop_fe__nv1_4__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 5) avail_sites_add(as, P_hop_fe__nv1_5__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 6) avail_sites_add(as, P_hop_fe__nv1_6__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 7) avail_sites_add(as, P_hop_fe__nv1_7__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 8) avail_sites_add(as, P_hop_fe__nv1_8__nn1_down_mm__ni, site);
                        if (nr_1nn_vacant_at_nn1_down_mm == 9) avail_sites_add(as, P_hop_fe__nv1_9__nn1_down_mm__ni, site);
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
