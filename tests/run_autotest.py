"""Plays tests/autotest.3dsx in Azahar from a script and collects its screenshots.
usage: run_autotest.py AZAHAR_EXE OUT_DIR SCENARIO...      (build first with tools/docker_build_test.sh,
and find the routes it plays with: run_plan.sh 4 4 1 0 20 ; run_plan.sh 6 6 0 0 20 3)"""
import os, struct, subprocess, sys, time
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
SD = Path(os.environ["APPDATA"]) / "Azahar/sdmc/3ds/Run1_autotest"


def save(**k):
    d = dict(max_level=1, max_level_int=1, diff=20., diff_int=20., inf_done=0, costume=0, speed=0, music=0, sound=0); d.update(k)
    b = struct.pack("<IIiiddiiiii", 0x314E5552, 3, d["max_level"], d["max_level_int"], d["diff"], d["diff_int"], d["inf_done"], d["costume"], d["speed"], d["music"], d["sound"])
    h = 2166136261
    for c in b: h = (h ^ c) * 16777619 & 0xFFFFFFFF
    return b + struct.pack("<I", h)


A, B, START, RK, LK, UK, DK, RS, LS, X, Y = 1, 2, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800   # 3DS key bits
def press(k, wait=8): return f"k {k:x} 3\nk 0 {wait}\n"
def tap(x, y, wait=8): return f"t {x} {y} 3\nk 0 {wait}\n"
def shot(n): return f"s {n}\nl {n}\n"
def play(n): return f"b 4000\n{shot(n)}"

def route(level, speed=0, shots=0, tag=""):
    """a route found by tests/plan.c, with pictures along the way"""
    ls = (HERE / f"routes/{level}_{speed}.txt").read_text().splitlines(); every = max(1, len(ls) // shots) if shots else 10**6
    return "".join(l + "\n" + (shot(f"{tag}{i // every}") if i % every == every - 1 else "") for i, l in enumerate(ls)) + "k 0 10\n"


SCEN = {
    "first": (None, "k 0 20\n" + shot("menu") + press(DK) * 3 + shot("menu_credits") + press(A) + shot("credits") + press(B) + press(UK) * 3 + press(A, 1)
              + "k 0 20\n" + shot("count1") + "k 0 70\n" + shot("count2") + "k 0 70\n" + shot("count3") + "k 0 60\n" + shot("text") + play("done1") + "k 0 30\n" + press(A, 30) + shot("level2")
              + "b 500\n" + shot("play2") + press(START) + shot("pause") + press(DK) * 7 + shot("pause_cursor") + tap(245, 200) + shot("pause_music") + press(START) + "b 900\n" + shot("done2")
              + "k 0 20\n" + press(Y, 20) + "l replayed\nk 0 600\nl fell\n" + press(START) + tap(40, 10) + shot("menu_again") + press(A, 20) + shot("select")),
    "unlock": (save(max_level=4, speed=1, costume=2), "k 0 30\n" + shot("menu4") + press(A, 15) + shot("select4") + press(A, 20) + route(4, 1) + shot("done4") + press(A, 20) + shot("worn") + press(A, 20) + "k 0 200\nb 200\n" + shot("bunny")),
    "tiny": (save(max_level=9), "k 0 20\n" + shot("menu") + press(A, 15) + shot("select") + press(A, 120) + shot("count") + "k 0 150\n" + shot("run")),
    "all": (save(max_level=51, max_level_int=12, diff=99., diff_int=40., inf_done=2, costume=7), "k 0 60\n" + shot("menu_all") + press(LK, 40) + shot("menu_all2") + press(A, 15) + shot("sel1")
            + press(RS) * 4 + shot("sel21") + press(LK) * 21 + shot("sel50") + press(B) + press(DK) + press(A, 20) + "k 0 150\n" + shot("inf99") + "b 400\n" + shot("inf_play") + press(START) + press(DK) * 2 + shot("inf_pause") + press(LK) * 2 + shot("inf_pick")
            + tap(40, 10, 20) + "l menu\n"),
    "edit": (save(max_level=3), "k 0 20\n" + press(DK) * 2 + press(A, 15) + shot("edit") + "".join(f"t {x} {y} 3\nk 0 3\n" for x, y in [(8, 200), (22, 186), (70, 150), (140, 150), (200, 120)]) + press(X) * 2 + "k 40 60\n" + shot("edit2")
             + tap(283, 194) + "l saved\n" + press(A, 20) + "k 0 250\n" + shot("playtest") + "b 3000\n" + shot("playtest_done") + "k 0 20\n" + press(A, 20) + shot("edit3") + press(B, 20) + shot("menu_back")),
    "turns": (save(max_level=51, costume=5), "k 0 20\n" + press(A, 15) + press(RS) + press(A, 20) + route(6, 0, 10, "turn") + shot("turn_done")),
    "last": (save(max_level=50, diff=99., costume=3), "k 0 20\n" + press(A, 15) + press(A, 20) + "k 0 200\n" + shot("l50") + "w\nk 0 60\n" + shot("adventure_done") + press(A, 20) + shot("intense_open")
             + press(DK) + press(A, 250) + "w\nk 0 60\n" + shot("infinite_done") + press(A, 20) + shot("menu_end")),
}


def convert(p):
    a = np.frombuffer(p.read_bytes(), np.uint8).reshape(720, 1024)[:, :720].reshape(720, 240, 3)
    f = lambda b: Image.fromarray(np.ascontiguousarray(b[:, ::-1, ::-1].transpose(1, 0, 2)))
    im = Image.new("RGB", (400, 496), (60, 0, 60)); im.paste(f(a[:400]), (0, 14)); im.paste(f(a[400:]), (40, 256)); ImageDraw.Draw(im).text((4, 1), p.stem, fill="white"); return im

def run(exe, out, name):
    sv, script = SCEN[name]; SD.mkdir(parents=True, exist_ok=True)
    for f in SD.iterdir():
        if f.suffix in (".bin", ".txt", ".sav"): f.unlink()      # only files this test wrote itself
    (SD / "script.txt").write_text(script)
    if sv: (SD / "run.sav").write_bytes(sv)
    t = time.time(); p = subprocess.Popen([exe, str(HERE / "autotest.3dsx")]); log = SD / "log.txt"
    while time.time() - t < 100 and p.poll() is None:
        time.sleep(.5)
        if log.exists() and log.read_text().endswith("END\n"): break
    p.kill(); p.wait()
    s = log.read_text() if log.exists() else "no log"
    sv2 = (SD / "run.sav").read_bytes() if (SD / "run.sav").exists() else b""
    if len(sv2) == 56: print("   saved file:", struct.unpack("<iiddiiiii", sv2[8:52]))
    print(f"== {name}: {'finished' if s.endswith('END' + chr(10)) else 'DID NOT FINISH'} in {time.time() - t:.0f}s\n{s}")
    bins = sorted(SD.glob("*.bin"), key=lambda q: q.stat().st_mtime); ims = [convert(b) for b in bins if b.stat().st_size == 720 * 1024]
    if ims:
        c = 4; r = (len(ims) + c - 1) // c; m = Image.new("RGB", (400 * c + 8 * c, 500 * r))
        for i, im in enumerate(ims): m.paste(im, (i % c * 408, i // c * 500)); im.save(out / f"{name}_{bins[i].stem}.png")
        m.save(out / f"_{name}.png")


if __name__ == "__main__":
    out = Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
    for n in sys.argv[3:]: run(sys.argv[1], out, n)
