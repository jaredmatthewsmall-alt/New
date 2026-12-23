"""Squad and staff advice.

Position and coaching scores are this program's own weightings on the 1-20
scale. They are estimates, not the game's internal formulas.
"""
from __future__ import annotations

from collections import Counter
from dataclasses import dataclass
from datetime import date
from statistics import mean, median

from .data import Player, Staff, norm


@dataclass
class Tip:
    priority: str  # High, Medium or Low
    area: str
    title: str
    detail: str


def _w(key: str, useful: str) -> dict[str, int]:
    return {**{a: 1 for a in useful.split()}, **{a: 3 for a in key.split()}}


_FULLBACK = _w("tackling marking positioning pace stamina work_rate",
               "crossing acceleration anticipation concentration decisions teamwork passing")
_WINGBACK = _w("crossing pace stamina work_rate acceleration",
               "tackling dribbling technique teamwork off_the_ball marking positioning")
_WINGER = _w("pace acceleration dribbling crossing technique",
             "off_the_ball first_touch flair agility passing finishing work_rate stamina")
WEIGHTS = {
    "GK": _w("reflexes handling one_on_ones positioning aerial_reach agility",
             "command_of_area communication concentration decisions kicking throwing"),
    "DC": _w("marking tackling heading positioning strength jumping_reach",
             "anticipation concentration composure decisions bravery pace passing"),
    "DR": _FULLBACK, "DL": _FULLBACK, "WBR": _WINGBACK, "WBL": _WINGBACK,
    "DM": _w("tackling positioning anticipation decisions work_rate",
             "marking passing teamwork concentration stamina strength composure first_touch"),
    "MC": _w("passing first_touch decisions vision teamwork",
             "technique work_rate stamina composure tackling anticipation off_the_ball"),
    "MR": _WINGER, "ML": _WINGER, "AMR": _WINGER, "AML": _WINGER,
    "AMC": _w("passing vision technique first_touch decisions off_the_ball",
              "flair composure dribbling anticipation agility long_shots"),
    "ST": _w("finishing off_the_ball composure anticipation first_touch",
             "pace acceleration heading strength technique dribbling decisions"),
}
_BACK4 = ["GK", "DR", "DC", "DC", "DL"]
FORMATIONS = {
    "4-2-3-1": _BACK4 + ["DM", "DM", "AMR", "AMC", "AML", "ST"],
    "4-3-3 DM Wide": _BACK4 + ["DM", "MC", "MC", "AMR", "AML", "ST"],
    "4-4-2": _BACK4 + ["MR", "MC", "MC", "ML", "ST", "ST"],
    "3-5-2": ["GK", "DC", "DC", "DC", "WBR", "WBL", "DM", "MC", "MC", "ST", "ST"],
    "3-4-3": ["GK", "DC", "DC", "DC", "WBR", "WBL", "MC", "MC", "AMR", "AML", "ST"],
}
# Playing out of position still works, at a cost, between closely related slots.
SIMILAR = [{"DR", "WBR"}, {"DL", "WBL"}, {"DM", "MC"}, {"MC", "AMC"},
           {"MR", "AMR"}, {"ML", "AML"}]

