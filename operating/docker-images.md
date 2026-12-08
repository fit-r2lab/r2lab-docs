---
title: Docker images
---

# Docker images

The `rhubarbe docker` command (see [the user guide](../user/docker-images.md))
runs a user container on top of a frisbee *host image* that has docker installed.
This page describes what the testbed needs to provide for that to work: where the
container images come from, and where they are stored.

## Two services with different roles

Two services are involved, and a single registry process cannot play both roles:

| role | what it is for | writable | where |
|---|---|---|---|
| **pull-through cache** of Docker Hub | exposes the *global* images, Docker Hub's, locally so that `-i ubuntu` is fast, like on a laptop | no, by design | `[docker] mirror` in `rhubarbe.conf`; currently <http://registry.theblueprintfactory.org>, operated by SLICES |
| **private registry** | where the images produced *locally* end up: `rhubarbe docker save` pushes there, and `rhubarbe docker images` lists it | yes, see [below](#docker-registry-access) | `[docker] registry`; currently `images.theblueprintfactory.org` |

The cache is optional: without a `mirror` setting, the nodes use Docker Hub
directly. Images from other registries, like `quay.io/...`, are not cached.

### Where the registry runs

The registry is at `images.theblueprintfactory.org`, with a `caddy` front end
that provides the TLS certificate. It is run by colleagues, not by the testbed.
Deletion of images is enabled.

## How the nodes learn about them

The host images know nothing about registries. At `rhubarbe docker load` time,
once the host has booted, rhubarbe configures the engine of the node, from the
`[docker]` section of `rhubarbe.conf`:

* docker: `registry-mirrors` (and `insecure-registries` if the mirror is in
  `http://`) are merged in `/etc/docker/daemon.json`, and docker is restarted;
* podman, on fedora: `/etc/containers/registries.conf.d/rhubarbe.conf` is
  written, which also makes short image names search Docker Hub, like docker does.

So if the cache moves, it is enough to change `[docker] mirror`: no image has to be
rebuilt. The other keys of that section are `registry`, `prefix` (the namespace in
the registry, `r2lab`), `host_image` (`docker` by default, or `podman`) and
`host_ssh_port` (2222).

(docker-registry-access)=
## Who can write in the registry

**Reads** are open to everybody.

The rules for writing on this registry still have to be confirmed. What the
testbed needs is:

* **pushes** without authentication from the testbed gateways (faraday, and the
  preplab for tests), which is where the nodes appear to come from, under
  `/v2/r2lab/`, our namespace;
* credentials for pushes in the other namespaces, and for all
  deletions.

The credentials are deliberately **not** in `rhubarbe.conf.local`, which every
experimenter can read, as nodes are no place to keep a secret.

There are no per-user accounts: the registry has no notion of an image owner, and
`r2lab/` is a shared space, like the repository of frisbee images. Everybody who
holds a lease is root on a node, and can thus push, and overwrite, any image
under `r2lab/`, whoever created it.

By convention, `rhubarbe docker save` puts images under `r2lab/<slice>/`, and
root's under `r2lab/r2lab-admin/`.

## Housekeeping

* `rhubarbe docker rmi` deletes images from our namespace, and is reserved to root;
  as deletions need credentials, set `registry_user` and `registry_password` in the
  `[docker]` section of root's `~/.rhubarbe.conf`, **mode 600**. If the image
  has other tags, only the named one is removed, unless `--all-tags`; if the
  registry cannot remove a single tag, nothing is deleted. By hand, beware that
  deleting a manifest by its digest removes all its tags.
* disk space is only reclaimed by the garbage collection of the registry, to be
  run on the server by its administrators, with `--delete-untagged` so as to
  also reclaim the images that no tag points to anymore (after an overwrite, or
  the removal of a tag); `rhubarbe docker save` commits whole containers, so the
  images can be big;
* `rhubarbe docker url [PATH]` prints the URL of the registry API, to craft
  requests by hand, e.g. `curl $(rhubarbe docker url)/_catalog`.

## What the host and container images must provide

**Host images** are frisbee images, `docker` (ubuntu) or `podman` (fedora), that must have:

* docker, started at boot, so that the `docker` command exists (on fedora,
  `podman-docker` provides it, as `rhubarbe` always calls `docker`);
* the **host sshd on port 2222**, with root login like on the other nodes: port
  22 is left to the container, that shares the network of the host;
* `ss`, and systemd.

They must not contain anything about registries or mirrors, see above. They are
built with the other images, see [](frisbee-images.md).

**Container images** can be any image from Docker Hub, quay.io or the private
registry. The container is started with `-dit`, is always called `container`, and
`ssh fitNN` lands in it. If the image has no sshd of its own, rhubarbe injects a
static `dropbear`, that is uploaded to the node and started in the container (it
needs a root user, `/etc/shadow`, `sed` and a shell, so no distroless images).
The binary is the `dropbear` setting of `rhubarbe.conf`, and is built with
`docker/dropbear/build-dropbear.sh` in the `r2lab-imaging` repo. As on the
nodes, there is no authentication in the container: access control is done
upstream by the gateway.

## Testing

`tests/docker_smoke.py` in the `rhubarbe` repo runs the whole sequence on real
nodes: `load`, `load -k`, `save` and `rmi`. It needs a lease and takes about 10
minutes.
