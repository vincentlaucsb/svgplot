# Agent Notes

Multiple people or agents may work in this repository at the same time.

Make every change on a named pull request branch, including changes made in
a managed worktree. Push that branch and merge through a pull request to
the default branch. Bypass this workflow only when the user explicitly
requests it for the change at hand.

Before editing, check `git status --short` and inspect any files you plan to
touch. Treat existing modifications as someone else's work unless you know you
made them in the current task.

Keep work items as orthogonal as practical. If another agent is working on a
feature area, prefer different files or a narrow additive change. Do not revert,
format, rename, or reorganize unrelated files just because they are nearby.

When changing shared surfaces such as `ChartOptions`, `HeatmapOptions`, CMake,
CI workflows, or `single_header.json`, mention the change clearly in your final
summary so parallel work can rebase or adjust with less surprise.

This project is header-only. Keep public includes under `include/svgplot/`, put
shared internals under `include/svgplot/core/`, and keep chart-specific internals
under their chart folders such as `include/svgplot/heatmap/`,
`include/svgplot/bar_chart/`, and `include/svgplot/line_chart/`. Preserve
`#include <svgplot/svgplot.hpp>` as the stable umbrella include.

Generated outputs such as `generated/`, `single_include/`, `out/`,
`test-results/`, and local Visual Studio files are ignored and should not be
committed.

Use `third_party/svg/svg.hpp` for native builds, WASM benchmarks, and release
amalgamation. Record the upstream revision and downstream changes in
`third_party/svg/README.md`. When updating the dependency, reconcile those
changes against upstream and check native tests, SVG fixtures and the generated
single header. For a deliberate cross-repository experiment, pass the same
include directory to CMake (`SVGPLOT_SVG_INCLUDE_DIR`) and
`wasm/build.py --svg-include`, and record it with the results.

When the destination scales and mark extents are known, compute the plot
viewport directly. In `include/svgplot/line_chart/bounds.hpp`, `size_line_plot`
combines scaled extrema and marker radius with the bounds of axes and labels
before the markers are built. This avoids visiting every marker again during
autoscaling. Account for SVG coordinate rounding and rotated labels when
deriving bounds. The outer responsive SVG can still fit titles and legends
using the plot's recorded `layout_bbox`.

## Versioning

Git tags are the release markers. Every svgplot version marker
(`CMakeLists.txt` `project(... VERSION)`, the `include/svgplot/svgplot.hpp`
banner, `package.json`, `wasm/npm/manifest.json`, and `package-lock.json`) is managed by
`scripts/version.mjs`:

- Bump with `node scripts/version.mjs bump X.Y.Z`. Do not edit the markers by
  hand.
- `node scripts/version.mjs check` runs in CI and fails when markers disagree;
  the release workflow also runs `check --tag <tag>` so a tag cannot ship a
  different source version.
- When adding a new version-bearing file, add it to the `markers` list in the
  script in the same change.

Temporary mockups and pull requests may use local `file:` dependencies,
including tarballs. Before merging to `main` or `master`, or publishing to
npm, publish the upstream dependency and switch the manifest and lockfile
to its public release. Verify with a clean install. Check
the public npm registry and GitHub tags, releases, and default branch as
the authoritative version sources. Only reuse main or master checkouts
between merges. For all other work, create a fresh worktree from the
verified public default branch.
