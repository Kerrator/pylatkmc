# Changelog

All notable changes to pylatkmc are documented here, following
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- **Model `ni100_flat`: vacancies on a flat Ni(100) surface.** It holds only the
  `surface_1NN_inplane` rows of `ni_example`'s table, with k0 = 1e13 Hz, so top-layer vacancies
  stay in the top layer. In the models that use the whole pure-Ni table (`ni_example`,
  `ni_fe_cr_v1`, `ni_dissolution_demo`), families that have no layer test, most of whose events
  need an adatom, also fire on top-layer vacancies and take them below the surface. Those models
  are unchanged: do not use them for vacancies on a flat surface.

- **Surface place-exchange family (`[exchange]`, opt-in).** `pylatkmc/exchange.py` emits a
  2-action species swap between an exposed atom (>= `min_vacant_nn1` Vacant 1NN) and a 1NN atom
  of the other species of `exchange.species` in the layer below (`NC_NN1_DOWN_*`), both
  orientations at `prefactor_Hz * exp(-Ea_eV/kT)` (coordination-independent), channels
  `surface_exchange_<sp>_up`. New diagnostic models `nicr_sharedhop_cr_mehl001_m3x141`
  (Ea 1.41 eV) and `_m3x120` (1.20 eV). Specs without `[exchange]` generate byte-identical
  proclists; every existing model is unchanged.

