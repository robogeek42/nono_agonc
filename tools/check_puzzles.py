#!/usr/bin/env python3
"""Check Agon nonogram .dat puzzles for valid format and a unique solution.

Usage (from the repository root or anywhere):
    python3 tools/check_puzzles.py
    python3 tools/check_puzzles.py 23 24 25
    python3 tools/check_puzzles.py data/P0024.dat
    python3 tools/check_puzzles.py --show-solutions 24
    python3 tools/check_puzzles.py --show-diffs 24
    python3 tools/check_puzzles.py --show-solutions --show-diffs 24
    python3 tools/check_puzzles.py --timeout 60 --max-solutions 2 27

With no puzzle arguments, every puzzle listed in data/puzzles.txt is checked.
Exit code is 0 only if all checked puzzles are valid and have exactly one
solution.

A .dat file is:
    byte 0: grid size N (5..25)
    bytes 1..N*N: 1 = filled square, 2 = crossed/empty square
"""

import argparse
import sys
import time
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data"


def clues(line):
    """Return the consecutive filled-run lengths for one row or column."""
    out = []
    run = 0
    for value in line:
        if value:
            run += 1
        elif run:
            out.append(run)
            run = 0
    if run:
        out.append(run)
    return tuple(out)


@lru_cache(maxsize=None)
def patterns(length, clue):
    """Return all row/column bitmasks matching a clue tuple."""
    result = []
    count = len(clue)

    def rec(index, pos, mask):
        if index == count:
            result.append(mask)
            return
        remaining = sum(clue[index + 1:]) + (count - index - 1)
        max_start = length - remaining - clue[index]
        for start in range(pos, max_start + 1):
            new_mask = mask
            for cell in range(start, start + clue[index]):
                new_mask |= 1 << cell
            rec(index + 1, start + clue[index] + 1, new_mask)

    rec(0, 0, 0)
    return tuple(result)


def solve(grid, max_solutions=2, timeout=30.0):
    """Find up to max_solutions solutions.

    Returns (status, solutions, elapsed) where status is:
      0  no solution / contradiction
      1  exactly one solution found (search completed)
      2  multiple solutions found (at least max_solutions)
     -1  timed out before completing the search
    """
    n = len(grid)
    clues_rows = [clues(row) for row in grid]
    clues_cols = [clues([grid[y][x] for y in range(n)]) for x in range(n)]
    row_dom = [set(patterns(n, c)) for c in clues_rows]
    col_dom = [set(patterns(n, c)) for c in clues_cols]
    full = (1 << n) - 1
    start_time = time.time()

    def possible_bits(dom):
        # poss[i][j] bit 0 => value 0 is possible; bit 1 => value 1 is possible
        poss = [[0] * n for _ in range(n)]
        for i in range(n):
            any_one = 0
            all_one = full
            for mask in dom[i]:
                any_one |= mask
                all_one &= mask
            for j in range(n):
                value = 0
                if not ((all_one >> j) & 1):
                    value |= 1
                if (any_one >> j) & 1:
                    value |= 2
                poss[i][j] = value
        return poss

    def propagate(rows, cols):
        changed = True
        while changed:
            changed = False
            col_possible = possible_bits(cols)  # [col][row]
            for r in range(n):
                new = set()
                for row_mask in rows[r]:
                    ok = True
                    for c in range(n):
                        bit = (row_mask >> c) & 1
                        if not (col_possible[c][r] & (1 << bit)):
                            ok = False
                            break
                    if ok:
                        new.add(row_mask)
                if not new:
                    return False
                if len(new) != len(rows[r]):
                    rows[r] = new
                    changed = True

            row_possible = possible_bits(rows)  # [row][col]
            for c in range(n):
                new = set()
                for col_mask in cols[c]:
                    ok = True
                    for r in range(n):
                        bit = (col_mask >> r) & 1
                        if not (row_possible[r][c] & (1 << bit)):
                            ok = False
                            break
                    if ok:
                        new.add(col_mask)
                if not new:
                    return False
                if len(new) != len(cols[c]):
                    cols[c] = new
                    changed = True
        return True

    solutions = []
    if not propagate(row_dom, col_dom):
        return 0, solutions, time.time() - start_time

    def dfs(rows, cols):
        if time.time() - start_time > timeout:
            raise TimeoutError
        if len(solutions) >= max_solutions:
            return

        best_len = 10 ** 9
        best_kind = 0  # 0 = row, 1 = column
        best_index = 0
        for i in range(n):
            size = len(rows[i])
            if 1 < size < best_len:
                best_len = size
                best_kind = 0
                best_index = i
        for i in range(n):
            size = len(cols[i])
            if 1 < size < best_len:
                best_len = size
                best_kind = 1
                best_index = i

        if best_len == 10 ** 9:
            solutions.append([
                [(next(iter(rows[r])) >> c) & 1 for c in range(n)]
                for r in range(n)
            ])
            return

        if best_kind == 0:
            for candidate in list(rows[best_index]):
                if len(solutions) >= max_solutions:
                    return
                new_rows = [set(x) for x in rows]
                new_cols = [set(x) for x in cols]
                new_rows[best_index] = {candidate}
                if propagate(new_rows, new_cols):
                    dfs(new_rows, new_cols)
        else:
            for candidate in list(cols[best_index]):
                if len(solutions) >= max_solutions:
                    return
                new_rows = [set(x) for x in rows]
                new_cols = [set(x) for x in cols]
                new_cols[best_index] = {candidate}
                if propagate(new_rows, new_cols):
                    dfs(new_rows, new_cols)

    try:
        dfs(row_dom, col_dom)
    except TimeoutError:
        return -1, solutions, time.time() - start_time
    return len(solutions), solutions, time.time() - start_time


