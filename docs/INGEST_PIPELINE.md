# Ingest pipeline runbook

End-to-end: from pyKMC simulation output to a compiled, HTST-rated pylatkmc model. All steps
live in `pylatkmc.ingest` (the moved bridge) except the classifier + audit UI, which live in
[PyKMC_Analysis](https://github.com/Kerrator/PyKMC_Analysis), a separate public repo. Install the extra first:

```bash
pip install -e ".[ingest]"   # pandas, scipy, ase  (+ LAMMPS/pARTn/IRA/pyKMC on PATH for HTST)
```

See `CATALOGUE_SCHEMA.md` for every file's columns and `FAMILY_REGISTRY.md` for the families.

---

## 🔢 Stages

```mermaid
flowchart LR
    accTitle: Ingest pipeline stages
    accDescr: Classify events, assign families with audit, recover per-bucket Vineyard prefactors from trajectories with canonical fallback, build the rate table, then generate and run the pylatkmc model.

    s1["1 · classify<br/>(PyKMC_Analysis)"]
    s2["2 · families + audit"]
    s3["3 · ν₀ recovery<br/>(trajectory + canonical)"]
    s4["4 · rate table"]
    s5["5 · generate + run<br/>(pylatkmc core)"]
    s1 --> s2 --> s4
    s3 --> s4 --> s5

    classDef k fill:#dbeafe,stroke:#2563eb,stroke-width:2px,color:#1e3a5f
    classDef n fill:#fef9c3,stroke:#ca8a04,stroke-width:2px,color:#713f12
    classDef o fill:#dcfce7,stroke:#16a34a,stroke-width:2px,color:#14532d
    class s1 k
    class s2,s3,s4 n
    class s5 o
```

### 1 · Classify (PyKMC_Analysis repo)

Turn per-sim `reference_table.pickle` into `classified_events.csv`. Run the classification
parts in PyKMC_Analysis's `Analysis/classify_lattice_events_parts/`; outputs land in
`PYKMC_ANALYSIS_OUTPUT_DIR`. Human audit (the Dash `event_viewer`) writes a per-user
`audit_log.csv` there. *(Runtime: minutes; one-off per dataset.)*

### 2 · Families + audit · 4 · Rate table — one pass

```bash
python -m pylatkmc.ingest.build_curated_catalogue \
    --events  .../classified_events.csv \
    --audit   .../audit_log.csv \
    --out-events .../classified_events_with_families.csv \
    --out-rate   .../rate_lookup_table_family.csv \
    --prefactors-bucket .../family_prefactors_bucket.csv \
    --prefactors        .../family_prefactors.csv
```

`--audit` is required; pass `--no-audit` instead if you have no audit log (every event is then
seeded by the registry). Assigns families (audit-aware) and aggregates barriers per
`(family_id, family_bucket_id)`, joining
ν₀ with **per-bucket → per-family → k0** precedence (`nu0_source` column records which). *(Seconds.)*

> Stage-by-stage equivalents remain: `python -m pylatkmc.ingest.family_assignment` then
> `python -m pylatkmc.ingest.build_family_rate_table`.

### 3 · ν₀ recovery (HTST — needs LAMMPS)

**Primary — from real trajectories** (per-bucket Vineyard ν₀ for every family with events,
including the 2-atom exchange/migration families):

```bash
python -m pylatkmc.ingest.cli recover \
    --rate-table .../rate_lookup_table_family.csv \
    --classified .../classified_events_with_families.csv \
    --T 500 --per-bucket 5 \
    --out-bucket   .../family_prefactors_bucket.csv \
    --out-family   .../family_prefactors.csv \
    --out-geometry .../recovery_audit.csv
    # --potential defaults to 'auto' (resolved per-sim from input.in: NiAlH / FeNiCr)
    # --families surface_1NN_inplane,...   to scope; --no-verify to skip firing-step provenance
```

Per geometry: catalogue cluster → frozen-boundary partial Hessian (`n_zero_modes = 0`, dx = 0.01,
auto-freeze gated to surface movers) → `vineyard_prefactor`. Gates (Ea, single imaginary mode,
1–50 THz range) drop bad geometries; the bucket median is written. *(Runtime: ~20 s/event, hundreds
of events — run in the background.)*

**Fallback — canonical slabs** for zero/low-event families (e.g. `bulk_1NN_inplane`):

```bash
python -m pylatkmc.ingest.htst.canonical_kappa --all-families \
    --out-csv .../family_prefactors.csv --T 500
```

After (3), re-run (4) so the new ν₀ lands in `rate_lookup_table_family.csv`.

### 5 · Generate + run (pylatkmc core — no ingest deps)

```bash
pylatkmc-gen build  models/<model>/<model>.kmcspec.toml      # spec + rate table → proclist.{c,h}
pylatkmc-gen provenance models/<model>/<model>.kmcspec.toml  # ν₀ coverage report (htst vs k0)
cmake -B build -DMODEL=<model> && cmake --build build         # → build/pylatkmc_<model>
mpirun -n 1 build/pylatkmc_<model> input.ini                  # runtime-T: any physics.temperature_K
```

Set `prefactor_style = "htst"` in the spec's `[rate_data]` to use the recovered ν₀; `"constant"`
uses the global `k0`. Rates are computed at the **runtime** temperature (one binary, any T).

---

## ✅ Sanity checks

- **Coverage:** `pylatkmc-gen provenance` (or the `nu0_source` column) should show which families are
  `trajectory_bucket` / `family` / `k0`.
- **Cross-validation:** recovered surface_1NN `nv1=0_nv2=1` ν₀ ≈ 13.13 THz.
  The recovery gate accepts 1–50 THz inclusive and flags values outside that range.
- **Full-system boundary check** (`tools/htst_fullsystem_xcheck.py`): for events that fired
  on-cadence, the 128-atom cluster-direct ν₀ agrees with the full-slab-boundary ν₀ to **9–16 %**
  (ratio 1.09–1.16, IRA alignment RMSD ~0.00 Å) — confirming the cluster frozen boundary is
  adequate, so cluster-direct recovery is trustworthy.
- **Idempotency:** re-running `recover` upserts the same `(family, bucket, T)` rows.
- **Tests:** `pytest tests/ingest` (49 fast + 1 LAMMPS-backed Hessian test).

## ⚠️ Gotchas

- Some alloy sims have **empty `pykmc.out`** (incomplete runs) — cluster-direct ν₀ is unaffected;
  only the firing-step *provenance* is skipped.
- ν₀ is **strongly bucket-dependent** (surface_1NN: 4.7→26.9 THz with vacancy count) — prefer the
  per-bucket join over a family median.
- `representative_row_indices` are **positional `.iloc[]` indices** into
  `classified_events_with_families.csv`, not `idx_ref`.
- The legacy `fix_catalogue_nvac.py` n_vac post-patch is being retired by an upstream classifier
  fix; until then, the committed rate table reflects the patched bucketing.
