# FM Advisor

A Windows program that reads a Football Manager 26 save and gives advice on your squad and staff.

## Start it

1. Install [Python 3.12 or newer](https://www.python.org/downloads/).
2. Double-click `run.bat`. The first run downloads the save reader; later runs start straight away.
3. Click **Open FM save...** and pick your `.fm` file, or click **Demo** to look around first.

Your save is copied and the copy is read. The original is never changed.

## What it tells you

- **Squad advice**: weak positions, missing cover, expiring contracts, costly non-starters,
  ageing line-ups, youngsters who are ready, injuries.
- **Staff advice**: roles nobody on your staff suits, weak training areas, expiring contracts.
- **Best XI** for the formation you choose, and the **best staff** for each training area and role.
- **Club policy**: checks the squad against the Edinburgh City five-foreign-player policy. See the
  [setup guide](docs/edinburgh-city-setup.md).
- **Data**: which columns were found in your save, and which were not.

Scores are this program's own weightings of the 1-20 attributes, not the game's internal formulas.
Potential ability is hidden unless you tick the spoiler box.

## Status

Saves are read by [fmsave](https://pypi.org/project/fmsave/) (MIT licence). The column names, scales
and commands used here follow the source of fmsave 0.23.0, but **this program has not yet been run
against a real save**. If something is missing from the advice, the Data tab shows what was found.

Limits of what can be read from an FM26 save:

- Staff job titles are not readable, so the program can't tell you which posts are vacant. It
  ranks your staff by how well they suit each role instead.
- Players you have loaned out are not in the squad list. Players loaned in are, and are left out of
  contract and wage advice.
- fmsave marks most staff ratings as unconfirmed for FM26. Check a few against the game.

**Import CSV...** also accepts player and staff tables exported by other tools.

## Tests

    python -m pip install pytest
    python -m pytest
