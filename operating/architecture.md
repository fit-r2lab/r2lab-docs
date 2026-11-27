---
title: Architecture
---

# Architecture

The testbed infrastructure runs on 3 boxes. On each of them, `run-updates`
follows the git repos every 5 minutes, and redeploys what has changed (see
[](../developer/auto-update.md)).

## `faraday.inria.fr`

The gateway of the testbed.

| service | role | details |
|---|---|---|
| `dnsmasq` (run by `NetworkManager`) | DHCP and DNS for the nodes and devices | [](inventory.md) |
| `monitornodes`, `monitorphones`, `monitorpdus` | probe the hardware, and report to the sidecar | [](monitoring.md) |
| `accountsmanager` | unix accounts of the users, and their `authorized_keys` | |
| `relaysapi` | HTTP API for the temperatures of the relay boxes | |
| `relaystemperatures.timer` | collects these temperatures, every 15 minutes | |
| `r2lab-nightly.timer` | nightly health check of the testbed | [](nightly.md) |

It also holds the [frisbee images](frisbee-images.md), that `rhubarbe` loads on
the nodes. As for [docker images](docker-images.md), see their own page.

## `r2lab.inria.fr`

The web front end.

| service | role | details |
|---|---|---|
| `nginx` | HTTPS termination, and static files, including this documentation under `/docs` | |
| `r2lab-django` | the website | |
| `r2lab-sidecar` | websockets server: live status of the testbed, and leases | [](sidecar.md) |
| `r2lab-sidecar-addr` | sets up the dedicated IP address of `r2lab-sidecar.inria.fr` | [](sidecar.md) |

## `r2labapi.inria.fr`

The API, and its database.

| service | role | details |
|---|---|---|
| `caddy` | HTTPS on port 443, reverse proxy to `r2lab-api` | [](api.md) |
| `r2lab-api` | users, slices, ssh keys, leases and node availability; listens on local port 9999 | [](api.md) |
| PostgreSQL | the database behind the API | [](api.md) |
| `r2lab-backup.timer` | hourly dump of the database | [](api.md) |
| `backups-rotate.timer` | rotation of these dumps, twice a day | [](api.md) |
| `r2lab-slice-warning.timer` | daily mail about slices that are about to expire | [](api.md) |

% sources (paths relative to ~/git): the deploy/ folders of rhubarbe, r2lab-nightly,
% r2lab.inria.fr, r2lab-sidecar, r2lab-api, and r2lab-embedded/services/