- **Observation hooks (build option, off by default).** `-DPYLATKMC_OBSERVE=ON`
  adds `[observe] event_counts`, `fixed_clock_count` and `fixed_clock_hz` and
  `run.stop_rule = sample_after_max_time`. Per-replica outputs:
  `event_counts.csv` (per-channel event counts), `fixed_clock.csv` and
  `fixed_clock.xyz` (the state holding at each fixed time k / hz). Native
  outputs are unchanged while observing; an OFF build's binary is
  sha256-identical to one without the option. `Process.channel` (hops
  `<family_id>_<mover>`, dissolution `dissolution_<mover>`, else `family_id`;
  codegen rejects a label that is not a C identifier) feeds a channel table
  at the end of `proclist.h`; `pylatkmc-gen info` lists it. `proclist.c` is
  unchanged; the three models' and the `ctrl_auag623` and `tier1_nife_w9`
  fixtures' `proclist.h` gain the table. Only accepted events are observed: a
  rejected, redrawn draw is never counted, and fixed-clock snapshots are
  written once the step's event is accepted, with its time. `[observe]`
  values and `run.stop_rule` parse strictly (`-EINVAL` at load), and so does
  the key set: an unknown `[observe]` key (a misspelling such as
  `observe.event_count`) or any `section.key` of 128+ characters fails the
  load of an observe build (OFF builds still skip both). A bad stop rule
  fails before any observation file is created. A trap does not mask an I/O
  error: a failed observation close or native-stream flush makes a trapped
  run `-EIO` (exit 1). `event_counts.csv` has no initial native row; a
  fixed-clock target before the first event gives `fixed` rows at step 0.
  Codegen fails when two distinct families or movers would share one
  sanitised default channel (`a-b`/`a.b`).
  See [HOW_IT_WORKS](docs/HOW_IT_WORKS.md#observation-hooks-optional-build-off-by-default).

- Optional incremental event-table updates for supported generated models.
  `PYLATKMC_REPLAY_ORDER` preserves seeded full-rebuild draws.
  `PYLATKMC_INCREMENTAL_ORACLE` checks enrolments and total rate against a full scan.

- **Hop landing-site gate (spec option, off by default).** New
  `rate_data.hop_min_final_coordination = m` (strict int 0..11, default 0).
  With m > 0, a hop fires only if its mover keeps >= m occupied 1NN at the
  landing site, not counting its own origin. Each hop Process gets
  `ShellCondition(NC_ANCHOR, "1nn", "Occupied", count >= m+1)` for 1NN
  directions, or `>= m` for 2NN directions. Without the gate, atoms hop to
  sites with no occupied neighbour and freeze there (no Process for nv1 = 12).
  - IR: `ShellCondition.op` is `"eq"` (the default, left out on serialisation)
    or `"ge"` (only at `NC_ANCHOR`, only with count >= 1). `"Occupied"` is a
    reserved pseudo-species: present non-Vacant 1NN, never the void species
    255. A spec species with that name is rejected.
  - Codegen computes the anchor's occupied count once per `case SP_VACANT`
    and guards one hop subtree per threshold. Only `ge` triples are hoisted,
    so with the gate off all three models regenerate byte-identical.
  - `translate_all`, `translate_simple_hop_family` and
    `_emit_simple_2action_hop` gain `min_final_coordination=`. With m > 0 an
    unknown bucket axis raises. `proclist.h` defines
    `PYLATKMC_HOP_MIN_FINAL_COORDINATION` only when every emitted hop is
    gated. `pylatkmc-gen build` and `info` print the gate, and `processes`
    honours it. Out-of-repo generators must pass the keyword and the Process
    list (`_build_proclist_h(spec, procs)`) themselves.
  - `kmc_run` prints one stderr warning (once per rank) when
    `physics.detached_removal_every > 0` on a binary without the macro.
  - The gate protects only the mover. A gated hop can disconnect a
    bystander or a whole cluster, and dissolution can strand atoms, so
    detached removal on a gated model can delete much of the slab (17% of
    all atoms at Au-Ag Ag75) and can delete pieces that would have
    reattached.
    Gated runs change the kinetics and do not reproduce ungated trajectories.
    On models with 2NN hops the enrolment order changes as well.
  - Tests: `test_processes.py`, `test_spec_load.py`, `test_decision_tree.py`,
    `test_translator.py`, `test_codegen_hop_gate.py`,
    `test_hop_gate_runtime.py` (ctypes enrolment against a test-only runtime
    pre-check oracle) and `test_detached_removal.py`.
- **Detached-atom removal (runtime option, off by default).** New `input.ini` key
  `physics.detached_removal_every = K`. Every K steps, after the step's event and
  before its sample output, atoms not connected by occupied 1NN links to the bottom
  layer (`layer_index == 0`) are set to Vacant: single atoms and floating clusters,
  every species (`runtime/src/core/detach.c`). No change to time, step or the RNG.
  Off is the production setting (ruled 2026-11-23); on a gated model removal can
  still delete large pieces that would rejoin (see the hop landing-site gate entry).
  - Counted per species, separately from `n_dissolution`. Only when the option is on:
    `summary.json` gains `n_detached_removed` and `n_detached_removed_Ni/_Fe/_Cr`,
    `pykmc.out` gains trailing columns `n_det_Ni n_det_Fe n_det_Cr`, and
    `aggregate_summary.json` gains `total_detached_removed` and a per-replica
    `n_detached_removed`.
  - With the option on, the vacancy list is sized to `n_sites`, so
    `max_dissolution_events` no longer caps dissolution.
  - With the key absent or `0`, every output file is byte-identical to before.
  - No codegen change. Tests: `test_state_remove_detached.py` (ctypes) and
    `test_detached_removal.py` (build+run on `ni_dissolution_demo`).
- **Electrochemical dissolution events (Erlebacher/MESOSIM).** A new analytical,
  non-conservative event type: a surface atom leaves the lattice (its site
  becomes `Vacant`) with the coordination- and potential-dependent rate
  `k = nu_E * exp(-(E_bare - Phi)/(kB*T))`, where
  `E_bare = sum_j eps(mover, neighbour_j)` over occupied 1NN neighbours.
  - Shared `pylatkmc/dissolution_rate.py` (duplicated byte-identically in
    `pyKMC-develop/pykmc/`) + canonical `epsilon_table.toml` anchored to DFT
    (Ke & Taylor 2020).
  - `translator.translate_dissolution_family` emits one 1-action Process per
    (mover, occupied-neighbour histogram) for coordinations in `[min, max]`,
    gated by exact occupied-species `ShellCondition`s at the anchor's 1NN shell
    (mutually exclusive buckets; high-coordination bulk atoms can't dissolve).
  - `Process.is_electrochemical` flag flows into the C `RateConst`
    (`{prefactor_Hz, Ea_eV, is_electrochemical, _pad}`, guarded by a
    `_Static_assert`); `rateconst_eval(rc, T, phi)` subtracts the runtime
    overpotential for electrochemical Processes only (clamped at a barrierless
    floor), so **one compiled binary runs at any Phi**.
  - New `[dissolution]` spec block (`DissolutionSpec`); new `input.ini` keys
    `physics.overpotential_phi_eV`, `physics.dissolution_prefactor_Hz`,
    `physics.max_dissolution_events`; `n_vac_max` sizing now budgets dissolution
    events; per-rank and aggregate summaries report `n_dissolution`.
  - New `ni_dissolution_demo` model + a vacancy-free pure-Ni example slab.
  - Tests: `test_dissolution_rate.py`, `test_dissolution_translate.py`, and a
    build+run `test_dissolution_smoke.py` (verifies a dissolution fires, a
    vacancy is created, and the first-event rate scales as `exp(Phi/kT)`).
- **Configurable dissolution rate law** (`[dissolution].rate_law`). `"clamped"`
  (default) keeps the barrierless floor (`k <= nu_E`) and regenerates
  `proclist.{c,h}` byte-identically to the pre-slot codegen; `"tafel_ceiling"`
  + `ceiling_Hz` emits `k = min(ceiling_Hz, nu_E*exp((Phi - E_bare)/(kB*T)))`
  for electrochemical Processes (no floor), via three `proclist.h` template
  slots (`{rate_law_comment}`, `{ceiling_block}` before `{hop_gate_block}`,
  `{rateconst_eval_block}`) holding a header tag, a
  `PYLATKMC_DISSOLUTION_CEILING_HZ` define and the law's `rateconst_eval`;
  `proclist.c` is law-independent. At hop gate m = 0 the `tafel_ceiling`
  `proclist.h` is byte-identical to the one the original rate-law commit
  6db9eb6 (Pub 3 A12 pin) emits; only the header matches, so A12 rebuilds
  still need 6db9eb6. `DissolutionSpec` rejects unknown keys. The spec's
  `ceiling_Hz > nu_E_Hz` check does not cover the runtime override
  `physics.dissolution_prefactor_Hz`, and codegen warns about it.
  The Python mirror lives in the new pylatkmc-only
  `pylatkmc/dissolution_rate_law.py`, so `dissolution_rate.py` stays
  byte-identical to pyKMC's copy. `RateConst` layout and runtime C unchanged.
  Tests: `test_dissolution_rate_law.py` (validator, committed
  `ni_dissolution_demo` regenerates unchanged, header goldens for both laws,
  both laws with the hop gate on, PYTHONHASHSEED determinism, C<->Python
  agreement via ctypes).
- `test_dissolution_rate.py`: the pyKMC parity check can no longer pass by
  skipping. A hermetic test pins `sha256(pylatkmc/dissolution_rate.py)` to
  pyKMC's copy (`SK_dissolution` 650bd097); the live grid test reads
  `PYKMC_DISSOLUTION_RATE_PATH` (skips with a reason when unset, fails when set
  to a missing file, asserts byte equality when present).

### Changed

- **A rejected event is removed from the table and the step is drawn again.** Before, an event
  that `state_apply_actions` refused (species mismatch, full vacancy list) still added a step
  and its time, counted as a dissolution, and could add a false displacement.
  - Now it is deleted from that step's table and r1, r2 are drawn again. `dt` adds the wait of
    every draw, so it stays exact (Exp of the allowed rate); `k_tot` is the accepted draw's. If
    nothing is left the step is a trap (`-ENODATA`).
  - The first rejection on each rank prints a note on stderr.
  - Runs without rejections are unchanged. Runs at the `max_dissolution_events` cap change:
    `n_dissolution` is now the true count and steps cost more.
  - No regeneration is needed: the runtime reads the new `State.last_apply_rc`, placed after
    the incremental `changed` pointer so the ctypes test mirrors keep their prefix.
  - Incremental builds re-match a rejected anchor on the next step, and replay-order builds
    replay the step's deletions, so both still equal the full rebuild.
- **`surface_subsurface_exchange_up`/`_down` are gated out of v0.3 translation.** Every
  curated row is a genuine 2-mover event (`n_moved` = 2, second mover ~2.37 Å). The 2-action
  swap fired them as single-atom interlayer hops at the exchange's barrier and ν₀, including a
  near-barrierless `exchange_down nv1=5` bucket. They join the new
  `translator._MULTI_MOVER_GATED_FAMILIES`. `translate_all` gains
  `on_gated_family(family_id, n_buckets, n_events)`, and `pylatkmc-gen build` prints every gated
  family it skips, the adatom-gated ones included (previously silent). All three models
  regenerate: 350 → 318 Processes. Model kinetics change; `ni_example`'s MSD/Arrhenius
  cross-check predates this.
- **No coupling to a sibling PyKMC_Analysis checkout.** PyKMC_Analysis is now a
  separate public repo (<https://github.com/Kerrator/PyKMC_Analysis>) whose
  classification outputs and `audit_log.csv` are git-ignored, per-user files.
  - `ni_fe_cr_v1` vendors its family table under `data/` (byte-identical to the
    table it read before, so its `generated/` proclist is unchanged);
    `ni_dissolution_demo` reuses it. Both drop the never-read `primary` and
    `fallback_scalar` paths. Every model now regenerates from a bare clone, and a
    test rejects spec data paths outside the repo. A missing `family_table` now
    raises a `FileNotFoundError` that names the path and the fix.
  - `pylatkmc.ingest.build_curated_catalogue` and `family_assignment` no longer
    default to an `audit_log.csv`: pass `--audit PATH` or `--no-audit`; a named
    audit file that does not exist is an error.
  - `tests/ingest` reads live outputs from `PYKMC_ANALYSIS_OUTPUT_DIR` (legacy
    `PYKMC_KMC_ROOT` still works) and skips when the files are absent.

### Fixed

- **Lost output fails the replica in every build.** A failed write, flush or
  close of `trajkmc.xyz` or `pykmc.out` was caught only by an OBSERVE build
  that observed, and `summary.json`'s open and close results were ignored, so
  a full disk could leave cut-short files behind an exit 0. Each is now
  `-EIO` (exit 1), a trapped run's `-ENODATA` included.
- **`k_event` reports the selection rate.** Under a
  `physics.dissolution_prefactor_Hz` override `pykmc.out` logged the baked
  dissolution rate while events were drawn with the overridden one.
- **The `tafel_ceiling` override warning** no longer claims an override at or
  above the ceiling pins every dissolution rate: the cap follows the
  exponential, so it pins barriers up to `kB*T*ln(prefactor/ceiling_Hz)`.
- **OBSERVE builds reject a `[section]` name of 64+ characters** instead of
  truncating it into another section.
- **Channel collisions compare `(family_id, mover)` pairs**, so `("x/y", "z")`
  and `("x", "y/z")` (both `x_y_z`) are reported.
- **A failed replica is no longer reported as a success.** A replica that failed
  in setup kept `run_rc` 0, the process always exited 0, and an earlier run's
  summaries survived in a reused output folder.
  - A setup failure is counted in `n_failed` with its error code.
  - If any replica fails, every rank exits 1. A trap (`run_rc` = `-ENODATA`)
    counts in `n_failed` and exits 1 on every rank. An `ENODATA` error from
    opening a file is reported as `-EIO`, so it cannot pass as a trap.
  - If startup fails on any rank, no replica runs and every rank exits 1, or 2
    if a rank was given no input file; before, the other ranks could hang. An
    input path that opens but cannot be read, such as a folder, now fails.
  - At startup each rank deletes its old `replica_NNNN/summary.json`, and rank 0
    the old `aggregate_summary.json`; one that cannot be deleted fails startup.
    A rank with no input file, or one it cannot read or rejects, deletes
    nothing, so read the exit status too.
  - If rank 0 cannot write `aggregate_summary.json` (or the gather fails),
    every rank exits 1; before, the failure was ignored and the job exited 0.
  - Output files of completed and trapped runs are byte-identical to before.

- **`physics.max_dissolution_events` no longer wraps.** The uint64 budget was
  cast straight to int32, so 2^31 and 2^64 - 1 became negative and 2^32 + 3
  became 3, each leaving the default 4 vacancy slots, and a budget near
  INT32_MAX overflowed `n_vac_initial + slack`. A budget at or past INT32_MAX
  now saturates to the "every site" request (`INITCONFIG_VAC_CAPACITY_ALL`),
  and `initconfig_load` caps the list at n_sites, so any budget of at least
  n_sites - n_vac_initial means every site. Smaller budgets are unchanged.

Candidates for v0.4 (none committed):

- Bystander runtime support — implement count-tuple expansion in
  `_expand_bystanders` for catalogues that emit species-count axes
  (e.g. `n_Fe_1nn`). The codegen hook is in place; today the function
  raises `NotImplementedError` for any Process with non-empty
  `bystanders`.
- Layer-index gating — the `li=k` bucket axis is currently dropped
  silently with a translator warning. Needs `site_class`-based
  Conditions for proper layer pinning.
- Per-arrangement Processes — when intra-bucket Eₐ_std is wide, split
  bucket-aggregated Processes into per-catalogue-row Processes for
  finer fidelity.
- Adatom-region Process catalogue — re-classify upstream events to add
  `species[NC_NN1_UP_*] == Ni` Conditions distinguishing adatom-down
  vs interlayer-hop arms (forward exchange-up events).

---

## [0.3.0] — 2026-05-07

### Added

- **`ShellCondition` IR class** (`pylatkmc/processes.py`): a hard count
  gate at `(coord, shell, species)` requiring exactly `count`
  matching neighbours. Threads catalogue bucketing
  (e.g. `nv1=4_nv2=1`) through to runtime so a Process discovered at
  high vacancy density can no longer fire on configurations that
  don't match.
- **`Process.shell_conditions`** field (default `()`); cross-validator
  rejects coords that appear in both `ShellCondition` and `Bystander`.
- **`load_bucket_exclusions`** helper in `translator.py`: reads a
  user-flagged CSV (`flag` column with `K`/`S`/`?`) and returns the
  set of (family_id, bucket_id) pairs to drop from translation. Used
  for opt-in pruning of suspect catalogue entries.
- **`_shell_conditions_from_bucket_key`**: decodes bucket IDs
  (`nv1=k_nv2=m`, `li=k_nv1=m`) into ShellConditions at the mover
  coord, per the upstream `corrected_nvac_nn1` convention (counts at
  `coord_mover_initial`, expected = 8 for surface, 12 for bulk).
- **3-adatom-layer support** in `tools/build_initial_config.py` and
  `tools/xyz_to_kmcinit.py` (`--n-adatom-layers N`): adds N empty
  FCC(100) layers above the top atom layer, giving forward
  exchange-up events landing positions for adatoms.
- **`tools/xyz_to_kmcinit.py`**: convert pyKMC `initial_config.xyz`
  files directly into pylatkmc `.kmcinit` format. Reconstructs the
  full lattice grid from atom positions, identifies vacancy sites by
  cKDTree mismatch, builds 1NN/2NN CSR with PBC, writes the binary.
- **End-to-end regression test** (`test_one_vac_no_high_density.py`):
  drives the binary on a real pyKMC-converted 1-vacancy config and
  asserts no `nv1>=2` Process ever fires in `pykmc.out`. Captures
  the v0.2 → v0.3 regression directly.
- **9 new decision-tree codegen tests** (count-loop emission, dedup,
  bare/gated mix, Bystander stub, determinism, `cc -Werror` compile
  gate on a multi-bucket fixture).
- **8 new IR tests** (ShellCondition construction, validation,
  hashability, JSON round-trip, Bystander-overlap rejection).
- **7 new translator tests** (bucket-key → ShellCondition emission,
  axis dispatch, backward-compat flag).

### Changed

- `_emit_simple_2action_hop` now emits ShellConditions by default;
  pass `emit_shell_gates=False` to recover v0.2 behaviour.
- `compile_decision_tree` runs `_expand_bystanders` before the
  dedup pass (no-op for current catalogue; v0.4 hook).
- Decision-tree leaves now group Processes that share Conditions but
  differ in `shell_conditions`, deduplicating CSR-walking count loops
  on `(coord, shell, species)` and emitting one `if`-gate per Process.
- `runtime/src/core/state.c:state_alloc` now allocates `species` of
  length `n_sites + 1`, with `species[n_sites] = 255` as a sentinel
  for out-of-lattice neighbour reads.
- `runtime/src/core/lattice.c:lattice_build_coord_table` fills
  missing-neighbour entries with the stub site index `n_sites`
  instead of `-1`. Eliminates the bus-error in `touchup_a` when a
  surface site's `NC_NN1_UP_*` resolves to nothing.

### Fixed

- **Spurious high-vacancy-density Process firings on a 1-vacancy
  system** — the v0.2 root cause. Translator dropped bucket keys
  during translation; `surface_1nn_inplane / nv1=4_nv2=1` fired
  ~33 % of events on a 1-vacancy slab where nv1=4 cannot physically
  occur. v0.3 ShellConditions gate this exactly.

### Validated

End-to-end sweep on 80 configurations (10 vacancy counts × 8
temperatures, 500k steps × 4 MPI replicas):

| n_vac | v0.2 Eₐ | v0.3 Eₐ | v0.3 R² |
|---|---|---|---|
| 1 | 0.220 | **0.627** | **1.000** |
| 2 | 0.229 | **0.573** | 0.997 |
| 3 | 0.230 | 0.558 | 0.995 |
| 4 | 0.239 | 0.482 | 0.971 |
| 5–10 | 0.22–0.26 | 0.40–0.49 | 0.92–0.98 |

Mean v0.3 Eₐ = **0.485 eV**.

### Test totals

163 → **188** unit tests passing.

### Commits

- bc0957a — v0.3.0: ShellCondition gates Process firing by catalogue bucket key

---

## [0.2.0] — 2026-05-06

### Added

- **Pattern-DB pipeline** replacing the v0.1 9-axis flat rate cube
  with a kmos-style decision tree. `pylatkmc-gen build <spec>` reads
  the curated FCC family CSV and emits a single `proclist.c`
  (decision tree + apply functions + rate table). The cube codepath
  is gone.
- **C runtime** with `avail_sites` (O(1) swap-last add/del),
  `active_filter` (coordination-based active-site gate),
  `state_apply_actions` (atomic multi-site Action application), and
  `coord_table` (per-site neighbour-direction lookup).
- **Catalogue translator** (`pylatkmc/translator.py`) producing a
  list[Process] from `rate_lookup_table_family.csv`. ~358 Processes
  for the production ni_fe_cr_v1 model.
- **Decision-tree codegen** (`pylatkmc/decision_tree.py`) — port of
  kmos's `_write_optimal_iftree` to C-emission. Greedy partitioning
  on most-shared CoordOffset; nested species-switch tree; leaf =
  `avail_sites_add(as, P, site)`.
- **NeighbourCode** direction enum (FCC-shaped, 23 codes) replacing
  the integer `(di, dj, dk)` IR. `lattice_build_coord_table()` walks
  each site's CSR and matches against canonical Cartesian deltas.
- **MPI ensemble** runs one independent simulation per rank;
  `MPI_Gather`-based aggregator writes per-rank +
  `aggregate_summary.json`.
- **Documentation**: `docs/PATTERN_DB.md` (architecture reference),
  `docs/HOW_IT_WORKS.md` (worked-example trace), updated
  `KMOS_COMPARISON.md` and `PYKMC_INTEGRATION.md`.
- **GitHub Actions CI** (`.github/workflows/tests.yml`): pytest on
  Linux + macOS × Python 3.10–3.13, plus a 1000-step end-to-end
  smoke run.

### Fixed

- **Codegen non-determinism**: `_most_shared_coord` previously broke
  ties via `-hash(coord)`, which depends on `PYTHONHASHSEED`. Two
  invocations on the same input produced byte-different
  `proclist.c`. Replaced with stable `str(coord)` lex-sort key;
  added regression test.

### Test totals

156 → **162** (with the determinism regression test).

### Commits

- 70e55f5 — M-E: Docs + CI for v0.2.0 release; fix codegen non-determinism
- e9e973a — M-D-Prep + M-D: Hard cutover to kmos-style pattern-DB pipeline
- d2ea83c — M-C: Runtime data structures (avail_sites + active_filter +
  state_apply_actions)
- 8d6807f — M-B: Decision tree codegen (port of kmos _write_optimal_iftree)
- 68cd9da — M-A.5+A.6+A.7: Translate all 12 fit-barrier families + CLI
  + production smoke
- 661bdff — M-A.3+A.4: Catalogue family rate table → Process IR
- d92cec4 — M-A.2: Catalogue Ea statistics → Process rate constants
- c9f264e — M-A.1: Add pattern-DB IR (Process, Condition, Action,
  Bystander, CoordOffset)

---

## [0.1.0] — pre-2026-05-06 (deprecated)

The original 9-axis flat rate cube. Replaced wholesale by v0.2.0.
See `e9e973a` for the cutover commit and `docs/PATTERN_DB.md` for
the design rationale.

[Unreleased]: https://github.com/Kerrator/pylatkmc/compare/v0.3.0...HEAD
[0.3.0]: https://github.com/Kerrator/pylatkmc/releases/tag/v0.3.0
[0.2.0]: https://github.com/Kerrator/pylatkmc/releases/tag/v0.2.0
[0.1.0]: https://github.com/Kerrator/pylatkmc/releases/tag/v0.1.0
