# PARROT

PARROT is a lo-fi resampler for the M-VAVE FM-1 that is a parrot. It listens to your computer over USB, or to
itself, keeps what it heard on four perches, and says it back across the keys: in pitch, pecked apart into seeds,
upside down, and as wrongly as you let it.

![PARROT while a key is held: the parrot with its beak open, the phrase and its perch](manual/img/singing.png "PARROT on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

**Which firmware does my FM-1 need first?** We recommend M-VAVE's own version 016, the current one: that is what this was installed over and tested on. If yours is older, update it first with M-VAVE's M-UPGRADE. Older versions may well work, but we haven't tried them. After that, updates and the other Monster Robot Soft firmwares install straight over each other.

- [Try it in the browser](emu/). Play it right here, with sound. It runs the same code as the FM-1, so you don't
  need one.
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- The [Manual](manual/) explains teaching, the keys, seeds, cheek, the mirror and crackers.
- [Download {{PKG}}](firmware/{{PKG}}) to use the command-line installer: `python3 tools/fm1_install.py {{PKG}}`.
- Made by Monster Robot Soft. The [source](https://github.com/type-two/parrot-fm) is under Apache-2.0: use it and change it as you like, and keep the credit. It is built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and felucca-bsp by Leo Kuroshita (MPL-2.0).

M-VAVE and FM-1 are trademarks of their owners. PARROT is not affiliated with M-VAVE.
