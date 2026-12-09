# Copyright (c) 2023-2026 Orange. All rights reserved.
# This software is distributed under the BSD 3-Clause-clear License, the text of which is available
# at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

"""Extract master phase durations and global slave phase spans from memory logs."""

import argparse
from collections import Counter, defaultdict
import csv
from dataclasses import dataclass, field
import math
import os
from pathlib import Path
import re
from typing import Optional
import warnings

import pandas as pd

if __package__:
    from . import utils
else:
    import utils


MASTER_METHODS = (
    "ComputeResourceRequirements",
    "MasterInitialize",
    "MasterFinalize",
)
SLAVE_METHODS = ("SlaveInitialize", "SlaveProcess", "SlaveFinalize")
METHODS = MASTER_METHODS + SLAVE_METHODS
COLUMNS = ("TaskId", "Task", "TaskName", "Occurrence", "Start", "Run") + METHODS
_RUN_PATTERN = re.compile(r"Task (.+) Run (Begin|End)")
_METHOD_PATTERN = re.compile(
    r"Task (.+) \.(" + "|".join(METHODS) + r")(?: ([0-9]+))? (Begin|End)"
)


def _warn(path, line, task, method, reason):
    """Report an invalid measurement with its source location and task context."""
    warnings.warn(
        f"{path}:{line}: task {task!r}, {method}: {reason}",
        UserWarning,
        stacklevel=2,
    )


@dataclass
class _Phase:
    """Track matched call extremes, pending Begin markers, and invalidity."""

    first: Optional[float] = None
    last: Optional[float] = None
    invalid: bool = False
    pending: dict = field(default_factory=dict)

    def merge(self, other):
        """Extend the global envelope and propagate invalidity from a contribution."""
        self.invalid |= other.invalid
        if other.first is not None:
            self.first = (
                other.first if self.first is None else min(self.first, other.first)
            )
            self.last = other.last if self.last is None else max(self.last, other.last)

    def duration(self):
        """Return the envelope duration, or N/A if absent or inconsistent."""
        if self.invalid or self.first is None:
            return "N/A"
        return self.last - self.first


@dataclass
class _Task:
    """Hold one process-local Run occurrence and its observed method phases."""

    name: str
    occurrence: int
    start: Optional[float]
    line: int
    end: Optional[float] = None
    has_begin: bool = True
    invalid_run: bool = False
    phases: dict = field(default_factory=dict)

    @property
    def label(self):
        """Return the task name suffixed with its process-local occurrence number."""
        return f"{self.name}_{self.occurrence}"

    @property
    def complete(self):
        """Check that the Run has valid, chronologically ordered boundaries."""
        return (
            self.has_begin
            and not self.invalid_run
            and self.start is not None
            and self.end is not None
            and self.end >= self.start
        )

    def observe(self, path, line, method, call, boundary, time):
        """Match a method event by call index and retain valid interval extremes."""
        phase = self.phases.setdefault(method, _Phase())

        def fail(reason):
            """Invalidate the current phase and explain the inconsistent event."""
            phase.invalid = True
            _warn(path, line, self.label, method, reason)

        if time is None:
            phase.invalid = True
        if boundary == "Begin":
            if call in phase.pending:
                fail("duplicate Begin")
            if method in MASTER_METHODS and (phase.first is not None or phase.pending):
                fail("multiple master method calls")
            phase.pending[call] = time
        elif call not in phase.pending:
            fail(f"End without matching Begin (call {call})")
        else:
            begin = phase.pending.pop(call)
            if begin is not None and time is not None:
                if time < begin:
                    fail("End precedes Begin")
                else:
                    phase.merge(_Phase(first=begin, last=time))

    def finish(self, path, line):
        """Validate Run containment and flag method calls with missing End markers."""
        if not self.complete:
            self.invalid_run = True
            _warn(path, line, self.label, "Run", "missing or invalid Run boundaries")
        for method, phase in self.phases.items():
            if phase.pending:
                phase.invalid = True
                _warn(path, line, self.label, method, "Begin without matching End")
                phase.pending.clear()
            if phase.first is not None and (
                self.start is None
                or phase.first < self.start
                or (self.end is not None and phase.last > self.end)
            ):
                phase.invalid = True
                _warn(path, line, self.label, method, "method outside Run boundaries")


def _process_logs(file_name):
    """List the master and workers in rank order, warning about intermediate gaps."""
    master = Path(file_name)
    pattern = re.compile(
        re.escape(master.stem) + r"_([1-9][0-9]*)" + re.escape(master.suffix)
    )
    workers = sorted(
        (int(match[1]), path)
        for path in master.parent.iterdir()
        if (match := pattern.fullmatch(path.name)) and path.is_file()
    )
    previous = 0
    for rank, path in workers:
        if rank > previous + 1:
            missing = (
                str(previous + 1)
                if rank == previous + 2
                else f"{previous + 1}-{rank - 1}"
            )
            warnings.warn(
                f"{master}: missing process log ranks {missing}; "
                "results cover available logs only",
                UserWarning,
                stacklevel=2,
            )
        previous = rank
    return [(0, master)] + workers


