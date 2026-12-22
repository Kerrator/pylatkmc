# NiCr parting pilots

Use a fresh Release build from a clean commit. The four supported pilot models
are `nicr_sharedhop_cr_mehl001`, its `_m3x141` and `_m3x120` variants, and
`nicr_sharedhop_cr_slope032`. Use their committed mapped proclists.

```sh
model=nicr_sharedhop_cr_mehl001
cmake -S . -B "build/$model" -DMODEL="$model" -DCMAKE_BUILD_TYPE=Release \
  -DPYLATKMC_OBSERVE=ON -DPYLATKMC_INCREMENTAL=ON -DPYLATKMC_REPLAY_ORDER=ON \
  -DPYLATKMC_INCREMENTAL_ORACLE=OFF
cmake --build "build/$model" -j4
```

The new keys require **PYLATKMC_OBSERVE=ON**. The unmodified OFF binary
warns and ignores them, including the base switch. Always use the pilot
launcher below for accepted runs. For a direct run such as a sparse video,
use `python tools/parting_run.py BINARY RUN_DIRECTORY` with a fresh directory,
local `input.ini` and `slab.kmcinit` and the paths shown below. This requires
an incremental OBSERVE build. It checks the binary digest, queries the compiled
model, revision and rebuild mode with `--parting-identity` and produces no
pilot receipt. Both launchers check the INI before starting and fail on
configuration warnings. SHA-256 uses CommonCrypto
on macOS and OpenSSL Crypto elsewhere. Use the path of the executable when
launching. A plain full-rebuild observer build stamps the commit at configure
time, so configure it again after changing source. The acceptance tool requires
the incremental replay build and checks its build manifest.

## Inputs

Create a builder FCC(100) slab with no initial vacancies in the metal, at
least one vacant adatom layer, no extra vacuum spacing and a pure Ni bilayer.
The substrate tool requires a new destination and reports the exact alloy
counts and atomic percentages. Only the two base planes are replaced. The
original random placement of the alloy is preserved. It also accepts Fe, so a
slab can hold Ni, Fe and Cr together. The parting tools on this page refuse such
a slab. Run it directly with a model that has hop rates for all three. None is
committed here (`ni_fe_cr_v1` moves only Ni), and a model without them leaves the
others frozen without a warning. Generate one with `tools/gen_mapped_hop_model.py`,
for example `--hop FAMILY=Ni,Fe,Cr --dissolver Fe`.

```sh
python tools/build_initial_config.py --nx 24 --ny 24 --nz 28 --n-adatom-layers 3 \
  --n-vacancies 0 --composition Ni35_Cr65 --seed 304 -o raw.kmcinit
python tools/slab_substrate_patch.py raw.kmcinit slab.kmcinit --cr-pct 65 --record builder.json
```

The patcher checks the Ni-then-Cr NumPy draw from the nominal percentage,
seed and shape, including the two planes it will replace. Its version 1
builder record pins these inputs and both slab digests. The launcher repeats
the draw and verifies the record. It checks the exact canonical builder header,
positions, site classes, layers, direction families and both ordered FCC
neighbor lists. The OBSERVE loader also checks the lengths and both CSR
ranges before using the indices. Pair identical records across models and
base modes. A slab cannot be reused for two compositions of one arm and seed.

Use a fresh pilot directory with only `builder.json`, `slab.kmcinit` and
`input.ini`. Use case-sensitive section and key names with one `key=value`
per line. Use unsigned decimal counts and finite decimal or scientific
notation for real numbers. Either `#` or `;` starts a comment. Unknown or
duplicate sections and keys, partial numbers and colon assignments fail.
Omit inert `summary_every`, `ratetable_path` and `rng_replay_path`. Parting
forces event counts, so an explicit `event_counts=0` fails preflight.
An analysis-only run can use the following settings.

