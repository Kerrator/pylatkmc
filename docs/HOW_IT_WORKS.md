# HOW_IT_WORKS.md — pylatkmc traced end-to-end

**Audience:** readers who want to understand the v0.2 pattern-DB
pipeline by following one concrete event from catalogue row to fired
hop. Read [`ARCHITECTURE.md`](ARCHITECTURE.md) and
[`PATTERN_DB.md`](PATTERN_DB.md) first.

**Last updated:** 2026-05-06 (v0.2.0).

---

## The example: a single Ni surface 1NN hop

We'll trace a Ni atom hopping into a vacant site at the +x in-plane
1NN of its current position on an FCC(100) surface. Catalogue family:
`surface_1NN_inplane`. Bucket: `nv1=1_nv2=2` (1 vacant 1NN of the
mover, 2 vacant 2NN). At T=500 K with k0=10¹³ Hz this corresponds to
one specific row in the family rate table.

```
Initial:                          After hop:
  layer 0:  Ni Ni Ni                 Ni Ni Ni
  layer 0:  Ni V  Ni     ─────►      Ni Ni V    (V at site +x of original)
  layer 0:  Ni Ni Ni                 Ni Ni Ni
                ^                          ^
            anchor site                hop destination
```

The anchor (vacancy site) and the +x site swap species: V → Ni at
anchor, Ni → V at +x.

---

## Stage 1 — pyKMC produces the catalogue row

