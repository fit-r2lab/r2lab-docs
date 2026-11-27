---
title: The API
---

# The API

The REST API of the testbed manages users, slices, leases and registrations. It
runs on `r2labapi.inria.fr`, in `/root/r2lab-api/`. For its development and
deployment, see [](../developer/repos/r2lab-api.md).

## Fedora / PostgreSQL major upgrade

Fedora upgrades often bump the PostgreSQL major version, which makes
the old data directory unreadable. Run these **on the VM**:

```bash
# BEFORE the Fedora upgrade — dumps the database
deploy/pg-upgrade.sh dump

# Do the Fedora upgrade (dnf system-upgrade, reboot, etc.)

# AFTER the Fedora upgrade — restores into the new PostgreSQL
deploy/pg-upgrade.sh restore
```

## Database backups

A systemd timer runs `pg_dump` every hour. Dumps are saved in
`/root/r2lab-backups/r2lab.<timestamp>.pgdump`.
Another timer, `backups-rotate.timer`, rotates these dumps twice a day, as
configured in `deploy/backups-rotate.yaml`.

```bash
# Check backup timer status
systemctl status r2lab-backup.timer

# Manually trigger a backup
systemctl start r2lab-backup.service

# Restore from a backup - the API must be stopped first
systemctl stop r2lab-api
deploy/restore-db.sh /root/r2lab-backups/r2lab.2026-03-13-14-00-00.pgdump
systemctl start r2lab-api
```

## Slice-expiry warnings

:::{note}
Since 2026, slices no longer have an expiry date by default, so this feature is
far less critical than it used to be.
:::

A systemd timer runs `scripts/warn-expiring-slices.py` once a day. It mails
the members of every slice whose expiry (`deleted_at`) is in the future but
within `WARNING_DAYS` (default 4) days, asking them to renew. Running once a
day, each member gets one reminder per day over the slice's final few days.

```bash
# Check the timer status
systemctl status r2lab-slice-warning.timer

# Preview without sending any mail
.venv/bin/python scripts/warn-expiring-slices.py --dry-run

# Manually trigger a run
systemctl start r2lab-slice-warning.service
```
