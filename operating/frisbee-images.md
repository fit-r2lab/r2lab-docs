---
title: Frisbee images
---

# Frisbee images

Frisbee images are the `.ndz` disk images that `rhubarbe load` writes on a node's
disk, and that `rhubarbe save` creates from one. For the user side, see the
[IMAGES tab](#tab-shell-tools-images); for the way nodes boot into the loading
and saving tools, see [](../hardware/frisbee-boot-image.md).

## Where images are stored

The reference repository is `/var/lib/rhubarbe-images` on `faraday` (the
`[frisbee] images_dir` setting of `rhubarbe.conf`). It has a minimal structure:

| location | what goes there | listed by `rimages` | backed up |
|---|---|---|---|
| toplevel | the images that matter | yes | yes |
| other subfolders, like `fedora/`, `ubuntu/`, `trimmed/` | older or special-purpose images | only with `--all` | yes (not on preplab) |
| `archive/`, `archive-oai/` | what we keep just in case | only with `--all` | **no**, too big |

This is how `rhubarbe` deals with subfolders:

- all images, subfolders included, can be loaded; so moving an image to a
  subfolder does not break `rload` for the people who use it;
- `rimages` only shows the toplevel, which gives minimal filtering; `rimages
  --all` shows everything, `rimages --subfolder fedora` one subfolder, and a
  search term (`rimages kube`) looks everywhere;
- an image in a subfolder is also listed by default if an alias at the toplevel
  points at it, like `docker.ndz -> trimmed/...`;
- when a name exists in several places, the toplevel wins over the subfolders;
  `rhubarbe resolve -v NAME` tells which file would be used.

### Aliases

Most names that people use, like `ubuntu` or `fedora`, are symlinks, possibly
chained (`ubuntu -> ubuntu-26 -> ubuntu-26.04-2026-11-03`), so that an image can
be updated without changing the name. `default.ndz` is what gets loaded when no
image is specified.

### Archiving

To archive an image, move the file to a subfolder by hand. The aliases that
pointed at it are then left behind and dangle; this moves them next to the file:

```bash
rhubarbe fix-links                 # dry-run
sudo rhubarbe fix-links            # do it
```

Keep in mind that moving an image into `archive/` also removes it from the
backups, at the next run.

## Backups

The `backup-faraday-images` systemd service runs on `faraday`, driven by the
timer of the same name; both units are in the `deploy/` folder of the
`r2lab-imaging` repository. It runs `rsync` towards three remote disks:

| destination | what is copied |
|---|---|
| `bigjack` and `bigjohn`, in `/containers/backup-faraday-images` | everything except `archive` and `archive-oai` |
| `distrait`, a.k.a. preplab, in `/var/lib/rhubarbe-images` | the toplevel `*.ndz` only |

Things to be aware of:

- these are **mirrors**, not a history: the syncs use `--delete`, so an image
  removed or overwritten on `faraday` is soon gone from the backups too;
- the exclusions are the exact names `archive` and `archive-oai`; a new
  `archive-something/` folder would be backed up unless added to the service;
- preplab is also a testbed, with images of its own: these go in its `prep/`
  subfolder, which the sync leaves alone (hence `share_subdir.distrait = prep`
  in `rhubarbe.conf`). `r2lab-imaging/frisbee/pull-from-preplab.sh`, run on
  `faraday`, brings them back;
- aliases are copied to preplab, but the files in subfolders are not, so an
  alias like `docker.ndz` only works there if its target was put there by other
  means.

To check on the backups:

```bash
systemctl list-timers backup-faraday-images.timer
journalctl -u backup-faraday-images --since yesterday
```

(sharing-images)=
## Sharing user images

A regular user (a slice account) cannot write in the repository. When they save
an image with

```bash
rsave 12 -o my-image
```

the result is stored in their own current directory, typically their home, under
a name like `saving__fit12__2026-12-03@10-00__my-image.ndz`. They can load it
from there, but nobody else sees it.

`rhubarbe share` moves such an image into the repository, under the name
`my-image.ndz`, makes it readable by all, and optionally creates aliases. It
only does a dry run unless run under `sudo`, as `rhubarbe-share`:

```bash
rhubarbe share my-image                          # dry-run, any user
sudo rhubarbe-share my-image                     # do it, authorized users only
sudo rhubarbe-share -a ubuntu-26 my-image        # same, plus an alias
```

See `rhubarbe share --help` for the other options, like `--clean` (remove the
earlier saves with the same name), `--force` (overwrite) and `--subdir`.

### Granting a slice the right to share

The rights are listed in `/etc/sudoers.d/rhubarbe-share` on `faraday`, with one
line per authorized account. As root, edit it with `visudo`, which checks the
syntax before saving:

```bash
visudo -f /etc/sudoers.d/rhubarbe-share
```

and add a line like this one, with the account name of the slice:

```
inria_myslice ALL=(ALL) NOPASSWD: /usr/local/bin/rhubarbe-share
```

The file must belong to root, with mode `0440`; `visudo -c` checks all the
sudoers files. There is nothing to restart, and removing the line revokes the
right. The user can check what they are granted with `sudo -l`.

:::{warning}
Only grant this to people you trust. The command then runs as root, so it can
for instance overwrite an existing image with `--force`, or redirect a common
alias like `ubuntu` to another image, which affects all users of the testbed.
:::

## Disk usage

Images weigh a few gigabytes each, and the repository only grows. As of December
2026 it holds about 730 GB, of which about 490 GB are backed up. It is worth
reviewing it from time to time:

```bash
du -sh /var/lib/rhubarbe-images
rimages --date
```

Trimming an image reduces its size; see the tools in `frisbee/offline/` in
`r2lab-imaging`.
