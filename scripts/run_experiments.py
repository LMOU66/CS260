"""Run the experiments of report Section 7 and store raw CSVs plus the environment record.

    py scripts/run_experiments.py --pilot                 # small pilot -> results/pilot/
    py scripts/run_experiments.py                         # full matrix -> results/
    py scripts/run_experiments.py --only bridge decrease  # selected experiments

Each experiment runs twice: bench_time (timing protocol, no counters) and bench_count
(operation counts and memory). Raw files: results/<exp>_time.csv and results/<exp>_count.csv.
"""
import argparse
import datetime
import json
import platform
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXPERIMENTS = ["matrix", "weights", "bridge", "decrease", "adjorder", "ties", "start"]


def binary(build: Path, name: str) -> Path:
    exe = build / f"{name}.exe"
    return exe if exe.exists() else build / name


def cpu_name() -> str:
    try:
        if platform.system() == "Windows":
            import winreg
            key = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DESCRIPTION\System\CentralProcessor\0")
            return winreg.QueryValueEx(key, "ProcessorNameString")[0].strip()
        if platform.system() == "Linux":
            for line in Path("/proc/cpuinfo").read_text().splitlines():
                if line.startswith("model name"):
                    return line.split(":", 1)[1].strip()
        if platform.system() == "Darwin":
            return subprocess.check_output(["sysctl", "-n", "machdep.cpu.brand_string"], text=True).strip()
    except Exception:
        pass
    return platform.processor() or "unknown"


def ram_gib():
    try:
        import psutil
        return round(psutil.virtual_memory().total / 2**30, 1)
    except ImportError:
        pass
    if platform.system() == "Windows":
        import ctypes

        class MemoryStatus(ctypes.Structure):
            _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong),
                        ("ullTotalPhys", ctypes.c_ulonglong), ("ullAvailPhys", ctypes.c_ulonglong),
                        ("ullTotalPageFile", ctypes.c_ulonglong), ("ullAvailPageFile", ctypes.c_ulonglong),
                        ("ullTotalVirtual", ctypes.c_ulonglong), ("ullAvailVirtual", ctypes.c_ulonglong),
                        ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]

        status = MemoryStatus()
        status.dwLength = ctypes.sizeof(MemoryStatus)
        ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status))
        return round(status.ullTotalPhys / 2**30, 1)
    return None


def git_revision() -> str:
    try:
        return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True,
                                       stderr=subprocess.DEVNULL).strip()
    except Exception:
        return "not a git checkout"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", default=str(ROOT / "build"), help="directory with bench_time / bench_count")
    ap.add_argument("--only", nargs="+", choices=EXPERIMENTS, default=EXPERIMENTS)
    ap.add_argument("--seeds", type=int, default=10)
    ap.add_argument("--max-n", type=int, default=None)
    ap.add_argument("--pilot", action="store_true", help="2 seeds, n <= 10000, output in results/pilot")
    ap.add_argument("--out", help="output directory (default results/ or results/pilot)")
    args = ap.parse_args()

    out = Path(args.out) if args.out else ROOT / "results" / ("pilot" if args.pilot else "")
    out.mkdir(parents=True, exist_ok=True)
    seeds = 2 if args.pilot else args.seeds
    max_n = 10000 if args.pilot and args.max_n is None else args.max_n
    extra = ["--seeds", str(seeds)] + (["--max-n", str(max_n)] if max_n else [])
    build = Path(args.build)

    env = {
        "date": datetime.datetime.now().isoformat(timespec="seconds"),
        "host": platform.node(),
        "os": platform.platform(),
        "cpu": cpu_name(),
        "ram_gib": ram_gib(),
        "python": platform.python_version(),
        "code_revision": git_revision(),
        "builds": [json.loads(subprocess.check_output([binary(build, b), "info"], text=True))
                   for b in ("bench_time", "bench_count")],
        "seeds": seeds,
        "max_n": max_n,
        "experiments": args.only,
    }
    (out / "environment.json").write_text(json.dumps(env, indent=2))
    print(json.dumps(env, indent=2))

    for exp in args.only:
        for mode in ("time", "count"):
            target = out / f"{exp}_{mode}.csv"
            t0 = time.time()
            with open(target, "w", newline="") as f:
                subprocess.run([binary(build, f"bench_{mode}"), exp, *extra], stdout=f, check=True)
            print(f"{exp:9s} {mode:5s} {time.time() - t0:7.1f} s -> {target}")


if __name__ == "__main__":
    main()
