# The upscaler's quality bench: the harness (build\harness.exe) over a matrix of scenes at 1x and 3x, DittoSR and,
# with --fsr, AMD's FSR on the same inputs - PSNR (higher is better), and the shimmer, flicker, ghosting and sparkle
# (lower is better; see test/harness.cpp). The runs go in parallel, each in its own folder.
#   python test/bench.py [--bin build] [--fsr <folder with amd_fidelityfx_loader_dx12.orig.dll and AMD's
#                        amd_fidelityfx_upscaler_dx12.dll>] [--set key=value ...] [--ratios 1,3] [--frames 48]
#                        [--save run.json] [--base run.json]
#   --set   dittosr.ini keys for DittoSR's runs (a toggle under test)
#   --base  a saved run: its numbers beside these, and the change
#   --fg    the frame generation's bench instead: DittoSR's in-between images (frame_gen=1) on the orbit (a camera
#           turning round a car, thin posts round it) and the tiles at 1.5x, 64 frames, the last 32 in-between images
#           measured - PSNR and the contours' PSNR (higher is better), beside the blend of the frames either side and
#           the frame shown twice
import argparse, json, os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

CASES = [
    ("tiles", "scene=tiles ghost=1 flick=1"),       # (a square moving over a detailed panning background: ghosting)
    ("grass move", "scene=grass vel=3 flick=1"),    # (thin blades, the camera turning)
    ("grass rest", "scene=grass vel=0 flick=1"),    # (... at rest: the jitter's own shimmer)
    ("wires move", "scene=wires vel=2 flick=1"),    # (cables and a fence thinner than a render pixel at 3x)
    ("wires rest", "scene=wires vel=0 flick=1"),
    ("glints", "scene=glints vel=3 flick=1"),       # (bright sparks: flashes)
    ("fire rest", "scene=fire vel=0 flick=1"),      # (a flipbook fire - a new texture every 3 frames - the camera still)
    ("fire move", "scene=fire vel=2 flick=1"),      # (... the camera panning)
]
METRICS = [("PSNR", r"mean PSNR ([0-9.]+)", True), ("shimmer", r"shimmer ([0-9.]+)", False),
           ("flicker", r"flicker ([0-9.]+)", False), ("ghost", r"ghost ([0-9.]+)", False), ("sparkle", r"sparkle ([0-9.]+)", False)]
FG_CASES = [
    ("orbit", "scene=orbit fgn=32"),                # (parallax at every depth, the background uncovered, thin posts)
    ("tiles", "scene=tiles fgn=32"),                # (a square moving over a detailed panning background)
]
FG_METRICS = [("PSNR", r"mean PSNR ([0-9.]+)", True), ("contours", r"contours ([0-9.]+)", True)]
FG_MODES = {"ditto": "fg=1", "blend": "fg=3", "hold": "fg=2"}  # (the harness' fg=: DittoSR's, the blend, the frame twice)


def run_one(work, harness, dll, args, frames, ratio, metrics):
    cmd = [harness, ".", "o", "dll=" + dll, "frames=%d" % frames, "ratio=%s" % ratio] + args.split()
    out = subprocess.run(cmd, cwd=work, capture_output=True, text=True, timeout=1800).stdout
    last = out.strip().splitlines()[-1] if out.strip() else ""
    r = {}
    for name, pat, _ in metrics:
        m = re.search(pat, last)
        if m: r[name] = float(m.group(1))
    if not r: r["error"] = last[:200]
    return r


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.path.join(root, "build"))
    ap.add_argument("--fsr", default="")
    ap.add_argument("--set", nargs="*", default=[])
    ap.add_argument("--ratios", default=None)
    ap.add_argument("--frames", type=int, default=None)
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--save", default="")
    ap.add_argument("--base", default="")
    ap.add_argument("--cases", default="", help="comma-separated case names (default: all)")
    ap.add_argument("--fg", action="store_true")
    a = ap.parse_args()
    ratios = (a.ratios or ("1.5" if a.fg else "1,3")).split(",")
    frames = a.frames or (64 if a.fg else 48)
    metrics = FG_METRICS if a.fg else METRICS
    cases = [c for c in (FG_CASES if a.fg else CASES) if not a.cases or c[0] in a.cases.split(",")]
    tmp = tempfile.mkdtemp(prefix="dittosr-quality-")
    jobs = []
    for impl in (list(FG_MODES) if a.fg else ["ditto", "fsr"] if a.fsr else ["ditto"]):
        for name, args in cases:
            for r in ratios:
                w = os.path.join(tmp, "%s-%s-%s" % (impl, name.replace(" ", "_"), r))
                os.makedirs(w)
                shutil.copy(os.path.join(a.bin, "harness.exe"), w)
                shutil.copy(os.path.join(a.bin, "amd_fidelityfx_dx12.dll"), w)
                shutil.copy(os.path.join(a.bin, "amd_fidelityfx_loader_dx12.dll"), w)
                if impl == "fsr":
                    for f in ("amd_fidelityfx_loader_dx12.orig.dll", "amd_fidelityfx_upscaler_dx12.dll"):
                        shutil.copy(os.path.join(a.fsr, f), w)
                    ini = ["[dittosr]", "enabled=0"]
                else:
                    ini = ["[dittosr]"] + (["frame_gen=1"] if a.fg else []) + a.set
                open(os.path.join(w, "dittosr.ini"), "w").write("\n".join(ini) + "\n")
                dll = "amd_fidelityfx_loader_dx12.dll" if impl == "fsr" else "amd_fidelityfx_dx12.dll"
                jobs.append(((impl, name, r), w, dll, args + (" " + FG_MODES[impl] if a.fg else "")))
    res = {}
    with ThreadPoolExecutor(a.jobs) as ex:
        futs = {ex.submit(run_one, w, os.path.join(w, "harness.exe"), dll, args, frames, k[2], metrics): k for k, w, dll, args in jobs}
        for f, k in futs.items():
            res["|".join(k)] = f.result()
    shutil.rmtree(tmp, ignore_errors=True)
    base = json.load(open(a.base)) if a.base else {}
    # the table: a row a case and ratio, DittoSR's metrics (the base's and the change), FSR's
    print("settings: %s" % (" ".join(a.set) or "(defaults)"))
    hdr = "| case | ratio | " + " | ".join(n for n, _, _ in metrics) + " |"
    print(hdr)
    print("|" + "---|" * (2 + len(metrics)))
    for name, _ in cases:
        for r in ratios:
            d = res.get("ditto|%s|%s" % (name, r), {})
            b = base.get("ditto|%s|%s" % (name, r), {})
            s = res.get("fsr|%s|%s" % (name, r), {})
            cells = []
            for n, _, hi in metrics:
                if n not in d: cells.append("-" if "error" not in d else "ERR"); continue
                c = "%.2f" % d[n]
                if n in b:
                    dv = d[n] - b[n]
                    good = (dv > 0) == hi
                    if abs(dv) >= 0.005 * max(abs(b[n]), 1e-6) and abs(dv) >= 0.01: c += " (%s%.2f%s)" % ("+" if dv > 0 else "", dv, " ok" if good else " !")
                if n in s: c += " / FSR %.2f" % s[n]
                for o in ("blend", "hold") if a.fg else ():
                    v = res.get("%s|%s|%s" % (o, name, r), {})
                    if n in v: c += " / %s %.2f" % (o, v[n])
                cells.append(c)
            print("| %s | %sx | %s |" % (name, r, " | ".join(cells)))
    if a.save:
        json.dump(res, open(a.save, "w"), indent=1)


if __name__ == "__main__":
    main()
