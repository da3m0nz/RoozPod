"""Compare the Rust engine (core/) with the C++ engine (src/core.cpp) day by day.

Both print the same report (tests/golden.c and core/examples/golden.rs) for every day
from 1340 to 1460. The reports must match, with one known exception: on days when the
clock jumps forward at midnight (Iran's daylight saving time until 2022), the C++ engine
ends the day at 01:00 instead of midnight, so its noon moon phase is half an hour late.
Only the moon phase line may differ on those days.

Usage: python3 tools/golden.py [step] [fun-file]
"""
import os, subprocess, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
step = sys.argv[1] if len(sys.argv) > 1 else "1"
extra = sys.argv[2:3]
out = os.path.join(root, "target", "golden")
os.makedirs(out, exist_ok=True)
c = os.path.join(out, "golden_c")
subprocess.check_call(["cc", "-O2", "-w", "tests/golden.c", "src/core.cpp", "-o", c, "-lstdc++", "-lm"], cwd=root)
subprocess.check_call(["cargo", "build", "-q", "--release", "--example", "golden"], cwd=root)
rust = os.path.join(root, "target", "release", "examples", "golden")
failed = False
for tz in ["UTC", "Europe/London", "America/New_York", "Asia/Tehran"]:
    env = dict(os.environ, TZ=tz)
    a = subprocess.run([c, step] + extra, env=env, capture_output=True, text=True, check=True).stdout.splitlines()
    b = subprocess.run([rust, step] + extra, env=env, capture_output=True, text=True, check=True).stdout.splitlines()
    bad = [] if len(a) == len(b) else [("length", len(a), len(b))]
    phase = 0
    for i, (x, y) in enumerate(zip(a, b)):
        if x == y:
            continue
        if x.startswith("• \x01") and y.startswith("• \x01"):
            phase += 1
        else:
            bad.append((i + 1, x, y))
    print(f"{tz}: {len(a)} lines, {phase} moon phase lines differ, {len(bad)} other differences")
    for d in bad[:10]:
        print("  ", d)
    failed |= bool(bad) or phase > 20
# City time zones and prayer times (core/src/geo.rs against src/cities.h and src/prayer.h).
g = os.path.join(out, "geo_c")
subprocess.check_call(["cc", "-O2", "-w", "-x", "c", "tests/geo.c", "-x", "c++", "src/core.cpp", "-o", g, "-lstdc++", "-lm"], cwd=root)
subprocess.check_call(["cargo", "build", "-q", "--release", "--example", "geo"], cwd=root)
a = subprocess.run([g], capture_output=True, text=True, check=True).stdout
b = subprocess.run([os.path.join(root, "target", "release", "examples", "geo")], capture_output=True, text=True, check=True).stdout
print(f"cities and prayer times: {len(a.splitlines())} lines, {'same' if a == b else 'DIFFERENT'}")
failed |= a != b
sys.exit(1 if failed else 0)
