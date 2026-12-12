"""Shared helpers for the PYLATKMC_INCREMENTAL tests.

Builds run on committed fixture proclists (tests/fixtures/reach), copied into a
temporary source tree because CMake reads only models/${MODEL}. Slabs are
committed fixtures too, so nothing here needs scipy. Nothing here regenerates
a committed proclist or writes into the checkout.
"""

from __future__ import annotations

import ctypes
import gzip
import json
import os
import shutil
import struct
import subprocess
import sys
from array import array
from dataclasses import dataclass
from pathlib import Path

import pytest

from pylatkmc import codegen, load
from pylatkmc.processes import Action, Condition, CoordOffset, Process, ShellCondition

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
FIXTURES = REPO_ROOT / "tests" / "fixtures" / "reach"
SLABS = FIXTURES / "slabs"
REACH_TOOL = REPO_ROOT / "tools" / "gen_reach_template.py"

B1 = "ctrl_auag623"
B1_PHI = 2.9073
T_K = 623.0
# Long B1 stress trajectories can stall after a slow dissolution followed
# by a fast hop at 623 K. Keep the step counts and narrow the rate span.
B1_STRESS_K = 950
RUNTIME = REPO_ROOT / "runtime" / "src"
DRIVER = Path(__file__).parent / "_incremental_test_driver.c"
INTERNALS = Path(__file__).parent / "_incremental_internals.c"
TEST_HASH = "unit-test-hash"
SP_VACANT, SP_NI, SP_FE = 0, 1, 2


def source_tree(dst: Path, model: str = B1, model_src: Path | None = None) -> Path:
    """Copy of the build inputs, with the fixture installed as models/<model>."""
    dst.mkdir(parents=True, exist_ok=True)
    shutil.copy2(REPO_ROOT / "CMakeLists.txt", dst / "CMakeLists.txt")
    shutil.copytree(REPO_ROOT / "runtime", dst / "runtime")
    (dst / "tools").mkdir(exist_ok=True)
    shutil.copy2(REACH_TOOL, dst / "tools")  # only on-builds run it
    install_model(dst, model, model_src)
    return dst


def install_model(tree: Path, model: str = B1, model_src: Path | None = None) -> None:
    src = (model_src or FIXTURES / model) / "generated"
    shutil.copytree(src, tree / "models" / model / "generated")


def configure(
    src: Path, build: Path, *options: str, model: str = B1
) -> subprocess.CompletedProcess:
    if shutil.which("cmake") is None:
        pytest.skip("cmake not on PATH")
    res = subprocess.run(
        ["cmake", "-S", str(src), "-B", str(build), f"-DMODEL={model}", *options],
        capture_output=True,
        text=True,
    )
    if res.returncode != 0 and "Could NOT find MPI" in res.stderr:
        pytest.skip("MPI not available")
    return res


def build(src: Path, build_dir: Path, *options: str, model: str = B1) -> Path:
    cfg = configure(src, build_dir, *options, model=model)
    assert cfg.returncode == 0, f"cmake configure failed:\n{cfg.stdout}\n{cfg.stderr}"
    res = subprocess.run(
        ["cmake", "--build", str(build_dir), "-j", "4"], capture_output=True, text=True
    )
    assert res.returncode == 0, f"cmake build failed:\n{res.stdout}\n{res.stderr}"
    binary = build_dir / f"pylatkmc_{model}"
    assert binary.is_file()
    return binary


