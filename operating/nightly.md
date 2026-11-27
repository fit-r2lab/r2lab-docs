---
title: The nightly service
---

# The nightly service

Nightly health check of the R2lab testbed (faraday), plus a safety net for
the V0 testbed (distrait). The code is in the
[`r2lab-nightly`](https://github.com/fit-r2lab/r2lab-nightly) repo; for its
deployment and development, see
[](../developer/repos/r2lab-nightly.md).

## What it does

- `nightly.py` runs hourly at nn:19 from `r2lab-nightly.timer`, and returns at
  once unless the `r2lab-nightly` slice currently holds a lease. When it does,
  for each node it turns it on, pings it, turns it off, checks it is down,
  then loads reference image 1 and checks the node, same with image 2.
  A failing node is marked unavailable in r2labapi, with the reason (this
  needs `admin_token` in the `[r2labapi]` section of `rhubarbe.conf.local`);
  a node that already is marked is left alone. It also sends a mail, and ends with
  `rhubarbe bye --nodes --phones --pdus`, which is forked on purpose, for
  process isolation and a hard timeout.
- `nightmail.py` builds and sends the report mail; it is imported by
  `nightly.py`, so the two have to stay together.
- `book-nightly.py` books the leases that nightly needs, see
  [](#nightly-booking).
- `turn-off-the-lights` is for distrait **only**: there is no lease system
  there, so this daily timer switches off all the nodes regardless. It plays
  the role of nightly on distrait, and is not suitable in production.

(nightly-booking)=
## Booking leases

The `book-nightly.py` script books leases en masse for the `r2lab-nightly`
slice, e.g. every Wednesday and Sunday between two dates. It must be run on
faraday:

```bash
# on faraday
cd /root/r2lab-nightly
.venv/bin/python book-nightly.py --from 2027-01-01 --until 2027-03-31 --days wed,sun --dry-run
```

Remove `--dry-run` to actually book. Use `--help` for details.

% sources still to be looked at (paths relative to ~/git, see INVENTORY.md)
% - rhubarbe/memory/HANG_FOREVER.md, TIMEOUT-LEVERS.md
