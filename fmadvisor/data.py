"""Turn exported CSV tables into Player and Staff records.

Column names vary between export tools and versions, so columns are matched by
alias. Whatever cannot be matched is reported in Coverage, never guessed.
"""
from __future__ import annotations

import csv
import io
import re
from dataclasses import dataclass, field
from datetime import date, datetime
from pathlib import Path

PLAYER_ATTRS = """corners crossing dribbling finishing first_touch free_kick_taking heading
long_shots long_throws marking passing penalty_taking tackling technique
aggression anticipation bravery composure concentration decisions determination flair leadership
off_the_ball positioning teamwork vision work_rate
acceleration agility balance jumping_reach natural_fitness pace stamina strength
aerial_reach command_of_area communication handling kicking one_on_ones reflexes throwing""".split()

STAFF_ATTRS = """attacking defending fitness mental tactical technical possession set_pieces
goalkeeping working_with_youngsters adaptability determination authority people_management motivating
judging_player_ability judging_player_potential judging_staff_ability negotiating
tactical_knowledge physiotherapy sports_science analysing_data""".split()
# fmsave exports these out of 20 and every other staff rating out of 100.
STAFF_NATIVE_20 = {"adaptability", "authority", "working_with_youngsters"}
# fmsave's three staff lists; its documentation matched them to these departments.
DEPARTMENTS = {"0": "Medical", "1": "Coaching", "2": "Recruitment"}

ALIASES = {
    "free_kick_taking": ["free_kicks"],
    "penalty_taking": ["penalties"],
    "one_on_ones": ["one_on_one"],
    "command_of_area": ["command_of_the_area"],
    "jumping_reach": ["jumping"],
    "aerial_reach": ["aerial_ability"],
    "off_the_ball": ["off_ball"],
    "work_rate": ["workrate"],
    "authority": ["level_of_discipline", "discipline"],
    "people_management": ["man_management"],
    "motivating": ["motivation"],
    "working_with_youngsters": ["youngsters"],
    "judging_player_ability": ["judging_ability"],
    "judging_player_potential": ["judging_potential"],
    "analysing_data": ["analyzing_data", "data_analysis"],
}
# Leading words that may wrap an attribute, e.g. attributes_technical_passing.
ATTR_PREFIX = {"attributes", "attribute", "attr", "technical", "mental", "physical",
               "goalkeeping", "goalkeeper", "gk", "coaching", "knowledge", "medical",
               "staff", "player", "current"}

FIELDS = {
    "name": ["name", "full_name", "player_name", "staff_name", "player", "display_name"],
    "age": ["age"],
    "club": ["club", "club_name", "contract_club", "contract_club_name", "team_club_name"],
    "wage": ["wage", "wage_weekly", "weekly_wage", "contract_wage", "contract_weekly_wage",
             "contract_wage_weekly", "salary", "wages"],
    "expiry": ["contract_expiry", "contract_expires", "expires", "expiry", "contract_end",
               "contract_end_date", "contract_expiry_date", "contract_until", "end_date"],
    "ca": ["ca", "current_ability", "ability_current", "ability_ca", "ability_current_ability"],
    "pa": ["pa", "potential_ability", "ability_potential", "ability_pa",
           "ability_potential_ability"],
    "injury": ["injury", "injury_name", "current_injury", "injury_type", "injury_type_name"],
    "job": ["job", "job_title", "role", "job_name", "staff_job", "employment_job",
            "employment_job_name", "contract_job"],
    "uid": ["uid"],
    "nation": ["nation_id"],
    "home_nation": ["club_fa_nation_id", "club_nation_id"],
    "team_slot": ["team_slot"],
    "birth": ["birth_date"],
    "joined": ["club_join_date"],
    "on_loan": ["on_loan"],
    "manager": ["is_human_manager"],
    "lists": ["list_indexes"],
    "positions": ["positions", "position", "best_position", "natural_positions"],
}

POSITIONS = ["GK", "DR", "DC", "DL", "WBR", "WBL", "DM", "MR", "MC", "ML",
             "AMR", "AMC", "AML", "ST"]
_WORDS = {"defensive_midfielder": "DM", "defensive_midfield": "DM", "goalkeeper": "GK",
          "striker": "ST", "forward": "ST"}
for _line, _names in {"D": ["defender", "defence"], "WB": ["wing_back", "wingback"],
                      "M": ["midfielder", "midfield"],
                      "AM": ["attacking_midfielder", "attacking_midfield"]}.items():
    for _side, _sides in {"R": ["right"], "L": ["left"], "C": ["centre", "center",
                                                                "central"]}.items():
        if _line + _side in POSITIONS:
            for _n in _names:
                for _s in _sides:
                    _WORDS[f"{_n}_{_s}"] = _WORDS[f"{_s}_{_n}"] = _line + _side


