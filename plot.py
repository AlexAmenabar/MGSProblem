
import sys
import re
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

from matplotlib.patches import Rectangle, Patch


# =============================================================
# Helpers
# =============================================================

def parse_gpu_ids(value):
    """
    Parse a GPU list and remove duplicates while preserving order.

    Supports both:
        0;1;2;1
        0,1,2,1

    Returns:
        [0, 1, 2]
    """

    if pd.isna(value):
        return []

    gpu_ids = [
        int(x.strip())
        for x in re.split(r"[;,]", str(value).strip().strip("[]"))
        if x.strip() != ""
    ]

    return list(dict.fromkeys(gpu_ids))


def read_allocations(filename):
    """Read and normalize an allocation CSV."""

    df = pd.read_csv(filename)

    df["job_id"] = pd.to_numeric(
        df["job_id"]
    ).astype(int)

    df["iteration"] = pd.to_numeric(
        df["iteration"]
    ).astype(int)

    df["start"] = pd.to_numeric(
        df["start"]
    )

    df["end"] = pd.to_numeric(
        df["end"]
    )

    df["gpu_ids"] = df["gpus"].apply(
        parse_gpu_ids
    )

    # Fix reversed start/end if necessary
    n_reversed = (
        df["end"] < df["start"]
    ).sum()

    n_valid = (
        df["end"] >= df["start"]
    ).sum()

    if n_reversed > n_valid:

        print(
            f"WARNING: start/end appear to be reversed "
            f"in {filename}."
        )

        old_start = df["start"].copy()

        df["start"] = df["end"]
        df["end"] = old_start

    return df


def merge_intervals(intervals):
    """Merge overlapping or adjacent time intervals."""

    intervals = sorted(intervals)

    merged = []

    for start, end in intervals:

        if not merged or start > merged[-1][1]:

            merged.append(
                [start, end]
            )

        else:

            merged[-1][1] = max(
                merged[-1][1],
                end
            )

    return merged


# =============================================================
# Main plotting function
# =============================================================