def load_dat(path):
    """Load and validate a .dat file. Raises ValueError on format errors."""
    data = path.read_bytes()
    if not data:
        raise ValueError("empty file")
    n = data[0]
    if not 5 <= n <= 25:
        raise ValueError(f"invalid grid size {n} (must be 5..25)")
    if len(data) != 1 + n * n:
        raise ValueError(
            f"file is {len(data)} bytes, expected {1 + n * n} for size {n}"
        )
    cells = data[1:]
    for i, value in enumerate(cells):
        if value not in (1, 2):
            raise ValueError(
                f"byte {i + 1} is {value}, expected 1 (fill) or 2 (cross)"
            )
    grid = [
        [1 if cells[y * n + x] == 1 else 0 for x in range(n)]
        for y in range(n)
    ]
    return n, grid


def load_puzzle_index():
    """Return id -> (filename, title) from data/puzzles.txt."""
    index = {}
    path = DATA / "puzzles.txt"
    if not path.exists():
        return index
    lines = path.read_text().splitlines()
    for line in lines[1:]:
        parts = line.split(",")
        if len(parts) >= 5:
            try:
                pid = int(parts[0])
            except ValueError:
                continue
            index[pid] = (parts[2], parts[3])
    return index


def print_grid(grid):
    for row in grid:
        print("    " + "".join("#" if cell else "." for cell in row))


def print_diffs(solutions):
    """Print a map of cells that differ between the found solutions.

    In the difference map:
      * = differs between solutions
      # = filled in every found solution
      . = empty in every found solution
    Coordinates are reported as 1-based (row, column).
    """
    n = len(solutions[0])
    diff_map = []
    differing = []
    for y in range(n):
        row = []
        for x in range(n):
            values = {sol[y][x] for sol in solutions}
            if len(values) > 1:
                row.append("*")
                differing.append((y + 1, x + 1))
            else:
                row.append("#" if solutions[0][y][x] else ".")
        diff_map.append("".join(row))

    print(
        "  Difference map (* = differs, "
        "# = filled in all solutions, . = empty in all solutions):"
    )
    for row in diff_map:
        print("    " + row)
    print(
        "  Differing cells (row, col): "
        + ", ".join(f"({r},{c})" for r, c in differing)
    )
    print(f"  Total differing cells: {len(differing)}")


def puzzle_id_from_path(path):
    """Return the puzzle ID encoded in a P0001.dat or legacy NNNNNN.dat name."""
    stem = path.stem
    if len(stem) >= 2 and stem[0] in ("P", "p") and stem[1:].isdigit():
        return int(stem[1:])
    try:
        return int(stem) % 10000
    except ValueError:
        return None


