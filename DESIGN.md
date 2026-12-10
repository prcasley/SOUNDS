# Monarch design system

The look is a dark "shadow" theme built as a piece of rack hardware: a brushed dark faceplate,
purple energy, cyan for readouts. It should feel like a machine bolted into a studio rack.
All artwork is drawn in code. Do not add character art, logos or names from any anime, game or other
franchise; the plugin is meant to be released publicly.

## Colour

| Token | Hex | Use |
|---|---|---|
| plate | `#1B1924` to `#0D0C13` | Faceplate, top to bottom, with brushed grain |
| recess | `#0A0910` | Sunken module panels |
| lcd | `#0B0720` to `#150B30` | LCD and readout windows |
| well | `#070A14` | Knob centres, orb centre |
| border | `#2A2046` | Card and section borders |
| track | `#241B3A` | Unfilled part of a knob arc |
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
- Share Tech Mono: everything on a display (LCD, readout windows, switch legends).

## Materials

- **Faceplate**: vertical gradient with fine horizontal grain, rack ears with slotted screws and vents.
- **Recess**: anything sunken (modules, LCD bezel, readout windows, button wells) is darker than the
  plate, shadowed on its top edge and highlighted on its bottom edge.
- **Knob**: drop shadow, knurled skirt, cap lit from above, pale pointer. A ring of LEDs outside the
  skirt shows the value; bipolar controls light from the centre.
- **Switch**: stepped controls are pointer ("chicken head") switches with printed legends and one lit
  LED per position. Use a switch, never a knob, for a control with fixed positions.
- **Button**: bevelled cap in a well. Toggles carry an amber lamp. ARISE is the only lit purple cap.
- **Display**: values appear only on LCD-style windows, in mono type, cyan on deep violet, with scanlines.

## Layout

Fixed 1200 x 730 window. Rack ears 40 wide each side.
Top row: LCD (548 x 244) | preset and target | POWER encoder (204) | ARISE and power readout | meters.
Bottom row: five modules, TONE 310, GLUE 240, AURA / WIDTH / LIMIT 166 each, gap 10.
Each module: title bar, knob row with a readout window under each knob, then a switch row.

## Motion

- The encoder's LED ring and the ARISE lamp breathe on a 3.4 s cycle and brighten with output level.
- LCD spectrum is segmented, with falling peak markers; it idles at a low shimmer when silent.
- LED meters rise fast and fall slowly. Gain reduction reads downward in amber.
- The LCD status line ends in a blinking cursor.

Motion reacts to the audio. Nothing flashes, and nothing animates faster than the music.
