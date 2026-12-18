from(bucket: "smart_home")
  |> range(start: -1m)
  |> filter(fn: (r) => r._measurement == "home" and r._field == "temperature_c")
  |> filter(fn: (r) =>
      (r.room == "kitchen" and r.device == "wroom-kitchen") or
      (r.room == "bathroom" and r.device == "wroom-bathroom") or
      (r.room == "bedroom" and r.device == "wroom-bedroom") or
      (r.room == "living_room" and r.device == "wroom-living_room"))
  |> aggregateWindow(every: 10s, fn: mean, createEmpty: false)
  |> keep(columns: ["_time", "_value", "room"])
