"""An invented club, so the program can be tried without a save."""
import csv
import random
from pathlib import Path

from .data import PLAYER_ATTRS, STAFF_ATTRS

_SQUAD = ("GK;GK;D (C);D (C);D (C);D/WB (R);D (L);DM;DM, M (C);M (C);M (C), AM (C);AM (C);"
          "AM (R);AM (L);AM (RL);ST (C);ST (C);D (C)").split(";")
_JOBS = ["Assistant Manager", "First Team Coach", "First Team Coach", "Goalkeeping Coach",
         "Fitness Coach", "Physio", "Chief Scout", "Scout"]


def write(folder) -> tuple[Path, Path]:
    rng = random.Random(26)
    players, staff = Path(folder) / "players.csv", Path(folder) / "staff.csv"
    with players.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["name", "age", "club", "wage", "contract_expiry", "current_ability",
                    "potential_ability", "injury", "positions", *PLAYER_ATTRS])
        for i, pos in enumerate(_SQUAD):
            level, age = rng.randint(9, 14), rng.randint(17, 34)
            ca = level * 9
            w.writerow([f"Demo Player {i + 1}", age, "Demo Town", rng.randint(2, 40) * 500,
                        f"{rng.randint(2026, 2029)}-06-30", ca,
                        ca + max(0, 24 - age) * rng.randint(2, 9),
                        "Hamstring strain" if i in (4, 14) else "", pos,
                        *(max(1, min(20, level + rng.randint(-3, 3))) for _ in PLAYER_ATTRS)])
    with staff.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["name", "age", "club", "job", "wage", "contract_expiry", *STAFF_ATTRS])
        for i, job in enumerate(_JOBS):
            w.writerow([f"Demo Staff {i + 1}", rng.randint(32, 63), "Demo Town", job,
                        rng.randint(1, 8) * 500, f"{rng.randint(2026, 2028)}-06-30",
                        *(rng.randint(6, 16) for _ in STAFF_ATTRS)])
    return players, staff