@dataclass
class Player:
    name: str
    age: int | None = None
    club: str = ""
    wage: float | None = None
    expiry: date | None = None
    ca: float | None = None
    pa: float | None = None
    injury: str = ""
    uid: str = ""
    nation: str = ""
    home_nation: str = ""  # the club's own association
    team_slot: str = ""
    birth: date | None = None
    joined: date | None = None
    on_loan: bool = False  # borrowed from another club; contract and wage are that club's
    positions: set[str] = field(default_factory=set)
    attrs: dict[str, float] = field(default_factory=dict)


@dataclass
class Staff:
    name: str
    age: int | None = None
    club: str = ""
    job: str = ""
    departments: set[str] = field(default_factory=set)
    is_manager: bool = False  # the person playing the game
    wage: float | None = None
    expiry: date | None = None
    attrs: dict[str, float] = field(default_factory=dict)


@dataclass
class Coverage:
    kind: str
    rows: int
    matched: dict[str, str]
    missing: list[str]
    unused: list[str]

    def text(self) -> str:
        lines = [f"{self.kind.upper()}: {self.rows} rows read", "", "Matched columns:"]
        lines += [f"  {k}  <-  {v}" for k, v in self.matched.items()] or ["  none"]
        lines += ["", "Not found (advice that needs these is skipped):",
                  "  " + (", ".join(self.missing) or "none"),
                  "", "Columns in the file that were not used:",
                  "  " + (", ".join(self.unused) or "none")]
        return "\n".join(lines)


def norm(text: str) -> str:
    text = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", text)
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def number(text: str) -> float | None:
    """Read a plain number; ranges and masked values such as '12-15' are unknown."""
    text = re.sub(r"[£€$,\s]", "", text or "")
    text = re.sub(r"(p/?w|perweek)$", "", text, flags=re.I)
    m = re.fullmatch(r"(-?\d+(?:\.\d+)?)([KkMm]?)", text)
    if not m:
        return None
    return float(m[1]) * {"": 1, "k": 1e3, "m": 1e6}[m[2].lower()]


def parse_date(text: str) -> date | None:
    text = (text or "").strip()
    m = re.match(r"\d{4}-\d{2}-\d{2}", text)
    if m:
        try:
            return date.fromisoformat(m[0])
        except ValueError:
            return None
    # Day first, as Football Manager shows by default.
    for fmt in ("%d/%m/%Y", "%d.%m.%Y", "%d %b %Y", "%d %B %Y"):
        try:
            return datetime.strptime(text, fmt).date()
        except ValueError:
            pass
    return None


def parse_positions(text: str) -> set[str]:
    """Read 'D/WB (R), M (LC)' as well as 'DC; ST' and 'Defender Centre'."""
    found: set[str] = set()
    for part in re.split(r"[,;|]", text or ""):
        m = re.fullmatch(r"\s*([A-Za-z/ ]+?)\s*\(([RLC]+)\)\s*", part)
        if m:
            for line in m[1].upper().replace(" ", "").split("/"):
                if line in ("ST", "S"):
                    found.add("ST")
                elif line == "DM":
                    found.add("DM")
                else:
                    found |= {line + s for s in m[2] if line + s in POSITIONS}
            continue
        for piece in part.split("/"):
            key = norm(piece)
            code = key.replace("_", "").upper()
            if code in POSITIONS:
                found.add(code)
            elif code in ("STC", "SC"):
                found.add("ST")
            elif code == "DMC":
                found.add("DM")
            elif key in _WORDS:
                found.add(_WORDS[key])
    return found


def _match_attr(attr: str, columns: dict[str, str]) -> str | None:
    best = None
    for alias in [attr, *ALIASES.get(attr, [])]:
        for col in columns:
            if col == alias:
                return col
            if col.endswith("_" + alias):
                prefix = col[: -len(alias) - 1].split("_")
                if set(prefix) <= ATTR_PREFIX and (best is None or len(col) < len(best)):
                    best = col
    return best


def _position_columns(columns: dict[str, str]) -> dict[str, str]:
    out = {}
    for col in columns:
        m = re.fullmatch(r"positions?_(?:ratings?_)?(.+)", col)
        if m:
            pos = parse_positions(m[1].replace("_", " "))
            if len(pos) == 1:
                out[col] = pos.pop()
    return out


def read_rows(path: str | Path) -> list[dict[str, str]]:
    text = Path(path).read_text(encoding="utf-8-sig")
    first = text.split("\n", 1)[0]
    delim = max(",;\t", key=first.count)
    return [{k: v or "" for k, v in row.items() if k is not None}
            for row in csv.DictReader(io.StringIO(text, newline=""), delimiter=delim)]


