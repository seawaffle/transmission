#!/usr/bin/env python3
"""BENCH on the emulator, beside a unit's own BENCH.TXT if there is one: how much slower the unit is, case by case.
    python3 -B tools/bench.py [BENCH.TXT from the unit's /ENAGA/DATA/TRANSMISSION] [--shots]
Checks too that the set comes back as it was. MINE is another set on each, so only the five others compare."""
from drive import *
def parse(text):
    """{case: [peak, mean, p99, drops, sounds, ways]}, and {page: [mean, worst]}. None: a dash."""
    cases, pages, into = {}, {}, None
    for line in text.splitlines():
        w = line.split()
        if w[:1] == ["CASE"]: into = cases
        elif w[:1] == ["PAGE"]: into = pages
        elif into is not None and len(w) == (7 if into is cases else 3): into[w[0]] = [None if x == "-" else float(x) for x in w[1:]]
        elif not w: into = None
    return cases, pages
def compare(unit, emu):
    (u, up), (e, ep) = parse(unit), parse(emu); print("\nunit / emulator     PEAK    MEAN     P99   SOUNDS    WAYS")
    for case in e:
        if case == "MINE" or case not in u: continue
        print(f"{case:14}", " ".join(f"{u[case][i] / e[case][i]:7.2f}" if u[case][i] and e[case][i] else "      -" for i in (0, 1, 2, 4, 5)), f"   {u[case][3]:.0f} dropouts" if u[case][3] else "")
    both = [p for p in ep if p in up and ep[p][0]]
    if both: print(f"pages, all together {sum(up[p][0] for p in both) / sum(ep[p][0] for p in both):.2f}")
def bench(d, shots=False, limit=400):
    """Runs it from the menu. Gives the file."""
    path = f"/ENAGA/DATA/{FOLDER}/BENCH.TXT"; d.key("F3"); d.key("OK"); [d.key(25) for _ in range(5)]; d.shot("94-menu") if shots else None; d.key("OK"); s = 0; was = None
    while s < limit:
        d.run(500); s += .5; at = d.rd("g_bench")
        if shots and at != was: d.shot(f"95-bench-{at if at < 9 else 'done'}")
        if at == 0xffffffff: break
        was = at
    print(f"BENCH took {s:.0f} s"); data = d.emu.card_file(path); return data.decode() if data else ""
if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]; d = Unit(); d.ready(); before = d.rd("g_mark")
    text = bench(d, "--shots" in sys.argv); (APP / "build" / "BENCH-EMULATOR.TXT").write_text(text); print(text)
    check("BENCH.TXT on the card, every case done", len(parse(text)[0]) == 6); d.run(1500); check("the set is as it was", d.rd("g_mark") == before)
    d.key("CLR"); d.key("F5"); d.run(2000); [d.key(25) if i else d.key("OK") for i in range(6)]; d.key("OK"); d.run(3000); at = d.rd("g_bench"); d.pad(3); d.key("F2"); d.key("CLR"); d.run(1500)   # again, from a set that plays; keys do nothing but CLR
    check("CLR stops it, and the set is as it was", at < 6 and d.rd("g_bench") == 0xffffffff and d.rd("g_mark") == before); d.shot("96-stopped") if "--shots" in sys.argv else None
    if args: compare(Path(args[0]).read_text(errors="replace"), text)
    sys.exit(1 if bad else 0)
