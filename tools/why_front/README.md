# WHY2025 front panel background

Builds `components/gui/why_front_art.h`: what the WHY2025 badge's front panel would show behind its display, so the
moon, its rings and the wireframe head of the panel's silkscreen (`source/Hardware/Frontpanel/frontpanel.kicad_pcb`,
MIT licence, Team:Badge) run on across the screen.

Alignment: the display's active area is 71.93 mm square (720 pixels of 0.0999 mm) centred on (75, 70), the same
place as the panel's cut-out (footprint W395HDC001-A_cutoutAA) and the display on the carrier. The silkscreen runs on
about 1 mm into the cut-out, where it is milled away; the screen shows that border from the original art, and inside
it the completed parts (moon texture, the rings as exact circles, the top of the head as a mesh joined to every line
that reaches the cut).

    python3 extract.py <path>/frontpanel.kicad_pcb   # -> silk.json
    python3 gen.py                                  # -> window.pkl, frontbg.png (numpy, pillow)
    python3 window.py ../../components/gui/why_front_art.h   # (scikit-image, shapely)
    python3 wprev.py                                # -> window_badge.png, the panel with the screen in it
