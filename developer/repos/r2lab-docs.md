---
title: r2lab-docs
---

# r2lab-docs

The source of this documentation, a [MyST](https://mystmd.org) book; the code is
in <https://github.com/fit-r2lab/r2lab-docs>.

## Build it locally

### Requirements

* node 24, to run `mystmd`
* `uv` and python 3.13, to run the scripts

If you use [`mise`](https://mise.jdx.dev), `mise install` provides all of these,
as specified in `mise.toml`.

### Run it

```bash
cd ~/git/r2lab-docs/
npm install
npm start
```

`npm start` generates the diffs between the steps of the tutorials, then runs
`myst start`; open the URL that it prints (<http://localhost:3000> by default).
