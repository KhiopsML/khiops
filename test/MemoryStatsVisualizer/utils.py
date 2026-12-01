# Copyright (c) 2023-2026 Orange. All rights reserved.
# This software is distributed under the BSD 3-Clause-clear License, the text of which is available
# at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

import os
import plotly.express as px

CSV_FIELD_SEPARATOR = "\t"
CSV_DECIMAL_SEPARATOR = ","


def build_process_filename(file_name, process_id):
    """Build process file: filename for master or with a suffix '_<processId>' per slave"""
    return (
        os.path.splitext(file_name)[0]
        + ("" if process_id == 0 else "_" + str(process_id))
        + os.path.splitext(file_name)[1]
    )


def extract_task_name(label):
    """Extract task name from a label containing 'Run Begin' or 'Run End'"""
    offset = label.find(" Run")
    task_name = label[len("Task ") : offset]
    return task_name


def format_csv_value(value):
    """Convert a summary value to text using the shared CSV decimal separator."""
    if isinstance(value, str):
        return value
    return str(value).replace(".", CSV_DECIMAL_SEPARATOR)


def append_suffix_before_extension(file_path, suffix):
    """Append a suffix to a file name immediately before its extension."""
    if suffix is None or suffix == "":
        return file_path

    suffix = str(suffix)
    if not suffix.startswith("_"):
        suffix = "_" + suffix
    root, extension = os.path.splitext(file_path)
    return root + suffix + extension


def add_output_suffix_argument(parser):
    """Add the optional suffix argument for generated CSV files."""
    parser.add_argument(
        "--suffix",
        help="suffix for generated CSV files (e.g. 116 adds _116 before .csv)",
    )


def get_process_number(file_name):
    """Count number of process, based on existing file with slave extensions"""

    process_number = 0
    while True:
        process_file_name = build_process_filename(file_name, process_number)
        if not os.path.isfile(process_file_name):
            break
        process_number += 1
    return process_number


def add_memory_log_argument(parser):
    """Add the master memory log file argument to a command-line parser."""
    parser.add_argument(
        "memory_log",
        help="master memory log file; numbered process logs must be alongside it",
    )


def parse_memory_log_args(parser):
    """Parse arguments and reject a missing master memory log."""
    args = parser.parse_args()
    if not os.path.isfile(args.memory_log):
        parser.error("memory log file does not exist: " + args.memory_log)
    return args


class ColorGenerator:
    """Utility class which returns a different color at each call
    ------------------
    There are two color types : 'Bold' and 'light'

    Note : There is a round robin to prevent 'out of range' error
    """

    color_light_index = 0
    color_bold_index = 0
    colors_bold = []
    colors_light = []

    def __init__(self):
        self.initialize()
        self.colors_bold = px.colors.qualitative.Vivid + px.colors.qualitative.Alphabet
        self.colors_light = px.colors.qualitative.Pastel2 + px.colors.qualitative.Vivid

    def initialize(self):
        """Initialize indexes, to get colors at the begining"""
        self.color_light_index = 0
        self.color_bold_index = 0

    def get_color_light(self):
        """Returns a light color"""
        if self.color_light_index >= len(self.colors_light):
            self.color_light_index = 0
        color = self.colors_light[self.color_light_index]
        self.color_light_index += 1
        return color

    def get_color_bold(self):
        """Returns a bold color"""
        if self.color_bold_index >= len(self.colors_bold):
            self.color_bold_index = 0
        color = self.colors_bold[self.color_bold_index]
        self.color_bold_index += 1
        return color


if __name__ == "__main__":
    g = ColorGenerator()
    for i in range(100):
        print(g.get_color_bold())
        print(g.get_color_light())
