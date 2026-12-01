# Copyright (c) 2023-2026 Orange. All rights reserved.
# This software is distributed under the BSD 3-Clause-clear License, the text of which is available
# at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

import argparse
import os
import re
import pandas as pd
import plotly.io as pio
import utils

"""
Aggregation  of the memory stats log produced by the Khiops tool

It takes log file as input and aggregate I/O time.
"""


def extract_driver_method(label):
    """Extract driver type, method Name, and Start/End"""
    driver_type = ""
    method_name = ""
    start_end = ""
    if label.find("driver") == 0:
        offset_s = label.find("[")
        offset_e = label.find("]")
        offset_be = label.find("Begin")
        if offset_be == -1:
            offset_be = label.find("End")
        assert offset_be != -1
        driver_type = label[offset_s + 1 : offset_e]
        method_name = label[offset_e + 2 : offset_be - 1]
        start_end = label[offset_be:]

        # Rename driver type in a more concise way
        schemes = ("hdfs", "ansi", "s3")
        for scheme in schemes:
            if driver_type.lower().find(scheme) != -1:
                driver_type = scheme
                break
    return driver_type, method_name, start_end


def collect_stat_io(file_name):
    """Collect I/O stats and associate each call with its active task."""
    stats = []
    inter_task_name = "Inter task"

    # Defines offset collected stats per task
    (
        ID,
        SLAVES,
        START,
        TIME,
        PROCESS_NB,
        READ_TIME,
        WRITE_TIME,
        READ,
        WRITE,
        ALLOC,
        GRANTED,
        NAME,
    ) = (
        0,
        1,
        2,
        3,
        4,
        5,
        6,
        7,
        8,
        9,
        10,
        11,
    )  # Keys for tuple fields in annotation families

    # Count number of process, based on existing file with slave extensions
    process_number = utils.get_process_number(file_name)

    # Analyse stat files for all processes to collect stats per task (and per inter-task the master)
    for process_id in range(process_number):
        process_file_name = utils.build_process_filename(file_name, process_id)

        # Read data file
        data = pd.read_csv(process_file_name, delimiter="\t")

        data_time = data["Time"]
        data_label = data["Label"]
        stats_size = len(data_time)
        start_time = 0
        task_name = inter_task_name
        start_task_name = inter_task_name
        for i in range(stats_size):
            label = data_label[i]

            if isinstance(label, str):
                if label.startswith("Task ") and " Run Begin" in label:
                    task_name = utils.extract_task_name(label)
                elif label.startswith("Task ") and " Run End" in label:
                    task_name = inter_task_name

            if isinstance(label, str) and label.find("driver") == 0:
                driver_type, method_name, start_or_end = extract_driver_method(label)
                if start_or_end == "Begin":
                    assert start_time == 0
                    start_time = data_time[i]
                    start_task_name = task_name

                if start_or_end == "End":
                    duration = data_time[i] - start_time
                    start_time = 0
                    stats.append(
                        [
                            str(process_id),
                            start_task_name,
                            driver_type,
                            method_name,
                            duration,
                        ]
                    )
    return pd.DataFrame(stats, columns=("rank", "task", "driver", "method", "time"))


