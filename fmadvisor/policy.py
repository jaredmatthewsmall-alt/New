"""Check a squad against a self-imposed recruitment policy (see the policies folder).

Saves hold nation codes, not names. Home players are recognised because each club carries
its own association's code; foreign codes have to be named by the user once.
"""
from __future__ import annotations

import json
import os
from collections import Counter
from datetime import date
from pathlib import Path

from .advice import Tip, _names, _sorted, best_eleven, rating
from .data import Player

POLICY_FILE = Path(__file__).parent.parent / "policies" / "edinburgh_city.json"


def load(path: Path = POLICY_FILE) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def names_file() -> Path:
    return Path(os.environ.get("APPDATA") or Path.home() / ".config") / "FM Advisor" / "nations.json"


def load_names() -> dict[str, str]:
    try:
        return json.loads(names_file().read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def save_names(names: dict[str, str]) -> None:
    names_file().parent.mkdir(parents=True, exist_ok=True)
    names_file().write_text(json.dumps(names, indent=2, ensure_ascii=False), encoding="utf-8")


def policy_year(policy: dict, today: date) -> int:
    """1 for the first season. Seasons are taken to change on 1 July."""
    season = today.year if today.month >= 7 else today.year - 1
    return max(1, season - policy["first_season"] + 1)


def senior(players: list[Player]) -> list[Player]:
    """Players registered with the club's first listed team, or everyone if teams are unknown."""
    if not any(p.team_slot for p in players):
        return list(players)
    return [p for p in players if p.team_slot == "0"]


def foreigners(players: list[Player]) -> list[Player]:
    return [p for p in senior(players) if p.nation and p.home_nation and p.nation != p.home_nation]


def _age_signed(p: Player) -> int | None:
    if not (p.birth and p.joined):
        return None
    before_birthday = (p.joined.month, p.joined.day) < (p.birth.month, p.birth.day)
    return p.joined.year - p.birth.year - before_birthday


def _strength(p: Player) -> float:
    return max((r for pos in p.positions if (r := rating(p, pos)) is not None), default=0)


def check(policy: dict, players: list[Player], names: dict[str, str],
          today: date | None) -> list[Tip]:
    if not players:
        return [Tip("Low", "Policy", policy["title"], "Open your save to check it.")]
    squad = senior(players)
    if not any(p.nation and p.home_nation for p in squad):
        return [Tip("High", "Data", "Nationalities are missing",
                    "This file has no nation codes, so the policy can't be checked.")]
    tips = []
    club = Counter(p.club for p in players if p.club).most_common(1)
    if club and not any(c.lower() in club[0][0].lower() for c in policy["clubs"]):
        tips.append(Tip("Low", "Policy", f"This policy was written for {policy['clubs'][0]}",
                        f"The club in this save is {club[0][0]}."))
    unknown = [p.name for p in squad if not (p.nation and p.home_nation)]
    if unknown:
        tips.append(Tip("Medium", "Data", "Some nationalities could not be read",
                        _names(unknown) + ". They are not counted."))

    abroad = foreigners(players)
    limit = policy["max_foreign"]
    if len(abroad) > limit:
        weakest = sorted(abroad, key=_strength)[:len(abroad) - limit]
        tips.append(Tip("High", "Limit", f"{len(abroad)} foreign players; the limit is {limit}",
                        "Move on " + str(len(abroad) - limit) + " before signing anyone else. "
                        "Lowest scoring: " + _names(p.name for p in weakest) + "."))

    unnamed = [p for p in abroad if not names.get(p.nation)]
    if unnamed:
        tips.append(Tip("High", "Data", "Name these players' countries below",
                        "The save stores only code numbers. Until they are named, the slots "
                        "can't be checked: " + _names(p.name for p in unnamed)))

    year = policy_year(policy, today) if today else None
    for slot in policy["slots"]:
        wanted = [n.casefold() for n in slot["nations"]]
        label = "/".join(slot["nations"])
        held = [p for p in abroad if names.get(p.nation, "").casefold() in wanted]
        if len(held) > slot["max"]:
            tips.append(Tip("High", "Limit",
                            f"{len(held)} players from {label}; the limit is {slot['max']}",
                            _names(p.name for p in held)))
        for p in held:
            if p.positions and not p.positions & set(slot["positions"]):
                tips.append(Tip("High", "Position", f"{p.name} is not a {slot['role']}",
                                f"{label} is reserved for that. Plays: "
                                + ", ".join(sorted(p.positions)) + "."))
            age, (low, high) = _age_signed(p), slot["ages"]
            if age is not None and not low <= age <= high:
                tips.append(Tip("Low", "Age", f"{p.name} joined aged {age}",
                                f"The recruitment age for {label} is {low}-{high}."))
        if year:
            target = slot["targets"][min(year, len(slot["targets"])) - 1]
            if len(held) < target:
                tips.append(Tip("Medium", "Recruit", f"Sign {target - len(held)} from {label}",
                                f"Year {year} target is {target}: a {slot['role']} aged "
                                f"{slot['ages'][0]}-{slot['ages'][1]}. Check the work permit "
                                "and that they would start before you commit."
                                + (" Free a foreign slot first." if len(abroad) >= limit else "")))
            elif target < len(held) <= slot["max"]:
                tips.append(Tip("Low", "Recruit", f"Ahead of plan on {label}",
                                f"You have {len(held)}; the year {year} target is {target}."))

    allowed = {n.casefold() for s in policy["slots"] for n in s["nations"]}
    others = [p for p in abroad if names.get(p.nation) and names[p.nation].casefold() not in allowed]
    if others:
        tips.append(Tip("Medium", "Nationality", "Foreign players outside the policy's countries",
                        _names(f"{p.name} ({names[p.nation]})" for p in others)
                        + ". They use up foreign places; let them go as contracts allow."))

    starters = {id(p) for _, p, _ in best_eleven(squad, policy["formation"]) if p}
    bench = [p.name for p in abroad if id(p) not in starters and not p.injury and p.attrs]
    if bench:
        tips.append(Tip("Medium", "Quality", "Foreign players who don't make your best XI",
                        _names(bench) + f". Best XI in {policy['formation']}. Each foreign place "
                        "should go to someone who improves the team."))

    size, home = policy["squad_size"], len(squad) - len(abroad) - len(unknown)
    if len(squad) > size:
        tips.append(Tip("Medium", "Squad", f"{len(squad)} senior players; the plan is {size}",
                        "Loan out or release the players you use least."))
    if home < size - limit:
        tips.append(Tip("Low", "Squad", f"{home} players from {policy['home']}; "
                        f"the plan is {size - limit}",
                        "Promote academy graduates first, then sign home players."))
    if not today:
        tips.append(Tip("Low", "Data", "Enter the in-game date",
                        "The yearly recruitment targets need it."))
    if not any(t.priority == "High" for t in tips):
        tips.append(Tip("Low", "Policy", "No hard limits broken",
                        f"{len(abroad)} of {limit} foreign places used"
                        + (f" in year {year}." if year else ".")))
    return _sorted(tips)
