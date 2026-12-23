# CLAUDE.md

Guidance for Claude Code in this repository. This file + `docs/` are authoritative; verify any
claim against source. (The old `.agents/AGENT.md` was **deleted** — it documented a retired
flat-rate-cube / `ratebuilder.py` / `.kmcrt` architecture that no longer exists.)

Keep papers, research notes and internal memos private. See [public content](CONTRIBUTING.md#public-content) for citation rules.

## What pylatkmc is

Species-aware **on-lattice kinetic Monte Carlo** (FCC), v0.3, Python 3.10–3.13. A TOML model spec
plus a curated FCC family rate catalogue (CSV) are translated by Python **codegen** into one
specialised C file, compiled against a static C+MPI runtime into **one binary per model**. Design
(spec-driven codegen, pattern-DB decision tree, O(1) avail-sites/BKL) is ported from kmos.

Three layers, one direction of dependency:

1. **Python codegen** — `pylatkmc/`: `loader.py` (TOML → `ModelSpec`), `translator.py`
   (family CSV → `list[Process]`), `decision_tree.py` (Processes → nested-switch `touchup_a` +
   rate table), `codegen.py` (`generate()` → `proclist.{c,h}`). `processes.py` is the frozen
   pydantic Process IR; `spec.py` the spec contract; `rate_expression.py`/`dissolution_rate.py`
   the rate laws.
2. **Generated C** — `models/<name>/generated/proclist.{c,h}`: model-specific, **committed** so
   users compile without regenerating. Codegen emits **only** these two files.
3. **Static C runtime** — `runtime/src/{core,io,mpi}/`: model-agnostic backbone (lattice/coord
   codes, state, avail_sites, active_filter, KMC step loop, INI/kmcinit/xyz I/O, per-rank MPI
   replicas). Never generated.

`pylatkmc/ingest/` is the optional pyKMC→pylatkmc bridge (builds the curated catalogue + HTST ν₀
prefactors); **the core never imports it**. Install via `pip install -e ".[ingest]"`.

## The CLI

`pylatkmc-gen` has **exactly four** subcommands (`pylatkmc/cli.py`): `build` (the only writer →
`<spec_dir>/generated/proclist.{c,h}`), `info`, `processes` (read-only; `--family-csv` optional),
`clean`. There is **no** `rate`/`provenance` subcommand. The ingest pipeline is a **separate** CLI:
`python -m pylatkmc.ingest.cli recover …` (one subcommand).

## Models

| Model | What | Regenerates in a bare clone? |
|---|---|---|
| `ni_example` | self-contained pure-Ni demo; **vendors** its catalogue in `data/` | **yes** — start here |
| `ni100_flat` | vacancies on a flat Ni(100) surface: only the `surface_1NN_inplane` rows of `ni_example`'s table, constant k0. With the whole table, top-layer vacancies sink below the surface | **yes** — vendors its 22 rows in `data/` |
| `ni_fe_cr_v1` | production Ni-Fe-Cr | **yes** — vendors `data/rate_lookup_table_family.csv`, a byte-identical copy of `ni_example`'s pure-Ni table (no Fe/Cr rows yet) |
| `ni_dissolution_demo` | electrochemical dissolution demo; reuses `ni_fe_cr_v1`'s catalogue for hops + an analytical `[dissolution]` family from a local `epsilon_table.toml` | **yes** — `family_table` points at `../ni_fe_cr_v1/data/` |
| `nife_sharedhop`, `nicr_sharedhop`, `nife_sharedhop_fe`, `nicr_sharedhop_cr` | dealloying controls: tier-1 NiFe / NiCr w9 models with ONE hop table for both species (the alloy's Ni F4 fit, or for the `_fe` / `_cr` models the dissolver's own Fe / Cr fit); only Fe / Cr dissolves. The two NiCr models floor hop barriers at 0.22 eV for n = 1, 2, 3 (Fu & Tsong 2000 Ni adatom, interim stand-in for Cr) and set `hop_min_final_coordination = 1` | **yes, but only with** `tools/gen_mapped_hop_model.py` (command in each spec header) — `pylatkmc-gen build` skips the unknown hop family (`hop_ni`/`hop_fe`/`hop_cr`; no hops at all) and lets Ni dissolve |
| `nicr_sharedhop_cr_ctrlhop`, `nicr_sharedhop_cr_hybridhop` | DIAGNOSTIC variants of `nicr_sharedhop_cr` for the parting-limit ratio scan; only the hop table differs. `ctrlhop` uses the Au-Ag control law Ea = 0.3115 n for every bucket; `hybridhop` keeps the floored Cr F4 law for n <= 4 and uses 0.3115 n for n >= 5. Not campaign models | same as above (`--hop hop_cr=Ni,Cr --dissolver Cr`, command in each spec header) |
| `nicr_sharedhop_cr_mehl001`, `nicr_sharedhop_cr_slope032` | DIAGNOSTIC variants of `nicr_sharedhop_cr` for the parting-limit composition scan: floored Cr F4 for n <= 4, then Ea = E0 + 0.322 (n - 4) eV (slope from Mehl et al. 1999). E0 is 0.610 eV for `mehl001` and 0.53207 eV for `slope032` (continuous at n = 4). Not campaign models | same as above (`--hop hop_cr=Ni,Cr --dissolver Cr`, command in each spec header) |
| `nicr_sharedhop_cr_mehl001_m3x141`, `nicr_sharedhop_cr_mehl001_m3x120` | DIAGNOSTIC variants of `nicr_sharedhop_cr_mehl001` (move-ablation arm M3): mehl001 plus the opt-in `[exchange]` family (`pylatkmc/exchange.py`), an exposed atom (>= 1 Vacant 1NN) swapping labels with a 1NN atom of the other species (Ni/Cr) in the layer below, both orientations at `Ea_eV` = 1.41 (EAM A4x adatom exchange on Ni(100)) / 1.20 eV (sensitivity), `prefactor_Hz` = 1e13, coordination-independent. Not campaign models | same as above (`--hop hop_cr=Ni,Cr --dissolver Cr`, command in each spec header) |

All of them also **compile** standalone from their committed `generated/` proclist. The catalogue
producer, [PyKMC_Analysis](https://github.com/Kerrator/PyKMC_Analysis), is a separate public repo
whose outputs (`rate_lookup_table_family.csv`, `audit_log.csv`, …) are git-ignored, per-user files;
never point a spec at a sibling checkout — copy a refreshed table into `models/<m>/data/` and commit
it with `generated/`.

## Rates are evaluated at RUNTIME, not baked (the biggest trap)

`RateConst = {prefactor_Hz, Ea_eV, is_electrochemical, _pad}` (24 B). `rateconst_eval(rc, T, φ)`
computes the rate at run time. **One binary runs at any temperature and any overpotential** — there
is no T-mismatch error path anywhere. Do **not** re-bake T into the prefactor. (Older `docs/` pages
and the deleted `.agents/AGENT.md` claim rates are baked-per-T and that a T-mismatch errors in
`state.c` — both false.)

## Invariants — things that break silently

- **Diffusion hops are HARDCODED to mover species `'Ni'`.** `codegen.generate()` calls
  `translate_all()` with no `mover_species`, so every hop emits `SP_NI` regardless of
  `spec.species` (`translator.py` default `'Ni'`). Only **dissolution** is species-aware. A non-Ni
  model compiles and runs but never diffuses its real species — no error at any stage.
- **`RateConst` is typedef'd in TWO translation units** — `decision_tree.emit_rate_table` (into
  `proclist.c`) and `codegen._PROCLIST_H_TEMPLATE` (into `proclist.h`); `proclist.c` does **not**
  include `proclist.h`. `_Static_assert(sizeof==24)` guards size, **not field order**. A one-sided
  reorder passes the assert and reads garbage rates.
- **Codegen must be byte-deterministic** across `PYTHONHASHSEED`. Tie-breaks use stable string
  sorts — never `hash()`/set/dict iteration order. A regression test diffs two seeds.
- **`generated/proclist.{c,h}` is committed; CI links it and never regenerates/diffs it.** Any
  emitter change that alters output requires regenerating **every** model's proclist and committing
  it. Every model regenerates from its vendored `data/` table, so there is no excuse for a
  partial set.
- **`ShellCondition` (default `op='eq'`) is an exact-count gate with a `-1` sentinel.** A coord
  that resolves to an absent/stub site leaves the count at `-1`, which matches no count (incl. 0),
  so the Process **silently never fires** — looks like "rate too low," not "gate never matched."
- **`coord_table` absent-neighbour sentinel is `n_sites`, NOT `-1`** (and `species[n_sites]=255`
  makes void reads a no-op). Three docstrings still say `-1` (`lattice.h`, `coord_codes.h`) — they
  are wrong; **don't** change the sentinel to match them (→ out-of-bounds / corruption).
- **Hops ignore the landing site unless the gate is on.** `rate_data.hop_min_final_coordination =
  m` (strict int 0..11, **default 0 = off**; `nicr_sharedhop` and `nicr_sharedhop_cr` set 1, every other in-repo model is off) gives each hop one
  `ShellCondition(NC_ANCHOR, 1nn, "Occupied", op='ge')` at `>= m+1` (1NN direction) or `>= m`
  (2NN): the mover keeps >= m occupied 1NN at the landing site, excluding its origin. Ungated,
  atoms hop onto sites with 0 occupied neighbours and freeze there. `RateData` accepts unknown keys,
  so a misspelt key is silently ignored; trust `build`'s `hop landing-site gate ON` line. The gate
  protects **only the mover**: a hop can still strand a bystander that rested on the mover alone,
  or a whole cluster connected to the slab through the mover, whose atoms all keep neighbours,
  and dissolution can strand atoms.
- **`op='ge'` exists only at `NC_ANCHOR` with `count >= 1`** (validator-enforced, so a lower bound
  never meets the `-1` sentinel). **`"Occupied"` is a reserved pseudo-species** (rejected as a spec
  species, any case): present non-Vacant 1NN, counted over the CSR with `_sp < SP_COUNT`, so the
  255 void never counts as support; never count it through `coord_table` lookups. **Only `ge`
  triples are hoisted** (once per `case SP_VACANT`); `eq` gates keep the leaf path, which is why
  ungated proclists stay byte-identical. Don't hoist `eq` gates.
- **`PYLATKMC_HOP_MIN_FINAL_COORDINATION` in `proclist.h` is the only record that a binary is
  gated.** It is derived from the emitted Processes (minimum over hops; absent if any hop is
  ungated), not from the spec. Out-of-repo generators (`auag_generate.py`, `tier1_generate.py`) must
  pass `min_final_coordination=` themselves **and** call `_build_proclist_h(spec, procs)`;
  `_build_proclist_h(spec)` alone emits no macro.
- **Detached removal (`physics.detached_removal_every = K > 0`) evaporates the slab on an ungated
  model**: each check deletes the refilled dust population, substrate included. `kmc_run` warns on
  stderr (once per rank) when K > 0 and the macro is absent; the run itself is unchanged. On a
  gated model removal is not only cleanup: at Au-Ag Ag75 (K=1000, 6e7 steps, 3/3 seeds) it deleted
  17% of all atoms, including a piece that reattaches with K=0. At Ag56 it removed 0. Production
  default is off (K = 0, ruled 2026-11-23).
- **A rejected event is removed and the step redrawn.** When `state_apply_actions` refuses the
  selected event, `kmc_step_once` deletes it from that step's table and draws again: one step,
  nothing counted, `k_tot` from the accepted draw, and `dt` the sum of every draw's wait (exact;
  keeping only the last draw's wait, as pyKMC does, runs the clock short). Generated apply
  functions discard the return code, so kmc.c reads `State.last_apply_rc`: an apply path that
  bypasses `state_apply_actions` cannot signal a rejection. Incremental builds must route the
  deletion through `incremental_reject` (anchor → changed set; replay log), or the pair never
  comes back and the oracle reports it missing. `last_apply_rc` sits **after** the incremental
  `changed` pointer; keep new `State` fields at the end and update every ctypes mirror
  (`test_state_apply_actions`, `test_state_remove_detached`, `test_hop_gate_runtime`).
- **Dissolution under-budgeting caps events with one stderr note.** The vac list is fixed-size
  (`n_vac_initial + max(max_dissolution_events, 4)`); past the cap every dissolution is rejected
  and redrawn, so the run goes on as hops (or traps) with slower steps. Budget
  above the number of dissolvable atoms. Default `max_dissolution_events=0` ⇒ only 4 events;
  default `overpotential_phi_eV=0` ⇒ effectively no dissolution at all. **`detached_removal_every
  = K > 0` removes the cap**: `replica.c` then sizes the vac list to every site
  (`INITCONFIG_VAC_CAPACITY_ALL`), so `max_dissolution_events` is ignored and nothing is ever
  rejected for a full list. Parting also reserves every site, even with K = 0. To exercise
  the cap, run with K = 0 and parting off. The budget
  saturates, never wraps: the list holds at most n_sites, so any budget >= n_sites -
  n_vac_initial (and any value >= 2^31, which `replica.c` maps to the sentinel) means every
  site. `INITCONFIG_VAC_CAPACITY_ALL` is `INT32_MAX`, so the sentinel and a huge budget agree.
- **`dissolution_prefactor_Hz` runtime override** silently replaces the baked prefactor for **all**
  electrochemical Processes when `> 0` (a value of exactly `0` means "use baked," not "set to 0").
  It also **bypasses the `tafel_ceiling` check** `ceiling_Hz > nu_E_Hz` (spec-only). The ceiling
  caps the rate *after* the exponential, so an override at or above it pins at the ceiling every
  dissolution with `Ea - phi <= kB*T*ln(override/ceiling_Hz)` (barriers above 0 included), not
  every dissolution: larger barriers still give `override*exp(-(Ea - phi)/(kB*T))`. Codegen warns
  for such specs. `pykmc.out`'s `k_event` is the rate the event was selected with (the overridden
  one; `avail_sites_rate`), while `Ea_eV` stays the baked barrier.
