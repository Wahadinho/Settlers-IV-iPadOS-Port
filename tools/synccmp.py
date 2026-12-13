#!/usr/bin/env python3
"""Compare two --sync-log files: the first tick, and in it the first line, where they part.

    tools/synccmp.py host.sync client.sync
"""
import sys

# lines of one player's own messages (they carry its number), not of the shared game
LOCAL = ("INetworkEngine::",)


def ticks(path):
    """{tick: [lines]} in the order written; a tick's lines are its header and trace."""
    blocks, order, cur = {}, [], None
    with open(path, encoding="latin-1") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("tick "):
                cur = int(line.split()[1])
                if cur not in blocks:
                    order.append(cur)
                blocks[cur] = [line]
            elif cur is not None and not any(k in line for k in LOCAL):
                blocks[cur].append(line)
    return blocks, order


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__.strip())
    a, b = sys.argv[1], sys.argv[2]
    ta, oa = ticks(a)
    tb, ob = ticks(b)
    common = [t for t in oa if t in tb]
    if not common:
        sys.exit("no tick in both logs")
    print(f"{a}: ticks {oa[0]} to {oa[-1]}; {b}: ticks {ob[0]} to {ob[-1]}; {len(common)} in both")
    for t in common:
        la, lb = ta[t], tb[t]
        if la == lb:
            continue
        i = next((k for k in range(min(len(la), len(lb))) if la[k] != lb[k]), min(len(la), len(lb)))
        print(f"first difference: tick {t}, line {i + 1} of the tick")
        for k in range(max(0, i - 3), i):
            print(f"  same  {la[k]}")
        print(f"  {a}: {la[i] if i < len(la) else '(no more lines)'}")
        print(f"  {b}: {lb[i] if i < len(lb) else '(no more lines)'}")
        sys.exit(1)
    print("the same in every tick both logs have")


if __name__ == "__main__":
    main()
