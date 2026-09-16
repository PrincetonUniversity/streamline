#!/usr/bin/env python3
## @file
## Output stitching and plotting utility for streamline visualization workflows.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import argparse
from dataclasses import dataclass
import numpy as np
from mpl_toolkits.axes_grid1 import make_axes_locatable
from pathlib import Path
from typing import Any


VARIABLE_NAMES = ("density", "mom1", "mom2", "mom3", "energy")
REPO_ROOT = Path(__file__).resolve().parents[1]
LOCAL_SETTINGS = REPO_ROOT / "settings.mk"
DEFAULT_SETTINGS = LOCAL_SETTINGS if LOCAL_SETTINGS.exists() else REPO_ROOT / "inputs" / "sod.mk"


def _problem_title(problem: str) -> str:
    """Return a readable title for a problem-generator identifier."""
    return problem.replace("_", " ").title()


## In-memory representation of one stitched streamline output and its metadata.
@dataclass(frozen=True)
class StitchedOutput:
    ## Backing array or file-backed object holding the stitched conserved state.
    data: Any
    ## Active spatial dimensionality of the simulation.
    _ndim: int
    ## Number of conserved variables stored in the leading array axis.
    nvar: int
    ## Output step index stored in the HDF5 metadata.
    step: int
    ## Simulation time associated with the stitched output.
    time: float
    ## Problem-generator name recorded in the output metadata.
    problem: str
    ## Active cell counts per block in `(x1, x2, x3)` order.
    block_shape: tuple[int, int, int]
    ## Number of blocks present in `(x1, x2, x3)` order.
    block_counts: tuple[int, int, int]
    ## Global lower domain bounds in `(x1, x2, x3)` order.
    lower: tuple[float, float, float]
    ## Global upper domain bounds in `(x1, x2, x3)` order.
    upper: tuple[float, float, float]

    ## Return `self` so stitched outputs can be used as context managers.
    #  @return This stitched output instance.
    def __enter__(self) -> StitchedOutput:
        return self

    ## Return the active spatial dimensionality of the simulation.
    #  @return Number of active spatial dimensions.
    @property
    def ndim(self) -> int:
        return self._ndim

    ## Close the backing data object when it exposes a callable `close` method.
    #  @return `None`.
    def close(self) -> None:
        data = self.data
        close = getattr(data, "close", None)
        if callable(close):
            close()

    ## Close the backing data object and propagate any exception from the context body.
    #  @param exc_type Exception type raised inside the context, if any.
    #  @param exc_value Exception instance raised inside the context, if any.
    #  @param traceback Traceback associated with the raised exception, if any.
    #  @return `False` so context-manager exceptions are not suppressed.
    def __exit__(self, exc_type: Any, exc_value: Any, traceback: Any) -> bool:
        self.close()
        return False

    @property
    ## Return the active grid shape with trailing singleton axes omitted.
    #  @return Active domain shape ordered as `(x1,)`, `(x2, x1)`, or `(x3, x2, x1)`.
    def active_shape(self) -> tuple[int, ...]:
        if self.ndim == 1:
            return (self.data.shape[-1],)
        if self.ndim == 2:
            return (self.data.shape[-2], self.data.shape[-1])
        return (self.data.shape[-3], self.data.shape[-2], self.data.shape[-1])

    @property
    ## Return cell-centered coordinate arrays for each active spatial axis.
    #  @return Tuple of coordinate arrays ordered from `x1` to the highest active axis.
    def coordinates(self) -> tuple[np.ndarray, ...]:
        np = _require_numpy()
        axes = []
        shape = self.data.shape[-3:]
        for dim in range(self.ndim):
            count = shape[2 - dim]
            start = self.lower[dim]
            stop = self.upper[dim]
            dx = (stop - start) / count
            axes.append(start + (np.arange(count) + 0.5) * dx)
        return tuple(axes)


def _decode_attr(value: Any) -> Any:
    if isinstance(value, bytes):
        return value.decode("utf-8")
    return value


def _require_h5py() -> Any:
    try:
        import h5py  # type: ignore
    except ModuleNotFoundError as exc:
        raise ModuleNotFoundError("h5py is required to read streamline HDF5 outputs") from exc
    return h5py