def _read_tasks(path, rank):
    """Stream process-local task summaries, including invalid orphan-event records.

    Worker master-method events are ignored. Occurrences are counted locally;
    association with master occurrences is performed separately using Run overlap.
    """
    counts = Counter()
    active = None
    line = 1
    with path.open(encoding="utf-8", newline="") as source:
        reader = csv.reader(source, delimiter="\t")
        header = next(reader, [])
        if "Time" not in header or "Label" not in header:
            raise ValueError(f"{path}: required columns Time and Label are missing")
        time_column, label_column = header.index("Time"), header.index("Label")
        for row in reader:
            line = reader.line_num
            if len(row) <= label_column:
                raise ValueError(f"{path}:{line}: missing Label field")
            label = row[label_column]
            run = _RUN_PATTERN.fullmatch(label)
            method_match = None if run else _METHOD_PATTERN.fullmatch(label)
            if run:
                name, boundary = run.groups()
                method, call = "Run", None
            elif method_match:
                name, method, call, boundary = method_match.groups()
                if rank and method in MASTER_METHODS:
                    continue
            else:
                continue
            time = None
            try:
                time = float(row[time_column].replace(",", "."))
                if not math.isfinite(time):
                    time = None
            except (ValueError, IndexError):
                pass
            if time is None:
                _warn(path, line, name, method, "invalid timestamp")
            if method == "Run" and boundary == "Begin":
                if active is not None:
                    active.finish(path, line)
                    yield active
                counts[name] += 1
                active = _Task(name, counts[name], time, line)
            elif active is None or active.name != name:
                _warn(path, line, name, method, "event outside matching Run")
                orphan = _Task(name, 0, None, line, has_begin=False, invalid_run=True)
                affected = (
                    (method,)
                    if method != "Run"
                    else (METHODS if rank == 0 else SLAVE_METHODS)
                )
                orphan.phases = {key: _Phase(invalid=True) for key in affected}
                if active is not None and method in active.phases:
                    active.phases[method].invalid = True
                yield orphan
            elif method == "Run":
                active.end = time
                active.finish(path, line)
                yield active
                active = None
            else:
                active.observe(path, line, method, call, boundary, time)
        if active is not None:
            active.finish(path, line)
            yield active


def _merge_worker(task, path, by_name, assigned):
    """Merge slave phases into the unique overlapping same-name master occurrence.

    Track assignments per worker to detect duplicate Runs. Uncertain attribution
    invalidates affected spans instead of silently omitting potential extremes.
    """
    same_name = by_name.get(task.name, [])
    candidates = []
    if task.complete:
        for master in same_name:
            if master.complete:
                if min(master.end, task.end) > max(master.start, task.start):
                    candidates.append(master)
            elif master.start is None or task.end > master.start:
                candidates.append(master)
    observed = {method for method in task.phases if method in SLAVE_METHODS}
    if not task.complete or len(candidates) != 1 or not candidates[0].complete:
        _warn(
            path,
            task.line,
            task.label,
            "Run",
            "no unique complete master occurrence; affected slave spans are N/A",
        )
        for master in candidates or same_name:
            for method in observed or SLAVE_METHODS:
                master.phases.setdefault(method, _Phase()).invalid = True
        return
    master = candidates[0]
    key = (master.name, master.occurrence)
    if key in assigned:
        _warn(path, task.line, master.label, "Run", "duplicate worker occurrence")
        for method in observed | assigned[key]:
            master.phases.setdefault(method, _Phase()).invalid = True
    assigned.setdefault(key, set()).update(observed)
    for method in observed:
        master.phases.setdefault(method, _Phase()).merge(task.phases[method])


def collect_task_method_times(file_name):
    """Return one row per master occurrence, without writing any files.

    Master phases use master-log intervals. Slave phases use the earliest Begin
    and latest End across participating processes, assuming aligned time axes.
    Unavailable or inconsistent timings are the string "N/A", with warnings for
    inconsistent events and uncertain worker attribution.
    """
    logs = _process_logs(file_name)
    tasks = []
    by_name = defaultdict(list)
    orphans = defaultdict(set)
    for task in _read_tasks(logs[0][1], 0):
        if task.has_begin:
            tasks.append(task)
            by_name[task.name].append(task)
        else:
            orphans[task.name].update(task.phases)
    if not tasks:
        raise ValueError(f"{file_name}: no master task Run Begin markers")
    for name, methods in orphans.items():
        for task in by_name[name]:
            for method in methods:
                task.phases.setdefault(method, _Phase()).invalid = True
    for rank, path in logs[1:]:
        assigned = {}
        for task in _read_tasks(path, rank):
            _merge_worker(task, path, by_name, assigned)
    records = []
    for task_id, task in enumerate(tasks, 1):
        record = {
            "TaskId": task_id,
            "Task": task.label,
            "TaskName": task.name,
            "Occurrence": task.occurrence,
            "Start": task.start if task.start is not None else "N/A",
            "Run": task.end - task.start if task.complete else "N/A",
        }
        record.update(
            (method, task.phases.get(method, _Phase()).duration()) for method in METHODS
        )
        records.append(record)
    return pd.DataFrame(records, columns=COLUMNS)


def compute_and_write_task_method_times(file_name, suffix=None):
    """Extract timings and write a tab-separated, decimal-comma CSV summary."""
    data = collect_task_method_times(file_name)
    output = utils.append_suffix_before_extension(
        os.path.splitext(file_name)[0] + ".TaskMethodTimes.csv", suffix
    )
    with open(output, "w", encoding="utf-8", newline="") as destination:
        writer = csv.writer(destination, delimiter=utils.CSV_FIELD_SEPARATOR)
        writer.writerow(data.columns)
        for row in data.itertuples(index=False, name=None):
            writer.writerow(utils.format_csv_value(value) for value in row)
    print(os.path.abspath(output))
    return output


def main():
    """Run the CSV exporter from the CLI and report fatal input or output errors."""
    parser = argparse.ArgumentParser(description=__doc__)
    utils.add_memory_log_argument(parser)
    utils.add_output_suffix_argument(parser)
    args = utils.parse_memory_log_args(parser)
    try:
        compute_and_write_task_method_times(args.memory_log, args.suffix)
    except (OSError, ValueError, csv.Error) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
