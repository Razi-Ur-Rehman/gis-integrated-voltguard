"""
VoltGuard - QGIS spatial preprocessing (run inside the QGIS Python Console).

Implements proposal section D.9 inside QGIS:
  1. load the zone polygons and the georeferenced outage reports;
  2. point-in-polygon spatial join (native:joinattributesbylocation);
  3. drop reports outside every zone;
  4. export data/Outages.csv and data/ZoneProfiles.csv for the C++ app;
  5. compute per-zone statistics and style a graduated (choropleth) layer;
  6. export a thematic map layout to gis/output/thematic_map.png.

Usage (QGIS 3.x):  Plugins > Python Console > Show Editor > open this file > Run.
Set PROJECT_DIR below if the script cannot detect the folder automatically.

Tested logic is mirrored by spatial_join_export.py (pure Python), which produces the
same CSV files; this script adds the QGIS layers, styling and map export.
"""

import csv
import os
from collections import defaultdict

from qgis.core import (
    QgsFeature,
    QgsField,
    QgsGraduatedSymbolRenderer,
    QgsLayoutExporter,
    QgsLayoutItemLabel,
    QgsLayoutItemLegend,
    QgsLayoutItemMap,
    QgsLayoutItemScaleBar,
    QgsLayoutPoint,
    QgsLayoutSize,
    QgsPalLayerSettings,
    QgsPrintLayout,
    QgsProject,
    QgsRendererRange,
    QgsSymbol,
    QgsUnitTypes,
    QgsVectorLayer,
    QgsVectorLayerSimpleLabeling,
)
from qgis.PyQt.QtCore import QVariant
from qgis.PyQt.QtGui import QColor, QFont
import processing

# --------------------------------------------------------------------------- paths
try:
    PROJECT_DIR = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", ".."))
except NameError:  # __file__ is not defined when pasted into the console
    PROJECT_DIR = r"D:\3rd Semester GIS\OOP\Project\VoltGuard"

GIS_DATA = os.path.join(PROJECT_DIR, "gis", "data")
GIS_OUT = os.path.join(PROJECT_DIR, "gis", "output")
APP_DATA = os.path.join(PROJECT_DIR, "data")
ZONES_PATH = os.path.join(GIS_DATA, "study_area_zones.geojson")
REPORTS_PATH = os.path.join(GIS_DATA, "outage_reports.csv")
os.makedirs(GIS_OUT, exist_ok=True)


def to_min(clock):
    h, m = clock.split(":")
    return int(h) * 60 + int(m)


# --------------------------------------------------------------------------- 1. load layers
project = QgsProject.instance()
zones = QgsVectorLayer(ZONES_PATH, "Study area zones", "ogr")
if not zones.isValid():
    raise RuntimeError("Cannot load " + ZONES_PATH)

uri = (
    "file:///" + REPORTS_PATH.replace("\\", "/")
    + "?delimiter=,&xField=Longitude&yField=Latitude&crs=EPSG:4326&detectTypes=no"
)
reports = QgsVectorLayer(uri, "Outage reports", "delimitedtext")
if not reports.isValid():
    raise RuntimeError("Cannot load " + REPORTS_PATH)
project.addMapLayer(zones)
project.addMapLayer(reports)

# --------------------------------------------------------------------------- 2-3. spatial join
# predicate 5 = "are within"; method 0 = one-to-many; DISCARD_NONMATCHING drops points outside zones.
result = processing.run(
    "native:joinattributesbylocation",
    {
        "INPUT": reports,
        "PREDICATE": [5],
        "JOIN": zones,
        "JOIN_FIELDS": ["zone_id", "zone_name"],
        "METHOD": 0,
        "DISCARD_NONMATCHING": True,
        "PREFIX": "",
        "OUTPUT": "memory:joined_reports",
        "NON_MATCHING": "memory:outside_reports",
    },
)
joined = result["OUTPUT"]
outside = result["NON_MATCHING"]
joined.setName("Outage reports with zone")
project.addMapLayer(joined)
print(f"Joined {joined.featureCount()} reports; {outside.featureCount()} fell outside every zone and were dropped")

# --------------------------------------------------------------------------- 4. export CSV for C++
rows = []
for f in joined.getFeatures():
    rows.append((f["Date"], f["StartTime"], f["EndTime"], f["zone_id"]))
rows.sort(key=lambda r: (r[3], r[0], r[1]))

with open(os.path.join(APP_DATA, "Outages.csv"), "w", newline="", encoding="utf-8") as fh:
    fh.write("# SYNTHETIC, ILLUSTRATIVE DATA - not real outage measurements (proposal G.4)\n")
    fh.write("# Zone ids assigned by QGIS spatial join; NONE,NONE = observed day without outage\n")
    w = csv.writer(fh)
    w.writerow(["Date", "StartTime", "EndTime", "ZoneId"])
    w.writerows(rows)

