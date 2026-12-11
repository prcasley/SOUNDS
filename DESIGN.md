# Monarch design system

The look is a dark "shadow" theme built as a futuristic glass console: light, not metal.
Purple energy, cyan for readouts.
All artwork is drawn in code. Do not add character art, logos or names from any anime, game or other
franchise; the plugin is meant to be released publicly.

## Colour

| Token | Hex | Use |
|---|---|---|
| ground | `#05040C` to `#030208` | Window background |
| core | `#0B0918` | Knob and encoder centres |
| purple | `#9333EA` | Knob arcs, glow |
| violet | `#6D28D9` | Primary button |
| lilac | `#C084FC` | Section and module labels |
| pale | `#E9D5FF` | Logo, big numbers |
| cyan | `#22D3EE` | Rank, meter tops, focus ring |
| text | `#E2E8F0` | Readout values |
| muted | `#94A3B8` | Captions, units |
| amber | `#FBBF24` | Gain-reduction meter, toggle lamps, bypass |
| red | `#F87171` | Top meter segments only |

Text must reach 4.5:1 against its background. `muted` is the dimmest text colour allowed.

## Type

Fonts are embedded (SIL Open Font License, see `Resources/fonts/OFL.txt`).

- Orbitron Black: logo, ARISE, rank letter.
- Orbitron Bold: module titles, control labels, preset name. Always upper case, wide tracking.
- Rajdhani SemiBold: secondary captions.
- Share Tech Mono: every value and everything on a display.

## Materials

The style is a glass console lit from inside: no screws, no brushed metal.

- **Ground**: near-black (`#05040C` to `#030208`) with a faint dot grid, a purple or cyan glow behind
  the main encoder, a neon line along the top and bottom edges, and HUD brackets in the corners.
- **Glass panel**: every module and the HUD. Faint white fill, purple outline, one cut corner, and a
  luminous top edge that fades from cyan to nothing.
- **Light-ring knob**: a thin arc shows the value (from the centre for bipolar controls), with a soft
  halo. The value is printed inside the knob in mono type. No separate readout window.
- **Segment selector**: a control with fixed positions is a row of segments; the chosen one is lit
  cyan. Never use a knob for fixed positions.
- **Main encoder**: tick ring that turns slowly, a segmented value arc from cyan to purple, counter-turning
  inner arcs, and a glowing core that shows the value in large type.
- **Button**: glass with a cut corner and a neon outline. Toggles turn amber when on. The main action
  (ARISE) is the only filled, glowing button.
- **Mini display**: small dark window inside a module that draws what the module is doing
  (EQ curve, saturation curve, phase, gain-reduction history, filter shape, envelope).

Each product keeps the system but leads with one accent: Monarch purple, Specter cyan, Warden lilac,
Oracle cyan. New plugins build their panel on `Source/Console.*`, which supplies all of the above.

Status is never shown by colour alone: in Oracle's checklist a filled dot means fine, a diamond means
fix this, and a ring means still listening.

## Layout

Fixed 1200-wide window, outer margin 56. Header 64 high. Top row 244 high: HUD (548 wide) | preset
buttons | main encoder (212) | secondary controls | meters. Below: five glass modules, gap 10.
Monarch and Warden are 664 high. Specter is 716 high and adds a keyboard under the modules.
Oracle is 664 high and is all displays: three panels above, four below.

## Motion

- The encoder's arc and core breathe on a 3.4 s cycle and brighten with output level; its rings turn slowly.
- The HUD spectrum (Monarch) or scope (Specter) is a glowing line; a scan line sweeps down the glass.
- Meters rise fast and fall slowly, with a white peak-hold tick. Gain reduction reads downward in amber.
- The HUD status line ends in a blinking cursor.

Motion reacts to the audio. Nothing flashes, and nothing animates faster than the music.

## BEETS GO (web)

The browser studio uses the same colours, type and glass panels, built in CSS. Its own rules:

- Views follow DAW convention: transport bar on top, then channel rack, piano roll, playlist and mixer.
- Step squares are at least 44 px. Beats are shown three ways: a numbered ruler, alternating shading
  per beat, and a cyan edge on each downbeat.
- Patterns A to D have one colour each (purple, cyan, amber, pink) and always show their letter.
- Meaning never rests on colour alone: guide marks are dashed squares with a dot, done steps carry a
  tick, the next step an arrow, and piano-roll rows are labelled ROOT or CHORD in words.
