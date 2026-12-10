# Monarch design system

The look is a dark "shadow" theme: near-black ground, purple energy, cyan for readouts.
All artwork is drawn in code. Do not add character art, logos or names from any anime, game or other
franchise; the plugin is meant to be released publicly.

## Colour

| Token | Hex | Use |
|---|---|---|
| ground | `#050810` | Window background |
| panel | `#0A0D1A` | Module cards |
| well | `#070A14` | Knob centres, orb centre |
| border | `#2A2046` | Card and section borders |
| hairline | `#1C1730` | Dividers inside a section |
| track | `#241B3A` | Unfilled part of a knob arc |
| purple | `#9333EA` | Knob arcs, glow |
| violet | `#6D28D9` | Primary button |
| lilac | `#C084FC` | Section and module labels |
| pale | `#E9D5FF` | Logo, big numbers |
| cyan | `#22D3EE` | Rank, meter tops, focus ring |
| text | `#E2E8F0` | Readout values |
| muted | `#94A3B8` | Captions, units |

Text must reach 4.5:1 against its background. `muted` is the dimmest text colour allowed.

## Type

- Display (logo, labels, big numbers): bold sans, wide letter-spacing. Target face: Orbitron.
- Body (captions, status): regular sans. Target face: Rajdhani.
- Readouts: monospace. Target face: Share Tech Mono.

The plugin currently uses the system's default faces with the same sizes and spacing; embedding the
target faces is a planned step.

## Layout

Fixed 1120 x 700 window: header 56, main area 400, spectrum 54, module rack 190.
Main area: input meters (220) | orb (flex) | output readouts (240). Outer margin 24, gaps 12.

## Motion

- Orb glow breathes on a 3.4 s cycle and brightens with output level.
- Dashed ring rotates once per 40 s and speeds up with level.
- Motes rise through the centre panel; brighter with level.
- Spectrum bars follow the output; they idle at a low shimmer when silent.
- Meters rise fast and fall slowly.

Motion reacts to the audio. Nothing flashes, and nothing animates faster than the music.
