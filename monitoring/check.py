"""Validate dashboard bindings offline, optionally checking verify-rooms.flux CSV counts."""
import argparse
import csv
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
ROOMS = ("kitchen", "bathroom", "bedroom", "living_room")
PAIRS = {(room, "wroom-" + room) for room in ROOMS}
UNITS = {"temperature_c": "celsius", "humidity_pct": "percent",
         "motion": "short", "light_raw": "short"}


def require(condition, problem):
    if not condition:
        raise ValueError(problem)


def check_query(query):
    require('r._measurement == "home"' in query, "Expected the home measurement")
    pairs = re.findall(r'r\.room == "(\w+)" and r\.device == "([\w-]+)"', query)
    require(len(pairs) == 4 and set(pairs) == PAIRS, "Wrong room/device filter")
    require('["_time", "_value", "room"]' in query, "Missing series label")


def check_dashboard():
    doc = json.loads((HERE / "dashboard.json").read_text())
    source, = doc["__inputs"]
    require(source["pluginId"] == "influxdb", "Select an InfluxDB source")
    uid = "${" + source["name"] + "}"
    fields = []
    for panel in doc["panels"]:
        target, = panel["targets"]
        for item in (panel, target):
            require(item["datasource"]["uid"] == uid, "Unbound data source")
        query = target["query"]
        check_query(query)
        for macro in ("v.defaultBucket", "v.timeRangeStart", "v.timeRangeStop", "v.windowPeriod"):
            require(macro in query, "Missing " + macro)
        field, = re.findall(r'r\._field == "(\w+)"', query)
        fields.append(field)
        defaults = panel["fieldConfig"]["defaults"]
        require(defaults["unit"] == UNITS[field], "Wrong units for " + field)
        require("fn: max" in query if field == "motion" else "fn: mean" in query,
                "Unexpected aggregation for " + field)
    require(sorted(fields) == sorted(UNITS), "Expected one panel per sensor field")
    alert = (HERE / "high-temperature.flux").read_text()
    check_query(alert)
    require('r._field == "temperature_c"' in alert and "v." not in alert and "$" not in alert,
            "Use a standalone temperature query for alerts")


def check_csv(path):
    headers = None
    seen = set()
    with path.open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.reader(stream):
            if not row or row[0].startswith("#"):
                continue
            if "room" in row and "device" in row:
                headers = row
                continue
            require(headers is not None and len(headers) == len(row), "Invalid CSV header or row")
            entry = dict(zip(headers, row))
            pair = (entry["room"], entry["device"])
            require(pair in PAIRS and pair not in seen, "Unexpected or repeated room/device pair")
            for field in UNITS:
                require(int(entry.get(field) or "0") > 0, f"{pair[0]} has no {field} readings")
            seen.add(pair)
    require(seen == PAIRS, "Missing rooms: " + ", ".join(sorted(r for r, _ in PAIRS - seen)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", nargs="?", type=Path, help="InfluxDB count export from verify-rooms.flux")
    args = parser.parse_args()
    try:
        check_dashboard()
        print("PASS: dashboard bindings, room IDs, units, aggregations and alert query structure")
        if args.csv:
            check_csv(args.csv)
            print("PASS: CSV contains all four sensor counts for each expected room and device")
    except (KeyError, OSError, ValueError, csv.Error) as exc:
        parser.exit(1, f"FAIL: {exc}\n")