@dataclass
class Kmcinit:
    """The parts of a .kmcinit the tests read."""

    raw: bytes
    n: int
    nn1_offsets: array
    nn1_indices: array
    layer: array
    species: array
    species_offset: int

    @classmethod
    def read(cls, path: Path) -> Kmcinit:
        raw = path.read_bytes()
        assert raw[:8] == b"KMCICv01"
        (header_len,) = struct.unpack_from("<I", raw, 8)
        header = json.loads(raw[12 : 12 + header_len].rstrip(b"\0"))
        n, m1, m2 = header["n_sites"], header["nn1_count"], header["nn2_count"]
        off = 12 + header_len + 4 + 12 * n  # payload_version, positions
        nn1_off = array("i", raw[off : off + 4 * (n + 1)])
        off += 4 * (n + 1)
        nn1_idx = array("i", raw[off : off + 4 * m1])
        off += 4 * m1 + 4 * (n + 1) + 4 * m2  # nn2 CSR
        layer = array("b", raw[off : off + n])
        off += 2 * n  # layer_index, site_class
        return cls(raw, n, nn1_off, nn1_idx, layer, array("B", raw[off : off + n]), off)

    def nn1(self, site: int) -> array:
        return self.nn1_indices[self.nn1_offsets[site] : self.nn1_offsets[site + 1]]

    def write(self, path: Path, species: array) -> Path:
        assert len(species) == self.n
        start = self.species_offset
        path.write_bytes(self.raw[:start] + species.tobytes() + self.raw[start + self.n :])
        return path


def make_slab(dst: Path, name: str = "b1_8x8x10") -> Path:
    """A committed slab (tests/fixtures/reach/slabs/README.md), unpacked to `dst`."""
    dst.write_bytes(gzip.decompress((SLABS / f"{name}.kmcinit.gz").read_bytes()))
    return dst


def skip_unless_launchable(binary: Path) -> None:
    """Skip only if MPI cannot start a process here, never because a run failed.

    With no argument the binary only starts MPI, prints its usage and exits 2,
    before any of the code under test runs.
    """
    probe = subprocess.run([str(binary)], capture_output=True, text=True)
    if probe.returncode != 2 or "usage:" not in probe.stderr:
        pytest.skip(f"MPI cannot launch a binary here: {probe.stderr[:200]}")


def run_kmc(
    binary: Path,
    slab: Path,
    work: Path,
    steps: int,
    removal_every: int = 0,
    sample_every: int = 1,
) -> tuple[subprocess.CompletedProcess, Path]:
    """Run one replica (singleton MPI) at B1's conditions; returns (process, output root)."""
    work.mkdir(parents=True, exist_ok=True)
    ini = work / "input.ini"
    ini.write_text(
        "[run]\n"
        f"max_steps = {steps}\n"
        f"sample_every = {sample_every}\n"
        "base_seed = 20260815\n"
        "[paths]\n"
        f"initconfig_path = {slab}\n"
        "output_root = .\n"
        "[physics]\n"
        "temperature_K = 623.0\n"
        f"overpotential_phi_eV = {B1_PHI}\n"
        "max_dissolution_events = 50000\n"
        f"detached_removal_every = {removal_every}\n"
    )
    proc = subprocess.run([str(binary), ini.name], cwd=work, capture_output=True, text=True)
    return proc, work


def shared_lib(
    out_dir: Path, name: str, sources: list[Path], *flags: str, include: tuple[Path, ...] = ()
) -> Path:
    """Compile `sources` into a shared library; returns its path."""
    if shutil.which("cc") is None:
        pytest.skip("cc not on PATH")
    lib = out_dir / f"lib{name}.{'dylib' if os.uname().sysname == 'Darwin' else 'so'}"
    cmd = ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-DNDEBUG", "-fPIC", "-shared"]
    cmd += [*flags, "-I", str(RUNTIME / "core")]
    for inc in include:
        cmd += ["-I", str(inc)]
    cmd += [*(str(s) for s in sources), "-lm", "-o", str(lib)]
    res = subprocess.run(cmd, capture_output=True, text=True)
    assert res.returncode == 0, f"{name} failed to compile:\n{res.stderr}"
    return lib