_COACH = {"determination": 1, "authority": 1, "motivating": 1}
COACHING = {
    "Attacking": {"attacking": 4, "tactical": 2, **_COACH},
    "Defending": {"defending": 4, "tactical": 2, **_COACH},
    "Possession": {"possession": 4, "technical": 2, **_COACH},
    "Set pieces": {"set_pieces": 5, **_COACH},
    "Physical conditioning": {"fitness": 5, **_COACH},
    "Goalkeeping": {"goalkeeping": 5, **_COACH},
}
# job label: (words that identify it, key attributes, priority if vacant, department)
JOBS = {
    "Assistant Manager": (["assistant_manager"], "people_management motivating determination "
                          "tactical_knowledge judging_player_ability", "High", "Coaching"),
    "Goalkeeping Coach": (["goalkeeping_coach", "goalkeeper_coach"], "goalkeeping determination "
                          "authority motivating", "High", "Coaching"),
    "Fitness Coach": (["fitness_coach"], "fitness determination authority motivating", "Medium", "Coaching"),
    "Set Piece Coach": (["set_piece_coach", "set_pieces_coach"],
                        "set_pieces determination authority motivating", "Medium", "Coaching"),
    "Physio": (["physio", "physiotherapist"], "physiotherapy", "High", "Medical"),
    "Sports Scientist": (["sports_scientist", "head_of_sports_science"], "sports_science", "Medium", "Medical"),
    "Scout": (["scout"], "judging_player_ability judging_player_potential adaptability", "High", "Recruitment"),
    "Recruitment Analyst": (["recruitment_analyst", "data_analyst", "performance_analyst"],
                            "analysing_data", "Low", "Recruitment"),
    "Head of Youth Development": (["head_of_youth"], "judging_player_potential "
                                  "working_with_youngsters people_management", "Medium", "Coaching"),
    "Director of Football": (["director_of_football", "sporting_director", "technical_director"],
                             "negotiating judging_player_ability judging_player_potential", "Low", "Recruitment"),
}


def weighted(attrs: dict[str, float], weights: dict[str, int]) -> float | None:
    """Weighted mean; None unless at least 70% of the weight is known."""
    known = {a: w for a, w in weights.items() if a in attrs}
    if sum(known.values()) < 0.7 * sum(weights.values()):
        return None
    return sum(attrs[a] * w for a, w in known.items()) / sum(known.values())


def rating(p: Player, pos: str) -> float | None:
    """Score at a position, or None if the player can't sensibly play there."""
    if pos in p.positions:
        penalty = 0
    elif any(pos in pair and pair & p.positions for pair in SIMILAR):
        penalty = 2
    else:
        return None
    score = weighted(p.attrs, WEIGHTS[pos])
    return None if score is None else score - penalty


def best_eleven(players: list[Player], formation: str):
    """The highest-scoring XI, filling as many slots as possible.

    Returns a list of (slot, player or None, score or None).
    """
    slots = FORMATIONS[formation]
    # state: bitmask of filled slots -> (total score, chosen (slot, player) pairs)
    states = {0: (0.0, ())}
    for i, p in enumerate(players):
        if p.injury:
            continue
        scores = [(s, r) for s, pos in enumerate(slots) if (r := rating(p, pos)) is not None]
        new = dict(states)
        for mask, (total, picks) in states.items():
            for s, r in scores:
                if not mask >> s & 1:
                    m = mask | 1 << s
                    if m not in new or total + r > new[m][0]:
                        new[m] = (total + r, picks + ((s, i),))
        states = new
    best = max(states, key=lambda m: (m.bit_count(), states[m][0]))
    chosen = dict(states[best][1])
    return [(pos, players[chosen[s]] if s in chosen else None,
             rating(players[chosen[s]], pos) if s in chosen else None)
            for s, pos in enumerate(slots)]


def _months(end: date, today: date) -> float:
    return (end - today).days / 30.44


def _names(items, limit=6) -> str:
    items = list(items)
    more = f" and {len(items) - limit} more" if len(items) > limit else ""
    return ", ".join(items[:limit]) + more


