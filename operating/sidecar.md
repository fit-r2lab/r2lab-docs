---
title: The sidecar
---

# The sidecar

[`r2lab-sidecar`](https://github.com/fit-r2lab/r2lab-sidecar) is the websockets companion to the R2lab testbed.  
It runs on address `r2lab-sidecar.inria.fr` on port `443`.  
It holds the overall testbed status + current leases, and is in charge of
broadcasting it to the connected clients - including the R2lab web interface.

## Live data flow

:::{figure} sidecar/statusflow.excalidraw.svg
:alt: overview of the status flow
:width: 100%
:::