```ini
[run]
max_steps = 100000000
max_time_s = 2
sample_every = 50000
base_seed = 2026121201
write_xyz = 0
write_log = 0
[paths]
initconfig_path = slab.kmcinit
output_root = .
[physics]
temperature_K = 623
overpotential_phi_eV = 4.30
frozen_base = 1
[observe]
parting = 1
snapshots = 1
targets_s = 0.0005,0.025,0.1,0.5,1,1.5,2
```

* Parting reserves one vacancy slot per lattice site, even without cleanup.
  Omit `physics.max_dissolution_events`; an explicit request remains in the
  manifest but cannot cap parting. Acceptance requires the full site capacity.
* `physics.frozen_base` defaults to 0. With 1 the runtime probes the generated
  action lists once on a coordinate row whose entries are the direction codes.
  A process can enroll only if none of its writes land on z=0 or 1. Both planes
  still contribute to coordination. This works for either hop endpoint, swaps
  and dissolution, including the full table used by the oracle. If enabled,
  detached removal also protects the two planes.
* `run.write_log` and `run.write_xyz` independently default to 1. XYZ controls
  both the native and old fixed-clock XYZ streams. Enable both switches for
  dual output. **Every pilot with XYZ requires sample_every=1** so every
  target state has a matching frame. Reserve that setting for tiny audits.
  With XYZ off, a pilot requires `observe.snapshots=1` and allows sparse
  native samples. Logging is optional. For a tiny dual-output audit use
  both writers, stride 1 and optionally snapshots too.
* `observe.snapshots` defaults to 0 and requires parting when enabled. It
  records complete occupancies independently of both trajectory writers.
* `observe.parting` defaults to 0. With 1 it enables exact channel counters
  and requires positive `sample_every`. Supply up to 256 strictly increasing
  positive seconds in `observe.targets_s` on one line (default 2). Use the
  older uniform `fixed_clock_count` separately. The pilot protocol requires
  2 s in the schedule. Set the time limit to at least the last target.
* Target records use the state in force at the specified time. A strictly
  later draw is excluded from all target fields. At equality the completed
  event and cleanup are included, even at terminal equality. The stop record
  may include a later event. A step cap before a target fails. A trap retains
  its nonzero replica status and makes every rank exit 1. Neither qualifies for acceptance.

## Records

Each replica gets a fresh directory. The runtime publishes `manifest.json`
after closing and hashing its outputs. It includes the build, input and slab
pins, seeds, realized alloy, shape, flags, protocol, file sizes and run status.
Schema 3 records removal cadence, configured and effective dissolution
prefactors in Hz, requested dissolution budget, allocated vacancy capacity
and stop rule. A zero override uses the generated 10 kHz prefactor in these
models. Both summaries carry `parting_schema=3`. They print temperature to
three decimal places. The manifest preserves the full parsed value.
`parting.jsonl` schema 3 holds one record per checkpoint. Steps count accepted
events. Sites and planes are zero-based, while XYZ IDs are site plus one.
The state clock is the normalized pair (`time_s`, `time_lo_s`). Compare
both words lexicographically, not their binary64 sum. A target is
(`target_s`, 0); (`next_s`, `next_lo_s`) is the accepted next event clock
for pre-event records, both null at a terminal tie. `high_repeats` counts
accepted steps whose high word did not change. Across a sparse interval
the other steps each require a distinct high-word increment; if the high
word never changes, each step requires a distinct low-word increment.
Schema-3 batch validation now requires this evidence, so older traces
must be checked with their matching tool revision. The packed stream is
unchanged: its clock is in the JSONL index, not the occupancy bytes.
`pykmc.out` prints the high word and wait with 17 significant digits,
enough to replay a single draw exactly. XYZ and summary times are rounded
views, not evidence of a tie.
Channel totals use the generated process dictionary. Each row of `layers`
is ordered from the bottom up, with the following integer columns.

| Index | Quantity |
|---|---|
| 0, 1, 2 | Ni, Cr, empty |
| 3 | Empty and connected to the ceiling |
| 4, 5 | Ni, Cr connected through solid to z=0 |
| 6, 7 | Cumulative Ni, Cr dissolved here |
| 8, 9 | Cumulative Ni, Cr removed as detached here |
| 10, 11 | Signed net Ni, Cr transferred here by hops and swaps |

