---
title: r2lab.inria.fr
---

# r2lab.inria.fr

The website of the testbed, made of a django app and a react app (for the Admin pages)

It marginally depends on another repo named `r2lab-raw` that comes with some
static data, that were deemed too heavy to remain here.

To run it locally, together with the services it relies on, see
[](../web-api-sidecar.md).

## How to do adapt the map layout

The live views (livemap, livetable, livehardware) do **not** derive their layout
from the [inventory](../../operating/inventory.md); only the dynamic data (status,
availability...) comes from the [sidecar](../web-api-sidecar.md).

So moving a node in the inventory has **no effect** on the views, and a change
in the physical layout of the room may require editing the code by hand.

### Empty slots

To mark a slot as empty (or to put a node back), edit this list in
`django/assets/r2lab/empty-slots.js`, this applies to all live views, including notably `livetable`

```js
export const empty_slots = [15]
```

### Slots with so-called 'PC' (the square thing in livemap)

In `django/assets/r2lab/livemap.js`, `livemap_geometry.mapnode_specs` hard-codes
one entry per cell of the map, with

- its position (`i`, `j` on the grid) 
- and its kind:
  - a regular node (`id`, `i`, `j`), 
  - or a square-rendered item (`nodepc: true`, with the `usrp_name` / `usrp_type` of its attached device).

### The livemap layout is hard-coded

The pillars, the sidecar icon and the phones are hard-coded nearby.
