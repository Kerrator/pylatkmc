"""Byte-level regression tests for the regular FCC(100) builder."""

import hashlib
import os
import subprocess
import sys
from pathlib import Path

import pytest

from tools.slab_substrate_patch import CR, FE, NI, Slab, patch

BUILDER = Path(__file__).resolve().parents[2] / "tools" / "build_initial_config.py"


def build(path: Path, args: str, hash_seed: int) -> str:
    return subprocess.run(
        [sys.executable, str(BUILDER), *args.split(), "-o", str(path)],
        env={**os.environ, "PYTHONHASHSEED": str(hash_seed)},
        check=True,
        capture_output=True,
        text=True,
    ).stdout


# Complete files from de7dede1, including the header, float32 positions,
# both CSR shells, direction bytes and species after the seeded vacancy draw.
@pytest.mark.parametrize(
    ("args", "digest"),
    [
        ("--nx 6 --ny 6", "6e3227fc1f2ea63211418feaaa55dedd6b8934a1e49e847318d6e6e607df5e0a"),
        (
            "--nx 2 --ny 1 --nz 4",
            "847bb9cd08c2265bb2235d459cb3e40bf3ecf892f6c250e6a8c2b498c8d0ea72",
        ),
        (
            "--nx 7 --ny 4 --nz 5 --n-adatom-layers 2 --seed 133 --composition Ni90_Fe5_Cr5 "
            "--vacuum-layers 1.25 --n-vacancies 3 --vacancy-layer 2",
            "87aec06f12cc4b115c5563951e20c663f53563402f35d364d6ea19ddf1d080be",
        ),
    ],
)
def test_stock_bytes(tmp_path: Path, args: str, digest: str) -> None:
    raw = tmp_path / "slab.kmcinit"
    build(raw, args, 1)
    assert hashlib.sha256(raw.read_bytes()).hexdigest() == digest


@pytest.mark.parametrize("hash_seed", [1, 67890])
def test_seeded_alloy_and_frozen_base(tmp_path: Path, hash_seed: int) -> None:
    raw = tmp_path / "raw.kmcinit"
    frozen = tmp_path / "frozen.kmcinit"
    build(
        raw,
        "--nx 5 --ny 7 --nz 6 --n-adatom-layers 3 --seed 17 --composition Ni43_Cr57 "
        "--n-vacancies 0",
        hash_seed,
    )
    patch(raw, frozen, cr_pct=57, record=tmp_path / "builder.json")
    assert hashlib.sha256(raw.read_bytes()).hexdigest() == (
        "0222ac2bfcaa777ffb61ffd6f42c5c7b7ea5aacf852d4be8dccbaed56d0941f2"
    )
    assert hashlib.sha256(frozen.read_bytes()).hexdigest() == (
        "8cf9f039bd26b9e55c769b15aa0168269680ec5ed278fbb7ceb91b1e81160516"
    )


def test_three_species_composition(tmp_path: Path) -> None:
    """Builder and patcher report the atoms in the file, not the request or a subset."""
    raw, dest = tmp_path / "raw.kmcinit", tmp_path / "slab.kmcinit"
    printed = build(
        raw,
        "--nx 12 --ny 12 --nz 10 --n-adatom-layers 3 --seed 447 --n-vacancies 0 "
        "--composition Ni20_Fe77_Cr3",
        1,
    )
    report = patch(raw, dest)
    slab = Slab.read(raw, backed=False, alloy=(NI, FE, CR))
    patched = Slab.read(dest, alloy=(NI, FE, CR)).species
    assert patched == bytes([NI]) * 288 + slab.species[288:]
    line = printed.split("composition: ")[1].split(" in ")[0]
    for name, code in (("Ni", NI), ("Fe", FE), ("Cr", CR)):
        made = float(line.split(name + " ")[1].split("%")[0])
        assert made == pytest.approx(100 * slab.species.count(code) / 1440, abs=0.1)
        true = 100 * patched[288:1440].count(code) / 1152
        assert report["at_pct"][name] == pytest.approx(true, abs=0.1)
    with pytest.raises(ValueError, match="species"):
        Slab.read(dest)  # the NiCr parting tools use this default


@pytest.mark.parametrize("layers", [4, 7, 128])
def test_open_z_csr(tmp_path: Path, layers: int) -> None:
    raw = tmp_path / "slab.kmcinit"
    build(raw, f"--nx 3 --ny 4 --nz {layers - 1} --n-adatom-layers 1 --n-vacancies 0", 1)
    # This independent scalar reader checks both offset ranges, each sorted
    # row against periodic FCC neighbours and every direction byte.
    slab = Slab.read(raw, backed=False)
    assert slab.header["nn1_count"] == slab.area * (12 * layers - 8)
    assert slab.header["nn2_count"] == slab.area * (6 * layers - 4)
