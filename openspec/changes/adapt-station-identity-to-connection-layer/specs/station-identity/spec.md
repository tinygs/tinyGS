# Spec Delta

## Purpose

Lets the server verify that the messages of a station come from that board, with a key that the station creates and registers without the intervention of its owner.

## ADDED Requirements

### Requirement: The station keeps its own key
The station SHALL create a key the first time it connects and SHALL keep it when the configuration is erased or the firmware is updated.

#### Scenario: Configuration erased
- **WHEN** the owner erases the configuration and sets the station up again
- **THEN** the station signs with the same key id as before

### Requirement: JSON messages are signed
Once its key is ready, the station SHALL add `kid`, `bc`, `mc` and `sig`, in that order and at the end, to every JSON object it publishes.

#### Scenario: Welcome after connecting
- **WHEN** the station connects to the MQTT server
- **THEN** it publishes a signed `welcome` before any other signed message of that connection

#### Scenario: Key not available
- **WHEN** the key cannot be read or created
- **THEN** the station publishes its messages without the authentication fields

### Requirement: Counters arrive in order
The station SHALL publish the signed messages of a boot with strictly increasing `mc` values, whatever caused each message.

#### Scenario: Status request during a burst of packets
- **WHEN** the server asks for `status` while received packets are waiting to be sent
- **THEN** each message arrives with a greater `mc` than the previous one

### Requirement: The key is registered in the server
While connected to MQTT, the station SHALL send its public key over HTTPS until the server trusts it, and SHALL send the `welcome` again in the next ping when it becomes trusted.

#### Scenario: Key accepted
- **WHEN** the server accepts the key for the first time
- **THEN** the station publishes a new signed `welcome` instead of its next ping

#### Scenario: The server asks for the key
- **WHEN** `station_key` arrives on the command topic of the station
- **THEN** the station registers its key again, without publishing an acknowledgment

#### Scenario: Request through the global topic
- **WHEN** `station_key` arrives through the global topic
- **THEN** the station ignores it
