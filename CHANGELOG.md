# Changelog

## 0.3.0 - 2025-07-10

- Lines of several tension sections, each strung on its own ruling span, worked and drawn
  together, with a report and a check of the whole line.
- A shield wire coordinated with the phase below it, bundled phases, steel strand, and ACSS.
- An ACSR or ACSS worked as aluminium and steel apart, the aluminium going slack past its knee.
- The final conductor crept from its everyday tension for the line's service life; a new
  conductor is no longer made shorter than it was by creep it has not had.
- Structures from a survey file, objects beside the line and the conductor blown toward them, and
  the factored loads on every structure.
- A sag measured in the field against the design, or read back as the conductor's temperature.
- Every span in detail at a case or a temperature, the stopwatch chart, the sag template, and a
  comparison of lines side by side.
- A line's own conductor library, its preferred units, and suggestions for a mistyped command,
  key or section.
- JSON from every command that works out figures, and CSV for the chart, the spans and the
  structures.
- The report now carries the stringing chart and the clipping offsets.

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
