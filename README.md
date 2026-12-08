# Model-Guided Answer Set Optimization with At-Most-One Constraints

This repository contains the implementation, the benchmark encodings and the instructions to reproduce the
experiments of the paper

> M. Alviano, C. Dodaro, S. Fiorentino.
> *Model-Guided Answer Set Optimization with At-Most-One Constraints.*

In several applications of Answer Set Programming (ASP), the literals contributing to the objective function are also
subject to At-Most-One (AMO) constraints. The paper introduces the **`#amomaximize`** statement, which extends
`#maximize` by embedding such constraints into the objective function, and computes its optima with the **`amosum`**
propagator (Alviano, Dodaro, Fiorentino, Maratea, IJCAI 2024) inside three model-guided algorithms:

- **SAT-UNSAT** (`su`): from a first stable model upwards, each bound asks for an improvement of `upd(step)`;
- **UNSAT-SAT** (`us`): from the largest possible value downwards, each UNSAT bound lowers the next one by `upd(step)`;
- **binary search** (`bs`): the middle of the interval between the best value found and the smallest UNSAT bound.

`upd` is a user-defined function of the step counter (`1`, `n`, `n^2`, `2^n`, ...), which generalizes the linear
SAT-UNSAT and UNSAT-SAT strategies.

---

# The language

`#amomaximize` has the syntax of an `#amosum` constraint without the bound. Each element is
`weight, terms : literals [group]`; the literals of the same group are subject to an AMO constraint, and the sum of
the weights of the true literals is maximized. For example (Combinatorial Auctions, `benchmarks/CombinatorialAuctionsOpt`):

```prolog
{ x(I) } :- bid(I, _).
:- x(B1), x(B2), package(B1, Item), package(B2, Item), B1 < B2.
#amomaximize{ Value, I, G : x(I), bid(I, Value), group(I, G) [G] }.
```

The repository also supports the `#amosum` and `#eosum` constraints of the IJCAI 2024 paper
(`#amosum{ W, T : L [G] } >= B.`, with at most / exactly one true literal per group).

---

# Dependencies

* `make`
* `conda`
* optionally, [`wasp`](https://alviano.github.io/wasp/index.html), compiled with `SCRIPT=python38`, for `amowasp`
  (not used in the experiments of the paper)

---

# Installation

Create the Conda environment, activate it and install everything at once:

```bash
conda env create -f environment.yml
conda activate amosum
./install.sh [--wasp <path_to_wasp_exe>]
```

`install.sh` installs the Python packages (`amosum`, with the commands `amoclingo`, `amowasp` and `amosumparser`, and
`fiore`), builds `amoclingo-core` (the C++ propagator, on top of clingo's C API) and, with `--wasp`, stores the path
of the `wasp` executable in the environment (`WASP_EXE`, set at every `conda activate`); then it checks the commands
on a small program. `./install.sh --no-pip` only rebuilds `amoclingo-core`; `./install.sh --help` lists the options.

---

# Usage

```bash
amoclingo <encoding> <instance> [options]          # C++ propagator (amoclingo-core), used in the paper
amoclingo <encoding> <instance> -lg py [options]   # Python propagator, on clingo's Python API
amowasp   <encoding> <instance> [options]          # Python propagator on WASP ($WASP_EXE, or --wasp <path>)
```

`amoclingo -h` and `amowasp -h` list all the options. The Python version is a port of the C++ one: same semantics,
options, output and exit codes (10 SAT, 20 UNSAT, 30 optimum). An equal tuple in two groups counts once (as clingo's
`#sum{T: C}`).

| Option | Values | Default |
|---|---|---|
| `--opt-strategy` | algorithm for `#amomaximize`: `sat-unsat`, `unsat-sat`, `binary` | `sat-unsat` |
| `--progression` | `upd` of `sat-unsat` / `unsat-sat`, an expression in the step `n` (from 0; a value below 1 counts as 1): `1`, `n`, `n^2`, `2^n`, ... | `1` |
| `--reason` | reasons of the `amosum` propagator: `ijcai` (all the false literals of the group), `nomin`, `min`, `minfly`, `cmin` | `nomin` |
| `--lazy` | when to propagate: `false`, `true`, `hybrid`, or a float in [0,1] | `false` |

---

# Reproducing the experiments

## Benchmarks

`benchmarks/` holds the encodings of the six benchmarks of the paper, one folder each, with three illustrative
instances; the last column is the number of instances used in the paper:

| Folder | Benchmark | Instances |
|---|---|---|
| `CombinatorialAuctionsOpt` | Combinatorial Auctions (CA) | 170 |
| `GroupAssignmentOpt` | Group Assignment (GA) | 280 |
| `KnapsackOpt` | Knapsack (K) | 100 |
| `TspOpt` | Traveling Salesman Problem (TSP) | 100 |
| `GraphColouringOpt` | Weighted Graph Coloring (WGC) | 300 |
| `WOD` | Weighted Operator Dispatch (WOD) | 100 |

Each folder has:

- `encoding-amosum-amo.asp`: the problem with `#amomaximize`, for `amoclingo`;
- `encoding-plain-amo.asp`: the same problem with `#maximize` and plain AMO constraints, for `clingo`;
- `encoding-checker.asp`: a checker of the answer sets;
- `instances/`: three of the instances of the paper.

The full benchmark set and the experimental results (one row per run, and the metrics per benchmark) are on Zenodo:
<https://doi.org/10.5281/zenodo.24977071>. There is one archive per benchmark; unpacking them in the root of this
repository adds all the instances to `benchmarks/<benchmark>/instances/`.

## Configurations

The algorithms of the paper are selected by `--opt-strategy` and `--progression`, always with
`--reason ijcai --lazy false`:

| Paper | Options |
|---|---|
| `su`-`1`, `su`-`n`, `su`-`n^2`, `su`-`2^n` | `--opt-strategy sat-unsat --progression 1` (`n`, `n^2`, `2^n`) |
| `us`-`1`, `us`-`n`, `us`-`n^2`, `us`-`2^n` | `--opt-strategy unsat-sat --progression 1` (`n`, `n^2`, `2^n`) |
| `bs` | `--opt-strategy binary` |

For example, `su`-`n` on a TSP instance:

```bash
amoclingo benchmarks/TspOpt/encoding-amosum-amo.asp benchmarks/TspOpt/instances/001-20-tsp.asp \
    --reason ijcai --lazy false --opt-strategy sat-unsat --progression n
```

and the baseline, clingo 5.8.0 with its default options:

```bash
clingo benchmarks/TspOpt/encoding-plain-amo.asp benchmarks/TspOpt/instances/001-20-tsp.asp
```

Each run had a time limit of 20 minutes and a memory limit of 8 GB.

---

# Publication

If you use this code, please cite the paper above and the `amosum` propagator:

```bibtex
@inproceedings{DBLP:conf/ijcai/AlvianoDFM24,
  author       = {Mario Alviano and
                  Carmine Dodaro and
                  Salvatore Fiorentino and
                  Marco Maratea},
  title        = {AMO-aware Aggregates in Answer Set Programming},
  booktitle    = {Proceedings of the Thirty-Third International Joint Conference on
                  Artificial Intelligence, {IJCAI} 2024, Jeju, South Korea, August 3-9,
                  2024},
  pages        = {3215--3223},
  publisher    = {ijcai.org},
  year         = {2024},
  url          = {https://www.ijcai.org/proceedings/2024/356}
}
```
