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
secret is sent. The public keys of the servers are in `tinyGS/src/Identity`: `ServerKeyProduction.h`, used by default,
and `ServerKeyTest.h`, for builds with `TEST_API=1`. They are public, so a fork builds with them and needs nothing else.

## Signed messages

Every message that the station publishes as a JSON object (`welcome`, `ping`, `rx`, `get_adv_prm`, `get_weblogin`, `nmc`
and `stat/status`) ends with these fields, always in this order:

```json
{ "...": "...", "kid":"fdb9494c191181da","bc":3,"mc":7,"sig":"1e2rscP50gk7BObXSzTm0w=="}
```

| Field | Meaning |
| ----- | ------- |
| `kid` | key id: first 8 bytes of the SHA-256 of the compressed public key, in hex |
| `bc`  | boots, kept in flash |
| `mc`  | messages signed since the boot |
| `sig` | base64 of the first 16 bytes of the HMAC-SHA256 of the topic, a line feed and the text up to `,"sig":` |

The last will (`tele/status`) and the two bytes that acknowledge a command are not signed. `get_weblogin` is `{"v":1}`
instead of `1`, so that it can be.

The counters are assigned when the message is sent, not when a packet is received. The server accepts each pair
(`bc`, `mc`) once. The biggest `welcome`
takes 1656 bytes with its topic, hence the 2048-byte buffers of the MQTT client.

## Registration

After connecting to MQTT, the station sends its public key to `POST /v3/station-key`, over HTTPS and from its own
task. It tries again, from two minutes up to one hour apart, until the server trusts the key. A new user or station
name, or adding the station again with a code, starts another registration.

Once a day, or every 20 boots, a registered key is sent again. The server forgets it if the station is deleted there, and
without this the station would never register again.

## Change of the MQTT password

The server can change the MQTT password of a user without anybody touching the stations. The current password stays in the
configuration; the other one, the next or the previous, is kept with the versions in the namespace `station_id`. Erasing
the configuration also erases it.

1. `tinygs/<user>/<station>/cmnd/nmc` brings the next password, encrypted for this station. It is stored, not used.
2. The station answers at once in `tele/nmc`, signed like the `welcome`.
3. When the server refuses the password in use (CONNACK 4 or 5, never a network failure), the next attempt uses the other
   one. The one that connects becomes the current password. The previous one is kept, so the server can go back.
4. If both have been refused twice, or the only one there is, the station asks for the active password in `POST /v3/nmc`,
   once an hour at most.

```json
{"v":1,"cv":7,"skid":"22182aefb5e04e6b","salt":"AAECAwQFBgcICQoLDA0ODw==","iv":"ICEiIyQlJicoKSor","ct":"2krnjbjDasQ85XfXH0xa5M75eTZixdBAmnsUBAwUc3g="}
```

| Field | Meaning |
| ----- | ------- |
| `cv` | version of the password. Those not greater than the one in use are ignored |
| `skid` | key id of the server key |
| `ct` | password, from 8 to 30 characters, encrypted with AES-256-GCM, and its 16-byte tag |

The key is `HKDF-SHA256(ecdh, salt, "tinygs nmc v1")` and the additional data are `tinygs nmc v1`, user, MAC, `kid` and
`cv`, joined with line feeds.

Answer: `{"cv":0,"nmpa":1,"ncv":7,"rc":0,"kid":"...","bc":3,"mc":8,"sig":"..."}`. The `welcome` has the first three too.

| Field | Meaning |
| ----- | ------- |
| `cv` | version in use, 0 if unknown |
| `nmpa` | 1 if a newer password is stored |
| `ncv` | version stored or, with an error, the one that failed; 0 if none |
| `rc` | 0 stored, 1 malformed, 2 another server key, 3 it could not be decrypted, 4 it could not be saved |

## Tests

`test/host` has the tests that run on a computer: `station_auth_test.cpp` for the cryptography and
`password_store_test.cpp` for the choice of the password, power cuts included.
