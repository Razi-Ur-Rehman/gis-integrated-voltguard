"""
Independent cross-check of the C++ prediction formulas on data/Outages.csv.

Prints the Historical Frequency and Seven-Day Weighted Adaptive risk of each
zone for selected 15-minute intervals, so the numbers shown by VoltGuard (and
the expectations in tests/integration) can be verified by hand.

Run:  python gis/scripts/check_zone_risk.py [HH:MM ...]
"""

import csv
import os
import sys
from collections import defaultdict
from datetime import date

HERE = os.path.dirname(os.path.abspath(__file__))
OUTAGES = os.path.normpath(os.path.join(HERE, "..", "..", "data", "Outages.csv"))


def to_min(clock):
    h, m = clock.split(":")
    return int(h) * 60 + int(m)


def load():
    days = defaultdict(lambda: defaultdict(set))  # zone -> date -> set(slots)
    with open(OUTAGES, encoding="utf-8") as f:
        rows = [line for line in f if not line.startswith("#")]
    for r in csv.DictReader(rows):
        z, d = r["ZoneId"], date.fromisoformat(r["Date"])
        slots = days[z][d]
        if r["StartTime"] == "NONE":
            continue
        s = to_min(r["StartTime"]) // 15
        e = -(-to_min(r["EndTime"]) // 15)
        slots.update(range(s, e))
    return days


def historical(zone_days, slot):
    n = len(zone_days)
    return 100.0 * sum(1 for s in zone_days.values() if slot in s) / n


def weighted(zone_days, slot):
    latest = max(zone_days)
    num = den = 0
    for d, s in zone_days.items():
        age = (latest - d).days
        if 0 <= age < 7:
            w = 7 - age
            den += w
            num += w if slot in s else 0
    return 100.0 * num / den


def main():
    clocks = sys.argv[1:] or ["02:15", "08:15", "09:00", "10:30", "12:15", "14:30", "17:15", "19:30", "20:00", "20:15"]
    data = load()
    print(f"{'Zone':5} {'Time':6} {'Historical %':>13} {'Weighted %':>11}")
    for z in sorted(data):
        for c in clocks:
            slot = to_min(c) // 15
            print(f"{z:5} {c:6} {historical(data[z], slot):13.1f} {weighted(data[z], slot):11.1f}")


if __name__ == "__main__":
    main()