def _require_numpy() -> Any:
    try:
        import numpy as np  # type: ignore
    except ModuleNotFoundError as exc:
        raise ModuleNotFoundError("numpy is required to stitch or plot streamline outputs") from exc
    return np


def _require_matplotlib() -> Any:
    try:
        import matplotlib.pyplot as plt  # type: ignore
    except ModuleNotFoundError as exc:
        raise ModuleNotFoundError("matplotlib is required to plot streamline outputs") from exc
    return plt


def _output_files(prefix: str | Path, output_index: int) -> list[Path]:
    prefix_path = Path(prefix)
    shared_path = prefix_path.parent / f"{prefix_path.name}_out{output_index:04d}.h5"
    if shared_path.exists():
        return [shared_path]
    pattern = f"{prefix_path.name}_rank*_out{output_index:04d}.h5"
    return sorted(prefix_path.parent.glob(pattern))


def _read_settings(path: Path = DEFAULT_SETTINGS) -> dict[str, int]:
    values: dict[str, int] = {}
    if not path.exists():
        return values
    for line in path.read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("#") or "=" not in stripped:
            continue
        key, value = (part.strip() for part in stripped.split("=", 1))
        if key.startswith("BLOCK_NX") or key == "STREAM_DIM":
            values[key] = int(value)
    return values


def _read_block(group: Any) -> tuple[tuple[int, int, int], tuple[float, float, float], tuple[float, float, float], Any]:
    np = _require_numpy()
    logical = (
        int(group.attrs["logical_i"]),
        int(group.attrs["logical_j"]),
        int(group.attrs["logical_k"]),
    )
    lower = (
        float(group.attrs["x1min"]),
        float(group.attrs["x2min"]),
        float(group.attrs["x3min"]),
    )
    upper = (
        float(group.attrs["x1max"]),
        float(group.attrs["x2max"]),
        float(group.attrs["x3max"]),
    )
    data = np.asarray(group["conserved"])
    return logical, lower, upper, data


