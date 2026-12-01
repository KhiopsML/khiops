---
name: cpp-changes
description: "Use when modifying Khiops C++ source or header files. Covers Khiops-specific implementation practices and validation."
applyTo: "**/*.cpp, **/*.h"
---

# C++ Change Instructions

## Coding Rules

Before editing C++ code, consult the relevant sections of the [Khiops Coding Guidelines](../../doc/development/coding-guidelines.md) and follow them. Read the full guide when a change spans multiple areas. It is the authoritative source for C++ style, naming, class structure, and language/library restrictions.

For module-specific architecture and naming, follow the [workspace instructions](../copilot-instructions.md) and nearby code.

Prefer simple, readable designs over local patches: consider the surrounding control flow and data representation,
use familiar and meaningful names, and avoid unnecessary conversions. Keep control-flow conditions explicit; avoid
encoding state implicitly in loop termination or reused variables. Prefer a single exit when it improves clarity, but
do not force it when it would make the code harder to read.

- Do not use the conditional (ternary) operator (`?:`); express conditional logic with explicit `if`/`else` statements.

## Khiops-Specific Practices

- Use the `Norm` contract macros (`require`, `ensure`, `assert`, `check`, and `cast`) for preconditions, postconditions, and runtime checks. Assertions are active in debug builds only; use them to state meaningful internal invariants, not instead of runtime handling of user or input errors.
- Do not wrap assertion macros in an `if`; express conditional assertions in a single assertion expression using `and`, `or`, and `not`.
- Use `PLParallelTask` for parallel work; do not introduce threads. See `src/Parallel/doc/bibliotheque parallele.md` for its master/slave model and shared-variable rules.
- For assertion failures or memory leaks, use a debug build; see the [debugging and testing guide](../../doc/development/debugging-and-testing.md) for breakpoint guidance.

## Validation

- Format changed C++ files with `clang-format`.
- Run `scripts/check-encoding.py` and `scripts/check-obsolete-copyright.py` on changed files.
- Build and run the focused tests for the affected module, following the [workspace build and test guidance](../copilot-instructions.md). See the [unit tests guide](../../doc/development/unit-tests.md) for test executable details.
- When addressing compiler warnings or control-flow-dependent initialization, build the relevant Release configuration as well as Debug.
