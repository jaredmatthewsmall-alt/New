"""The desktop window."""
from __future__ import annotations

import queue
import tempfile
import threading
import tkinter as tk
from datetime import date
from pathlib import Path
from tkinter import filedialog, messagebox, ttk

from . import advice, data, demo, policy, save

COLOURS = {"High": "#b3261e", "Medium": "#8a5a00", "Low": "#2f6b3a"}


def saves_folder() -> Path:
    base = Path.home() / "Documents" / "Sports Interactive" / "Football Manager 26"
    return next((p for p in (base / "games", base) if p.is_dir()), Path.home())


class App(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("FM Advisor")
        self.geometry("1100x720")
        self.minsize(820, 520)
        self.players: list[data.Player] = []
        self.staff: list[data.Staff] = []
        self.coverage: dict[str, str] = {}
        self.policy = policy.load()
        self.nation_names = policy.load_names()
        self.keep_names = True  # False for the demo's invented codes
        self.messages: queue.Queue = queue.Queue()
        self.formation = tk.StringVar(value="4-2-3-1")
        self.today = tk.StringVar()
        self.hidden = tk.BooleanVar()
        self.status = tk.StringVar(value="Open a save, or try the demo club.")
        self._build()

    def _build(self):
        bar = ttk.Frame(self, padding=8)
        bar.pack(fill="x")
        self.buttons = [
            ttk.Button(bar, text="Open FM save...", command=self.open_save),
            ttk.Button(bar, text="Import CSV...", command=self.open_csv),
            ttk.Button(bar, text="Demo", width=6, command=self.open_demo)]
        for b in self.buttons:
            b.pack(side="left", padx=(0, 6))
        ttk.Label(bar, text="Formation").pack(side="left", padx=(12, 4))
        box = ttk.Combobox(bar, textvariable=self.formation, state="readonly", width=14,
                           values=list(advice.FORMATIONS))
        box.pack(side="left")
        box.bind("<<ComboboxSelected>>", lambda e: self.refresh())
        ttk.Label(bar, text="In-game date").pack(side="left", padx=(12, 4))
        entry = ttk.Entry(bar, textvariable=self.today, width=12)
        entry.pack(side="left")
        entry.bind("<Return>", lambda e: self.refresh())
        entry.bind("<FocusOut>", lambda e: self.refresh())
        ttk.Checkbutton(bar, text="Show potential (spoilers)", variable=self.hidden,
                        command=self.refresh).pack(side="left", padx=12)

        ttk.Label(self, textvariable=self.status, padding=(8, 4)).pack(side="bottom", fill="x")
        self.progress = ttk.Progressbar(self, mode="indeterminate")

        tabs = ttk.Notebook(self)
        tabs.pack(fill="both", expand=True, padx=8)
        cols = [("Priority", 80), ("Area", 110), ("Advice", 290), ("Why", 560)]
        self.squad_tips = self._table(tabs, "Squad advice", cols)
        self.staff_tips = self._table(tabs, "Staff advice", cols)
        self.xi = self._table(tabs, "Best XI", [("Position", 80), ("Player", 260), ("Age", 60),
                                                ("Score /20", 90)])
        self.coaching = self._table(tabs, "Best staff", [("Training area or role", 220), ("Best", 260),
                                                      ("Second", 260), ("Third", 260)])
        self.policy_tips = self._table(tabs, "Club policy", cols)
        self._nation_bar(self.policy_tips)
        frame = ttk.Frame(tabs)
        tabs.add(frame, text="Data")
        self.report = tk.Text(frame, wrap="word", state="disabled", padx=8, pady=8)
        scroll = ttk.Scrollbar(frame, command=self.report.yview)
        self.report.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right", fill="y")
        self.report.pack(fill="both", expand=True)

    def _table(self, tabs, title, columns):
        frame = ttk.Frame(tabs)
        tabs.add(frame, text=title)
        tree = ttk.Treeview(frame, columns=[c for c, _ in columns], show="headings")
        for name, width in columns:
            tree.heading(name, text=name, anchor="w")
            tree.column(name, width=width, anchor="w", stretch=name in ("Why", "Player"))
        for name, colour in COLOURS.items():
            tree.tag_configure(name, foreground=colour)
        scroll = ttk.Scrollbar(frame, command=tree.yview)
        tree.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right", fill="y")
        tree.pack(side="top", fill="both", expand=True)
        if "Why" in tree["columns"]:
            # Rows are one line high, so show the selected row in full underneath.
            full = ttk.Label(frame, padding=8, wraplength=1000, text="Select a row to read it in full.")
            full.pack(side="bottom", fill="x", before=tree)
            tree.bind("<<TreeviewSelect>>", lambda e: full.configure(
                text="\n".join(tree.item(tree.selection()[0], "values")[2:])
                if tree.selection() else ""))
        return tree

    def _nation_bar(self, tree):
        bar = ttk.Frame(tree.master, padding=8)
        bar.pack(side="bottom", fill="x", before=tree)
        ttk.Label(bar, text="Foreign players").pack(side="left")
        self.nation_box = ttk.Combobox(bar, state="readonly", width=60)
        self.nation_box.pack(side="left", padx=6)
        self.nation_box.bind("<<ComboboxSelected>>", lambda e: self._show_nation())
        ttk.Label(bar, text="are from").pack(side="left")
        self.nation_name = ttk.Combobox(bar, width=18, values=[
            n for s in self.policy["slots"] for n in s["nations"]])
        self.nation_name.pack(side="left", padx=6)
        ttk.Button(bar, text="Save", command=self.name_nation).pack(side="left")
        self.nation_codes: list[str] = []

    def _show_nation(self):
        i = self.nation_box.current()
        self.nation_name.set(self.nation_names.get(self.nation_codes[i], "") if i >= 0 else "")

    def name_nation(self):
        i, name = self.nation_box.current(), self.nation_name.get().strip()
        if i < 0 or not name:
            return
        self.nation_names[self.nation_codes[i]] = name
        # Codes without the "db" prefix only mean something in this one save.
        if self.keep_names:
            try:
                policy.save_names({k: v for k, v in self.nation_names.items()
                                   if k.startswith("db")})
            except OSError as e:
                messagebox.showerror("FM Advisor", f"Could not remember the country: {e}")
        self.refresh()

    def _fill_nations(self):
        groups: dict[str, list[str]] = {}
        for p in policy.foreigners(self.players):
            groups.setdefault(p.nation, []).append(p.name)
        # Countries that still need a name come first.
        self.nation_codes = sorted(groups, key=lambda c: c in self.nation_names)
        self.nation_box["values"] = [
            f"{self.nation_names.get(c, 'Unnamed')}: {', '.join(groups[c])}"
            for c in self.nation_codes]
        if groups:
            self.nation_box.current(0)
        else:
            self.nation_box.set("")
        self._show_nation()

    # Loading

    def open_save(self):
        path = filedialog.askopenfilename(title="Open a Football Manager 26 save",
                                          initialdir=saves_folder(),
                                          filetypes=[("Football Manager save", "*.fm")])
        if path:
            self.read_save(path)

    def read_save(self, path):
        for b in self.buttons:
            b.configure(state="disabled")
        self.progress.pack(side="bottom", fill="x", padx=8)
        self.progress.start()

        def work():
            try:
                with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
                    out = save.export(path, tmp, lambda t: self.messages.put(("status", t)))
                    players, pc = data.load(out.players, "players")
                    if out.injuries:
                        data.add_injuries(players, out.injuries, out.game_date)
                    if out.nations:
                        data.stable_nations(players, out.nations)
                    staff, sc = data.load(out.staff, "staff") if out.staff else ([], None)
                self.messages.put(("done", (Path(path).name, out, players, pc, staff, sc)))
            except Exception as e:  # shown to the user; the window must stay usable
                self.messages.put(("error", str(e) or repr(e)))

        threading.Thread(target=work, daemon=True).start()
        self.after(100, self._poll)

    def _poll(self):
        while not self.messages.empty():
            kind, value = self.messages.get()
            if kind == "status":
                self.status.set(value)
                continue
            self.progress.stop()
            self.progress.pack_forget()
            for b in self.buttons:
                b.configure(state="normal")
            if kind == "error":
                self.status.set("The save could not be read.")
                messagebox.showerror("FM Advisor", value)
            else:
                self._save_loaded(*value)
            return
        self.after(100, self._poll)

    def _save_loaded(self, name, out, players, pc, staff, sc):
        self.coverage = {"players": pc.text()}
        note = ""
        if sc:
            self.coverage["staff"] = sc.text()
        else:
            note = " Staff could not be read; see the Data tab."
        if out.notes:
            self.coverage["notes"] = "SAVE READER MESSAGES\n\n" + out.notes
        self.players, self.staff = players, staff
        self.nation_names, self.keep_names = policy.load_names(), True
        self.today.set(out.game_date.isoformat() if out.game_date else "")
        if not out.game_date:
            note += " Enter the in-game date for contract advice; injuries could not be checked."
        self.status.set(f"{name}: {len(players)} players, {len(staff)} staff.{note}")
        self.refresh()

    def open_csv(self):
        for kind in ("players", "staff"):
            path = filedialog.askopenfilename(
                title=f"Choose your {kind} CSV (Cancel to skip)",
                filetypes=[("CSV file", "*.csv"), ("All files", "*.*")])
            if not path:
                continue
            try:
                rows, coverage = data.load(path, kind)
            except (OSError, ValueError) as e:
                messagebox.showerror("FM Advisor", str(e))
                continue
            setattr(self, kind, rows)
            self.coverage[kind] = coverage.text()
            if kind == "players":
                self.nation_names, self.keep_names = policy.load_names(), True
        self.status.set(f"{len(self.players)} players, {len(self.staff)} staff.")
        self.refresh()

    def open_demo(self):
        with tempfile.TemporaryDirectory() as tmp:
            *tables, injuries = demo.write(tmp)
            for kind, path in zip(("players", "staff"), tables):
                rows, coverage = data.load(path, kind)
                setattr(self, kind, rows)
                self.coverage[kind] = coverage.text()
            data.add_injuries(self.players, injuries, demo.TODAY)
        self.today.set(demo.TODAY.isoformat())
        self.nation_names, self.keep_names = dict(demo.NATIONS), False
        self.status.set("Demo club (invented data).")
        self.refresh()

    # Display

    def refresh(self):
        text = self.today.get().strip()
        today: date | None = data.parse_date(text)
        if text and not today:
            self.status.set("The in-game date should look like 2026-01-10.")

        def fill(tree, rows, tag=False):
            tree.delete(*tree.get_children())
            for row in rows:
                tree.insert("", "end", values=row, tags=(row[0],) if tag else ())

        def tips(items):
            return [(t.priority, t.area, t.title, t.detail) for t in items]

        fill(self.squad_tips, tips(advice.squad_advice(
            self.players, self.formation.get(), today, self.hidden.get())), True)
        fill(self.staff_tips, tips(advice.staff_advice(self.staff, today)), True)
        fill(self.policy_tips, tips(policy.check(
            self.policy, self.players, self.nation_names, today)), True)
        self._fill_nations()
        fill(self.xi, [(pos, p.name if p else "nobody available", p.age or "" if p else "",
                        f"{r:.1f}" if r is not None else "")
                       for pos, p, r in advice.best_eleven(self.players, self.formation.get())])
        fill(self.coaching, [
            [area] + [f"{s.name} ({r:.1f})" for r, s in ranked] + ["-"] * (3 - len(ranked))
            for area, ranked in [*advice.coaching_table(self.staff).items(),
                                 *advice.role_table(self.staff).items()]])
        self.report.configure(state="normal")
        self.report.delete("1.0", "end")
        self.report.insert("1.0", "\n\n\n".join(self.coverage.values()))
        self.report.configure(state="disabled")


def main():
    App().mainloop()
