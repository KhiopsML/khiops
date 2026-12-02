# Copyright (c) 2023-2026 Orange. All rights reserved.
# This software is distributed under the BSD 3-Clause-clear License, the text of which is available
# at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

"""Generates the release issue template from the release checklist."""

from pathlib import Path
import sys

START_MARKER = "<!-- release-issue-checklist:start -->"
END_MARKER = "<!-- release-issue-checklist:end -->"
REPOSITORY_URL = "https://github.com/KhiopsML/khiops"


def get_marked_content_bounds(text, start_marker, end_marker):
    """Returns the content bounds between a pair of unique markers."""
    if text.count(start_marker) != 1 or text.count(end_marker) != 1:
        raise ValueError(f"Expected exactly one {start_marker!r} and {end_marker!r}.")

    start = text.index(start_marker) + len(start_marker)
    end = text.index(end_marker)
    if start >= end:
        raise ValueError(
            f"Markers are missing or out of order: {start_marker!r}, {end_marker!r}."
        )

    return start, end


def extract_marked_content(text, start_marker, end_marker):
    """Extracts and trims the content between a pair of markers."""
    start, end = get_marked_content_bounds(text, start_marker, end_marker)
    return text[start:end].strip()


def replace_marked_content(text, start_marker, end_marker, replacement):
    """Replaces the content between a pair of markers."""
    start, end = get_marked_content_bounds(text, start_marker, end_marker)
    return f"{text[:start]}\n{replacement.strip()}\n{text[end:]}"


def make_issue_links_absolute(content):
    """Rewrites links that are relative to the release-process document."""
    replacements = (
        (
            "](#versioning)",
            f"]({REPOSITORY_URL}/blob/main/doc/development/release-process.md#versioning)",
            2,
        ),
        (
            "](#manual-testing-procedure)",
            "][manual-tests]",
            1,
        ),
        (
            "](../../packaging/common/khiops/WHATSNEW.txt)",
            f"]({REPOSITORY_URL}/blob/main/packaging/common/khiops/WHATSNEW.txt)",
            1,
        ),
    )

    for source, replacement, expected_count in replacements:
        actual_count = content.count(source)
        if actual_count != expected_count:
            raise ValueError(
                f"Expected {expected_count} occurrence(s) of {source!r}, found {actual_count}."
            )
        content = content.replace(source, replacement)

    return content


def main():
    """Generates the issue template and reports whether it changed."""
    repository_root = Path(__file__).resolve().parents[1]
    source_path = repository_root / "doc/development/release-process.md"
    template_path = repository_root / ".github/ISSUE_TEMPLATE/release-template.md"

    try:
        source = source_path.read_text(encoding="utf-8")
        template = template_path.read_text(encoding="utf-8")
        checklist = extract_marked_content(source, START_MARKER, END_MARKER)
        issue_checklist = make_issue_links_absolute(checklist)
        updated_template = replace_marked_content(
            template, START_MARKER, END_MARKER, issue_checklist
        )
    except (OSError, ValueError) as error:
        print(
            f"Could not generate the release issue template: {error}", file=sys.stderr
        )
        return 1

    if updated_template == template:
        return 0

    template_path.write_text(updated_template, encoding="utf-8")
    print(f"Updated {template_path.relative_to(repository_root)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
