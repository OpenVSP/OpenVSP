Parasite Drag help figures
==========================

parasitedrag_figs.py draws the figures of ../../ParasiteDrag.md into ../../images/ParasiteDrag_*.png, and shots.py takes
its screenshot.  measurements.py holds the measured friction.  Nothing in this folder is installed; keep it free of .md
files (the help build globs *.md).

    cd src/help/figure_src/parasitedrag
    <build>/venv/bin/python parasitedrag_figs.py
    VSP_SNAP_EXE=<vsp program> <build>/venv/bin/python shots.py
    <build>/venv/bin/python verify.py               # prints PASS or FAIL per statement; exits 1 on any FAIL
    <build>/venv/bin/python verify.py measured      # only the checks named, so they can run side by side
    <build>/venv/bin/python ../propeller/renumber.py ../../ParasiteDrag.md

The page layout comes from ../propeller/figlib.py: every image is 7 in wide at 200 dpi with 9 pt text.  A curve is always
computed by the program, never from the page's equations.

verify.py checks the page's equations, defaults, names and example against the program.
