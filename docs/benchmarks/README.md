# Olivia benchmark reports

Use these reports to compare measured performance across revisions of
[Olivia](../README.md). Check the workload, build settings, and hardware
before comparing results from separate reports.

## Reports

- [2026-12-28 — Shared C23 GUI](2026-12-28-ui.md) measured 0.169 ms
  median GPU time for the marker and idle inspector, down from 1.780 ms.
  The median presentation interval stayed near 16.7 ms.

- [2026-12-28 — Auto Export on Save](2026-12-28-save.md) measured
  median save-to-presentation times of 309 ms for geometry, 469 ms
  for roughness and 455 ms for a packed texture.
- [2026-12-28 — Blender viewport preview](2026-12-28-preview.md) measured
  a median 245.41 ms from **Refresh** to drawing the PBR frame and
  258.70 ms after changing copper roughness.
- [2026-12-28 — Persistent scenes](2026-12-28-scenes.md) measured
  0.979 ms to save and 0.153 ms to reopen a three-node scene.
- [2026-12-28 — Blender export and live asset reload](2026-12-28-reload.md)
  measured median times from GLB publication to presentation of 150.84 ms
  for geometry, 204.18 ms for roughness and 185.16 ms for a texture.
- [2026-12-28 — Material preparation and Vulkan replay](2026-12-28-pbr.md)
  found less checkerboard aliasing with mipmaps for 174,776 extra
  upload bytes. The timing ranges overlapped.
- [2026-12-28 — Incremental mesh builds and binary loading](2026-12-28-assets.md)
  measured a 113.65 ms median asset update without relinking the game,
  down from 253.81 ms with linked geometry.
- [2026-12-28 — Static mesh and triangle replay](2026-12-28-mesh.md)
  measured a 0.1576 ms median mesh frame interval and a 249.5 ms median
  module rebuild after changing camera speed.
- [2026-12-28 — Independent game and editor](2026-12-28-editor.md)
  measured a median 304.019 ms from saving C23 to presenting the replacement.
- [2026-12-27 — Minimal game on Windows](2026-12-27-minimal-game.md)
  recorded median times of 649.4 ms for a clean Debug build, 245.3 ms
  after touching `main.c` and 157.534 ms to first present in RelWithDebInfo.

## Add a report

1. Follow the [measurement guide](../../context/benchmark/measurement.md)
   to compare the baseline and candidate on the same workload.
2. Copy the template below into `docs/benchmarks/YYYY-MM-DD-workload.md`.
   Use the measurement date and a short, descriptive workload name.
   Keep earlier reports when you repeat a comparison on a new revision.
3. Replace the prompts with observed results. Include regressions and
   inconclusive results. Explain any differences in the test environments.
4. Add a dated link under **Reports** with the workload and a one-line
   finding. Replace the empty-state sentence when adding the first report.
   If the comparison supports a [C23 task](../tasks/README.md), link the
   report from that task's verification section.
5. Open the report from the list. Check that the commands reproduce the
   workload and that the measurements support the finding.

## Report template

```markdown
# Workload name

Measured on YYYY-MM-DD.

## Finding

State what changed and whether the difference exceeded run-to-run variation.

## Reproduction

- Identify both revisions and any local edits.
- Record the hardware, operating system, compiler, build configuration, and flags.
- Give the working directory and exact build and measurement commands.
- Describe the inputs, settings, and where measurement starts and stops.
- State how you verified both outputs and what you observed.
- Give the warm-up procedure, run order, run count, and samples per run.

## Measurements

| Metric and unit | Baseline median | Baseline range | Candidate median | Candidate range |
| --- | --- | --- | --- | --- |
| Metric | Value | Min to max | Value | Min to max |

Explain what each sample represents. Include or link the per-run results
and note any trade-offs, unmeasured costs, or limits on the comparison.
```
