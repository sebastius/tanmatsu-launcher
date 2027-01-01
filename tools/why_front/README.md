# WHY2025 front panel background

Builds `components/gui/why_front_art.h` from the silkscreen of the WHY2025 badge's front panel
(`source/Hardware/Frontpanel/frontpanel.kicad_pcb`, MIT licence, Team:Badge). The art is laid out for a
720 x 720 screen; the moon, its rings and the top of the head, which the display hides on the panel, are completed.

    python3 extract.py <path>/frontpanel.kicad_pcb   # -> silk.json
    python3 gen.py                                  # -> frontbg.png, frontbg4x.png (needs numpy, pillow)
    python3 vec.py                                  # -> vec.json (needs scikit-image, skan)
    python3 enc.py ../../components/gui/why_front_art.h