def _synthetic_processes() -> list[Process]:
    anchor, read, centre, px = (
        CoordOffset(code=f"NC_{c}") for c in ("ANCHOR", "NN2_DIAG_PP", "NN2_DIAG_MM", "NN1_PX")
    )

    def proc(name: str, rate: float, conditions: list, actions: list, shell: tuple = ()) -> Process:
        return Process(
            name=name,
            family_id=name,
            Ea_eV=0.0,
            rate_constant=rate,
            prefactor_Hz=rate,
            conditions=tuple(Condition(coord=c, species=s) for c, s in conditions),
            actions=tuple(Action(coord=c, before=b, after=a) for c, b, a in actions),
            shell_conditions=shell,
        )

    two_fe_at_centre = ShellCondition(coord=centre, shell="1nn", species="Fe", count=2)
    return [
        # No vacancy needed: enrols at an inactive anchor if one is touched.
        proc("ni_to_fe", 1.0, [(anchor, "Ni")], [(anchor, "Ni", "Fe")]),
        # READ outside nn1.
        proc("fe_to_ni", 2.0, [(anchor, "Fe"), (read, "Ni")], [(anchor, "Fe", "Ni")]),
        # SHELL centre outside nn1, not itself read.
        proc("fe_leaves", 0.2, [(anchor, "Fe")], [(anchor, "Fe", "Vacant")], (two_fe_at_centre,)),
        proc("refill", 0.1, [(anchor, "Vacant")], [(anchor, "Vacant", "Ni")]),
        proc(
            "hop",
            0.3,
            [(anchor, "Vacant"), (px, "Ni")],
            [(anchor, "Vacant", "Ni"), (px, "Ni", "Vacant")],
        ),
    ]


def write_synthetic_model(out: Path) -> Path:
    """The synthetic model's proclist.{c,h}, written by the real emitter."""
    spec = load(FIXTURES / B1 / f"{B1}.kmcspec.toml")
    processes = _synthetic_processes()
    out.mkdir(parents=True, exist_ok=True)
    (out / "proclist.c").write_text(codegen._build_proclist_c(processes, spec))
    (out / "proclist.h").write_text(codegen._build_proclist_h(spec, processes))
    return out


def write_1nn_only_template(directory: Path) -> Path:
    """A template with no READ and no SHELL: the negative control's reach.

    The reach is then anchor + nn1(anchor), so K = changed sites + their nn1.
    """
    directory.mkdir(parents=True, exist_ok=True)
    header = directory / "pt_reach_template.h"
    header.write_text(
        "#ifndef PT_REACH_TEMPLATE_H\n"
        "#define PT_REACH_TEMPLATE_H\n"
        "static const int PT_READ_CODES[] = { 0 };\n"
        "static const int PT_N_READ = 0;\n"
        "static const int PT_SHELL_CODES[] = { 0 };\n"
        "static const int PT_N_SHELL = 0;\n"
        "#endif\n"
    )
    return header


