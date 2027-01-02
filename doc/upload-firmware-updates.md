# Upload Firmware Updates workflow

`.github/workflows/upload-firmware-updates.yml` copies the ESP32, ESP32-S3,
ESP32-C3 and ESP32-C6 OTA binaries of a version over Tailscale and SSH to the
`firmware-updates` directory of a server. It runs in two ways:

- **When a release is published** in `tinygs/tinyGS`, after "Build Firmware" ends. It
  copies the `-ota.bin` files of the release to production, without building them
  again. Pre-releases are ignored.
- **On demand**, it builds the chosen version tag and copies it to the chosen server.

It only copies files. Which station gets which file is still decided by the server.

On demand, the environment sets the server and the build:

| Environment            | Server        | Build                        |
| ---------------------- | ------------- | ---------------------------- |
| `production` (default) | `main`        | As is                        |
| `test`                 | `test-tinygs` | With `TEST_API=1` (test API) |

The files are `firmware_<version>.bin` (ESP32), `firmware_s3_<version>.bin`,
`firmware_c3_<version>.bin` and `firmware_c6_<version>.bin`. The last one is left out in
the versions that do not support the ESP32-C6. `<version>` is the tag, which must
be the same number as in `tinyGS/src/Status.h`; otherwise nothing is copied. If any of them is already on the server nothing is
copied either, and the run fails, unless it was started on demand with `overwrite` enabled.

## Setup

### 1. SSH key

Create a key without passphrase, only for this workflow:

```bash
ssh-keygen -t ed25519 -N '' -C github-actions-tinygs-firmware-updates -f ~/.ssh/github-actions-tinygs-firmware-updates
```

Add its public half to `~/.ssh/authorized_keys` on both servers, in one line:

```
restrict,from="100.64.0.0/10,fd7a:115c:a1e0::/48",command="/usr/share/doc/rsync/support/rrsync -wo -no-del /home/gmartin/tinygs/nodered-api/data/firmware-updates" ssh-ed25519 AAAA... github-actions-tinygs-firmware-updates
```

That `rrsync` path comes with the `rsync` package itself, so it is valid on both
servers.

`rrsync` confines the key to that directory, write only and without deleting.
`restrict` disables the shell terminal and all forwarding, and `from` accepts it
only from the tailnet.

### 2. Tailscale

`TAILSCALE_KEY` is a reusable and ephemeral pre-auth key of the login server. The
access rules must let its nodes reach port 22 of both servers.

### 3. Repository secrets

They are all secrets, not variables, because GitHub shows the variables in the
logs and those of a public repository can be read by anyone.

| Secret                       | Value                                               |
| ---------------------------- | --------------------------------------------------- |
| `TAILSCALE_KEY`              | Pre-auth key                                        |
| `TAILSCALE_LOGIN_SERVER`     | URL of the login server                             |
| `FIRMWARE_SSH_KEY`           | Private half of the SSH key                         |
| `FIRMWARE_SSH_USER`          | User that owns the directory, on both servers       |
| `FIRMWARE_PROD_SSH_HOST`     | Tailscale address of `main`                         |
| `FIRMWARE_PROD_SSH_HOST_KEY` | Host key of `main`, as `ssh-ed25519 AAAA...`        |
| `FIRMWARE_TEST_SSH_HOST`     | Tailscale address of `test-tinygs`                  |
| `FIRMWARE_TEST_SSH_HOST_KEY` | Host key of `test-tinygs`, as `ssh-ed25519 AAAA...` |

## Running it on demand

GitHub only offers the workflow once the file is in the default branch of the
repository. The built commit does not need to contain it.

Push the tag to the repository that runs the workflow, and then run it:

```bash
git tag -a 2701011 -m 2701011
git push private 2701011
gh workflow run upload-firmware-updates.yml -R tinygs/tinygs-firmware-private -f tag=2701011 -f environment=production
```

On the web, choose the tag in the `tag` field. "Use workflow from" is only the branch
the workflow file is read from.
