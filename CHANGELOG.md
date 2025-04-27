# Changelog

## 0.2.0 - 2025-04-27

- The current a conductor carries at a temperature by the heat balance of IEEE 738, the sun's
  heat by the line's place and hour, and the temperature a current runs it at.
- The transient after a step in current, and the emergency rating it allows.
- Weather cases given a current rather than a temperature, rated in a line's [rating] air.
- Wind and weight spans at every structure, uplift, line angles and insulator swing.
- Sagging a span in the field by stopwatch, targets and angle of sight.
- Clipping offsets for a conductor sagged in blocks.
- Pulling tensions through the stringing blocks, and a reel plan with its splices.
- Aeolian vibration judged by the safe design tension, and the dampers each span wants.
- Unbalanced ice: how a section settles when ice falls from some spans and not others.
- A Markdown report on a whole line, its findings first.

## 0.1.0 - 2025-03-31

The first release.

- Catenaries of level and inclined spans: sag, low point, length, support tension and uplift.
- A library of ACSR, AAC and AAAC conductors, and conductors of the file's own.
- The NESC loading districts and weather cases of ice, wind and temperature.
- The change of state on the ruling span of a tension section, initial and final.
- Tension limits and the stringing tension they allow.
- The stringing chart, in a table or as CSV.
- Structures on a ground profile, ground clearance and crossings.
- A profile drawing in SVG.
- Every quantity in SI or US units, and JSON for the line reports.