def squad_advice(players: list[Player], formation: str, today: date | None,
                 show_hidden=False) -> list[Tip]:
    if not players:
        return [Tip("High", "Data", "No players loaded", "There is nothing to analyse.")]
    tips = []
    if not any(rating(p, pos) is not None for p in players for pos in p.positions):
        tips.append(Tip("High", "Data", "Positions or attributes are missing",
                        "Line-up and depth advice needs both. See the Data tab for what "
                        "was found in this file."))
    else:
        xi = best_eleven(players, formation)
        in_xi = {id(p) for _, p, _ in xi if p}
        scores = [r for _, _, r in xi if r is not None]
        average = mean(scores)
        for pos, need in Counter(FORMATIONS[formation]).items():
            able = [(r, p) for p in players if (r := rating(p, pos)) is not None]
            fit = [x for x in able if not x[1].injury]
            backups = [x for x in fit if id(x[1]) not in in_xi]
            if len(fit) < need:
                tips.append(Tip("High", "Depth", f"Not enough fit players at {pos}",
                                f"{formation} needs {need}; you have {len(fit)}."))
                continue
            starters = [(p, r) for q, p, r in xi if q == pos and p]
            if starters:
                weak_p, weak = min(starters, key=lambda x: x[1])
                if average - weak >= 1.5:
                    tips.append(Tip("High", "Transfers", f"Strengthen {pos}",
                                    f"{weak_p.name} scores {weak:.1f} there; your best XI "
                                    f"averages {average:.1f}."))
            if not backups:
                tips.append(Tip("Medium", "Depth", f"No cover at {pos}",
                                "Nobody outside the best XI can play there."))
            elif starters:
                r, p = max(backups, key=lambda x: x[0])
                drop = min(s for _, s in starters) - r
                if drop >= 2:
                    tips.append(Tip("Low", "Depth", f"Thin cover at {pos}",
                                    f"The best backup, {p.name}, scores {drop:.1f} below "
                                    "the starter."))
        if today:
            for _, p, _ in xi:
                if p and p.expiry and not p.on_loan and 0 <= _months(p.expiry, today) <= 12:
                    tips.append(Tip("High", "Contracts", f"Decide on {p.name}'s contract",
                                    f"In your best XI and out of contract on "
                                    f"{p.expiry:%d %b %Y}. Renew, or sell before it runs out."))
            others = [p for p in players if id(p) not in in_xi and p.expiry and not p.on_loan
                      and 0 <= _months(p.expiry, today) <= 6]
            if others:
                tips.append(Tip("Medium", "Contracts", "Squad contracts ending within 6 months",
                                _names(p.name for p in others)))
        wages = [p.wage for p in players if p.wage]
        if len(wages) >= 11:
            typical = median(p.wage for p in players if id(p) in in_xi and p.wage) \
                if any(p.wage for p in players if id(p) in in_xi) else median(wages)
            costly = [p for p in players if id(p) not in in_xi and not p.injury and not p.on_loan
                      and p.wage and p.wage > 1.25 * typical]
            for p in sorted(costly, key=lambda p: -p.wage)[:5]:
                tips.append(Tip("Medium", "Wages", f"{p.name} is expensive for a non-starter",
                                f"Earns {p.wage:,.0f}; the typical starter earns "
                                f"{typical:,.0f}. Consider selling or loaning."))
        ages = [p.age for _, p, _ in xi if p and p.age]
        if ages and mean(ages) >= 29:
            tips.append(Tip("Medium", "Age", "The best XI is ageing",
                            f"Average age {mean(ages):.1f}. Oldest: " + _names(
                                f"{p.name} ({p.age})" for p in sorted(
                                    (p for _, p, _ in xi if p and p.age),
                                    key=lambda p: -p.age)[:3])))
        for p in players:
            if id(p) in in_xi or p.injury or not p.age or p.age > 21:
                continue
            near = [(average - r, pos) for pos in p.positions
                    if (r := rating(p, pos)) is not None]
            if near and min(near)[0] <= 1.5:
                tips.append(Tip("Low", "Development", f"Give {p.name} ({p.age}) minutes",
                                f"Already close to first-team level at {min(near)[1]}."))
    hurt = [f"{p.name} ({p.injury})" for p in players if p.injury]
    if hurt:
        tips.append(Tip("Medium" if len(hurt) >= 4 else "Low", "Injuries",
                        f"{len(hurt)} injured", _names(hurt)))
    if show_hidden:
        for p in players:
            if p.ca and p.pa and p.age and p.age <= 21 and p.pa - p.ca >= 30:
                tips.append(Tip("Low", "Development", f"{p.name} has big potential",
                                f"Current ability {p.ca:.0f}, potential {p.pa:.0f}."))
    return _sorted(tips)


def _has_job(s: Staff, words: list[str]) -> bool:
    # Whole words only; a Chief Scout still counts as a scout.
    return any(f"_{w}_" in f"_{norm(s.job)}_" for w in words)


