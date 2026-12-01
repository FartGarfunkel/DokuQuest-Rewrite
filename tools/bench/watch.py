#!/usr/bin/env python3
# tools/bench/watch.py — checks the one scope a DQ_BENCH run watched (DQ_BENCH_WATCH=<scope>: its time every frame in the
# file's last column) against a budget, and the frame times beside it. Exit 1 if the scope's p99 or its worst frame is over.
#   python3 tools/bench/watch.py frames.csv [p99_ms=0.5] [max_ms=4] [skip_frames=0]
# e.g. the rooms' skin: DQ_BENCH=f.csv DQ_BENCH_WATCH="room skin.opaque" dokuquest ... --smoke-script tools/playtests/skin_room.json
import csv, sys

def pct(v, p):
    if not v: return float('nan')
    v = sorted(v); return v[min(len(v) - 1, max(0, int(round(p / 100 * (len(v) - 1)))))]

rows = list(csv.DictReader(open(sys.argv[1])))
p99max = float(sys.argv[2]) if len(sys.argv) > 2 else 0.5
worst = float(sys.argv[3]) if len(sys.argv) > 3 else 4.0
skip = int(sys.argv[4]) if len(sys.argv) > 4 else 0
rows = [r for r in rows if int(r['frame']) >= skip and r.get('watch') not in (None, '')]
if not rows: print('watch: no frames with the watched column (was DQ_BENCH_WATCH set?)'); sys.exit(1)
w = [float(r['watch']) for r in rows]
t = [float(r['total']) for r in rows]
print(f"watched scope over {len(w)} frames: avg {sum(w) / len(w):.3f} ms  p50 {pct(w, 50):.3f}  p95 {pct(w, 95):.3f}  p99 {pct(w, 99):.3f}  max {max(w):.3f}")
print(f"frame total: avg {sum(t) / len(t):.2f} ms  p50 {pct(t, 50):.2f}  p99 {pct(t, 99):.2f}  max {max(t):.2f}")
ok = pct(w, 99) <= p99max and max(w) <= worst
print('watch: PASS' if ok else f'watch: FAIL (budget p99 {p99max} ms, worst {worst} ms)')
sys.exit(0 if ok else 1)