def stitch_output(
    prefix: str | Path,
    output_index: int,
    *,
    block_shape: tuple[int, int, int] | None = None,
) -> StitchedOutput:
    h5py = _require_h5py()
    np = _require_numpy()
    files = _output_files(prefix, output_index)
    if not files:
        raise FileNotFoundError(
            f"no files matched {Path(prefix).name}_out{output_index:04d}.h5 "
            f"or {Path(prefix).name}_rank*_out{output_index:04d}.h5"
        )

    blocks: list[tuple[tuple[int, int, int], tuple[float, float, float], tuple[float, float, float], np.ndarray]] = []
    metadata: dict[str, Any] | None = None

    for path in files:
        with h5py.File(path, "r") as handle:
            current = {
                "ndim": int(handle.attrs["stream_dim"]),
                "nvar": int(handle.attrs["nvar"]),
                "step": int(handle.attrs["step"]),
                "time": float(handle.attrs["time"]),
                "problem": _decode_attr(handle.attrs["problem"]),
            }
            if metadata is None:
                metadata = current
            elif current != metadata:
                raise ValueError(f"inconsistent metadata in {path}")

            for name in handle["blocks"]:
                blocks.append(_read_block(handle["blocks"][name]))

    assert metadata is not None
    if not blocks:
        raise ValueError("no blocks found in HDF5 output")

    sample = blocks[0][3]
    if sample.ndim != 4:
        raise ValueError(f"expected conserved dataset with 4 dimensions, found {sample.shape}")

    if block_shape is None:
        settings = _read_settings()
        block_shape = (
            settings.get("BLOCK_NX1", sample.shape[-1]),
            settings.get("BLOCK_NX2", 1 if metadata["ndim"] < 2 else sample.shape[-2]),
            settings.get("BLOCK_NX3", 1 if metadata["ndim"] < 3 else sample.shape[-3]),
        )

    active_nx1, active_nx2, active_nx3 = block_shape
    total_nx1 = sample.shape[-1]
    total_nx2 = sample.shape[-2]
    total_nx3 = sample.shape[-3]
    if metadata["ndim"] == 1:
        active_nx2 = 1
        active_nx3 = 1
    elif metadata["ndim"] == 2:
        active_nx3 = 1

    ghost_x1 = (total_nx1 - active_nx1) // 2
    ghost_x2 = (total_nx2 - active_nx2) // 2
    ghost_x3 = (total_nx3 - active_nx3) // 2
    if (
        active_nx1 <= 0
        or active_nx2 <= 0
        or active_nx3 <= 0
        or total_nx1 != active_nx1 + 2 * ghost_x1
        or total_nx2 != active_nx2 + 2 * ghost_x2
        or total_nx3 != active_nx3 + 2 * ghost_x3
    ):
        raise ValueError(
            "block_shape does not match the conserved dataset shape; pass the active block "
            "extents for the build that generated these files"
        )

    logical_max = np.max(np.asarray([block[0] for block in blocks]), axis=0)
    block_counts = tuple(int(value) + 1 for value in logical_max)
    global_shape = (
        metadata["nvar"],
        block_counts[2] * active_nx3,
        block_counts[1] * active_nx2,
        block_counts[0] * active_nx1,
    )
    stitched = np.empty(global_shape, dtype=sample.dtype)

    lower = [np.inf, np.inf, np.inf]
    upper = [-np.inf, -np.inf, -np.inf]
    seen: set[tuple[int, int, int]] = set()

    for logical, block_lower, block_upper, data in blocks:
        if logical in seen:
            raise ValueError(f"duplicate block at logical index {logical}")
        seen.add(logical)

        active = data[
            :,
            ghost_x3 : ghost_x3 + active_nx3,
            ghost_x2 : ghost_x2 + active_nx2,
            ghost_x1 : ghost_x1 + active_nx1,
        ]
        i0 = logical[0] * active_nx1
        j0 = logical[1] * active_nx2
        k0 = logical[2] * active_nx3
        stitched[:, k0 : k0 + active_nx3, j0 : j0 + active_nx2, i0 : i0 + active_nx1] = active

        for dim in range(3):
            lower[dim] = min(lower[dim], block_lower[dim])
            upper[dim] = max(upper[dim], block_upper[dim])

    expected_blocks = block_counts[0] * block_counts[1] * block_counts[2]
    if len(seen) != expected_blocks:
        raise ValueError(f"missing blocks: found {len(seen)}, expected {expected_blocks}")

    return StitchedOutput(
        data=stitched,
        _ndim=metadata["ndim"],
        nvar=metadata["nvar"],
        step=metadata["step"],
        time=metadata["time"],
        problem=str(metadata["problem"]),
        block_shape=(active_nx1, active_nx2, active_nx3),
        block_counts=block_counts,
        lower=(float(lower[0]), float(lower[1]), float(lower[2])),
        upper=(float(upper[0]), float(upper[1]), float(upper[2])),
    )


def _active_variable_names(nvar: int) -> tuple[str, ...]:
    if nvar == 3:
        return ("density", "mom1", "energy")
    if nvar == 4:
        return ("density", "mom1", "mom2", "energy")
    return VARIABLE_NAMES[:nvar]


def _variable_index(var: int | str, nvar: int) -> int:
    if isinstance(var, int):
        index = var
    else:
        if var.isdigit():
            index = int(var)
        else:
            names = _active_variable_names(nvar)
            if var not in names:
                raise ValueError(f"unknown variable '{var}', expected one of {names} or an index")
            index = names.index(var)
    if index < 0 or index >= nvar:
        raise IndexError(f"variable index {index} out of range [0, {nvar})")
    return index


def style_axis(axis: Any) -> None:
    """Apply the standard axis styling used by visualization regressions."""
    axis.minorticks_on()
    axis.tick_params(which="both", direction="in", top=True, right=True)


def style_colorbar(axis: Any) -> None:
    """Style a colorbar with inward major and minor ticks on both sides."""
    axis.minorticks_on()
    axis.tick_params(
        which="both",
        direction="in",
        top=True,
        bottom=True,
        left=True,
        right=True,
    )


