# MQTT commands

This document describes the MQTT commands a tinyGS station accepts. All
station commands arrive on the station's own command topic and are routed by
the last topic segment; the station never accepts station-scoped commands from
the global topic.

## set_password

Changes the web console password for the station (HTTP user `admin`, the same
credential used by the web dashboard, the firmware upload endpoint, and the
access point).

- **Topic:** `tinygs/<user>/<station>/cmnd/set_password`
- **Payload:** JSON object with a `pass` string, for example `{"pass":"clave12345"}`
- **Scope:** station only. Publishing to `tinygs/global/set_password` has no effect.

### Validation

The password must be 8 to 32 characters long. An empty password is rejected so
that a remote command cannot disable authentication.

### Behaviour

- **Valid password:** the station stores the new password and reboots. It does
  not publish a success acknowledgment; the `welcome` telemetry sent when it
  reconnects confirms the change. The web dashboard, the `/update` firmware
  upload endpoint and the access point all use the new password after the
  reboot.
- **Invalid command:** the station keeps running with the previous password and
  publishes a numeric result on `tinygs/<user>/<station>/stat/set_password`:

  | Result | Meaning                          |
  | ------ | -------------------------------- |
  | `0`    | success (not published)          |
  | `1`    | malformed payload or missing `pass` |
  | `2`    | password length outside 8..32    |

The password is never written to the device logs in clear text.

# Station identity

Each station creates its own P-256 key the first time it connects and keeps it in the NVS namespace
`station_id`, apart from the configuration. Erasing the configuration, updating or going back to an older
firmware does not remove it; erasing the whole flash does.

The station and the server get the same authentication key from their keys (ECDH and HKDF-SHA256), so nothing
secret is sent. The public key of the server is in `tinyGS/src/Identity/ServerKey.h`, one per environment. A build
for an environment without a key neither signs nor registers.

## Signed messages

The `welcome` ends with these fields, always in this order:

```json
{ "...": "...", "kid":"fdb9494c191181da","bc":3,"mc":7,"sig":"1e2rscP50gk7BObXSzTm0w=="}
```

| Field | Meaning |
| ----- | ------- |
| `kid` | key id: first 8 bytes of the SHA-256 of the compressed public key, in hex |
| `bc`  | boots, kept in flash |
| `mc`  | messages signed since the boot |
| `sig` | base64 of the first 16 bytes of the HMAC-SHA256 of the topic, a line feed and the text up to `,"sig":` |

The server rejects a pair (`bc`, `mc`) that is not greater than the last one accepted. The biggest `welcome`
takes 1656 bytes with its topic, hence `MQTT_MAX_PACKET_SIZE=2048`.

## Registration

After connecting to MQTT, the station sends its public key once to `POST /v3/station-key`, over HTTPS and from its own
task. It tries again, from two minutes up to one hour apart, until the server trusts the key. Only a new user
or station name, or adding the station again with a code, starts another registration.

`test/host/station_auth_test.cpp` checks the cryptography on a computer.
