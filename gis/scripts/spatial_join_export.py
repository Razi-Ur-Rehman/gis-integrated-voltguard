"""
Point-in-polygon spatial join and CSV export WITHOUT QGIS.

This script reproduces the QGIS workflow of proposal section D.9 with plain
Python so the pipeline can be re-run on any machine:

  1. read zone polygons (gis/data/study_area_zones.geojson)
  2. read georeferenced outage reports (gis/data/outage_reports.csv)
  3. assign each report to the zone polygon that contains it
  4. drop reports that fall outside every zone (logged)
  5. export data/ZoneProfiles.csv and data/Outages.csv for the C++ application
  6. export gis/output/zone_outage_stats.csv and an SVG thematic-map preview

The official deliverable map should still be produced in QGIS (see
gis/QGIS_WORKFLOW.md and qgis_spatial_join.py); the SVG is a quick preview.

Run:  python gis/scripts/spatial_join_export.py
"""

import csv
import json
import os
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
GIS_DIR = os.path.normpath(os.path.join(HERE, ".."))
APP_DATA = os.path.normpath(os.path.join(GIS_DIR, "..", "data"))
OUT_DIR = os.path.join(GIS_DIR, "output")


def point_in_ring(x, y, ring):
    """Ray casting; ring is a list of (x, y) with the first point repeated or not."""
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


def load_zones(path):
    with open(path, encoding="utf-8") as f:
        gj = json.load(f)
    zones = []
    for feat in gj["features"]:
        props = feat["properties"]
        ring = [tuple(p) for p in feat["geometry"]["coordinates"][0]]
        zones.append({"id": props["zone_id"], "name": props["zone_name"], "land_use": props.get("land_use", ""), "ring": ring})
    return zones


def to_min(clock):
    h, m = clock.split(":")
    return int(h) * 60 + int(m)


def main():
    zones = load_zones(os.path.join(GIS_DIR, "data", "study_area_zones.geojson"))
    joined = []
    dropped = []
    with open(os.path.join(GIS_DIR, "data", "outage_reports.csv"), newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            x, y = float(row["Longitude"]), float(row["Latitude"])
            zone = next((z for z in zones if point_in_ring(x, y, z["ring"])), None)
            if zone is None:
                dropped.append(row["ObsId"])
                continue
            joined.append((row["Date"], row["StartTime"], row["EndTime"], zone["id"]))

    joined.sort(key=lambda r: (r[3], r[0], r[1]))
    os.makedirs(APP_DATA, exist_ok=True)
    with open(os.path.join(APP_DATA, "ZoneProfiles.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["ZoneId", "ZoneName"])
        for z in zones:
            w.writerow([z["id"], z["name"]])
    with open(os.path.join(APP_DATA, "Outages.csv"), "w", newline="", encoding="utf-8") as f:
        f.write("# SYNTHETIC, ILLUSTRATIVE DATA - not real outage measurements (proposal G.4)\n")
        f.write("# Zone ids assigned by point-in-polygon spatial join; NONE,NONE = observed day without outage\n")
        w = csv.writer(f)
        w.writerow(["Date", "StartTime", "EndTime", "ZoneId"])
        w.writerows(joined)

    # ---- Zone statistics for the thematic map --------------------------------------
    days = defaultdict(set)
    outage_minutes = defaultdict(int)
    records = defaultdict(int)
    for d, s, e, zid in joined:
        days[zid].add(d)
        if s != "NONE":
            records[zid] += 1
            outage_minutes[zid] += to_min(e) - to_min(s)
    os.makedirs(OUT_DIR, exist_ok=True)
    stats = []
    for z in zones:
        n = len(days[z["id"]])
        avg = outage_minutes[z["id"]] / 60.0 / n if n else 0.0
        level = "High" if avg >= 3.0 else ("Moderate" if avg >= 1.5 else "Low")
        stats.append((z, n, records[z["id"]], avg, level))
    with open(os.path.join(OUT_DIR, "zone_outage_stats.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["ZoneId", "ZoneName", "ObservedDays", "OutageRecords", "AvgOutageHoursPerDay", "RiskCategory"])
        for z, n, rc, avg, level in stats:
            w.writerow([z["id"], z["name"], n, rc, f"{avg:.2f}", level])

    write_svg_preview(os.path.join(OUT_DIR, "thematic_map_preview.svg"), stats)
    print(f"Joined {len(joined)} reports into {len(zones)} zones; dropped {len(dropped)} outside the study area: {dropped}")
    print(f"Wrote {APP_DATA}/ZoneProfiles.csv, {APP_DATA}/Outages.csv and {OUT_DIR}/zone_outage_stats.csv")


def write_svg_preview(path, stats):
    """Choropleth preview: average outage hours per observed day, three classes."""
    colours = {"Low": "#fee8c8", "Moderate": "#fdbb84", "High": "#e34a33"}
    xs = [p[0] for s in stats for p in s[0]["ring"]]
    ys = [p[1] for s in stats for p in s[0]["ring"]]
    minx, maxx, miny, maxy = min(xs), max(xs), min(ys), max(ys)
    width, height, pad = 640, 520, 40

    def proj(x, y):
        px = pad + (x - minx) / (maxx - minx) * (width - 2 * pad)
        py = pad + (maxy - y) / (maxy - miny) * (height - 2 * pad - 80)
        return px, py

    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" font-family="Arial">',
             f'<rect width="{width}" height="{height}" fill="white"/>',
             '<text x="20" y="25" font-size="16" font-weight="bold">VoltGuard - Average outage hours per observed day</text>']
    for z, n, rc, avg, level in stats:
        pts = " ".join(f"{proj(x, y)[0]:.1f},{proj(x, y)[1]:.1f}" for x, y in z["ring"])
        parts.append(f'<polygon points="{pts}" fill="{colours[level]}" stroke="#333" stroke-width="1.5"/>')
        cx = sum(p[0] for p in z["ring"]) / len(z["ring"])
        cy = sum(p[1] for p in z["ring"]) / len(z["ring"])
        px, py = proj(cx, cy)
        parts.append(f'<text x="{px:.1f}" y="{py - 8:.1f}" font-size="13" text-anchor="middle" font-weight="bold">Zone {z["id"]}</text>')
        parts.append(f'<text x="{px:.1f}" y="{py + 8:.1f}" font-size="11" text-anchor="middle">{z["name"]}</text>')
        parts.append(f'<text x="{px:.1f}" y="{py + 24:.1f}" font-size="11" text-anchor="middle">{avg:.2f} h/day ({level})</text>')
    ly = height - 70
    for i, level in enumerate(["Low", "Moderate", "High"]):
        parts.append(f'<rect x="{20 + i * 150}" y="{ly}" width="18" height="14" fill="{colours[level]}" stroke="#333"/>')
        label = {"Low": "Low (< 1.5 h)", "Moderate": "Moderate (1.5-3 h)", "High": "High (>= 3 h)"}[level]
        parts.append(f'<text x="{44 + i * 150}" y="{ly + 12}" font-size="12">{label}</text>')
    parts.append(f'<text x="20" y="{height - 30}" font-size="11" fill="#a00">Synthetic, illustrative data - not real outage records.</text>')
    parts.append(f'<text x="20" y="{height - 14}" font-size="11">Preview only; produce the final thematic map in QGIS.</text>')
    parts.append("</svg>")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(parts))


if __name__ == "__main__":
    main()