- **`KB_EV_PER_K` has one source** (`rate_expression.py`), mirrored into the generated C macro and
  into `dissolution_rate.py` (test-guarded). Don't introduce a second kB. Keep `dissolution_rate.py`
  pure-stdlib and **byte-identical** to pyKMC's `pykmc/dissolution_rate.py` (hermetic sha256 pin in
  `test_dissolution_rate.py`; the live grid test runs only with `PYKMC_DISSOLUTION_RATE_PATH` set,
  and fails if it is set but empty or not a file).
  pylatkmc-only dissolution logic goes in `dissolution_rate_law.py`, never in `dissolution_rate.py`.
- **The dissolution rate law (`[dissolution].rate_law`) lives only in `proclist.h`.** `"clamped"`
  (default) floors the barrier (`k <= nu_E`); `"tafel_ceiling"` drops the floor and caps at
  `ceiling_Hz`. It is rendered through three `_PROCLIST_H_TEMPLATE` slots (`{rate_law_comment}`,
  `{ceiling_block}` before `{hop_gate_block}`, `{rateconst_eval_block}`); `proclist.c` and
  `RateConst` are law-independent, and codegen does not pass the law to the translator (the
  diagnostic `rate_constant` is the phi = 0 rate, where both laws agree). A spec that omits the key
  gets `clamped`; `DissolutionSpec` forbids unknown keys, so a misspelt one fails to load. Editing the template moves the header goldens in
  `test_dissolution_rate_law.py` (default = pre-`rate_law` header; `tafel_ceiling` = the 6db9eb6
  Pub 3 A12 pin's header) — re-baseline only on purpose.
- **`[exchange]` (opt-in, default absent) is a species swap, not a hop.** `ExchangeSpec` has no defaults and forbids unknown keys; `codegen.build_processes` and `tools/gen_mapped_hop_model.py` append its 8 Processes after dissolution (anchor = upper atom, partner = `NC_NN1_DOWN_*`, gate `ANCHOR 1nn Vacant >= min_vacant_nn1`). Exposure counts Vacant sites only, so an atom of a full top lattice layer (no up neighbours) never exchanges. `min_vacant_nn1 >= 1` keeps every eligible anchor inside the active filter; both swapped sites go through `state_apply_actions`, so the incremental rebuild covers them (oracle-tested in `test_exchange.py`). Exchanges return `HopOutcome` (-1, -1), like dissolution, and trigger the one-time MSD note.
- **`key.axes` / rate-cube machinery is validated but VESTIGIAL.** `spec.py` still enforces
  `Key/KeyAxis`, the permanent `site_class`/`direction` axes, and `n_cube_entries()`, and the
  loader **requires** a `[[key.axes]]` block — but the translator → IR → decision-tree path drives
  emission, *not* the axes. Don't present axes as the codegen driver.
- **Bystanders are a stub** — `_expand_bystanders` raises; non-scalar `rate_constant` raises.
  Today's catalogue emits none, so these hard-fail only if a future catalogue adds species-count
  axes.
- **Observation hooks (`-DPYLATKMC_OBSERVE`, default OFF) must leave OFF builds untouched.** An
  OFF Release binary is sha256-identical to the off-build of `OFF_BASE` in
  `tests/unit_py/test_incremental_build.py` (now `d1384b0`, the last commit that changed the off
  runtime on purpose), and passing `-DPYLATKMC_OBSERVE=OFF` builds the same binary as omitting
  it. That holds because every use is under
  `#ifdef PYLATKMC_OBSERVE`, `observe.c` is empty without it, and the channel table at the end of
  `proclist.h` is inside `#ifdef PYLATKMC_OBSERVE_TABLES`, which only `observe.c` defines. New
  struct fields (`KmcContext.obs`, `KmcRunConfig.stop_rule`, `InputConfig.observe_*`/`.stop_rule`)
  are appended **last** under the `#ifdef` (ctypes tests read struct prefixes); nothing goes into
  `ReplicaStats` (MPI_BYTE gather). Channel labels never reach `proclist.c`: relabelling changes
  `proclist.h` only. Counts increment once per **accepted** step (before detached removal), so their
  sum equals `st->step`; inside Step 3's redraw loop `observe_before_event` runs before every apply
  attempt but only stages the pre-event state, and `observe_after_event` (after the loop) writes the
  staged fixed-clock snapshots with the accepted draw's time — a rejected draw is never counted or
  written. `event_counts.csv` has no initial *native* row, but a fixed-clock target before the
  first event gives `fixed` rows at step 0 (all counts 0). Hop channels are per mover
  (`<family_id>_<mover>`, `translator.observation_channel`); labels must be C identifiers (codegen
  re-checks), and codegen **fails** if sanitising makes two (family_id, mover) pairs share a
  default label (`a-b`/`a.b`, `Ni`/`NI`, `x/y`+`z`/`x`+`y/z`; `observation_channel_collisions`,
  which compares (family_id, mover) as pairs); an explicit shared
  label is not a collision. `[observe]` values, `run.stop_rule`, any unknown `[observe]` key
  (e.g. `observe.event_count`), any `section.key` of 128+ characters (`set_key` returns
  `-EINVAL`) and any section name of 64+ characters (it would be truncated into another section)
  fail `input_config_load`; that propagation is OBSERVE-only, so OFF builds still ignore
  `set_key`'s return (unknown and overlong keys are skipped, overlong sections truncated). `kmc_check_stop_rule` runs before
  `observe_open`. A trap does not mask an I/O error: a failed observation close or native-stream
  flush turns `-ENODATA` into `-EIO` (exit 1); native streams and `summary.json` are checked in
  every build (see Exit status). Hooks read state only — no RNG draw — so native
  outputs stay byte-identical while observing. `_build_proclist_h(spec)` without the Process list
  emits no channel table, and an OBSERVE build of that header fails at compile time (the
  `#error` in `observe.c`). The committed `tests/fixtures/reach/tier1_nife_w9/generated/
  proclist.h` was such a header (its out-of-repo `tier1_generate.py` omits the Process list); it
  was regenerated from that generator's own inputs with the Process list passed — `proclist.c` and
  the rest of the header byte-identical, only the channel table added — so it builds OBSERVE ON.
  Don't paste a channel table into a header by hand.
- **Inert INI keys**: `summary_every` (`summary.json` is written once at end only),
  `rng_replay_path`, and `ratetable_path` are accepted but never acted on.

## Build / run / test — facts (procedures live in skills & agents)

```bash
pip install -e ".[dev]"                                  # pydantic/numpy + pytest/ruff/mypy
pylatkmc-gen build models/<m>/<m>.kmcspec.toml           # → generated/proclist.{c,h}
cmake -B build -DMODEL=<m> && cmake --build build -j4    # → build/pylatkmc_<m> (MPI + C11 required)
mpirun -n N build/pylatkmc_<m> input.ini                 # one KMC replica per rank
pytest tests/unit_py/ -q                                 # the default + only CI suite
ruff check pylatkmc/ tests/ tools/ && mypy pylatkmc/     # ruff = hard gate; mypy strict, advisory
```

- `-DMODEL` is a **CACHED** cmake var (default `ni_fe_cr_v1`) — re-run the configure step when
  switching models. `REQUIRE_GENERATED=ON` (default) hard-fails if `generated/` has no `.c`.
- Outputs: `<output_root>/replica_NNNN/` (`trajkmc.xyz`, `pykmc.out`, `summary.json`) + rank-0
  `aggregate_summary.json`. OBSERVE builds may add `event_counts.csv`, `fixed_clock.{csv,xyz}`
  (`docs/HOW_IT_WORKS.md`, "Observation hooks"). `pykmc.out` columns (space-delimited, 9):
  `step time_s dt_s n_vac k_tot k_event Ea_eV proc_id site` — **no** motif/direction column.
  Full INI key list: `set_key` in `runtime/src/io/config_reader.c`.
- Exit status (`runtime/src/main.c`, the same on every rank): **0** = every replica completed.
  A trap (`run_rc` = `-ENODATA`, no event left) exits 1 and counts in `n_failed`.
  A run (trapped or not) that lost native
  output — a failed write, flush or close of `trajkmc.xyz`/`pykmc.out` (checked at the end of
  `kmc_run` in every build; OBSERVE builds that observe also check at each sample) or of the
  per-rank `summary.json` — is `-EIO`, so it exits 1; so is a failed observation file close.
  **1** = any replica failed (setup or
  inside `kmc_run`, or lost output), any rank failed startup, or `aggregate_summary.json` could not be written.
  **2** = usage (a rank was given no input file). Startup failures run no replica.
- Build the `.kmcinit` referenced by `paths.initconfig_path` with `tools/build_initial_config.py`
  or `tools/xyz_to_kmcinit.py` — don't hand-roll the binary format (the `initconfig.h` docstring's
  field order is stale; `initconfig.c` is authoritative).