def runtime_lib(
    out_dir: Path,
    model: str = B1,
    defines: tuple[str, ...] = (),
    template_dir: Path | None = None,
    generated: Path | None = None,
    internals: bool = False,
) -> ctypes.CDLL:
    """The whole runtime (minus MPI) on a fixture proclist, plus the test driver.

    `generated` names another directory holding a proclist.{c,h}. `internals`
    compiles _incremental_internals.c in place of incremental.c.
    An incremental library takes its reach template from `template_dir`, or
    else generates the model's.
    """
    out_dir.mkdir(parents=True, exist_ok=True)
    generated = generated or FIXTURES / model / "generated"
    if "-DPYLATKMC_INCREMENTAL" in defines:
        if template_dir is None:
            template_dir = out_dir
            proclist = generated / "proclist.c"
            cmd = [sys.executable, "-I", str(REACH_TOOL), str(proclist)]
            cmd.append(str(template_dir / "pt_reach_template.h"))
            res = subprocess.run(cmd, capture_output=True, text=True)
            assert res.returncode == 0, res.stderr
        # incremental.c includes exactly this file, as it does in a CMake build.
        header = template_dir / "pt_reach_template.h"
        defines = (*defines, f'-DPT_REACH_TEMPLATE_HEADER="{header}"')
    sources = [
        *sorted((RUNTIME / "core").glob("*.c")),
        *(RUNTIME / "io" / f for f in ("initconfig.c", "pykmc_out.c", "xyz_writer.c")),
        generated / "proclist.c",
        DRIVER,
    ]
    if internals:
        sources = [INTERNALS if s.name == "incremental.c" else s for s in sources]
    # The generated proclist has unused parameters in some apply functions.
    flags = ["-Wno-unused-parameter", *defines]
    path = shared_lib(out_dir, f"runtime_{model}", sources, *flags, include=(generated,))
    lib = ctypes.CDLL(str(path))
    sim, i32, u64 = ctypes.c_void_p, ctypes.c_int32, ctypes.c_uint64
    i32p, u8p = ctypes.POINTER(i32), ctypes.POINTER(ctypes.c_uint8)
    api = {
        "open": (sim, [ctypes.c_char_p, ctypes.c_double, ctypes.c_double, u64, u64]),
        "close": (None, [sim]),
        "step": (ctypes.c_int, [sim]),
        "draw": (ctypes.c_int, [sim, i32p, i32p, ctypes.POINTER(ctypes.c_double)]),
        "run": (ctypes.c_int, [sim, u64]),
        "full_rebuild": (None, [sim, u8p]),
        "table": (None, [sim, u8p]),
        "r_tot": (ctypes.c_double, [sim]),
        "set_species": (ctypes.c_int, [sim, i32, ctypes.c_uint8]),
        "n_sites": (i32, [sim]),
        "n_procs": (i32, []),
        "species": (u8p, [sim]),
        "coord_table": (i32p, [sim]),
        "lattice": (ctypes.c_void_p, [sim]),
        "steps": (u64, [sim]),
        "n_detached_removed": (u64, [sim]),
    }
    if "-DPYLATKMC_INCREMENTAL" in defines:
        api["mark_changed"] = (None, [sim, i32])
        api["changed"] = (i32, [sim, i32p])
    if "-DPYLATKMC_INCREMENTAL_ORACLE" in defines:
        api["oracle_checks"] = (u64, [sim])
        api["oracle_failures"] = (u64, [sim])
        api["add_pair"] = (None, [sim, i32, i32])
        api["del_pair"] = (None, [sim, i32, i32])
        api["clear_table"] = (None, [sim])
        api["set_rate"] = (None, [sim, i32, ctypes.c_double])
        api["forget_changes"] = (None, [sim])
        api["settle"] = (ctypes.c_int, [sim])
        api["oracle"] = (ctypes.c_int, [sim])
        api["inc"] = (ctypes.c_void_p, [sim])
    if internals:
        api["fail_alloc"] = (None, [ctypes.c_int])
        api["flip_active"] = (None, [ctypes.c_void_p, i32])
        api["before_stamp_wrap"] = (None, [ctypes.c_void_p])
    for fn, (restype, argtypes) in api.items():
        getattr(lib, f"inc_test_{fn}").restype = restype
        getattr(lib, f"inc_test_{fn}").argtypes = argtypes
    return lib


class Sim:
    """One replica in a runtime_lib."""

    def __init__(
        self,
        lib: ctypes.CDLL,
        slab: Path,
        phi: float = B1_PHI,
        seed: int = 20260815,
        removal_every: int = 0,
        temperature: float = T_K,
    ) -> None:
        self.lib = lib
        self.h = lib.inc_test_open(str(slab).encode(), temperature, phi, seed, removal_every)
        assert self.h, "inc_test_open failed"
        self.n_sites = lib.inc_test_n_sites(self.h)
        self.n_procs = lib.inc_test_n_procs()

    def __enter__(self) -> Sim:
        return self

    def __exit__(self, *exc: object) -> None:
        self.lib.inc_test_close(self.h)

    def species(self) -> bytes:
        return ctypes.string_at(self.lib.inc_test_species(self.h), self.n_sites)
