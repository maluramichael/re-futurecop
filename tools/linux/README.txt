re-futurecop for Linux (x86_64)

A new engine for Future Cop: L.A.P.D. (1998). It brings no game files: you need
the FCopLAPD and Video folders from your own installation.

1. Unpack the archive to a folder you may write to, for example ~/Games/re-futurecop.
   Settings, save games and logs are kept there, beside the programs.
2. Copy the FCopLAPD and Video folders from your installed game to this computer.
   The game's files are only read.
3. Start ./re-futurecop-launcher, choose that folder and press Play.

Without the launcher: ./futurecop -data ~/Games/FutureCop

Needed: a 64-bit system with glibc 2.28 or newer, X11 or Wayland, and a graphics
driver with OpenGL 4.1. SDL2 is built into the programs. The button that opens a
folder dialog uses zenity or kdialog; without them type or paste the path.

An update: unpack the new archive over the old folder. Your settings and save
games stay.

Manual, source and bug reports: https://github.com/maluramichael/re-futurecop
Licences: LICENSE, NOTICE, OFL.txt and SDL2-LICENSE.txt