def load(path: str | Path, kind: str) -> tuple[list, Coverage]:
    """Load a CSV as kind 'players' or 'staff'."""
    rows = read_rows(path)
    columns = {norm(c): c for c in (rows[0] if rows else {})}
    wanted = (["name", "age", "club", "wage", "expiry"]
              + (["uid", "ca", "pa", "injury", "on_loan", "positions",
                  "nation", "home_nation", "team_slot", "birth", "joined"] if kind == "players"
                 else ["job", "lists", "manager"]))
    fields = {f: next((a for a in FIELDS[f] if a in columns), None) for f in wanted}
    names = PLAYER_ATTRS if kind == "players" else STAFF_ATTRS
    attrs = {a: _match_attr(a, columns) for a in names}
    pos_cols = _position_columns(columns) if kind == "players" else {}

    if rows and not fields["name"]:
        raise ValueError(f"No name column found in {Path(path).name}. "
                         f"Columns: {', '.join(columns.values())}")

    def get(row, key):
        return row[columns[fields[key]]].strip() if fields.get(key) else ""

    def scale(cols):
        """Some exports store attributes out of 100 instead of 20."""
        cols = [c for c in cols if c]
        top = max((number(r[columns[c]]) or 0 for r in rows for c in cols), default=0)
        return 5 if top > 20 else 1

    # The two staff groups are scaled apart. Scaling column by column would misread a club
    # whose best physiotherapy rating is 15 out of 100.
    native = STAFF_NATIVE_20 if kind == "staff" else set()
    main_scale = scale(c for a, c in attrs.items() if a not in native)
    native_scale = scale(c for a, c in attrs.items() if a in native)
    pos_scale = scale(pos_cols)
    out = []
    for row in rows:
        if not get(row, "name"):
            continue
        values = {}
        for a, c in attrs.items():
            v = number(row[columns[c]]) if c else None
            if v is not None and v > 0:
                values[a] = v / (native_scale if a in native else main_scale)
        age = number(get(row, "age"))
        common = dict(name=get(row, "name"), age=int(age) if age else None,
                      club=get(row, "club"), wage=number(get(row, "wage")),
                      expiry=parse_date(get(row, "expiry")), attrs=values)
        if kind == "staff":
            job = get(row, "job").replace("_", " ")
            out.append(Staff(job="" if job == "unknown" else job,
                             departments={DEPARTMENTS[i] for i in get(row, "lists").split(";")
                                          if i in DEPARTMENTS},
                             is_manager=get(row, "manager").lower() == "true", **common))
            continue
        pos = parse_positions(get(row, "positions"))
        pos |= {p for c, p in pos_cols.items()
                if (number(row[columns[c]]) or 0) / pos_scale >= 15}
        injury = get(row, "injury")
        if norm(injury) in ("", "none", "false", "0", "no", "fit"):
            injury = ""
        out.append(Player(ca=number(get(row, "ca")), pa=number(get(row, "pa")),
                          injury=injury, positions=pos, uid=get(row, "uid"),
                          nation=get(row, "nation"), home_nation=get(row, "home_nation"),
                          team_slot=get(row, "team_slot"), birth=parse_date(get(row, "birth")),
                          joined=parse_date(get(row, "joined")),
                          on_loan=get(row, "on_loan").lower() == "true", **common))

    matched = {k: columns[c] for k, c in {**fields, **attrs}.items() if c}
    if pos_cols:
        matched["positions"] = ", ".join(columns[c] for c in pos_cols)
    used = {c for c in [*fields.values(), *attrs.values(), *pos_cols] if c}
    return out, Coverage(kind, len(out), matched,
                         [k for k in [*fields, *attrs] if k not in matched],
                         [orig for c, orig in columns.items() if c not in used])


def add_injuries(players: list[Player], path: str | Path, today: date | None) -> None:
    """Mark current injuries from fmsave's injuries table.

    Its "typed" rows carry the day a player is expected back, so a player is injured while
    that day is ahead of the in-game date. Without an in-game date nothing can be marked.
    """
    if not today:
        return
    by_uid = {p.uid: p for p in players if p.uid}
    for row in read_rows(path):
        back = parse_date(row.get("date", ""))
        player = by_uid.get(row.get("player_uid", ""))
        if row.get("kind") == "typed" and player and back and back > today:
            name = row.get("type_name") or "Injured"
            player.injury = f"{name}, back {back:%d %b %Y}"


def stable_nations(players: list[Player], path: str | Path) -> None:
    """Swap save-local nation ids for database ids, which stay the same in other saves."""
    ids = {row.get("nation_id"): row.get("database_id") for row in read_rows(path)}
    for p in players:
        # Prefixed so an id that has no entry can't be confused with a database id.
        p.nation, p.home_nation = (f"db{ids[n]}" if ids.get(n) else n
                                   for n in (p.nation, p.home_nation))