Each validated action updates its own planes. The number of undepleted planes
within the top threshold region detects crossings in constant work per action.
Topology runs only at zero, native samples, targets, threshold transitions,
bottom attack checkpoints and stop. Wet void starts at the ceiling. Solid
starts at z=0. Both use the full 1NN graph with lateral periodicity.
`before_bottom` and `bottom` bracket Cr dissolution on z=2 until the first
wet, attached loss. Wet means at least one bath-connected vacant neighbour
immediately before the event. This measurement never gates the dynamics.
`bottom_access` means the bath reaches z≤2. `breakup` means more than 10% of
Ni above the base is detached. Their first observed times are sampled bounds.
Fast intervening changes may be missed. `hit` and `recross` concern depletion.
Both require a paired `before_crossing` with the same process and site,
even with cleanup enabled. A `cleanup_hit` first crosses during removal.
A `cleanup_restored` follows a paired ordinary recross undone by removal
in the same step. Both include per-plane `cleanup_cr` for that pass so the
pre-cleanup depth can be recovered. A zero initial Cr count blocks the depth
test. The threshold is the ceiling of 46% of the alloy planes, each depleted by at least 25% from the top down.

## Packed occupancies

With snapshots enabled, each JSONL row indexes one record in `snapshots.bin`
using its `kind`, `step`, `time_s` and a `snapshot` object with a zero-based
byte `offset` and the record's SHA-256 hex digest (`sha256`). The manifest
also pins the complete file. Records are contiguous and follow the JSONL
order, even for repeated states. The target uses the held occupancy.
For site i, extract the two bits at shift 2 × (i mod 4) from byte floor(i/4).
Codes 0, 1 and 2 denote vacancy, Ni and Cr. Code 3 is invalid. Unused high
bits must be zero. A 24 × 24 × 31 slab has 17,856 sites. Each record is
4,464 bytes, so 202 records need 901,728 bytes plus the JSONL index.

A cleanup-only hit is discovered after removal. Its row also indexes the
pre-event occupancy as `before_snapshot` immediately after the post-event
bytes, at step minus one and (`before_time_s`, `before_time_lo_s`). The runtime reconstructs it
from a journal of site writes on scheduled cleanup steps. Ordinary crossings
and bottom attacks use separate pre-event and post-event rows.

## Cost

The observer updates the integer ledger in O(1) per validated site action.
At a checkpoint, depth and output scale with the number of planes and the
two connectivity searches take O(sites + edges). Packing and hashing an
enabled checkpoint take O(sites). Repeated crossings, bottom
attacks and stride 1 can make these searches frequent. There is no
unconditional wetness search in the event loop.

Replay order separately scans and sorts the m eligible sites of the selected
process, costing O(m log m) for the sort. The full rebuild scans the lattice.
Detached removal floods the solid at its configured cadence. The optional
oracle performs its own full comparison and stays off for production.

## Acceptance

Place a JSON plan beside the run directories before starting any job. Use the
same plan for every invocation. Replace the illustrative pins with independent
SHA-256 digests and the full clean source commit. All combinations of the four
axes must appear exactly once. Pair the same slab and kinetic seed across arms
and base modes for each composition and slab seed. Unknown plan, build and
run fields are errors. All INIs are compared before launch, normalizing
defaults. Only the declared seed and base can change across INIs. A base
pair differs only in `frozen_base`. Validated results include the effective
`settings` from the checked manifest. Summaries group by model, nominal Cr
percentage, base, full `[nx, ny, n_layers]` shape and alloy thickness, not
just site count. The plan still requires one slab draw per composition and seed.

