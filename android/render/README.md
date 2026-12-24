# The knobs and keys

Modelled and lit here, rendered with Blender's Cycles, seen straight from above; nothing is taken from a photo.

    python3 -m venv --system-site-packages bv && bv/bin/pip install bpy
    PX=4 SPP=300 bv/bin/python knob.py          # out/knob_00.png .. 11, the pointers
    PX=4 SPP=110 bv/bin/python keys.py          # out/: buttons, lamps, slider, window, keys
    python3 pack.py                             # res/drawable-nodpi/r_*.webp, app/knob.h