def plot_output(
    stitched: StitchedOutput,
    var: int | str = 0,
    slice_index: int | None = None,
    axis: int = 2,
    cmap: str = "viridis",
    plot_kwargs: dict[str, Any] | None = None,
    subplot_kwargs: dict[str, Any] | None = None,
    aspect: str | float | None = None,
    mean_over_axes: int | None = None,
) -> tuple[Any, Any]:
    plt = _require_matplotlib()
    var_index = _variable_index(var, stitched.nvar)
    field = stitched.data[var_index]
    subplot_kwargs = subplot_kwargs or {}
    plot_kwargs = plot_kwargs or {}
    opt = {"shading": "nearest", "cmap": cmap}
    opt.update(plot_kwargs)
    if "aspect" in subplot_kwargs and aspect is None:
        aspect = subplot_kwargs.pop("aspect")
    if "mean_over_axes" in plot_kwargs and mean_over_axes is None:
        mean_over_axes = plot_kwargs.pop("mean_over_axes")
    ndim = stitched.ndim
    if mean_over_axes is not None:
        if mean_over_axes < 0 or mean_over_axes >= stitched.ndim:
            raise ValueError(f"mean_over_axes {mean_over_axes} out of range for ndim={stitched.ndim}")
        field = np.mean(field, axis=mean_over_axes + 1, keepdims=True)
        ndim -= 1
    coordinates = stitched.coordinates
    while len(coordinates) > ndim:
        coordinates = coordinates[:-1]

    if ndim == 1:
        opt.pop("shading", None)
        opt.pop("cmap", None)
        x, = coordinates
        fig, ax = plt.subplots(**subplot_kwargs)
        if aspect is not None:
            ax.set_aspect(aspect)
        ax.plot(x, field[0, 0, :], **plot_kwargs)
        ax.set_xlabel("x1")
        variable_names = _active_variable_names(stitched.nvar)
        ax.set_ylabel(variable_names[var_index] if var_index < len(variable_names) else f"var{var_index}")
        ax.set_title(
            f"{_problem_title(stitched.problem)} — step={stitched.step} "
            f"time={stitched.time:.6g}"
        )

    elif ndim == 2:
        x1, x2 = coordinates
        image = field[0, :, :]
        fig, ax = plt.subplots(**subplot_kwargs)
        if aspect is not None:
            ax.set_aspect(aspect)
        mesh = ax.pcolormesh(x1, x2, image, **opt)
        variable_names = _active_variable_names(stitched.nvar)
        ax.set_xlabel("x1")
        ax.set_ylabel("x2")
        ax.set_title(
            f"{_problem_title(stitched.problem)} — step={stitched.step} "
            f"time={stitched.time:.6g}"
        )
        colorbar_axis = make_axes_locatable(ax).append_axes(
            "right", size="5%", pad=0.1
        )
        fig.colorbar(
            mesh,
            cax=colorbar_axis,
            label=variable_names[var_index] if var_index < len(variable_names) else f"var{var_index}",
        )
        style_colorbar(colorbar_axis)

    elif ndim == 3:
        if axis not in (0, 1, 2):
            raise ValueError("axis must be 0, 1, or 2 for 3D data")

        axis_sizes = {
            0: field.shape[2],
            1: field.shape[1],
            2: field.shape[0],
        }
        if slice_index is None:
            slice_index = axis_sizes[axis] // 2
        if slice_index is not None and (slice_index < 0 or slice_index >= axis_sizes[axis]):
            raise IndexError(f"slice_index {slice_index} out of range for axis {axis}")

        x1, x2, x3 = coordinates
        if axis == 0:
            image = field[:, :, slice_index]
            x_coord, y_coord = x2, x3
            xlabel, ylabel = "x2", "x3"
        elif axis == 1:
            image = field[:, slice_index, :]
            x_coord, y_coord = x1, x3
            xlabel, ylabel = "x1", "x3"
        else:
            image = field[slice_index, :, :]
            x_coord, y_coord = x1, x2
            xlabel, ylabel = "x1", "x2"

        fig, ax = plt.subplots(**subplot_kwargs)
        if aspect is not None:
            ax.set_aspect(aspect)
        mesh = ax.pcolormesh(x_coord, y_coord, image, **opt)
        variable_names = _active_variable_names(stitched.nvar)
        ax.set_xlabel(xlabel)
        ax.set_ylabel(ylabel)
        ax.set_title(
            f"{_problem_title(stitched.problem)} — step={stitched.step} "
            f"time={stitched.time:.6g} slice axis={axis} index={slice_index}"
        )
        colorbar_axis = make_axes_locatable(ax).append_axes(
            "right", size="5%", pad=0.1
        )
        fig.colorbar(
            mesh,
            cax=colorbar_axis,
            label=variable_names[var_index] if var_index < len(variable_names) else f"var{var_index}",
        )
        style_colorbar(colorbar_axis)
    else:
        raise ValueError(f"unsupported dimensionality: {ndim}")

    ax.margins(tight=True)
    style_axis(ax)

    return fig, ax