def compute_aggregates(file_name):
    """Load data from files
    ----------

    Parameters
    ----------
    file_name: str
        name of the input memory stat log file, without suffix for the master process and
        with a suffix '_<processId>' per slave process

    Returns
    ----------
    5 DataFrames :

        - all statistics
        - statitstics grouped by method
        - statitstics grouped by method and driver
        - statitstics grouped by rank, method and driver
        - statistics grouped by task, method and driver
    """
    # Loading data
    df_stats = collect_stat_io(file_name)

    if df_stats.empty:
        raise Exception("no I/O statistics to collect")
    else:
        # Aggregation by ProcessId method and driver
        df_groupby_rank = df_stats.groupby(["rank", "method", "driver"]).agg(
            min=("time", "min"),
            max=("time", "max"),
            mean=("time", "mean"),
            median=("time", "median"),
            stddev=("time", "std"),
            sum=("time", "sum"),
            count=("time", "count"),
        )

        # Aggregation by method and driver
        df_groupby_driver = df_stats.groupby(["method", "driver"]).agg(
            min=("time", "min"),
            max=("time", "max"),
            mean=("time", "mean"),
            median=("time", "median"),
            stddev=("time", "std"),
            sum=("time", "sum"),
            count=("time", "count"),
        )

        # Aggregation by method
        df_groupby_method = df_stats.groupby(["method"]).agg(
            min=("time", "min"),
            max=("time", "max"),
            mean=("time", "mean"),
            median=("time", "median"),
            stddev=("time", "std"),
            sum=("time", "sum"),
            count=("time", "count"),
        )

        # Aggregation by task, method and driver
        df_groupby_task = df_stats.groupby(["task", "method", "driver"]).agg(
            min=("time", "min"),
            max=("time", "max"),
            mean=("time", "mean"),
            median=("time", "median"),
            stddev=("time", "std"),
            sum=("time", "sum"),
            count=("time", "count"),
        )

        df_groupby_rank = df_groupby_rank.sort_values(by=["driver", "method"])
        df_groupby_driver = df_groupby_driver.sort_values(by=["driver", "method"])
        df_groupby_method = df_groupby_method.sort_values(by=["method"])
        df_groupby_task = df_groupby_task.sort_values(by=["task", "driver", "method"])

        return (
            df_stats,
            df_groupby_method,
            df_groupby_driver,
            df_groupby_rank,
            df_groupby_task,
        )


def compute_and_write_aggregates(memory_log_file_name, raise_errors=False, suffix=None):
    """Write raw I/O data and aggregate tables to separate CSV files.

    The output files are:
    - '.all_stats.csv': all statistics
    - '.aggregate_stats_group_by_method.csv': statistics grouped by method
    - '.aggregate_stats_group_by_driver.csv': statistics grouped by method and driver
    - '.aggregate_stats_group_by_rank.csv': statistics grouped by rank, method and driver
    - '.aggregate_stats_group_by_task.csv': statistics grouped by task, method and driver

    Parameters
    ----------
    memory_log_file_name: str
        The name of the input memory stat log file, without suffix for the master process and
        with a suffix '_<processId>' per slave process
    raise_errors: bool
        Propagate collection errors instead of printing them.
    suffix: str, optional
        Suffix appended before each generated CSV extension.

    """

    # Compute all aggregates
    try:
        (
            df_stats,
            df_groupby_method,
            df_groupby_driver,
            df_groupby_rank,
            df_groupby_task,
        ) = compute_aggregates(memory_log_file_name)
    except Exception as error:
        if raise_errors:
            raise
        print("Error in IO analysis of log file " + memory_log_file_name + ":", error)
        return

    dir_name = os.path.dirname(memory_log_file_name)
    file_name = os.path.splitext(os.path.basename(memory_log_file_name))[0]
    statistics = (
        (df_stats, "all_stats"),
        (df_groupby_method, "aggregate_stats_group_by_method"),
        (df_groupby_driver, "aggregate_stats_group_by_driver"),
        (df_groupby_rank, "aggregate_stats_group_by_rank"),
        (df_groupby_task, "aggregate_stats_group_by_task"),
    )
    for data, table_suffix in statistics:
        stats_file_name = file_name + "." + table_suffix + ".csv"
        stats_file_name = utils.append_suffix_before_extension(stats_file_name, suffix)
        output_path = os.path.abspath(os.path.join(dir_name, stats_file_name))
        print("Save statistics file " + output_path)
        data.to_csv(
            output_path,
            sep=utils.CSV_FIELD_SEPARATOR,
            decimal=utils.CSV_DECIMAL_SEPARATOR,
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Summarize Khiops I/O statistics.")
    utils.add_memory_log_argument(parser)
    utils.add_output_suffix_argument(parser)
    args = utils.parse_memory_log_args(parser)
    compute_and_write_aggregates(args.memory_log, raise_errors=True, suffix=args.suffix)
