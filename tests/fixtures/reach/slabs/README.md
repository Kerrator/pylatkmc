# Test slabs for the incremental build

Gzipped `.kmcinit` files, committed so that these tests need no scipy (CI
installs only `.[dev]`, and `tools/build_initial_config.py` needs scipy).

Each came from

```bash
python tools/build_initial_config.py --nx X --ny X --nz Z --composition NiA_FeB \
    --n-vacancies 0 --n-adatom-layers 3 --seed 301 -o slab.kmcinit
```

followed by setting every site of layers 0 and 1 to Ni (species code 1), as
`slab_substrate_patch.py slab.kmcinit 2` does, and gzip level 9 with mtime 0.

| File | X | Z | A | B |
|---|---|---|---|---|
| `b1_8x8x10` | 8 | 10 | 44 | 56 |
| `tier1_8x8x10` | 8 | 10 | 25 | 75 |
| `b1_16x16x20` | 16 | 20 | 44 | 56 |

`b1_16x16x20` is the smallest of the sizes tried that survives 1e4 steps of
the ungated B1 model with detached removal at K = 1.
