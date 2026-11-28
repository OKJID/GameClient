# Peer reconnect timings

How the client repairs a peer link. The service side of the connection order is section 6.6 of the realtime protocol.

| What | When | Effect |
| --- | --- | --- |
| GameNetworkingSockets gives up on the link | 30 s (`TimeoutConnected`) | The link closes and the disconnect handler retries. |
| The game drops a player who stays unreachable | 60 s | The disconnect window of the match ends. |

- `RequestSignalling` calls made while the realtime hub is not ready wait in a queue. The client keeps the latest one per peer and sends them when the hub is ready, after `SetPeerTransports`. Leaving the lobby drops the queue.
- Outside a running match, a GameNetworkingSockets step without `relay` that connects over a relayed route counts as failed. The client closes it as a restart, never as a leave, and sends `RequestSignalling` with that `failed_attempt`, so the pair moves to its next step. Plugin steps and relay steps keep a relayed route. During a match a working relayed link stays up.

The values live in `Core/GameEngine/Include/GameNetwork/GenOnline/MeshReconnectPolicy.h`.
