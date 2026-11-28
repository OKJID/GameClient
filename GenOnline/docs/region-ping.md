# Region latency measurement

The lobby list shows a ping per lobby. The service computes it per viewer, from measured round trips when it has them
and from GeoIP locations otherwise.

## Beacons

The service names the beacons in the `ping_beacons` field of the `Ready` event, a list of `{ "region", "host", "port" }`.
The client keeps no list of its own. It pings exactly the beacons of the last `Ready` and pings nothing when the list is
empty or missing. The beacon list is service configuration and lives in the infrastructure repository.

## Measurement

The client sends UDP datagrams to each named host and port. A beacon echoes the payload back.

- 5 pings per region, 400 ms apart, one shared socket on a worker thread. DNS resolution runs on that thread too.
- A reply counts when it arrives within 1.5 s and carries the sequence number of a sent ping. Nothing is resent.
- The result of a region is the median of its replies. A region without a reply is left out.
- The payload is the ASCII text `GenOnlinePing <sequence>`.

A measurement runs after every `Ready`, so once after sign in and once after each realtime reconnect, and then every
15 minutes. It never runs while a match is loading or running. A match that starts during a measurement cancels it and
the measurement runs again after the match.

## Report

The client calls the hub method `ReportRegionLatency` with `{ "regions": [ { "region", "rtt_ms" } ] }` when at least
2 regions answered and the result differs from the last report of the session by more than 10 ms in a region or in its
set of regions. The service keeps the values in the session in memory only.

Each `LobbySummary` carries `latency_source`, `beacon` when every member pair was measured and `geo` otherwise. The lobby
list tooltip shows the ping with "(measured)" or "(estimated)".
