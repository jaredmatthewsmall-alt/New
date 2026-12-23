"""Export tables from an FM save using the fmsave command-line tool.

A copy of the save is read, so the original is never opened by another tool
while the game may be writing to it.
"""
from __future__ import annotations

import re
import shutil
import subprocess
import sys
from dataclasses import dataclass
from datetime import date
from pathlib import Path


class SaveError(Exception):
    pass


@dataclass
class Export:
    players: Path
    staff: Path | None
    staff_problem: str
    club_only: bool  # False when staff could only be exported for the whole world
    game_date: date | None


def find_tool() -> str:
    tool = shutil.which("fmsave", path=str(Path(sys.executable).parent)) or shutil.which("fmsave")
    if not tool:
        raise SaveError("The save reader (fmsave) is not installed. Start the program with "
                        "run.bat, which installs it.")
    return tool


def _run(args: list[str]) -> subprocess.CompletedProcess:
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    try:
        return subprocess.run(args, capture_output=True, text=True, encoding="utf-8",
                              errors="replace", creationflags=flags, timeout=1200)
    except subprocess.TimeoutExpired:
        raise SaveError("Reading the save took more than 20 minutes, so it was stopped.")


def _problem(result: subprocess.CompletedProcess) -> str:
    return (result.stderr or result.stdout or f"exit code {result.returncode}").strip()[-1500:]


def game_date(info: str) -> date | None:
    """Find a line of `fmsave info` that is clearly the in-game date."""
    for line in info.splitlines():
        if re.search(r"(in[-_ ]?game|game|current)[-_ ]?date", line, re.I):
            m = re.search(r"\d{4}-\d{2}-\d{2}", line)
            if m:
                try:
                    return date.fromisoformat(m[0])
                except ValueError:
                    return None
    return None


def export(save: str | Path, workdir: str | Path, progress=lambda text: None) -> Export:
    tool, work = find_tool(), Path(workdir)
    progress("Copying the save...")
    copy = work / "career.fm"
    try:
        shutil.copyfile(save, copy)
    except OSError as e:
        raise SaveError(f"Could not copy the save: {e}")

    progress("Reading your players...")
    players = work / "players.csv"
    result = _run([tool, "export", str(copy), "players", "--managed-club", "-o", str(players)])
    if result.returncode or not players.exists():
        raise SaveError("The save reader could not export your players:\n\n" + _problem(result))

    progress("Reading your staff...")
    staff, club_only, problem = work / "staff.csv", True, ""
    result = _run([tool, "export", str(copy), "staff", "--managed-club", "-o", str(staff)])
    if result.returncode or not staff.exists():
        problem = _problem(result)
        club_only = False
        result = _run([tool, "export", str(copy), "staff", "-o", str(staff)])
        if result.returncode or not staff.exists():
            problem += "\n" + _problem(result)
            staff = None
        else:
            problem = ""

    info = _run([tool, "info", str(copy)])
    copy.unlink(missing_ok=True)
    return Export(players, staff, problem, club_only, game_date(info.stdout))
