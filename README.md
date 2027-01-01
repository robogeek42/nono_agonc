# nono_agonc
Nonograms for Agon in agondev C.

Nonograms are picture logic puzzles in which cells in a grid must be coloured or left blank to reveal a hidden pixture.

The numbers along side grid columns and rows show how many unbroken lines of filled-in squares are in any given row or column.

The goal is to complete the picture!

![Help Screen](HelpScreen.png)

![In Progress](InProgress.png).

![Puzzle Complete](Complete.png).

## Install package

Build the package with:

```bash
make package
```

This creates `dist/install.obey` and `dist/nono.zip`. Copy both files to the same
directory on the Agon SD card (for example the root) and run from MOS 3:

```text
obey install.obey
```

The installer requires `unzip.bin` in `/bin` (included in the usual Agon SD-card
distributions). It creates `/nono`, `/nono/data`, and `/nono/user`.

If `/nono` already exists, the installer asks whether to overwrite the program and
data files. `/nono/user` and `/nono/.resumeid` are left untouched, so completed
puzzles, in-progress games, and options are kept.
