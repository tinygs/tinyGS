# Design

## Context

See proposal.md for the motivation and `doc/mqtt-commands.md` for the protocol. The original code assumes that everything runs in the main loop: `PubSubClient` connects, receives and publishes there. In this branch `esp-mqtt` has its own task, holds its internal lock while it dispatches events, and reconnects by itself with the credentials it was created with.

## Goals / Non-Goals

**Goals:** keep the server protocol and the modules in `src/Identity` unchanged except for the access to the configuration.

**Non-Goals:** changing the cryptography, the server endpoints, or the reconnection policy for network failures.

## Decisions

### Sign only in the main loop
The `esp-mqtt` task sets atomic flags (connected, refused, status, advanced parameters, station key) and copies `nmc` under a short lock; `MQTT_Client::loop()` consumes them. The counters then grow in the order of publication. A lock around sign and publish was discarded: an event handler would take it while holding the lock of `esp-mqtt`, and the main loop would take both in the opposite order. The two-byte acknowledgments are not signed and still leave from the event.

### Create the client again after a refusal
CONNACK 4 and 5 are noted in the error event and handled after the disconnection event, once the attempt is counted. The loop destroys the client and creates it with the password of `MqttPassword`, waiting 20 s per failed attempt plus the 10-20 s of random delay, as in the original. `esp_mqtt_set_config` was discarded: it resets the fields that are not given. Network failures keep the automatic reconnection.

### One TLS connection at a time during a recovery
A recovery only starts after refusals, when there is no client. While it runs, no client is created and the restart after too many attempts waits. When it succeeds, the attempts go back to zero and the connection is immediate.

### Reuse the existing log lock
Both branches had added a lock to the log. The one of this branch stays, with its 100 ms limit, and now covers the reading too. `getLog` returns a copy, because the buffer moves with every message.

### Local topic buffer
`buildTopic` used a static buffer from two tasks. A corrupted topic would also break the signature, so the buffer is now local.

## Risks / Trade-offs

- [A long operation in the main loop delays the `welcome` and the `status` answer] → They were delayed in the same way with `PubSubClient`.
- [Destroying the client blocks the main loop until its task ends] → Only after a refusal, when the station is not connected.
- [Several `status` requests before the loop runs give one answer] → The answer has the latest state.
- [`esp_fill_random` needs the radio on when the key is created] → The Ethernet library starts WiFi in station mode also in Ethernet-only mode; to be confirmed on an Ethernet board.
- [Memory for a second TLS connection] → The registration waits below 60 kB free; to be measured with `esp-mqtt`.

## Migration Plan

An update keeps the configuration and creates the key on the first connection. An older firmware ignores the namespace `station_id` and uses the password in the configuration, which is always the last one accepted.