def plot_allocations(
    filename,
    reconf_filename,
    output="gpu_allocations.png",
    N_GPUS = 1
):

    # =========================================================
    # Read allocation CSV files
    # =========================================================

    df = read_allocations(filename)

    reconf_df = read_allocations(reconf_filename)

    # =========================================================
    # Determine GPUs
    # =========================================================

    # Include every GPU, even if it never executes a job
    gpu_ids = list(range(N_GPUS))

    R = len(gpu_ids)

    gpu_to_row = {
        gpu: r
        for r, gpu in enumerate(gpu_ids)
    }

    # =========================================================
    # Determine jobs
    # =========================================================

    jobs = sorted(
        set(df["job_id"].unique()) |
        set(reconf_df["job_id"].unique())
    )

    job_to_index = {
        job: i
        for i, job in enumerate(jobs)
    }

    # =========================================================
    # Makespan
    # =========================================================

    makespan = int(
        max(
            df["end"].max(),
            reconf_df["end"].max()
        )
    )

    margin = max(
        20,
        int(0.05 * makespan)
    )

    plot_end = makespan + margin

    print(f"Makespan: {makespan}")
    print(f"Plotting time range: 0 - {plot_end}")

    # =========================================================
    # Process reconfiguration allocations
    #
    # Each record directly represents a reconfiguration interval.
    #
    # Duplicate GPU IDs are removed before plotting.
    #
    # Store intervals by (job, GPU), so each reconfiguration
    # is plotted using the corresponding job color.
    # =========================================================

    reconf_intervals = {}

    job_reconf_intervals = {}

    n_reconfigurations = 0

    for _, row in reconf_df.iterrows():

        job = int(row["job_id"])

        start = int(row["start"])
        end = int(row["end"])

        if end <= start:
            continue

        # Clip to plotting range
        start = max(0, start)
        end = min(plot_end, end)

        if end <= start:
            continue

        # Unique GPU IDs
        gpus = set(row["gpu_ids"])

        if not gpus:
            continue

        n_reconfigurations += 1

        # Store the interval once per GPU.
        for gpu in gpus:

            if gpu not in gpu_to_row:
                continue

            key = (job, gpu)

            if key not in reconf_intervals:
                reconf_intervals[key] = []

            reconf_intervals[key].append(
                (start, end)
            )

        # Store the interval once per job for time calculation.
        if job not in job_reconf_intervals:
            job_reconf_intervals[job] = []

        job_reconf_intervals[job].append(
            (start, end)
        )

    # =========================================================
    # Merge intervals
    #
    # Avoid duplicated drawing and double-counting overlapping
    # reconfiguration intervals belonging to the same job.
    # =========================================================

    for key in reconf_intervals:

        reconf_intervals[key] = merge_intervals(
            reconf_intervals[key]
        )

    for job in job_reconf_intervals:

        job_reconf_intervals[job] = merge_intervals(
            job_reconf_intervals[job]
        )

    # =========================================================
    # Calculate reconfiguration time
    #
    # Aggregate time = sum of the reconfiguration time of
    # individual jobs.
    #
    # Wall-clock time = union of reconfiguration intervals
    # across all jobs.
    # =========================================================

    job_reconf_time = {}

    for job, intervals in job_reconf_intervals.items():

        job_reconf_time[job] = sum(
            end - start
            for start, end in intervals
        )

    total_reconf_time = sum(
        job_reconf_time.values()
    )

    all_reconf_intervals = [
        interval
        for intervals in job_reconf_intervals.values()
        for interval in intervals
    ]

    global_reconf_intervals = merge_intervals(
        all_reconf_intervals
    )

    wallclock_reconf_time = sum(
        end - start
        for start, end in global_reconf_intervals
    )

    print("\nReconfiguration statistics")
    print("--------------------------")

    print(
        f"Number of reconfigurations: {n_reconfigurations}"
    )

    for job in sorted(job_reconf_time):

        print(
            f"Job {job}: {job_reconf_time[job]} time units"
        )

    print(
        f"Aggregate reconfiguration time: "
        f"{total_reconf_time} time units"
    )

    print(
        f"Wall-clock reconfiguration time: "
        f"{wallclock_reconf_time} time units"
    )

    # =========================================================
    # Occupancy matrix
    #
    # -1 = idle
    #  0 = first job
    #  1 = second job
    # ...
    # =========================================================

    occupancy = -np.ones(
        (R, plot_end),
        dtype=int
    )

    # =========================================================
    # Fill occupancy matrix
    # =========================================================

    for _, row in df.iterrows():

        job = int(row["job_id"])

        start = int(row["start"])
        end = int(row["end"])

        if end <= start:
            continue

        start_plot = max(0, start)
        end_plot = min(plot_end, end)

        if start_plot >= end_plot:
            continue

        for gpu in row["gpu_ids"]:

            r = gpu_to_row[gpu]

            occupancy[
                r,
                start_plot:end_plot
            ] = job_to_index[job]

    # =========================================================
    # Plot
    # =========================================================

    fig, ax = plt.subplots(
        figsize=(16, 6)
    )

    im = ax.imshow(
        occupancy,
        aspect="auto",
        interpolation="none",
        extent=[
            0,
            plot_end,
            R - 0.5,
            -0.5
        ],
        cmap="viridis",
        vmin=-1,
        vmax=max(len(jobs) - 1, 0)
    )

    # =========================================================
    # Draw reconfiguration allocations
    #
    # Same color as the job, with diagonal hatching.
    # =========================================================

    for (job, gpu), intervals in reconf_intervals.items():

        r = gpu_to_row[gpu]

        job_color = im.cmap(
            im.norm(job_to_index[job])
        )

        for start, end in intervals:

            ax.add_patch(
                Rectangle(
                    (start, r - 0.5),
                    end - start,
                    1,
                    facecolor=job_color,
                    edgecolor="black",
                    hatch="////",
                    linewidth=0.5,
                    zorder=3
                )
            )

    # =========================================================
    # Axis labels
    # =========================================================

    ax.set_xlabel("Time step")
    ax.set_ylabel("GPU")

    ax.set_yticks(
        range(R)
    )

    ax.set_yticklabels(
        [
            f"GPU {gpu}"
            for gpu in gpu_ids
        ]
    )

    ax.set_title(
        f"GPU Allocation "
        f"(makespan = {makespan}, "
        f"aggregate reconfiguration time = {total_reconf_time})"
    )

    # =========================================================
    # Vertical grid lines
    # =========================================================

    number_of_ticks = 20

    ax.set_xticks(
        np.linspace(
            0,
            plot_end,
            number_of_ticks + 1
        )
    )

    ax.grid(
        axis="x",
        linestyle="--",
        alpha=0.4
    )

    # =========================================================
    # Add job / iteration labels
    # =========================================================

    for _, row in df.iterrows():

        job = int(row["job_id"])
        iteration = int(row["iteration"])

        start = int(row["start"])
        end = int(row["end"])

        if start >= plot_end or end <= start:
            continue

        end_plot = min(end, plot_end)

        visible_width = end_plot - start

        if visible_width < 3:
            continue

        for gpu in row["gpu_ids"]:

            r = gpu_to_row[gpu]

            ax.text(
                (start + end_plot) / 2,
                r,
                f"J{job}-I{iteration}",
                ha="center",
                va="center",
                fontsize=8,
                zorder=4
            )
    


    # =========================================================
    # Mark makespan
    # =========================================================

    ax.axvline(
        makespan,
        linestyle="--",
        linewidth=1.5
    )

    ax.text(
        makespan,
        R - 0.5,
        f"  makespan = {makespan}",
        rotation=90,
        va="bottom",
        ha="left"
    )

    # =========================================================
    # Legend
    # =========================================================

    if n_reconfigurations > 0:

        reconf_legend = Patch(
            facecolor="white",
            edgecolor="black",
            hatch="////",
            label="Reconfiguration"
        )

        ax.legend(
            handles=[reconf_legend],
            loc="upper right"
        )

    # =========================================================
    # Save
    # =========================================================

    plt.tight_layout()

    plt.savefig(
        output,
        dpi=300,
        bbox_inches="tight"
    )

    plt.close()

    print(f"\nFigure saved to: {output}")


# =============================================================
# Main
# =============================================================

if __name__ == "__main__":

    if len(sys.argv) < 4:

        print(
            "Usage: python plot.py "
            "allocations.csv reconfAllocation.csv [output.png]"
        )

        sys.exit(1)

    output = (
        sys.argv[3]
        if len(sys.argv) > 4
        else "gpu_allocations.png"
    )

    plot_allocations(
        sys.argv[1],
        sys.argv[2],
        output,
        int(sys.argv[4])
    )
