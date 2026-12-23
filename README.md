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
- **Staff advice**: vacant jobs, staff who are weak at their job, weak training areas, expiring contracts.
- **Best XI** for the formation you choose, and the **best coaches** for each training area.
- **Data**: which columns were found in your save, and which were not.

Scores are this program's own weightings of the 1-20 attributes, not the game's internal formulas.
Potential ability is hidden unless you tick the spoiler box.

## Status

Saves are read by [fmsave](https://pypi.org/project/fmsave/) (MIT licence). **This program has not
yet been run against the real fmsave or a real save**; it was tested with a stand-in. If something is
missing from the advice, the Data tab shows the column names in your save. Add them to `FIELDS` or
`ALIASES` in `fmadvisor/data.py`.

**Import CSV...** also accepts player and staff tables exported by other tools.

## Tests

    python -m pip install pytest
    python -m pytest
