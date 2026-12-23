import csv
import os
import stat
import sys
from datetime import date

import pytest

from fmadvisor import advice, data, demo, save


def table(path, rows):
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, rows[0])
        w.writeheader()
        w.writerows(rows)
    return path


@pytest.mark.parametrize("text,expected", [
    ("D/WB (R), M (LC)", {"DR", "WBR", "ML", "MC"}),
    ("DC; ST", {"DC", "ST"}),
    ("DM, AM (RLC), ST (C)", {"DM", "AMR", "AML", "AMC", "ST"}),
    ("Defender Centre|Attacking Midfielder Left", {"DC", "AML"}),
    ("GK", {"GK"}), ("", set()), ("nonsense", set()),
])
def test_positions(text, expected):
    assert data.parse_positions(text) == expected


def test_numbers_and_dates():
    assert data.number("£12.5K p/w") == 12500
    assert data.number("12-15") is None
    assert data.parse_date("30/6/2027") == date(2027, 6, 30)
    assert data.parse_date("2027-13-45") is None


def test_other_column_names_and_hundred_scale(tmp_path):
    path = table(tmp_path / "p.csv", [
        {"name": "A", "club_name": "X", "attributes.technical.passing": 80,
         "attributes_finishing": 35, "position_dc": 95, "position_st": 20, "odd": 1}])
    (p,), cov = data.load(path, "players")
    assert p.attrs == {"passing": 16, "finishing": 7}
    assert p.positions == {"DC"} and p.club == "X"
    assert "odd" in cov.unused and "tackling" in cov.missing


def test_club_name_is_not_taken_as_player_name(tmp_path):
    with pytest.raises(ValueError, match="No name column"):
        data.load(table(tmp_path / "p.csv", [{"club_name": "X", "age": 20}]), "players")


def player(name, pos, level=12, **kw):
    return data.Player(name, positions={pos}, attrs=dict.fromkeys(data.PLAYER_ATTRS, level), **kw)


def full_squad():
    return [player(f"P{i}", pos) for i, pos in enumerate(advice.FORMATIONS["4-4-2"])]


def test_best_eleven_fills_slots_and_skips_injured():
    squad = full_squad() + [player("Star", "ST", 18), player("Hurt", "ST", 20, injury="Knee")]
    names = {p.name for _, p, _ in advice.best_eleven(squad, "4-4-2") if p}
    assert len(names) == 11 and "Star" in names and "Hurt" not in names


def test_squad_advice_finds_problems():
    squad = full_squad()
    squad[0].attrs = dict.fromkeys(data.PLAYER_ATTRS, 7)
    squad[1].expiry = date(2026, 6, 30)
    titles = [t.title for t in advice.squad_advice(squad, "4-4-2", date(2026, 1, 1))]
    assert "Strengthen GK" in titles and "Decide on P1's contract" in titles
    assert "No cover at GK" in titles
    # no date, no contract claims
    assert not any("contract" in t.title for t in advice.squad_advice(squad, "4-4-2", None))


def test_potential_only_shown_on_request():
    squad = full_squad() + [player("Kid", "ST", 5, age=17, ca=60, pa=160)]
    assert not any("potential" in t.title for t in advice.squad_advice(squad, "4-4-2", None))
    assert any("potential" in t.title for t in advice.squad_advice(squad, "4-4-2", None, True))


def test_missing_attributes_are_reported_not_scored():
    squad = [data.Player("A", positions={"ST"}, attrs={"finishing": 20})]
    assert advice.rating(squad[0], "ST") is None
    assert advice.squad_advice(squad, "4-4-2", None)[0].area == "Data"


def test_staff_advice():
    low = dict.fromkeys(data.STAFF_ATTRS, 6)
    staff = [data.Staff("Pat", job="Physio", attrs=low),
             data.Staff("Sam", job="Chief Scout", attrs=dict.fromkeys(data.STAFF_ATTRS, 15))]
    titles = [t.title for t in advice.staff_advice(staff, None)]
    assert "Upgrade Pat (Physio)" in titles
    assert "No Assistant Manager found" in titles and "No Scout found" not in titles


def test_empty_inputs():
    assert advice.squad_advice([], "4-4-2", None)
    assert advice.staff_advice([], None)
    assert all(p is None for _, p, _ in advice.best_eleven([], "4-4-2"))


