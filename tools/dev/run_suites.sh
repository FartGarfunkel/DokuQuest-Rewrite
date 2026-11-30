#!/bin/sh
# tools/dev/run_suites.sh TAG TEST... — run test executables from ./build, 4 at a time (fewer if other work shares the
# PC: set JOBS), each with its own userdir under $SCRATCH (default build/scratch/suites); print a summary line each and
# any FAIL lines. Exit code = number of suites that failed. Run from the repo root.
#   tools/dev/run_suites.sh mytag test_lowpoly test_anim dq-test-gameplay
S=${SCRATCH:-build/scratch/suites}
J=${JOBS:-4}
mkdir -p "$S"
tag=$1; shift
bad=0
while [ $# -gt 0 ]; do
  batch=""
  i=0; while [ $i -lt "$J" ] && [ $# -gt 0 ]; do batch="$batch $1"; shift; i=$((i + 1)); done
  for t in $batch; do (./build/$t --userdir "$S/${tag}_$t" > "$S/${tag}_$t.log" 2>&1; echo $? > "$S/${tag}_$t.rc") & done
  wait
  for t in $batch; do
    rc=$(cat "$S/${tag}_$t.rc")
    echo "$t exit=$rc $(grep -a -E 'passed|audited' "$S/${tag}_$t.log" | tail -1)"
    grep -a -E '^FAIL|^  FAIL' "$S/${tag}_$t.log" | head -4
    [ "$rc" != 0 ] && bad=$((bad + 1))
  done
done
exit $bad
