# VoltGuard Dashboard

A web dashboard for demonstrating VoltGuard. It does **not** re-implement any algorithm: every
number on the page comes from the compiled C++ program (`build/voltguard`), which the small
Node.js server runs with the options chosen in the browser.

```text
Browser (index.html, app.js, charts.js)
   |  GET /api/plan?zone=A&model=weighted&strategy=disruption&maxLoad=2500
   v
Node.js server (server.js, no npm packages)
   |  ./build/voltguard --data data --zone A --model weighted --strategy disruption --compare --output <temp>.csv
   v
C++ engine  ->  console output + exported schedule CSV  ->  parsed to JSON  ->  charts
```

## Run it

Requirements: the C++ program must be built, and Node.js 18 or newer.

```bash
cmake -S . -B build && cmake --build build   # once
node dashboard/server.js                     # or: cd dashboard && npm start
```

Open <http://localhost:8080>. In GitHub Codespaces the port is forwarded automatically; click
**Open in Browser** when the pop-up appears (or use the **Ports** tab).

If `node` is not found in an existing codespace, run **Codespaces: Rebuild Container** from the
command palette (the dev container installs Node.js), or install it with `sudo apt-get install -y nodejs`.

Options: `PORT=9000 node dashboard/server.js` changes the port; `VOLTGUARD_BIN=/path/to/voltguard`
points to a different build.

## What the page shows

| Panel | Source in the C++ output |
|---|---|
| Summary cards | `Summary:` lines and the hard-constraint audit line |
| Daily plan (Gantt) | exported schedule CSV; risk shading from the 24-hour timeline |
| Load profile | peak load per hour from the timeline |
| Risk windows | `Predicted Outage-Risk Windows` block |
| Strategy comparison | `--compare` table |
| Schedule details | exported schedule CSV (status and explanation) |
| Zone summary and map | `--list-zones` table, zone polygons from `gis/data/study_area_zones.geojson` |
| Data validation | validation report (switch the data set to *Broken files* to see errors) |
| C++ engine output | the exact command and the raw console text |

## Security

The server listens on `127.0.0.1` only. Browser input is checked against fixed lists (models,
strategies, data sets) and strict patterns (zone id, watts, feeder pattern) and is passed to the
program as an argument array, never through a shell.
