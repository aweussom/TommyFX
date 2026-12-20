# SPDX-License-Identifier: MIT
"""Train one Neural Amp Modeler model per captured effect and list them in amps.tsv.

    python train_amp.py <takes folder> [--amps <folder>] [--epochs 100] [--only <text>]

The takes folder holds the standard NAM input.wav (v3.0.0) and one
<msb>-<lsb>-<name>-output.wav per effect, already aligned to sample 0 of input.wav,
so every model is trained with latency 0 (--latency auto lets the trainer find it from the markers). thru-output*.wav (the dry chain) is skipped.

Each model is written to <amps>/<msb>-<lsb>-<name>.nam (default amps folder:
%APPDATA%/TommyFX/Amps, the one TommyFX reads). amps.tsv there keeps its numbers: a
model already listed keeps its number, a new one gets the next free number, because
hosts store the number (amp_model) and must find the same model next year.
A model whose .nam exists is not trained again. Results go to <amps>/train-log.tsv.

Run it with the venv that has the trainer (ext/nam-venv). That venv is made from the Store's Python, which cannot write to
%APPDATA% (Windows puts it in the package's own folder): give --amps a folder outside AppData and copy from there.
"""
import argparse
import os
import re
import sys
import time
from pathlib import Path

for s in (sys.stdout, sys.stderr):
    s.reconfigure(encoding="utf-8", errors="replace")

TAKE = re.compile(r"^(\d+)-(\d+)-(.+)-output$")


def read_tsv(path):
    rows = {}
    if path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            if not line.strip() or line.startswith("#"):
                continue
            number, name, file = line.split("\t")[:3]
            rows[file] = (int(number), name)
    return rows


def write_tsv(path, rows):
    lines = ["# number\tname\tfile (written by train_amp.py; numbers never change)"]
    for file, (number, name) in sorted(rows.items(), key=lambda r: r[1][0]):
        lines.append(f"{number}\t{name}\t{file}")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("takes", type=Path)
    ap.add_argument("--amps", type=Path, default=Path(os.environ.get("APPDATA", ".")) / "TommyFX" / "Amps")
    ap.add_argument("--epochs", type=int, default=100)
    ap.add_argument("--only", default="", help="train only takes whose name contains this")
    ap.add_argument("--latency", default="0", help="samples, or auto: the trainer finds it from input.wav's markers")
    ap.add_argument("--force", action="store_true", help="train again even if the .nam exists (new takes)")
    ap.add_argument("--ignore-checks", action="store_true", help="train even if the trainer's data checks fail")
    args = ap.parse_args()

    # Python from the Microsoft Store (and a venv made from it) writes AppData into its own package folder, where TommyFX never looks
    # (2026-12-20: the first models landed in ...\Packages\PythonSoftwareFoundation...\LocalCache\Roaming). Train elsewhere, then copy.
    appdata = Path(os.environ.get("APPDATA", "")).resolve()
    store = "PythonSoftwareFoundation" in str(Path(sys.base_prefix)) or "WindowsApps" in str(Path(sys.base_prefix))
    if store and appdata.parts and args.amps.resolve().is_relative_to(appdata):
        sys.exit(f"this Python is the Store's: what it writes under {appdata} goes to its package folder instead. Give --amps a folder "
                 "outside AppData and copy the .nam files and amps.tsv to %APPDATA%/TommyFX/Amps afterwards.")

    from nam.train.core import train  # slow import: after the arguments are known

    source = args.takes / "input.wav"
    if not source.exists():
        sys.exit(f"no input.wav in {args.takes}")
    args.amps.mkdir(parents=True, exist_ok=True)
    table = args.amps / "amps.tsv"
    rows = read_tsv(table)
    log = args.amps / "train-log.tsv"
    if not log.exists():
        log.write_text("file\tesr\tseconds\tepochs\tlatency\n", encoding="utf-8")

    takes = []
    for wav in sorted(args.takes.glob("*-output.wav")):
        m = TAKE.match(wav.stem)
        if m and args.only in wav.stem:
            takes.append((wav, int(m.group(1)), int(m.group(2)), m.group(3)))
    if not takes:
        sys.exit("no <msb>-<lsb>-<name>-output.wav takes found")

    for wav, msb, lsb, name in takes:
        base = f"{msb}-{lsb}-{name}"
        file = base + ".nam"
        if args.force or not (args.amps / file).exists():
            print(f"== {base}: training {args.epochs} epochs", flush=True)
            t = time.time()
            out = train(str(source), str(wav), str(args.amps / "runs" / base), epochs=args.epochs,
                        latency=None if args.latency == "auto" else int(args.latency),
                        silent=True, modelname=base, ignore_checks=args.ignore_checks)
            if out is None or out.model is None:
                print(f"   {base}: training failed (data checks?), skipped", flush=True)
                continue
            out.model.net.export(str(args.amps), basename=base,
                                 other_metadata={"training": out.metadata.model_dump()})
            esr = out.metadata.validation_esr
            seconds = round(time.time() - t)
            print(f"   {base}: ESR {esr:.4f} in {seconds} s", flush=True)
            with log.open("a", encoding="utf-8") as f:
                f.write(f"{file}\t{esr:.5f}\t{seconds}\t{args.epochs}\t{out.metadata.data.latency.calibration.recommended if args.latency == 'auto' else args.latency}\n")
        if file not in rows:
            number = max([n for n, _ in rows.values()] + [0]) + 1
            rows[file] = (number, f"{name.replace('-', ' ')} ({msb}/{lsb})")
        write_tsv(table, rows)  # after every model, so a stopped run keeps what it made
    print(f"amps.tsv: {len(rows)} models in {table}")


if __name__ == "__main__":
    main()