def resolve_targets(args):
    """Return list of (label, path) to check."""
    index = load_puzzle_index()
    targets = []
    if not args:
        # Check puzzles in puzzles.txt order; fall back to all .dat files.
        seen = set()
        if index:
            # Keep puzzles.txt order
            lines = (DATA / "puzzles.txt").read_text().splitlines()
            for line in lines[1:]:
                parts = line.split(",")
                if len(parts) >= 5:
                    try:
                        pid = int(parts[0])
                    except ValueError:
                        continue
                    fname = parts[2]
                    path = DATA / fname
                    seen.add(path)
                    targets.append((f"#{pid:03d} {parts[3]} [{fname}]", path))
        for path in sorted(DATA.glob("*.dat")):
            if path not in seen:
                targets.append((path.name, path))
        return targets

    for arg in args:
        if arg.isdigit():
            pid = int(arg)
            if pid in index:
                fname, title = index[pid]
                targets.append((f"#{pid:03d} {title} [{fname}]", DATA / fname))
            else:
                raise ValueError(f"puzzle id {arg} not found in data/puzzles.txt")
            continue

        path = Path(arg)
        if path.is_file():
            pid = puzzle_id_from_path(path)
            if pid in index:
                fname, title = index[pid]
                targets.append((f"#{pid:03d} {title} [{path.name}]", path))
            else:
                targets.append((path.name, path))
        elif (DATA / arg).is_file():
            path = DATA / arg
            pid = puzzle_id_from_path(path)
            if pid in index:
                fname, title = index[pid]
                targets.append((f"#{pid:03d} {title} [{path.name}]", path))
            else:
                targets.append((path.name, path))
        else:
            raise ValueError(f"file not found: {arg}")
    return targets


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Check nonogram .dat files for format and unique solution."
    )
    parser.add_argument(
        "puzzles",
        nargs="*",
        help="puzzle IDs, .dat paths, or filenames in data/ (default: all)",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=30.0,
        help="per-puzzle search timeout in seconds (default: 30)",
    )
    parser.add_argument(
        "--max-solutions",
        type=int,
        default=2,
        help="stop after finding this many solutions (default: 2)",
    )
    parser.add_argument(
        "--show-solutions",
        action="store_true",
        help="print solution grids (especially useful for ambiguous puzzles)",
    )
    parser.add_argument(
        "--show-diffs",
        action="store_true",
        help="for ambiguous puzzles, print a map and list of cells that differ",
    )
    opts = parser.parse_args(argv)

    if opts.max_solutions < 1:
        parser.error("--max-solutions must be at least 1")

    try:
        targets = resolve_targets(opts.puzzles)
    except ValueError as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1

    if not targets:
        print("No puzzles found.")
        return 1

    failed = 0
    for label, path in targets:
        if not path.exists():
            print(f"{label}: MISSING ({path})")
            failed += 1
            continue
        try:
            n, grid = load_dat(path)
        except ValueError as exc:
            print(f"{label}: INVALID ({exc})")
            failed += 1
            continue

        count, solutions, elapsed = solve(
            grid, max_solutions=opts.max_solutions, timeout=opts.timeout
        )
        if count == 0:
            print(f"{label}: NO SOLUTION ({n}x{n}, {elapsed:.2f}s)")
            failed += 1
        elif count == -1:
            print(
                f"{label}: TIMEOUT after {elapsed:.2f}s "
                f"(found {len(solutions)} solution(s); try --timeout 60)"
            )
            failed += 1
        elif count == 1:
            print(f"{label}: UNIQUE ({n}x{n}, {elapsed:.2f}s)")
            if opts.show_solutions:
                print_grid(solutions[0])
        else:
            print(
                f"{label}: AMBIGUOUS - at least {count} solutions "
                f"({n}x{n}, {elapsed:.2f}s)"
            )
            failed += 1
            if opts.show_solutions:
                for i, sol in enumerate(solutions):
                    print(f"  Solution {i + 1}:")
                    print_grid(sol)
            if opts.show_diffs:
                print_diffs(solutions)

    print(f"\nChecked {len(targets)} puzzle(s), {len(targets) - failed} OK, {failed} failed.")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
