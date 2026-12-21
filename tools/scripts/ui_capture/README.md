# Headless editor captures (Linux development evidence)

Runs the SDK `editorhost` with the built bundle under Xvfb and drives it with `xdotool` (XTEST),
capturing with ImageMagick `import`/`xwd`. `atom.c` keeps an X client connected that interns
`_XEMBED_INFO` (the SDK editorhost refuses to create a window when that atom does not exist yet on a
fresh Xvfb, which then resets atoms when the last client disconnects).

    gcc atom.c -o atom -lX11
    xvfb-run -a -s "-screen 0 2300x1100x24" ./cap2.sh   # matrix of states + exchange frames
    xvfb-run -a -s "-screen 0 2300x1100x24" ./cap3.sh   # resize steps

Paths inside the scripts point at this session's scratch and build directories; adjust before reuse.
These captures come from Linux/X11 rendering (Liberation Sans). Windows rendering, fractional DPI
scaling and FL Studio hosting are NOT covered and remain pending (T18).
