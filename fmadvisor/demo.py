"""An invented club, so the program can be tried without a save.

The files use fmsave's column names and scales, as an FM26 save would: no job titles, and
staff ratings out of 100 except for three out of 20.
"""
import csv
import random
from datetime import date
from pathlib import Path

from .data import PLAYER_ATTRS, POSITIONS, STAFF_ATTRS, STAFF_NATIVE_20

TODAY = date(2026, 1, 10)
_SQUAD = ("GK;GK;DC;DC;DC;DR WBR;DL;DM;DM MC;MC;MC AMC;AMC;AMR;AML;AMR AML;ST;ST;DC").split(";")
# nation code -> name; code 1 is the club's own
NATIONS = {"2": "Japan", "3": "South Korea", "4": "England"}
_ABROAD = {9: 2, 3: 3, 16: 4}
_DEPARTMENTS = [1, 1, 1, 1, 0, 0, 2, 2]


def write(folder) -> tuple[Path, Path, Path]:
    """Write players, staff and injuries tables."""
    rng = random.Random(26)
    paths = tuple(Path(folder) / f"{n}.csv" for n in ("players", "staff", "injuries"))
    codes = {p: "stc" if p == "ST" else p.lower() for p in POSITIONS}
    with paths[0].open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["uid", "name", "age", "ability_current", "ability_potential", "club_name",
                    "natural_positions", *(f"attributes_{a}" for a in PLAYER_ATTRS),
                    *(f"raw_attributes_{a}" for a in PLAYER_ATTRS),
                    *(f"positions_{c}" for c in codes.values()), "on_loan",
                    "nation_id", "club_fa_nation_id", "team_slot", "birth_date",
                    "club_join_date", "contract_wage", "contract_end"])
        for i, where in enumerate(_SQUAD):
            level, age, natural = rng.randint(9, 14), rng.randint(17, 34), where.split()
            attrs = [max(1, min(20, level + rng.randint(-3, 3))) for _ in PLAYER_ATTRS]
            w.writerow([100 + i, f"Demo Player {i + 1}", age, level * 9,
                        level * 9 + max(0, 24 - age) * rng.randint(2, 9), "Demo Town",
                        ";".join(codes[p].upper() for p in natural), *attrs,
                        *(a * 5 for a in attrs), *(20 if p in natural else 1 for p in codes),
                        "true" if i == 11 else "false",
                        _ABROAD.get(i, 1), 1, 0, f"{2025 - age}-03-01", "2025-07-01", rng.randint(2, 40) * 500,
                        f"{rng.randint(2026, 2029)}-06-30"])
    with paths[1].open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["is_human_manager", "name", "age", "club_name", "job", "job_code",
                    "list_indexes", "wage", "contract_end",
                    *(f"attributes_{a}" for a in STAFF_ATTRS)])
        for i, department in enumerate([None, *_DEPARTMENTS]):
            rated = department is not None
            w.writerow([str(not rated).lower(), f"Demo Staff {i}" if rated else "You",
                        rng.randint(32, 63), "Demo Town", "", "", department if rated else "",
                        rng.randint(1, 8) * 500, f"{rng.randint(2026, 2028)}-06-30",
                        *((rng.randint(6, 16) if a in STAFF_NATIVE_20 else rng.randint(30, 80))
                          if rated else "" for a in STAFF_ATTRS)])
    with paths[2].open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["kind", "player_uid", "player_name", "date", "type_name"])
        w.writerow(["typed", 104, "Demo Player 5", "2026-03-01", "Hamstring strain"])
        w.writerow(["typed", 114, "Demo Player 15", "2026-02-20", ""])
        w.writerow(["typed", 100, "Demo Player 1", "2025-11-02", "Bruised toe"])
        w.writerow(["history", 101, "Demo Player 2", "2026-05-02", ""])
    return paths