def coaching_table(staff: list[Staff]):
    """Best three members of staff for each training area, by estimated score."""
    coaches = [s for s in staff if not s.is_manager and (
        "coach" in norm(s.job) or "assistant_manager" in norm(s.job) if s.job
        else "Coaching" in s.departments)]
    table = {}
    for area, weights in COACHING.items():
        ranked = [(r, s) for s in coaches if (r := weighted(s.attrs, weights)) is not None]
        table[area] = sorted(ranked, key=lambda x: -x[0])[:3]
    return table


def role_table(staff: list[Staff]):
    """Best three people for each job by its key attributes, whatever they do now."""
    table = {}
    for label, (_, keys, _, department) in JOBS.items():
        ranked = [(r, s) for s in staff if not s.is_manager
                  and (not s.departments or department in s.departments)
                  and (r := weighted(s.attrs, {k: 1 for k in keys.split()})) is not None]
        table[label] = sorted(ranked, key=lambda x: -x[0])[:3]
    return table


def _job_tips(staff: list[Staff]) -> list[Tip]:
    """Vacancies and weak job holders. Needs job titles."""
    tips = []
    for label, (words, keys, priority, _) in JOBS.items():
        holders = [s for s in staff if _has_job(s, words)]
        if not holders:
            tips.append(Tip(priority, "Vacancy", f"No {label} found",
                            "Hire one if your board allows it. Look for: "
                            + keys.replace(" ", ", ").replace("_", " ") + "."))
        for s in holders:
            score = weighted(s.attrs, {k: 1 for k in keys.split()})
            if score is not None and score < 10:
                tips.append(Tip("Medium", "Staff quality", f"Upgrade {s.name} ({label})",
                                f"Averages {score:.1f}/20 on the attributes that matter "
                                "for the job."))
    return tips


def _fit_tips(staff: list[Staff]) -> list[Tip]:
    """What can be said without job titles: which roles nobody on the staff suits."""
    tips = [Tip("Low", "Data", "Job titles are not in this save",
                "The save reader can't read them from FM26, so vacancies can't be checked. "
                "Advice is based on who suits each role; see the Best staff tab.")]
    for label, ranked in role_table(staff).items():
        keys, priority = JOBS[label][1:3]
        look = "Look for: " + keys.replace(" ", ", ").replace("_", " ") + "."
        if not ranked:
            tips.append(Tip("Low", "Recruitment", f"Nobody rated for {label}",
                            "No one in that department has readable ratings. " + look))
        elif ranked[0][0] < 12:
            score, best = ranked[0]
            tips.append(Tip(priority, "Recruitment", f"Nobody on your staff is a strong {label}",
                            f"The best fit is {best.name} at {score:.1f}/20. {look}"))
    return tips


def staff_advice(staff: list[Staff], today: date | None) -> list[Tip]:
    staff = [s for s in staff if not s.is_manager]
    if not staff:
        return [Tip("High", "Data", "No staff loaded",
                    "Staff advice needs a staff table. See the Data tab.")]
    tips = _job_tips(staff) if any(s.job for s in staff) else _fit_tips(staff)
    training = {area: ranked for area, ranked in coaching_table(staff).items() if ranked}
    for area, ranked in training.items():
        if ranked[0][0] < 12:
            tips.append(Tip("Medium", "Coaching", f"Weak training area: {area}",
                            f"Your best option is {ranked[0][1].name} at "
                            f"{ranked[0][0]:.1f}/20."))
    for name, n in Counter(ranked[0][1].name for ranked in training.values()).items():
        if n >= 4:
            tips.append(Tip("Low", "Coaching", f"You rely heavily on {name}",
                            f"Best coach in {n} of {len(training)} training areas. Sharing "
                            "the load across more coaches keeps workloads down."))
    if today:
        ending = [s for s in staff if s.expiry and 0 <= _months(s.expiry, today) <= 12]
        if ending:
            tips.append(Tip("Medium", "Contracts", "Staff contracts ending within a year",
                            _names(f"{s.name} ({s.expiry:%d %b %Y})" for s in ending)))
    return _sorted(tips)


def _sorted(tips: list[Tip]) -> list[Tip]:
    return sorted(tips, key=lambda t: ["High", "Medium", "Low"].index(t.priority))
