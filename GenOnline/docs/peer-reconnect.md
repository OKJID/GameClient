# Peer reconnect timings

How the client builds and repairs a peer link. The service side of the connection order is section 6.6 of the realtime protocol.

## Race of a step

A `StartSignalling` names one link in `transport` and `relay`. A race step also carries `candidates`, a list of `{transport, relay}` in the order the pair tries them. The first entry repeats `transport` and `relay`. Without `candidates` the step has one link.

The client builds every candidate it can at once: GameNetworkingSockets direct beside the plugin transport (EOS). A plugin candidate needs the same plugin transport on this client, else it is skipped. The last step of every pair, GameNetworkingSockets over the Cloudflare TURN servers, comes alone and is never raced.

| Rule | Effect |
| --- | --- |
| A direct link connects (GNS on a direct route, or EOS `CONNECTED_DIRECT`) | It sends at once. The other link has 1.5 s from the first direct connect to become direct too. |
| Both links are direct within those 1.5 s | The lower median probe round trip wins, a tie keeps the link that connected first. |
| A relayed link connects | It wins only when the other link failed or its step timed out. An EOS relay (`CONNECTED_RELAYED`, plugin state 6) beats a relayed GNS link. |
| A GNS link without `relay` connects over a relayed route outside a match | It counts as failed. Inside a match a working link is never closed for being relayed. |
| One link fails or times out | It closes without a report and without `RequestSignalling`. |
| Every link of the step failed | The client sends the failed connection report and `RequestSignalling` with that `failed_attempt`, once. |

Until the race settles, each side sends on a link that can send and accepts game, anticheat and probe frames from both links.

## Agreement

The side with the lower user id decides. It sends a `SELECT` frame on the winning link: channel 5, then one byte for the link kind (0 GNS, 1 plugin) and the attempt as a little endian 32 bit number. The other side follows the `SELECT` of the current attempt and keeps a `SELECT` that arrives before its `StartSignalling`. When the selected link still cannot send 5 s after the `SELECT`, the other side keeps the link that can send and settles on it.

Both sides keep the loser receiving for at least 2 s, so the frames sent before the `SELECT` arrive. A GNS loser then closes once its pending and unacknowledged reliable bytes are zero, and at the latest after 10 s. A plugin loser cannot count its pending bytes and stays open for the full 10 s unless the plugin reports it closed. A loser closes with the restart reason, which the peer never counts as a leave.

Each side sends the winner of every race and repair to the hub with `ReportPeerTransport` (`target_user_id`, `transport` of the winning link). The service stores that transport as the last winner of the pair and orders the candidates of the next restart by it. A race also sends the existing connection report: outcome `connected`, `transport` of the winning link and the `attempt` of the step. A losing link sends no report.

## Repair in a match

| What | When | Effect |
| --- | --- | --- |
| A connected peer sends no packets after the synced match start finished and after it sent game packets | 3 s of silence | The side with the higher user id sends one `RequestSignalling` without `failed_attempt`, once per outage. A stalled loader or a dragged window before the match start never counts. |
| The service answers with the race candidates, ordered by the last winner | | The client keeps the old link and builds the candidate of the other kind beside it. |
| The old link delivers again, or the candidate connects | first of the two | That link wins and the decider sends `SELECT`. The old link is never closed before a new link can send. |
| The candidate fails while the old link stands | | The candidate closes, the old link stays. |
| The old link ends and the candidate fails | | The client sends `RequestSignalling` with the `failed_attempt` of the repair. |
| GameNetworkingSockets gives up on the link | 30 s (`TimeoutConnected`) | The link closes and the disconnect handler retries. |
| The game drops a player who stays unreachable | 60 s | The disconnect window of the match ends. |

- A pair holds one link of each kind, so a repair beside a GNS link builds only the EOS candidate and a repair beside an EOS link builds only the GNS candidate. A pair without a plugin transport keeps its GNS link until the 30 s timeout.
- When the old link wins a repair, the client sends no connection report but sends `ReportPeerTransport` for the old link, which also marks the pair connected again on the service.
- The anticheat peer is registered once from the realtime event. Each anticheat message goes on the link that sends, held messages go out as soon as a new winner can send, and a link change never registers or removes the peer.
- When the old link loses a repair, the anticheat messages it sent from 1 s before its last received packet go back to the held queue and out on the winner, unless GNS reports every reliable send of the old link acknowledged.
- The silence watch ends with the match. A later match in the same lobby watches again only after its own synced start.
- `RequestSignalling` calls made while the realtime hub is not ready wait in a queue. The client keeps the latest one per peer and sends them when the hub is ready, after `SetPeerTransports`. Leaving the lobby drops the queue.

The values live in `Core/GameEngine/Include/GameNetwork/GenOnline/MeshReconnectPolicy.h`.