- `tests/unit_py/` is the only suite a bare `pytest`/CI runs. ctypes tests skip without `cc`;
  compile-gate tests skip without cmake/MPI; many tests skip on missing toolchain/data/personal
  paths — **a green run with many skips means little**. `tests/ingest/` needs `[ingest]` extras and
  is **not** collected by default; its two live-catalogue tests read `PYKMC_ANALYSIS_OUTPUT_DIR`
  (legacy: `PYKMC_KMC_ROOT` = a workspace with `apps/PyKMC_Analysis/`) and skip when the files are
  absent. `ingest.build_curated_catalogue` / `family_assignment` require `--audit PATH` or
  `--no-audit` (no default audit log). mypy is advisory in CI (`continue-on-error`).

## Where procedures and depth live

- **Dispatched sub-agents** (`.claude/agents/`, zero trigger surface — invoke via the `Task` tool):
  `engine-codegen-runtime` (spec/codegen/runtime edits, add species/family, regenerate), 
  `curate-rate-catalogue` (build the catalogue + HTST ν₀; formerly `ingest-htst-bridge`),
  `cross-engine-validation` (MSD/diffusivity vs off-lattice pyKMC).
- **Skills** (`.claude/skills/`, auto-trigger): `build-run-model`, `verify-pylatkmc-change`.
- **Docs** (`docs/`): `PATTERN_DB.md` (primary: CSV → IR → decision tree → avail_sites → BKL →
  state), `ARCHITECTURE.md`, `HOW_IT_WORKS.md`, `CATALOGUE_SCHEMA.md`, `FAMILY_REGISTRY.md`,
  `INGEST_PIPELINE.md`, `KMOS_COMPARISON.md`, `PYKMC_INTEGRATION.md`. Several predate the
  dissolution merge and still describe the baked-rate model / stale test counts — trust code.

## Agent skills

Per-repo config for the engineering-pipeline skills (`to-prd`, `to-issues`, `triage`, …), written
by `configure-engineering-workflow` (2026-07-17):

- **Issue tracker — local markdown** (`docs/agents/issue-tracker.md`): issues/PRDs live under
  `.scratch/<feature-slug>/` (gitignored, machine-local). No GitHub Issues; PRs are not a triage
  surface.
- **Triage labels** (`docs/agents/triage-labels.md`): the five canonical roles keep their default
  strings (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`), recorded
  in each issue file's `Status:` line.
- **Domain docs** (`docs/agents/domain.md`): single-context — `CONTEXT.md` + `docs/adr/` at the
  repo root (neither exists yet; skills proceed silently until they do).
