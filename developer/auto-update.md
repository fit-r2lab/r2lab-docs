---
short_title: Auto-update
---

# Auto-update for continuous deployment

% sources (paths relative to ~/git, see INVENTORY.md)
% - */deploy/update.sh and the systemd units/timers next to them

## updates

* every piece of code that might be of interest to either the infra (or the nodes, btw) is kept in a git repository `r2lab-embedded`
* among others, this contains `services/run-updates.sh` and related systemd unit
  files (service, timer), that run **every 5 minutes** on faraday, r2lab and
  r2labapi (and on distrait, for `r2lab-embedded` only)
* for each git repo listed for the host in `services/hosts/`, it follows the
  upstream branch, and when that has changed it **runs the repo's own
  `deploy/update.sh`**, which builds and restarts what needs to be
* each of these repos also keeps its systemd unit files in its `deploy/` folder,
  installed with `systemctl link`

## can't wait ?

You can trigger such an update at will by doing

```bash
systemctl start run-updates.service
```

alternatively, you can also call directly a specific repo's update script, e.g.:

```
cd /root/r2lab-api
./deploy/update.sh
```

## troubleshooting

To see what the latest runs have done, log into the box in question, and

```bash
journalctl -u run-updates.service --since '10 minute ago'
```

## where are the repos cloned

to be written in plain english

- always under `/root` except for `rhubarbe` that is under `/opt/rhubarbe` - it was thought at the time that regular/slice users could maybe need to read that; it's not the case after all, but the choice remains

- as far as rhubarbe again, the services run within a uv venv that is updated by the update script; regular users use the rhubarbe that is `pip install'ed