```json
{
  "commit": "<40 hex digits>",
  "models": ["nicr_sharedhop_cr_mehl001"],
  "cr_pct": [65], "bases": ["frozen"], "seeds": [304],
  "targets_s": [0.0005,0.025,0.1,0.5,1,1.5,2],
  "builds": {
    "nicr_sharedhop_cr_mehl001": {
      "binary": "<path relative to plan or absolute>",
      "binary_sha256": "<digest>"
    }
  },
  "runs": [{
    "tag": "m0_65_304_frozen", "model": "nicr_sharedhop_cr_mehl001",
    "cr_pct": 65, "base": "frozen", "seed": 304, "base_seed": 2026121201,
    "builder_sha256": "<digest>", "slab_sha256": "<digest>", "input_sha256": "<digest>"
  }]
}
```

```sh
python tools/parting_accept.py plan.json --run m0_65_304_frozen
python tools/parting_accept.py plan.json
```

The first command launches just one singleton MPI process and requires a zero
exit before reading results. An exclusive start marker, the runtime manifest
and the atomic receipt share one random launch ID. The process reads private
read-only copies under `inputs/`. Both sets of inputs and the build and
plan pins are rechecked before issuing a receipt. Preserve file timestamps
and use individual regular files throughout. Links and reversed start,
output or receipt chronology fail validation. Redirect command output outside the
run directory. A retry needs a fresh directory. The second command rechecks
every receipt, pin, row, clock, layer balance and requested output before
printing run results and group summaries. Keep the build directory available.
The validator checks every native XYZ frame with a separately constructed FCC
graph. It replays each generated event at its recorded site, applies cleanup
when due, and compares all site species. This includes the Cr-to-vacancy
change at the paired bottom attack. For stride 1, eligibility is recomputed
at each pre-frame using the pinned process names, coordination, exposure,
landing and frozen gates. The log must reproduce the selected rate, barrier
and total rate at writer precision. The validator cross-checks process labels
against the generated channel dictionary and reads the dissolution law from
the pinned header. Exchange is not inferred from the process count.

For sparse pilots, the validator unpacks every indexed occupancy, independently
rebuilds bath and solid connectivity, and checks all plane counts, access,
breakup, event brackets, action budgets and cross-plane traffic. For each
species it matches departures to arrivals and loss planes. In doubled FCC
coordinates the minimum cost cannot exceed exchanges plus twice the hops
minus the absolute signed hop displacement. A second assignment charges
unit moves using the maximum of dz, (dx+dy)/2 and (max(dx,dy)+dz)/2.
When the final action can be undone, both the whole interval and the
prefix excluding that action must fit their respective budgets. It checks
process eligibility against each recorded attack and crossing pre-state.
The first eligible stop must follow the time bracket, including when the
stop rule waits for the next sample. Sparse snapshots cannot establish
every intervening event or transient. Escape, return and Fe channels
are absent. Their counts must be zero. Replica, log, channel counters and
singleton aggregate must agree, including scheduled cleanup.

At 2 s read bottom-plane loss, the first wet attached attack, global dissolved
Cr divided by initial Cr, the legacy native-sample verdict, and retained
structure separately. A missing native sample yields a null verdict. A null
first time means no such observation through the horizon. The attached counts
exclude the base. The number of planes containing open void and attached solid
does not establish a persistent network. Step90 is a separate stop metric,
null for zero eventual loss or if no native sample attained it.

For a complete historical native trajectory use
`python tools/strict_parting.py RUN --n-alloy 26 --rule legacy`.
Use `legacy-resolved` to also require the original resolution flag for
`passes`. The scorer requires the slab, INI, successful summary, step zero
and every native sample through a sampled final step. It checks the six-place
XYZ coordinates against the exact float32 builder grid by site ID.
Vacancies are omitted or supplied explicitly as X or Vacant on an all-site
frame. The only other accepted names are Ni and Cr. Use `--json NEWFILE`
for an exclusive output. The scorer checks movement and earlier eligible
stops. When a manifest exists it binds the INI, slab, trajectory and summary
digests. Scores without one are labeled `unpinned-historical`. Keep all
snapshot and index files for spatial reanalysis at recorded times.