def _build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Stitch and plot streamline HDF5 outputs.")
    subparsers = parser.add_subparsers(dest="command", required=True)

    stitch_parser = subparsers.add_parser("stitch", help="Print stitched-output metadata.")
    stitch_parser.add_argument("prefix", help="Output prefix, e.g. streamline")
    stitch_parser.add_argument("output", type=int, help="Output index")
    stitch_parser.add_argument("--block-nx1", type=int, default=None, help="Active block size in x1")
    stitch_parser.add_argument("--block-nx2", type=int, default=None, help="Active block size in x2")
    stitch_parser.add_argument("--block-nx3", type=int, default=None, help="Active block size in x3")

    plot_parser = subparsers.add_parser("plot", help="Plot a stitched output.")
    plot_parser.add_argument("prefix", help="Output prefix, e.g. streamline")
    plot_parser.add_argument("output", type=int, help="Output index")
    plot_parser.add_argument("--block-nx1", type=int, default=None, help="Active block size in x1")
    plot_parser.add_argument("--block-nx2", type=int, default=None, help="Active block size in x2")
    plot_parser.add_argument("--block-nx3", type=int, default=None, help="Active block size in x3")
    plot_parser.add_argument("--var", default="density", help="Variable name or index")
    plot_parser.add_argument("--axis", type=int, default=2, help="Slice axis for 3D data")
    plot_parser.add_argument("--slice-index", type=int, default=None, help="Slice index for 3D data")
    plot_parser.add_argument("--cmap", default="viridis", help="Matplotlib colormap")
    plot_parser.add_argument("--save", type=Path, default=None, help="Write figure to a file instead of showing it")

    return parser


def main() -> None:
    parser = _build_parser()
    args = parser.parse_args()

    block_shape = None
    if args.block_nx1 is not None or args.block_nx2 is not None or args.block_nx3 is not None:
        settings = _read_settings()
        block_shape = (
            args.block_nx1 if args.block_nx1 is not None else settings.get("BLOCK_NX1", 1),
            args.block_nx2 if args.block_nx2 is not None else settings.get("BLOCK_NX2", 1),
            args.block_nx3 if args.block_nx3 is not None else settings.get("BLOCK_NX3", 1),
        )

    stitched = stitch_output(args.prefix, args.output, block_shape=block_shape)

    if args.command == "stitch":
        print(f"problem={stitched.problem}")
        print(f"step={stitched.step}")
        print(f"time={stitched.time:.16g}")
        print(f"ndim={stitched.ndim}")
        print(f"nvar={stitched.nvar}")
        print(f"active_shape={stitched.active_shape}")
        print(f"block_shape={stitched.block_shape}")
        print(f"block_counts={stitched.block_counts}")
        print(f"lower={stitched.lower}")
        print(f"upper={stitched.upper}")
        return

    fig, _ = plot_output(
        stitched,
        var=args.var,
        slice_index=args.slice_index,
        axis=args.axis,
        cmap=args.cmap,
    )
    plt = _require_matplotlib()
    if args.save is not None:
        fig.savefig(args.save, bbox_inches="tight", dpi=200)
        plt.close(fig)
        return
    plt.show()


if __name__ == "__main__":
    main()
## @endcond
