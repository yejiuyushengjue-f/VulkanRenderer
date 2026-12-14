"""Run the Windows Release comparison or recompute its summary using Python 3."""

import argparse
import csv
from datetime import datetime
import math
import os
from pathlib import Path
import platform
import shutil
import statistics
import subprocess


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-portfolio"
COUNTS = (100, 1000)


def run(out):
    out.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    for name in ("VK_INSTANCE_LAYERS", "VK_LOADER_LAYERS_ENABLE", "VK_LAYER_VALIDATE_SYNC",
                 "VK_SCREENSHOT_FRAMES", "VK_SCREENSHOT_DIR"):
        env.pop(name, None)
    subprocess.run(["cmake", "-S", ".", "-B", str(BUILD), "-G", "Ninja",
                    "-DCMAKE_BUILD_TYPE=Release"], cwd=ROOT, env=env, check=True)
    subprocess.run(["cmake", "--build", str(BUILD), "--parallel", "2"], env=env, check=True)
    # Prefer the runtime paired with the configured MinGW compiler.
    for line in (BUILD / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        if line.startswith("CMAKE_CXX_COMPILER:"):
            env["PATH"] = str(Path(line.split("=", 1)[1]).parent) + os.pathsep + env["PATH"]
    with (out / "environment.txt").open("w", encoding="utf-8") as log:
        print(datetime.now().astimezone().isoformat(), platform.platform(), platform.processor(), file=log)
        if os.name == "nt":
            import winreg
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                                r"HARDWARE\DESCRIPTION\System\CentralProcessor\0") as key:
                print(winreg.QueryValueEx(key, "ProcessorNameString")[0].strip(), file=log)
        if shutil.which("nvidia-smi"):
            info = subprocess.run(["nvidia-smi", "--query-gpu=name,driver_version,temperature.gpu",
                                   "--format=csv"], capture_output=True, text=True)
            print(info.stdout.strip(), file=log)
    for n in COUNTS:
        log = out / f"release-{n}.log"
        with log.open("w", encoding="utf-8") as stream:
            subprocess.run([str(BUILD / "VulkanRenderer.exe"), "--instance-benchmark",
                            str(n), str(out / f"{n}.csv")], cwd=ROOT, env=env,
                           stdout=stream, stderr=subprocess.STDOUT, check=True)
        report = log.read_text(encoding="utf-8", errors="replace")
        if "validation=0" not in report or "screenshot:" in report:
            raise ValueError(f"Check layers and build type in {log}")
        print(report.strip())


def load_samples(file, n):
    with file.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    if len(rows) != 960:
        raise ValueError(f"{file}: incomplete run")
    samples = []
    for i, r in enumerate(rows):
        block, offset = divmod(i, 120)
        round_id, pos = divmod(block, 2)
        path = ("baseline", "instanced")[(round_id + pos) % 2]
        expected = [i + 1, round_id + 1, pos + 1, "warmup" if offset < 20 else "sample",
                    path, n, n if path == "baseline" else 1, 0]
        fields = ("frame", "round", "position", "phase", "path", "instances", "main_draws", "shadow_draws")
        if [r[k] for k in fields] != list(map(str, expected)):
            raise ValueError(f"{file}: unexpected schedule or draws at frame {i+1}")
        cpu = int(r["cpu_ticks"]) * 1e9 / int(r["cpu_hz"])
        if not math.isclose(cpu, float(r["cpu_ns"])):
            raise ValueError("Invalid CPU conversion")
        bits = int(r["valid_bits"])
        gpu = None
        if bits:
            ticks = (int(r["end_tick"]) - int(r["start_tick"])) % (1 << bits)
            gpu = ticks * float(r["period_ns"])
            if not math.isclose(gpu, float(r["gpu_ns"])):
                raise ValueError("Invalid GPU conversion")
        elif r["gpu_ns"]:
            raise ValueError("Unexpected GPU result without timestamp support")
        if offset >= 20:
            samples.append((round_id + 1, path, cpu, gpu))
    return samples


def stats(values, divisor):
    if all(v is None for v in values):
        return ["", ""]
    ordered = sorted(values)
    return [round(x / divisor, 6) for x in
            (statistics.median(ordered), ordered[math.ceil(0.95 * len(ordered)) - 1])]


def summarize(out):
    results = []
    for n in COUNTS:
        samples = load_samples(out / f"{n}.csv", n)
        for rnd in (1, 2, 3, 4, "all"):
            for path in ("baseline", "instanced"):
                group = [r for r in samples if r[1] == path and rnd in (r[0], "all")]
                results.append([n, rnd, path, len(group), n if path == "baseline" else 1, 0,
                                *stats([s[2] for s in group], 1000),
                                *stats([s[3] for s in group], 1_000_000)])
    with (out / "summary.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["instances", "round", "path", "samples", "main_draws", "shadow_draws",
                         "cpu_median_us", "cpu_p95_us", "gpu_median_ms", "gpu_p95_ms"])
        writer.writerows(results)
    print(out / "summary.csv")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--recompute", type=Path, help="Rebuild summary.csv from existing raw CSVs")
    group.add_argument("--output", type=Path, help="New results directory")
    args = parser.parse_args()
    if args.recompute:
        summarize(args.recompute)
    else:
        directory = args.output or ROOT / "artifacts" / datetime.now().strftime("benchmark-%Y%m%d-%H%M%S")
        run(directory.resolve())
        summarize(directory.resolve())
