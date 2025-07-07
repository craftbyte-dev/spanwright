# spanwright

Sag and tension for overhead power lines. spanwright strings a bare conductor across a tension
section, works out how it hangs in every weather the line must stand, new and once it has crept,
and checks the result against tension limits and the clearance the conductor must keep over the
ground, roads and rivers it crosses.

It is the arithmetic a line designer does with a sag tension program and a profile drawing:

- the catenary of each span, level or inclined, with its sag, low point, length and the tension
  and uplift at each support
- the change of state from the stringing tension to any temperature, ice and wind, worked on the
  ruling span of the section, with the conductor's first loading curve and its final modulus
- the stringing tension that the line's limits allow together, and which of them governs
- the stringing chart crews sag the conductor by
- the current a conductor carries at a temperature, by the heat balance of IEEE 738
- the lowest the conductor comes to the ground in every span, and over each crossing
- the wind and weight spans of every structure, and any structure the conductor pulls up
- how far the insulators swing along the line when ice falls from some spans and not others
- a profile drawing of the ground, the structures and the conductor

## Building

spanwright is C++20 with no dependencies beyond the standard library. Catch2 is fetched for the
tests.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

GCC 14, Clang 18, MSVC 2022 and Apple Clang build it with every warning on.

## A line file

A line is described in an ini file. This one strings a Drake across five spans at 28 kN and works
it out in the NESC heavy district, a cold night and an emergency rating:

```ini
[line]
name = Kettle Creek tap
conductor = Drake
spans = 268, 305, 331, 290, 352 m

[stringing]
temperature = 15 C
tension = 28 kN

[weather heavy]
district = heavy

[weather cold]
temperature = -30 C

[weather hot]
temperature = 100 C
```

The sections are:

