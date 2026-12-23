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


FAKE = """#!{python}
import sys
from fmadvisor import demo
import pathlib, shutil, tempfile
a = sys.argv[1:]
if a[0] == "info":
    print("Game date: 2026-02-03"); sys.exit()
if "{mode}" == "bad" or ("{mode}" == "nostaff" and a[2] == "staff"):
    sys.exit("cannot read " + a[2])
if "{mode}" == "world" and a[2] == "staff" and "--managed-club" in a:
    sys.exit("flag not allowed")
p, s = demo.write(tempfile.mkdtemp())
shutil.copy(p if a[2] == "players" else s, a[a.index("-o") + 1])
"""


@pytest.fixture
def fake(tmp_path, monkeypatch):
    """A stand-in for the fmsave command, following its documented arguments."""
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
def test_export_modes(fake, tmp_path):
    source, work = fake("ok")
    out = save.export(source, work)
    assert out.club_only and out.staff and out.game_date == date(2026, 2, 3)
    assert source.read_bytes() == b"save" and not (work / "career.fm").exists()


@pytest.mark.skipif(os.name == "nt", reason="the stand-in is a shebang script")
@pytest.mark.parametrize("mode", ["world", "nostaff", "bad"])
def test_export_fallbacks(fake, mode):
    source, work = fake(mode)
    if mode == "bad":
        with pytest.raises(save.SaveError, match="cannot read players"):
            save.export(source, work)
        return
    out = save.export(source, work)
    assert not out.club_only
    assert (out.staff is not None) == (mode == "world")