with open(os.path.join(APP_DATA, "ZoneProfiles.csv"), "w", newline="", encoding="utf-8") as fh:
    w = csv.writer(fh)
    w.writerow(["ZoneId", "ZoneName"])
    for z in zones.getFeatures():
        w.writerow([z["zone_id"], z["zone_name"]])

# --------------------------------------------------------------------------- 5. statistics + styling
days = defaultdict(set)
minutes = defaultdict(int)
for d, s, e, zid in rows:
    days[zid].add(d)
    if s != "NONE":
        minutes[zid] += to_min(e) - to_min(s)

stats_layer = QgsVectorLayer("Polygon?crs=EPSG:4326", "Average outage hours per day", "memory")
prov = stats_layer.dataProvider()
prov.addAttributes(
    [
        QgsField("zone_id", QVariant.String),
        QgsField("zone_name", QVariant.String),
        QgsField("obs_days", QVariant.Int),
        QgsField("avg_hours", QVariant.Double),
    ]
)
stats_layer.updateFields()
features = []
for z in zones.getFeatures():
    zid = z["zone_id"]
    n = len(days[zid])
    avg = minutes[zid] / 60.0 / n if n else 0.0
    nf = QgsFeature(stats_layer.fields())
    nf.setGeometry(z.geometry())
    nf.setAttributes([zid, z["zone_name"], n, round(avg, 2)])
    features.append(nf)
prov.addFeatures(features)
stats_layer.updateExtents()

classes = [(0.0, 1.5, "Low (< 1.5 h)", "#fee8c8"), (1.5, 3.0, "Moderate (1.5-3 h)", "#fdbb84"), (3.0, 24.0, "High (>= 3 h)", "#e34a33")]
ranges = []
for lo, hi, label, colour in classes:
    sym = QgsSymbol.defaultSymbol(stats_layer.geometryType())
    sym.setColor(QColor(colour))
    ranges.append(QgsRendererRange(lo, hi, sym, label))
stats_layer.setRenderer(QgsGraduatedSymbolRenderer("avg_hours", ranges))
stats_layer.setLabelsEnabled(True)
lab = QgsPalLayerSettings()
lab.fieldName = "'Zone ' || zone_id || '\\n' || format_number(avg_hours, 2) || ' h/day'"
lab.isExpression = True
stats_layer.setLabeling(QgsVectorLayerSimpleLabeling(lab))
project.addMapLayer(stats_layer)

with open(os.path.join(GIS_OUT, "zone_outage_stats_qgis.csv"), "w", newline="", encoding="utf-8") as fh:
    w = csv.writer(fh)
    w.writerow(["ZoneId", "ZoneName", "ObservedDays", "AvgOutageHoursPerDay"])
    for f in stats_layer.getFeatures():
        w.writerow([f["zone_id"], f["zone_name"], f["obs_days"], f["avg_hours"]])

# --------------------------------------------------------------------------- 6. thematic map
layout = QgsPrintLayout(project)
layout.initializeDefaults()
layout.setName("VoltGuard thematic map")
map_item = QgsLayoutItemMap(layout)
map_item.setRect(20, 20, 20, 20)
map_item.setLayers([joined, stats_layer])
extent = stats_layer.extent()
extent.scale(1.15)
map_item.setExtent(extent)
map_item.attemptMove(QgsLayoutPoint(10, 25, QgsUnitTypes.LayoutMillimeters))
map_item.attemptResize(QgsLayoutSize(190, 150, QgsUnitTypes.LayoutMillimeters))
layout.addLayoutItem(map_item)

title = QgsLayoutItemLabel(layout)
title.setText("VoltGuard - Historical outage pattern by zone (synthetic, illustrative data)")
title.setFont(QFont("Arial", 14))
title.adjustSizeToText()
title.attemptMove(QgsLayoutPoint(10, 8, QgsUnitTypes.LayoutMillimeters))
layout.addLayoutItem(title)

legend = QgsLayoutItemLegend(layout)
legend.setLinkedMap(map_item)
legend.attemptMove(QgsLayoutPoint(210, 25, QgsUnitTypes.LayoutMillimeters))
layout.addLayoutItem(legend)

scale = QgsLayoutItemScaleBar(layout)
scale.setStyle("Single Box")
scale.setLinkedMap(map_item)
scale.applyDefaultSize()
scale.attemptMove(QgsLayoutPoint(10, 180, QgsUnitTypes.LayoutMillimeters))
layout.addLayoutItem(scale)

project.layoutManager().addLayout(layout)
png = os.path.join(GIS_OUT, "thematic_map.png")
QgsLayoutExporter(layout).exportToImage(png, QgsLayoutExporter.ImageExportSettings())
print("Exported", png)
