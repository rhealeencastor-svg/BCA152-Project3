// Run in InfluxDB Data Explorer. Include unexpected device IDs to reveal setup mistakes.
from(bucket: "smart_home")
  |> range(start: -5m)
  |> filter(fn: (r) => r._measurement == "home")
  |> group(columns: ["room", "device", "_field"])
  |> count(column: "_value")
  |> group()
  |> pivot(rowKey: ["room", "device"], columnKey: ["_field"], valueColumn: "_value")
  |> sort(columns: ["room", "device"])