| section | keys |
| --- | --- |
| `[line]` | `name`, `conductor` (a library name), `spans` (lengths, when there are no structures), `ground` (a CSV profile beside the file), `structures` (a CSV survey of them), `library` (a file of conductors of its own, searched first), `bundle` (subconductors a phase), `spacing`, and `units` (`si` or `us`, to show it in) |
| `[conductor]` | `base`, then any of `name`, `family`, `stranding`, `area`, `core` (the steel's area), `model` (`linear` or `bimetallic`), `diameter`, `mass`, `strength`, `modulus`, `initial modulus`, `creep`, `expansion`, `resistance`, `hot resistance` |
| `[stringing]` | `temperature`, `tension` (horizontal); without a tension, the most the limits allow; `creep years`, the service life the final conductor has crept for, ten unless given |
| `[limits]` | a case name, or `strung`, with a share of the rated strength (`60%`) or a force; add `final` to the name to limit the crept conductor |
| `[weather NAME]` | `district`, `temperature`, `ice`, `wind` or `wind speed`, `constant`, `ice density`; or a `current`, and the `air` it runs in, for the temperature to be worked out |
| `[rating]` | `air`, `wind`, `angle`, `elevation`, `emissivity`, `absorptivity`, and `latitude`, `day`, `hour`, `azimuth` and `sky` for the sun |
| `[structure NAME]` | `chainage`, `ground` (from the profile when not given), `height`, `hold` (`suspension` or `dead end`), `angle` (the line's turn), `insulator`, `insulator weight` |
| `[loads]` | `vertical`, `wind`, `tension`: the load factors, NESC Grade B's 1.50, 2.50 and 1.65 unless given |
| `[shield]` | `conductor`, `above` (its attachment over the phase's), `tension`, `ratio` (80% unless given), `temperature` |
| `[clearance]` | `ground`, the least the conductor may come to the ground, and `swing`, the most an insulator may swing |
| `[object NAME]` | `chainage`, `offset` (to the side of the conductor), `top` (its elevation), `clearance` |
| `[crossing NAME]` | `from`, `to`, `clearance`, `surface` (the ground's when not given) |

Every quantity takes its unit: `28 kN`, `6300 lb`, `0.5 in`, `4 psf`, `60 F`, `795 kcmil`. A bare
number is SI, except an area, which is square millimetres, and an angle, which is degrees.

A structure survey is a CSV file with name, chainage or station and height columns, and ground,
hold and angle columns when they are wanted; `examples/coulee-tap.ini` is surveyed this way, in
feet. A ground profile is a CSV file with a chainage or station column and an elevation column, each
headed with its unit when it is not metres:

```
station (ft),elevation (ft)
0,704.1
150,709.8
```

## Commands

The commands are grouped, as `spanwright help` lists them, by what they are for.

**The line**

| command | what it does |
| --- | --- |
| `sag` | the sags and tensions of a line in each weather case |
| `design` | the stringing tension a line's limits allow |
| `chart` | the stringing chart: sags and tension by temperature |
| `spans` | every span in detail under one case: length, sag, low point and end tensions |
| `check` | every check of a line at once: limits, clearances, uplift, swing and the shield |
| `report` | everything worked out for a line, as Markdown, its findings first |
| `compare` | two to four lines side by side |

**The ground and the structures**

| command | what it does |
| --- | --- |
| `clearance` | the lowest the conductor comes to the ground in each span |
| `profile` | the line's profile drawn as SVG |
| `template` | the sag template to lay on a profile sheet and spot structures by |
| `structures` | each structure's wind and weight spans, and any uplift |
| `swing` | how far each suspension insulator swings in the wind and at line angles |
| `loads` | the factored loads one conductor puts on every structure |
| `shield` | whether the shield wire sags less than the phase and stays above it |
| `unbalanced` | how the line settles when ice has fallen from some spans and not others |
| `vibration` | whether the conductor is strung tight enough to sing, and its dampers |

**Building it**

| command | what it does |
| --- | --- |
| `sagging` | how a crew checks one span's sag: stopwatch, targets and angle of sight |
| `measure` | a sag measured in the field against the design, and the conductor to take up |
| `clipping` | the clipping offsets for a conductor sagged in blocks |
| `pull` | the tensions through the stringing blocks as the conductor is pulled |
| `reels` | the reels a phase takes, and where their splices go |

**The conductor**

| command | what it does |
| --- | --- |
| `rating` | the current a conductor carries at a temperature, or the reverse |
| `catenary` | how one span hangs at a tension, or the tension for a sag |
| `conductors` | the conductors spanwright knows by name |
| `districts` | the NESC loading districts |
| `convert` | a quantity from one unit into another |

`spanwright COMMAND --help` gives a command's options. Every command takes `--us` to show its
quantities in feet, pounds and degrees Fahrenheit, and `--si` to show them in SI whatever the
line file's `units` prefer. The commands that work out figures take `--json` for a document in
SI whose keys name their units; `chart`, `spans` and `structures` also take `--csv`. Commands
that report on a whole line work every tension section; the others take `--section N`.

```sh
spanwright sag examples/kettle-creek.ini
spanwright design examples/marsh-road.ini
spanwright chart examples/kettle-creek.ini --us --from 0F --to 100F --step 10F
spanwright chart examples/ridge-crossing.ini --span 11-12 --stopwatch 3
spanwright clearance examples/ridge-crossing.ini
spanwright check examples/river-crossing.ini
spanwright profile examples/ridge-crossing.ini --cases hot,heavy --out ridge.svg
spanwright loads examples/ridge-crossing.ini --case heavy
spanwright measure examples/ridge-crossing.ini --span 11-12 --sag 7.9m
spanwright catenary --span 300m --rise 40m --tension 28kN --conductor Drake
spanwright rating --conductor Drake --temperature 100C --latitude 30 --day 161 --hour 11
spanwright compare examples/kettle-creek.ini examples/marsh-road.ini
```

The exit status is 0 when the work is done, 1 when the input cannot be read or built, 2 when the
command line is wrong, and 3 when the work is done and found something: a tension over its limit,
a clearance short of what is needed, a structure pulled up or an insulator swung too far.

## Examples

| file | what it shows |
| --- | --- |
| `kettle-creek.ini` | a Drake across five spans at a stringing tension of the file's own |
| `marsh-road.ini` | a Hawk whose stringing tension its limits set, with a case heated by a current |
| `ridge-crossing.ini` | a Dove over a ridge on a ground profile, with crossings, a barn, a shield wire and a turn |
| `river-crossing.ini` | a Cardinal over a river on one long span, in three tension sections |
| `coulee-tap.ini` | a Linnet surveyed in feet, its structures and ground in survey files, shown in US units |
| `library/yard-stock.ini` | a library of conductors a line file can name |

## How it works

A conductor hangs in a catenary, y = c (cosh(x / c) - 1), where c is the horizontal tension over
the weight per metre. An inclined span puts its low point toward the lower support, and past it
when the span is steep enough that the lower support holds the conductor down.

A strung conductor is remembered by its length with no tension at 0 C. Any temperature stretches
that length thermally and the average tension along the span stretches it elastically; the
horizontal tension in a weather case is the one whose catenary is exactly as long as that.
Suspension insulators swing until the horizontal tension is the same in every span of a section,
so the change of state is worked on the ruling span, the root of the sum of S^4 / C over the sum
of C^2 / S, and each span then hangs at the tension that gives.

A new conductor's strands settle as it is first pulled, so it stretches along a softer first
loading curve than the final modulus it springs back along. spanwright makes the conductor final
by the greater of its worst load's permanent stretch and ten years of creep, and works every case
again. Final sags are the deeper; they are what clearances are checked against.

## Tension sections

A dead end between a line's first and last structures starts a new tension section: each is
strung and worked on its own ruling span. `sag`, `clearance`, `structures`, `swing`,
`vibration` and `report` work every section in turn, `profile` draws them all; the other commands work one, named with
`--section N`. `examples/river-crossing.ini` carries a Cardinal over a river on one long span
between dead ends on the banks, with a section on the flats either side.

## Limits

spanwright treats the conductor's stress strain curves as straight lines, the first loading at a
secant modulus, rather than the makers' polynomials. An ACSR given `model = bimetallic` is worked
as its aluminium and its steel apart, so above its knee temperature the aluminium goes slack and
the core carries the tension; otherwise the whole conductor stretches along one modulus. It is a
designer's tool for checking a line, not a substitute for the utility's own standards.
