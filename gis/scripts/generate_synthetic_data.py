"""
Generate the ILLUSTRATIVE (synthetic) GIS inputs for VoltGuard.

Outputs (in gis/data/):
  study_area_zones.geojson   - 4 predefined zone polygons (EPSG:4326)
  outage_reports.csv         - georeferenced outage reports (points, no zone id yet)

Each report is a point with a date and either an outage interval or the
value NONE for "no outage on this day at this location". The zone id is
NOT stored: it is assigned later by the spatial join (QGIS or
spatial_join_export.py), exactly as described in proposal section D.9.

These data are synthetic and must not be presented as real outage records.
Run:  python gis/scripts/generate_synthetic_data.py
"""

import csv
import json
import os
import random
from datetime import date, timedelta

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.normpath(os.path.join(HERE, "..", "data"))

SEED = 2026
START_DATE = date(2026, 4, 6)
NUM_DAYS = 28

# Study area: a small illustrative block of sectors in Islamabad (lon, lat).
# Polygons are simplified rectangles with one bevelled corner; they are not
# official sector boundaries.
ZONES = [
    {
        "zone_id": "A",
        "zone_name": "Residential Area 1",
        "land_use": "Residential",
        "ring": [(73.000, 33.690), (73.030, 33.690), (73.030, 33.715), (73.005, 33.715), (73.000, 33.710)],
    },
    {
        "zone_id": "B",
        "zone_name": "Residential Area 2",
        "land_use": "Residential",
        "ring": [(73.030, 33.690), (73.060, 33.690), (73.060, 33.710), (73.055, 33.715), (73.030, 33.715)],
    },
    {
        "zone_id": "C",
        "zone_name": "Commercial Area",
        "land_use": "Commercial",
        "ring": [(73.000, 33.665), (73.030, 33.665), (73.030, 33.690), (73.000, 33.690)],
    },
    {
        "zone_id": "D",
        "zone_name": "Mixed-Use Area",
        "land_use": "Mixed-Use",
        "ring": [(73.030, 33.665), (73.060, 33.665), (73.060, 33.690), (73.030, 33.690)],
    },
]

# Recurring pattern per zone: (start, end, probability that it happens on a given day).
# Zone A gains an evening outage in the final week, so the weighted model differs
# from the historical one. Zone B has evening and late-night outages, Zone C is mostly
# stable, Zone D has a late-morning and an early-evening block.
PATTERNS = {
    "A": [("08:00", "09:00", 0.90), ("14:00", "16:00", 0.85)],
    "B": [("02:00", "03:00", 0.60), ("19:00", "21:00", 0.90)],
    "C": [("12:00", "13:00", 0.45)],
    "D": [("10:00", "11:30", 0.80), ("17:00", "18:00", 0.70)],
}
RECENT_SHIFT = {"A": [("20:00", "21:00", 0.95)]}  # applies to the last 7 days only

# Days with no report at all (missing data, e.g. survey gaps).
MISSING_DAYS = {"B": {9, 10, 23}, "D": {15}}


def to_min(clock):
    h, m = clock.split(":")
    return int(h) * 60 + int(m)


def to_clock(minutes):
    return f"{minutes // 60:02d}:{minutes % 60:02d}"


def random_point_in(ring, rng):
    """Rejection sampling inside the polygon's bounding box."""
    xs = [p[0] for p in ring]
    ys = [p[1] for p in ring]
    while True:
        x = rng.uniform(min(xs), max(xs))
        y = rng.uniform(min(ys), max(ys))
        if point_in_ring(x, y, ring):
            return round(x, 6), round(y, 6)


def point_in_ring(x, y, ring):
    inside = False
    n = len(ring)
    for i in range(n):
        x1, y1 = ring[i]
        x2, y2 = ring[(i + 1) % n]
        if (y1 > y) != (y2 > y):
            xin = x1 + (y - y1) * (x2 - x1) / (y2 - y1)
            if x < xin:
                inside = not inside
    return inside


def jitter(clock, rng, max_shift=15):
    """Occasional 15-minute deviation of a scheduled start or end."""
    shift = rng.choice([0, 0, 0, 0, -max_shift, max_shift])
    return max(0, min(24 * 60, to_min(clock) + shift))


def write_geojson(path):
    features = []
    for z in ZONES:
        ring = list(z["ring"]) + [z["ring"][0]]
        features.append(
            {
                "type": "Feature",
                "properties": {"zone_id": z["zone_id"], "zone_name": z["zone_name"], "land_use": z["land_use"]},
                "geometry": {"type": "Polygon", "coordinates": [[list(p) for p in ring]]},
            }
        )
    collection = {
        "type": "FeatureCollection",
        "name": "study_area_zones",
        "crs": {"type": "name", "properties": {"name": "urn:ogc:def:crs:OGC:1.3:CRS84"}},
        "features": features,
    }
    with open(path, "w", encoding="utf-8") as f:
        json.dump(collection, f, indent=2)


def generate_reports(rng):
    rows = []
    obs = 1
    for z in ZONES:
        zid = z["zone_id"]
        for d in range(NUM_DAYS):
            if d in MISSING_DAYS.get(zid, set()):
                continue
            day = START_DATE + timedelta(days=d)
            patterns = list(PATTERNS[zid])
            if d >= NUM_DAYS - 7:
                patterns += RECENT_SHIFT.get(zid, [])
            events = []
            for start, end, p in patterns:
                if rng.random() < p:
                    s = jitter(start, rng)
                    e = jitter(end, rng)
                    if e > s:
                        events.append((s, e))
            # Rare unscheduled outage (deviation from the usual pattern).
            if rng.random() < 0.12:
                s = rng.randrange(0, 23 * 4) * 15
                events.append((s, s + rng.choice([30, 45, 60])))
            if not events:
                x, y = random_point_in(z["ring"], rng)
                rows.append([f"OBS{obs:05d}", x, y, day.isoformat(), "NONE", "NONE", "No outage reported"])
                obs += 1
                continue
            for s, e in events:
                x, y = random_point_in(z["ring"], rng)
                rows.append([f"OBS{obs:05d}", x, y, day.isoformat(), to_clock(s), to_clock(e), "Outage"])
                obs += 1
    # A few reports outside every zone: the spatial join must drop them.
    for k in range(3):
        day = START_DATE + timedelta(days=k * 5)
        rows.append([f"OBS{obs:05d}", round(73.08 + k * 0.004, 6), 33.70, day.isoformat(), "13:00", "14:00", "Outage"])
        obs += 1
    return rows


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    rng = random.Random(SEED)
    write_geojson(os.path.join(OUT_DIR, "study_area_zones.geojson"))
    rows = generate_reports(rng)
    with open(os.path.join(OUT_DIR, "outage_reports.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["ObsId", "Longitude", "Latitude", "Date", "StartTime", "EndTime", "ReportType"])
        w.writerows(rows)
    print(f"Wrote {len(ZONES)} zones and {len(rows)} reports to {OUT_DIR}")


if __name__ == "__main__":
    main()