def test_fmsave_format(tmp_path):
    """Column names, scales and blanks as fmsave 0.23.0 documents them for FM26."""
    p, s, i = demo.write(tmp_path)
    players, cov = data.load(p, "players")
    data.add_injuries(players, i, demo.TODAY)
    assert set(cov.missing) == {"injury"}
    assert players[5].positions == {"DR", "WBR"} and players[15].positions == {"ST"}
    assert max(v for x in players for v in x.attrs.values()) <= 20
    # back in the future: injured. Already back, or only a history row: not.
    assert {x.name for x in players if x.injury} == {"Demo Player 5", "Demo Player 15"}
    assert [x.name for x in players if x.on_loan] == ["Demo Player 12"]

    staff, cov = data.load(s, "staff")
    assert cov.missing == [] and staff[0].is_manager and not staff[0].attrs
    # the manager's blank first row must not hide the 100-point scale
    assert 10 < max(v for x in staff for v in x.attrs.values()) <= 20
    assert staff[1].departments == {"Coaching"} and not staff[1].job
    tips = advice.staff_advice(staff, None)
    assert any(t.title == "Job titles are not in this save" for t in tips)
    assert not any(t.area == "Vacancy" for t in tips)
    assert all(ranked for ranked in advice.coaching_table(staff).values())
    assert all(ranked for ranked in advice.role_table(staff).values())


def test_staff_scales_are_separate(tmp_path):
    path = table(tmp_path / "s.csv", [
        {"name": "A", "attributes_authority": 15, "attributes_physiotherapy": 15,
         "attributes_fitness": 70, "job": "head_physio"}])
    (s,), _ = data.load(path, "staff")
    assert s.attrs == {"authority": 15, "physiotherapy": 3, "fitness": 14}
    assert s.job == "head physio"
    assert any(t.title == "Upgrade A (Physio)" for t in advice.staff_advice([s], None))


def test_loaned_in_players_get_no_contract_or_wage_tips():
    squad = full_squad()
    squad[1].expiry, squad[1].on_loan = date(2026, 6, 30), True
    for p in squad:
        p.wage = 1000
    squad.append(player("Loanee", "ST", 5, wage=90000, on_loan=True))
    tips = advice.squad_advice(squad, "4-4-2", date(2026, 1, 1))
    assert not any("contract" in t.title or "expensive" in t.title for t in tips)


FAKE = """#!{python}
import sys
from fmadvisor import demo
import shutil, tempfile
a = sys.argv[1:]
if a[0] == "info":
    print("Game          FM26\\nIn-game date  2026-02-03"); sys.exit()
assert a[3:5] == ["--managed-club", "-o"]
if "{mode}" == "bad" or ("{mode}" == "nostaff" and a[2] == "staff"):
    sys.exit("cannot read " + a[2])
if "{mode}" == "warn":
    print("a check failed", file=sys.stderr)
names = ["players", "staff", "injuries"]
shutil.copy(demo.write(tempfile.mkdtemp())[names.index(a[2])], a[5])
"""


@pytest.fixture
def fake(tmp_path, monkeypatch):
    """A stand-in for the fmsave command."""
    def make(mode):
        tool = tmp_path / "fmsave"
        tool.write_text(FAKE.format(python=sys.executable, mode=mode))
        tool.chmod(tool.stat().st_mode | stat.S_IEXEC)
        monkeypatch.setattr(save, "find_tool", lambda: str(tool))
        monkeypatch.setenv("PYTHONPATH", os.getcwd())
        source, work = tmp_path / "my.fm", tmp_path / "work"
        source.write_bytes(b"save")
        work.mkdir()
        return source, work
    return make


@pytest.mark.skipif(os.name == "nt", reason="the stand-in is a shebang script")
@pytest.mark.parametrize("mode", ["ok", "warn", "nostaff", "bad"])
def test_export(fake, mode):
    source, work = fake(mode)
    if mode == "bad":
        with pytest.raises(save.SaveError, match="cannot read players"):
            save.export(source, work)
        return
    out = save.export(source, work)
    assert out.game_date == date(2026, 2, 3) and out.injuries
    assert (out.staff is None) == (mode == "nostaff")
    assert {"ok": out.notes == "", "warn": "a check failed" in out.notes,
            "nostaff": "cannot read staff" in out.notes}[mode]
    assert source.read_bytes() == b"save" and not (work / "career.fm").exists()