Upstream (in [PyKMC_Analysis](https://github.com/Kerrator/PyKMC_Analysis), a separate repo), pyKMC simulations
produce `classified_events_with_families.csv`. After aggregation into
`rate_lookup_table_family.csv`, the row for our event looks like:

```
family_id              ,family_bucket_id,n_events,Ea_mean_eV,Ea_std_eV,...
surface_1NN_inplane    ,nv1=1_nv2=2     ,4271    ,0.6121    ,0.0892   ,...
```

Key fields:
- **`family_id = surface_1NN_inplane`** — the family registry knows
  this is a 4-direction in-plane hop (±x, ±y).
- **`family_bucket_id = nv1=1_nv2=2`** — bucketed by (n_vacant_1NN,
  n_vacant_2NN) of the mover atom.
- **`n_events = 4271`** — pyKMC saw 4271 distinct events that landed
  in this bucket.
- **`Ea_mean_eV = 0.6121`** — bucket-mean activation energy.

Source: [`pylatkmc/translator.py:FamilyBucketRow`](../pylatkmc/translator.py).

---

## Stage 2 — translator emits Processes

`pylatkmc-gen build` calls
[`translator.translate_all`](../pylatkmc/translator.py) with the rows
above. For `surface_1NN_inplane`, the direction table is:

```python
SURFACE_1NN_INPLANE_DIRS = (
    CoordOffset(code="NC_NN1_PX"),
    CoordOffset(code="NC_NN1_MX"),
    CoordOffset(code="NC_NN1_PY"),
    CoordOffset(code="NC_NN1_MY"),
)
```

`_emit_simple_2action_hop(family_id="surface_1NN_inplane",
bucket_id="nv1=1_nv2=2", direction=NC_NN1_PX, mover_species="Ni",
Ea_eV=0.6121, rate_Hz=...)` produces:

```python
Process(
    name="surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni",
    family_id="surface_1NN_inplane",
    Ea_eV=0.6121,
    rate_constant=1.0e13 * exp(-0.6121 / (8.617e-5 * 500)) ≈ 6.32e6,
    conditions=(
        Condition(coord=CoordOffset(code="NC_ANCHOR"), species="Vacant"),
        Condition(coord=CoordOffset(code="NC_NN1_PX"), species="Ni"),
    ),
    actions=(
        Action(coord=CoordOffset(code="NC_ANCHOR"), before="Vacant", after="Ni"),
        Action(coord=CoordOffset(code="NC_NN1_PX"), before="Ni", after="Vacant"),
    ),
)
```

Three more Processes are emitted for the same bucket (`NC_NN1_MX`,
`NC_NN1_PY`, `NC_NN1_MY`); all share the same rate. For 56 buckets ×
6 translated fit-barrier families, 318 total Processes are produced
(the gated `adatom_attachment` and `surface_subsurface_exchange_up`/`_down`
families add none — see
`docs/FAMILY_REGISTRY.md`).

Inspect:

```bash
$ pylatkmc-gen processes models/ni_fe_cr_v1/ni_fe_cr_v1.kmcspec.toml
…
Total Processes: 318
Processes per family:
  bulk_1NN_inplane                            48 Processes
  subsurface_1NN_inplane                     192 Processes
  surface_1NN_inplane                         16 Processes
  …
Ea_eV range: min=0.001  max=1.198
```

---

## Stage 3 — codegen emits proclist.c

`generate(spec, out_dir)` (in
[`pylatkmc/codegen.py`](../pylatkmc/codegen.py)) calls four M-B
emitters and bundles their output into one `proclist.c`:

### 3.1 — `emit_process_enum`

```c
enum {
    P_bulk_1nn_inplane__nv1_0_nv2_1__nn1_px__ni,
    …
    P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni,    // ← our process
    …
    N_PROCS                                            // = 318
};
```

### 3.2 — `emit_rate_table`

```c
typedef struct { double rate; double Ea_eV; } RateConst;
static const RateConst rate_table[N_PROCS] = {
    …
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni] = {
        .rate   = 6.3204182e+06,
        .Ea_eV  = 0.612100
    },
    …
};
```

### 3.3 — `emit_apply_actions`

```c
static HopOutcome apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni(
    State *st, const Lattice *lat, int site)
{
    StateAction acts[2] = {
        { .site = site,                                        /* anchor */
          .before = SP_VACANT, .after = SP_NI },
        { .site = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX],
          .before = SP_NI,     .after = SP_VACANT },
    };
    state_apply_actions(st, acts, 2, SP_VACANT);
    return (HopOutcome){
        .v_origin = acts[0].site,    /* the V→Ni action's site */
        .v_dest   = acts[1].site,    /* the Ni→V action's site */
    };
}

…

static const ApplyFn apply_table[N_PROCS] = {
    …
    [P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni] =
        apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni,
    …
};
```

### 3.4 — `compile_decision_tree(processes, "touchup_a")`

```c
void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {
    switch (st->species[site]) {                  // most-shared coord = NC_ANCHOR
        case SP_VACANT:
            switch (st->species[lat->coord_table[site * N_NEIGHBOUR_CODES
                                                  + NC_NN1_PX]]) {
                case SP_NI:
                    /* every Process whose conditions are
                     * (NC_ANCHOR=Vacant, NC_NN1_PX=Ni, …) gets enrolled */
                    avail_sites_add(as,
                        P_surface_1nn_inplane__nv1_0_nv2_0__nn1_px__ni, site);
                    avail_sites_add(as,
                        P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni, site);
                    /* (more Processes here for other buckets) */
                    break;
                case SP_FE:
                    avail_sites_add(as,
                        P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__fe, site);
                    …
            }
            …  /* deeper switches for other coords */
            break;
        case SP_NI:
            …  /* Processes with anchor species = Ni */
            break;
    }
}
```

Final proclist.c is ~5000 lines for ni_fe_cr_v1.

---

## Stage 4 — CMake builds the binary

```bash
$ cmake -B build -DMODEL=ni_fe_cr_v1
$ cmake --build build -j 4
…
[100%] Linking C executable pylatkmc_ni_fe_cr_v1
[100%] Built target pylatkmc_ni_fe_cr_v1
```

CMake's `file(GLOB)` picks up:
- All `runtime/src/{core,io,mpi}/*.c` (the static backbone)
- `models/ni_fe_cr_v1/generated/proclist.c` (everything model-specific)
- `runtime/src/main.c`

Linked into `pylatkmc_lib.a` (static archive) + the executable.

---

## Stage 5 — runtime startup

`replica_run` in
[`runtime/src/mpi/replica.c`](../runtime/src/mpi/replica.c):

```c
initconfig_load(cfg->initconfig_path, &lat, &st);       // mmap .kmcinit
lattice_build_coord_table(&lat);                        // populate coord_table
                                                         //   (see Stage 6 below)
avail_sites_alloc(&as, pylatkmc_n_procs, lat.n_sites);
for (int p = 0; p < pylatkmc_n_procs; ++p)
    avail_sites_set_rate(as, p, pylatkmc_rate_table[p].rate);

active_filter_alloc(&af, lat.n_sites, /*bulk_threshold=*/12);
active_filter_compute_static(af, &lat);                 // mark surface/edge sites

rng_seed(&rng, cfg->base_seed, rank);

KmcContext ctx = { .lat = &lat, .st = &st, .as = as, .af = af, .rng = &rng, … };
kmc_run(&ctx);                                          // step loop
```

---

## Stage 6 — coord_table built once

`lattice_build_coord_table(lat)` (in
[`runtime/src/core/lattice.c`](../runtime/src/core/lattice.c)) walks
each site's nn1/nn2 CSR adjacency, computes the PBC-wrapped Cartesian
delta for each edge in `nn_d` units, and matches it against
`NEIGHBOUR_CODE_DELTAS[]` within `COORD_MATCH_TOL = 0.05 nn_d`.

For our anchor site `s` in the middle of a (100) surface:

| Edge → neighbour | Cartesian delta `(dx,dy,dz)/nn_d` | Matched code |
|---|---|---|
| `s+1` (in-plane +y) | `(0, 1, 0)` | `NC_NN1_PY` |
| `s-1` (in-plane -y) | `(0, -1, 0)` | `NC_NN1_MY` |
| `s+8` (in-plane +x) | `(1, 0, 0)` | `NC_NN1_PX`  ← **the +x neighbour** |
| `s-8` (in-plane -x) | `(-1, 0, 0)` | `NC_NN1_MX` |
| `s+64..s+71` (cross-layer up to layer 1) | `(±0.5, ±0.5, +0.707)` | `NC_NN1_UP_*` |
| `s+9, s+15, s+57, s+63` (in-plane diagonal 2NN) | `(±1, ±1, 0)` | `NC_NN2_DIAG_*` |
| `s+128` (axial 2NN through PBC z-wrap) | `(0, 0, +√2)` | `NC_NN2_PZ` |

Result: `lat->coord_table[s * 23 + NC_NN1_PX]` is set to the absolute
site index of the +x neighbour. Reads thereafter are O(1).

---

## Stage 7 — the per-step loop

`kmc_step_once` in
[`runtime/src/core/kmc.c`](../runtime/src/core/kmc.c):

### 7.1 — `active_filter_rescan(af, lat, st)`

The filter's static mask flagged surface and edge sites at startup.
Now we OR in: every vacancy + every 1NN of vacancy.

For our setup (1 surface vacancy at site `s`), the active set contains
~13 sites: `s` itself + 8 1NN of `s` + the 4-corner static-active sites
on the slab boundary.

### 7.2 — `avail_sites_clear(as)`

Wipes every `(proc, site)` enrolment from the previous step. O(n_procs
× active sites) but only walks the actually-enrolled entries; rates
stay.

### 7.3 — Touchup at every active site

```c
for (int i = 0; i < n_active; ++i) {
    touchup_a(lat, st, as, active_filter_site_at(af, i));
}
```

When `touchup_a` runs at our anchor site `s`:
- `st->species[s] == SP_VACANT` → enters `case SP_VACANT:` branch
- `st->species[coord_table[s * 23 + NC_NN1_PX]]` → reads species at +x
- That site is occupied by Ni → enters `case SP_NI:` branch
- Multiple Processes enrol at `s`: one per `(family, bucket, mover)`
  triple matching the conditions. Among them is our target:
  `P_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni`.

After the per-site touchups complete, `as` has, for each Process, a
dense list of all sites where that Process is currently eligible.

### 7.4 — `avail_sites_refresh_cum_rates(as)`

Each finite positive binary64 rate is an odd integer times a power of two.
The smallest such power across the catalogue sets the common ticket unit.
For each process in ID order, multiply its integer rate by its enrollment
count and add the product to the exact multiword prefix. Only the clock
uses the total scaled back to Hz and rounded to binary64 (nearest, ties to
even). Invalid rates and a nonfinite total fail the run.

### 7.5 — BKL select

```c
int rc = avail_sites_select(as, rng, rng_next_u64, &proc, &site);
if (rc != 0) return rc;
double dt = -log(rng_next_open(rng)) / r_tot;
```

Ticket stream v1 consumes enough raw 64-bit words, low word first, to
cover the bit length of the integer total minus one. Mask unused high
bits and retry the whole ticket if it reaches or exceeds the total.
A total of one needs no random bits. The wait uses a fresh nonzero
53-bit uniform after selection. Earlier seeds produce different trajectories.

Binary search finds the first prefix strictly greater than the ticket.
Subtract the preceding prefix and integer-divide by the process's integer
rate to get the slot. Every enrolled site thus owns exactly its rate in
tickets, even when consecutive prefixes would round to the same double.

### 7.6 — `apply_event(ctx, proc, site)`

```c
HopOutcome ho = pylatkmc_apply_table[proc](st, lat, site);
```

Dispatches into
`apply_actions_surface_1nn_inplane__nv1_1_nv2_2__nn1_px__ni(st, lat, s)`,
which runs:

```c
StateAction acts[2] = {
    { .site = s,                          .before = SP_VACANT, .after = SP_NI     },
    { .site = lat->coord_table[s * 23 + NC_NN1_PX],
                                          .before = SP_NI,     .after = SP_VACANT },
};
state_apply_actions(st, acts, 2, SP_VACANT);
return (HopOutcome){ .v_origin = s, .v_dest = lat->coord_table[…] };
```

`state_apply_actions` (in
[`runtime/src/core/state_actions.c`](../runtime/src/core/state_actions.c))
does five passes:

1. **Validate** every action's `before` against `st->species[]`. For
   our example: `species[s] == SP_VACANT` ✓, `species[+x] == SP_NI` ✓.
2. **Reject duplicate sites.** Both actions reference distinct sites ✓.
3. **Check n_vac overflow.** delta = (+1 vacancy at +x) + (-1 vacancy
   at s) = 0; n_vac stays at 1, ≤ n_vac_max ✓.
4. **Mutate species.** `species[s] = SP_NI`, `species[+x] = SP_VACANT`.
5. **Update vac_list.** Remove `s` from vac_list (swap-last); add `+x`
   to vac_list. n_vac stays at 1; old slot 0 now holds `+x`.

If any of passes 1-3 fails, nothing is mutated, the return code lands in
`st->last_apply_rc` and `apply_event` records nothing. `kmc_step_once` then
deletes that (proc, site) from the step's table and repeats 7.4-7.6 with
a fresh ticket and wait. One step is counted. Its `dt` adds every draw's wait,
each over the rates still in the table, so the wait is Exp(allowed rate); its
`r_tot` is the accepted draw's. If the table empties, the step is a trap
(`-ENODATA`). The removal lasts one step: the next full rebuild enrols the
pair again. An incremental build adds the anchor to the changed-site set
(`incremental_reject`) so the next update re-matches it, and a replay-order
build replays the step's swap-last deletions when it remaps a redraw.

### 7.7 — MSD bookkeeping

Back in `kmc.c:apply_event`:

```c
if (ho.v_origin >= 0 && ho.v_dest >= 0) {
    int32_t new_idx = st->vac_idx_of[ho.v_dest];
    /* Cartesian delta from origin to dest, with PBC. */
    double dx = positions[+x] - positions[s];   // ≈ +nn_d
    double dy = ...;                            // 0
    double dz = ...;                            // 0
    st->unwrapped_xyz[3 * new_idx + 0] += dx;
    /* dy, dz add 0 */
}
```

After the hop: `st->unwrapped_xyz[0:3]` accumulates `+nn_d` in x. Over
many hops this grows; the per-replica `mean_msd_A2` reported at the
end of the run integrates this displacement squared.

### 7.8 — Tick

The state clock is a normalized pair of binary64 values, `time_s` and
`time_lo_s`. For every draw, TwoSum splits the high word plus the wait
into its rounded sum and exact residual. Add the prior low word to that
residual and renormalize with a second TwoSum. Compare both words in
order, including for stop limits and observation targets. This requires
round-to-nearest binary64 arithmetic without reassociation. Never force
a minimum tick: a nonpositive wait, overflow or a pair that fails to
advance returns `-ERANGE` before apply. Only an accepted draw publishes
the candidate pair and increments the step, including any redraw waits.

Back in `kmc_run`: if detached removal is on, it runs now (7.9). Then,
if `step % cfg->sample_every == 0`, write the trajectory frame
(`xyz_writer`) and the per-step log row (`pykmc_out`).

### 7.9 — Detached-atom removal (optional, off by default)

With `physics.detached_removal_every = K > 0` in `input.ini`, `kmc_run`
calls `state_remove_detached`
([`runtime/src/core/detach.c`](../runtime/src/core/detach.c)) after
every step whose number is a multiple of K, before that step's sample
output. It flood-fills over occupied 1NN links (any species) from the
occupied sites of the bottom layer (`layer_index == 0`). Every occupied
site it does not reach is set to Vacant through `state_apply_actions`:
single atoms and whole floating clusters, every species. If the bottom
layer is empty it removes nothing and warns once on stderr.

Production runs leave it off (K = 0; ruled 2026-11-23). Removal changes
trajectories: at Au-Ag Ag75 it deleted a 2,394-atom piece that reattaches
by itself with K = 0. Use K > 0 only as a deliberate experiment.

- No change to `time_s`, `step` or the RNG stream, and no rate refresh is
  needed. The removed sites go through `state_apply_actions`, so an
  incremental build records them in the changed-site set and the next step
  rematches only the anchors that read them (see Incremental builds). A
  default (incremental-off) build picks them up in the next step's full
  rescan (7.1).
- A detached cluster has up to K steps to rejoin the slab, less if it
  detaches shortly before a check. Rejoining can take far longer: in one
  K = 0 run a 2,300-atom piece was attached again at 18.4 s and 38.2 s
  after K = 1000 had deleted it at 2.93 s. Results depend on K. An atom
  that hops into vacuum is deleted at the next check.
- Removals are counted per species in `State.n_detached_removed[]`,
  separately from `n_dissolution`.
- With the option on, the vacancy list is sized to `n_sites`, so
  `max_dissolution_events` no longer caps dissolution.
- With the key absent or `0`, none of this runs and every output file is
  byte-identical to a run without the feature.

**Use removal only on a model with the hop landing-site gate.** The gate
is necessary, not sufficient. Without
the gate (`rate_data.hop_min_final_coordination = 0`, the default), hops
land atoms on sites with no occupied neighbour. The detached population
refills between checks, and each check deletes it, so removal evaporates
the slab, substrate included. An ungated Au-Ag Ag56 control with K = 1000
lost 7,542 of 7,636 Au and trapped at step 81,986. `kmc_run` therefore
prints one stderr warning at the start when K > 0 and `proclist.h` does
not define `PYLATKMC_HOP_MIN_FINAL_COORDINATION`. It prints once per rank,
so `mpirun -n N` shows N copies. With the gate on
([PATTERN_DB](PATTERN_DB.md#hop-landing-site-gate-opge-off-by-default)),
no hop leaves its own mover unsupported. **The gate protects only the
mover, though.** A supported hop can strand a bystander that rested on
the mover alone, or a whole cluster connected to the slab through the
mover, whose atoms all keep neighbours, and a dissolution event can
strand an atom that rested on the dissolved atom. These events are not
always rare or small: after dealloying, a supported hop at a thin neck
can disconnect thousands of atoms, and removal deletes them at the next
check, whether or not they would have rejoined. How often they happen
depends on the model:

- Au-Ag, 6e7 gated steps (K = 1000, 3 seeds): Ag56 removed 0/0/0;
  Ag75 removed 2,856/2,848/2,774.
- Ni-Fe-hop, 6e7 gated steps (one seed): Ag56/75/80 removed 0/0/0.
- Toy `ni_example` slab in the ctypes tests: 236 stranding events
  (257 atoms) in 5,000 gated steps from a rough start.

Earlier scoping windows ended before the first break: Au-Ag 0 removed in
3e5 gated steps (Ag56 2e5, Ag75 1e5, the connectivity check run after
every step) and Ni-Fe-hop 0 removed in 2.0e6 gated steps at each of Ag56
and Ag75 (K = 1000). Those were single-seed, short-horizon runs.

---


### Incremental builds

The default binary rebuilds the active-site list and all process enrolments at
each step. An incremental build does the full scan at startup, records which
sites each generated process matcher reads, and subsequently rematches only
anchors whose inputs may have changed. One MPI rank still runs one replica.

```sh
cmake -S . -B build_replay -DMODEL="$model" \
    -DPYLATKMC_INCREMENTAL=ON -DPYLATKMC_REPLAY_ORDER=ON
cmake --build build_replay
```

The generated model must be a single `proclist.c` with a supported
`touchup_a` matcher. Configure checks every read in that function.
First-neighbour shell counts and direct coordinate lookups are supported.
Second-neighbour shell counts require the default full rebuild. Incremental
startup verifies that each first-neighbour edge is present in both directions.
The per-site index supports up to 64 enrolled processes at one site.

With replay order enabled, a draw selects the same process and packed slot
as the full rebuild. The selector reconstructs that process's original site
order using the static sites, current vacancy-list positions and neighbour
row order. Matching initial state, seed, rates and floating-point behaviour
then reproduces the event stream. With incremental updates alone, swap-last
deletions can change which site a given draw selects.

For verification, add `-DPYLATKMC_INCREMENTAL_ORACLE=ON`. This builds a
second event table and checks the active set, enrolled process/site pairs and
total rate. Checks run every step by default. Set `-DPYLATKMC_ORACLE_EVERY=N`
to check every N steps and when the table has zero total rate. A mismatch
sets a nonzero per-replica `run_rc`.

Both summaries record the build hash and rebuild mode. The build directory's
`BUILD-MANIFEST.txt` includes the model, build options and hashes of both
generated sources, the derived header and the binary. When building from a
source archive, supply its revision with `-DPYLATKMC_BUILD_HASH=<commit>`.
Use a fresh output directory for each comparison.

### Observation hooks (optional build, off by default)

See [NiCr parting pilots](PARTING.md) for the optional frozen base, independent
log and XYZ switches, and the layer observer. In the uniform fixed-clock mode,
a target exactly at stop uses the final state and a blank next-event field.

A build with `-DPYLATKMC_OBSERVE=ON` can write extra per-replica files. It
reads state only (no RNG draw, rate or state change), so `trajkmc.xyz` and
`pykmc.out` stay byte-identical to a build without the option. Every key
defaults to off; with all of them off nothing extra is written and
`summary.json` is unchanged too. A build without the option prints
`unknown key` for these keys and ignores them.

```ini
[run]
stop_rule = sample_after_max_time  # default: max_time

[observe]
event_counts = 1           # event_counts.csv
fixed_clock_count = 20     # fixed_clock.{csv,xyz}: targets k / fixed_clock_hz,
fixed_clock_hz = 400.0     #   k = 1..20; hz must be > 0 when count > 0
```

| File (in `replica_NNNN/`) | Contents |
|---|---|
| `event_counts.csv` | Header `sample,target_s,step,event_time_s,<channel...>`. One cumulative count per observation channel. Rows: `fixed` at each fixed-clock target (pre-event counts), `native` at each `sample_every` step, `stop` once at the end. There is **no initial `native` row**: native rows start at step `sample_every`, and every count before the first row is zero. A `fixed` row can have step 0, though: a target that falls before the first event shows the initial state (step 0, all counts 0). Counts increment once per accepted step, before detached removal, so each row's counts sum to its `step`. A draw that is rejected, removed and drawn again (a full vacancy list, say) is never counted. |
| `fixed_clock.xyz` | At each target t_k, the configuration that holds at t_k: the state before the first event later than t_k. At an exact tie the event is applied first. Frames keep the state's own `time=`. |
| `fixed_clock.csv` | `target_s,state_step,state_since_s,next_event_s` per frame. `next_event_s` is the accepted event's time; rejected draws never show. Snapshots due in a step are staged from the pre-event state and written once its event is accepted, so a step that ends in a trap writes none. |

Channels come from each Process's `channel` label. The translator labels per
mover species: a hop is `<family_id>_<mover>` (e.g. `bulk_1NN_inplane_ni`,
`bulk_1NN_inplane_fe`), dissolution `dissolution_<mover>`
(`translator.observation_channel`, mover lower-cased, made a C identifier).
A Process built without a label gets its `family_id`. Codegen numbers the
distinct labels in sorted order (no hashing) and emits the table into
`proclist.h`; it rejects a label that is not a C identifier, since the names
go into C string literals. Making labels identifiers is many-to-one (`a-b`
and `a.b` both give `a_b_ni`; movers `Ni` and `NI` of one family both end
in `_ni`), so
codegen also fails when two distinct (family_id, mover) pairs would share a
default label (`translator.observation_channel_collisions`); rename the family
or give its Processes an explicit `channel`. An explicit label shared on
purpose is allowed. `pylatkmc-gen info <spec>` lists the channels.

A `proclist.h` written without the Process list (`_build_proclist_h(spec)`,
as older out-of-repo generators do) has no channel table, and an observe
build of it stops at the `#error` in `observe.c`; regenerate it with a
generator that passes the Process list. The committed
`tests/fixtures/reach/tier1_nife_w9/generated/proclist.h` was one: it was
regenerated that way from its generator's inputs (`proclist.c` and the rest
of the header unchanged, the table added), so it builds with the option.

`run.stop_rule = sample_after_max_time` keeps stepping past `max_time_s` up
to the first `sample_every` step, so the last `trajkmc.xyz` frame lies
beyond the horizon. It needs `sample_every > 0` and `max_time_s > 0`.
`max_steps` still caps the run.

The `[observe]` values and `run.stop_rule` are parsed strictly: `event_counts`
must be `0` or `1`, `fixed_clock_count` a non-negative integer that fits in
64 bits (no sign), `fixed_clock_hz` a finite number, `stop_rule` one of the two
names, each with nothing after it. Anything else fails `input_config_load`
(`-22`): every rank exits 1 and no replica folder is touched. So does any
other key in `[observe]` (a misspelling such as `event_count` would otherwise
leave its stream off without a word), and any `section.key` of 128 or more
characters, which the reader cannot hold (`set_key` returns `-22`), and any
`[section]` name of 64 or more characters (truncating it would make a
different, shorter key). A build without the option still warns about unknown
keys and skips them, skips overlong ones silently, and truncates overlong
section names, as before.

Other failures set the replica's `run_rc` and the job exits 1. `-22` (EINVAL)
means a bad setting: `sample_after_max_time` without its two keys (checked
before any observation file is opened, so none is left behind), or
`fixed_clock_hz <= 0` with a nonzero count. `-5` (EIO) means an observation
file could not be opened, written, flushed or closed. While observing,
`trajkmc.xyz` and `pykmc.out` are also flush-checked at each sample (the run
stops there). In every build, observing or not, they are checked when
`kmc_run` closes them, and the per-rank `summary.json` when it is written: a
failed write, flush or close of any of them is `-5` as well. A trap does not
hide either: a run that ends with no event left (`-ENODATA`, exit 1)
but whose observation files fail to close, or whose native output or
`summary.json` was lost, reports `-5` and exits 1. `-34` (ERANGE) means a target
was already passed. `summary.json` gains an `"observe"` object (channel
totals, frames written) only when a key is on, and `"stop_rule"` only when
it is not the default.

## Stage 8 — pykmc.out logged

For our example step at step=100:

```
# step time_s dt_s n_vac k_tot k_event Ea_eV proc_id site
100  3.911813084e-11  1.572640e-13  1  2.174612e+12  6.320418e+06  0.6121  142  44
```

- `proc_id = 142` is the integer index of our Process; cross-reference
  the generated enum in proclist.c to map back to the human-readable
  name.
- `site = 44` is the anchor site index.
- `k_event = 6.32e6` is the rate this Process contributes (one
  invocation worth): the rate the event was selected with, so under a
  `physics.dissolution_prefactor_Hz` override a dissolution row shows the
  overridden rate (`Ea_eV` stays the baked barrier).
- `Ea_eV = 0.6121` matches the bucket's mean.

With detached removal on (7.9) the header and each row gain three
cumulative columns, `n_det_Ni n_det_Fe n_det_Cr`, and `n_vac` is the
count after that step's removal. `summary.json` then also has
`n_detached_removed` and `n_detached_removed_Ni/_Fe/_Cr`, and the
aggregate below has `total_detached_removed` plus a per-replica
`n_detached_removed`.

---

## Stage 9 — aggregate summary

After all replicas finish, rank 0 collects per-replica `ReplicaStats`
via MPI_Gather and writes:

```json
{
  "n_replicas": 2,
  "n_success": 2,
  "n_failed": 0,
  "base_seed": 42,
  "temperature_K": 500.000,
  "n_procs": 318,
  "n_steps_mean": 100000.0,
  "total_time_s_mean": 4.039998173e-08,
  "mean_msd_A2_mean":  6.792775e+05,
  …
  "replicas": [
    {"rank": 0, "n_steps": 100000, "total_time_s": 4.04e-08, "mean_msd_A2": 4.49e+05},
    {"rank": 1, "n_steps": 100000, "total_time_s": 4.04e-08, "mean_msd_A2": 9.10e+05}
  ]
}
```

---

## What's NOT shown in this trace

- **Multi-site events.** A triple hop has `len(actions) = 3` and the
  `apply_actions_<name>` function builds a `StateAction[3]` array.
  v0.2 emits these from the catalogue but the MSD heuristic in
  `apply_event` skips them (one-time stderr warning).
- **Bystanders.** The IR supports rate-modulating soft counts but
  v0.2's translator and codegen don't use them (rates are scalar
  per Process). Adding Bystanders is a future M-A++.
- **Active-volume / spatial bounding box.** pyKMC has this but
  pylatkmc deliberately doesn't.
- **IRA-style reconstruction.** Lives in pyKMC, not here.

---

## See also

- [`PATTERN_DB.md`](PATTERN_DB.md) — full pipeline reference.
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — three-layer overview.
- [`PYKMC_INTEGRATION.md`](PYKMC_INTEGRATION.md) — interaction with the
  upstream catalogue.
