# Spec Delta

## Purpose

Lets the server change the MQTT password of a user without anybody touching the stations, and lets a station that lost the change recover the active password.

## ADDED Requirements

### Requirement: The next password is stored without using it
The station SHALL decrypt and store the password received in `nmc` on its own command topic, SHALL answer in `tele/nmc` with a signed result, and SHALL keep using the current password.

#### Scenario: Valid password
- **WHEN** a password for this station arrives with a version greater than the current one
- **THEN** the station answers with `rc` 0 and stays connected with the current password

#### Scenario: Command through the global topic
- **WHEN** `nmc` arrives through the global topic
- **THEN** the station ignores it and does not answer

### Requirement: A refused password gives way to the other one
When the server refuses the credentials, the station SHALL use the other stored password in the next attempt. A network failure SHALL NOT change the password in use.

#### Scenario: The server activates the next password
- **WHEN** the server refuses the current password and accepts the stored one
- **THEN** the accepted password becomes the current one and is still used after a restart

#### Scenario: Network failure
- **WHEN** the connection fails without an answer from the server
- **THEN** the station tries again with the same password

### Requirement: Recovery of the active password
When the server has refused every stored password twice, the station SHALL ask for the active one over HTTPS, once an hour at most, and SHALL NOT open an MQTT connection nor restart because of failed attempts meanwhile.

#### Scenario: Password recovered
- **WHEN** the server answers with the active password
- **THEN** the station connects with it at once

### Requirement: Passwords do not outlive the configuration
Erasing the configuration SHALL also erase the stored MQTT passwords.

#### Scenario: Configuration erased from the console
- **WHEN** the owner erases the configuration
- **THEN** no MQTT password is left in the station

### Requirement: Secrets stay out of the log
The station SHALL NOT write to the serial port nor to the web console the MQTT password, the console password or the answer that carries them.

#### Scenario: Automatic configuration
- **WHEN** the station receives its credentials with a code
- **THEN** the log shows that they were received, without their values
