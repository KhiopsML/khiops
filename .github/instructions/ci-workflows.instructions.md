---
name: ci-workflows
description: "Use when modifying GitHub Actions workflows, composite actions, CI triggers, matrices, packaging pipelines, or release automation under .github/workflows/ or .github/actions/."
applyTo: ".github/workflows/**, .github/actions/**"
---

# GitHub Actions Workflow & Action Instructions for Khiops

## Scope

This file applies to workflow changes in `.github/workflows/` and composite actions in `.github/actions/`.

## Composite Actions (`.github/actions/`)

Reusable composite actions called by workflows:

| Action | Purpose | Key Inputs |
|--------|---------|------------|
| **build-khiops** | CMake configure + build via presets | `preset-name` (required), `override-flags`, `targets` |
| **check-tag-version** | Verify Git tag matches `KHIOPS_VERSION` in source | None (reads `github.ref_name`) |
| **run-standard-tests** | Run LearningTest suite (Khiops, Coclustering, KNI) | `running-mode`, `config`, `binary-path`, `testing-context-description`, `warning_as_error` |
| **test-khiops-install** | Validate `khiops_env`, `khiops -s`, MPI config | `bin-dir` |
| **test-khiops-on-iris** | Functional Iris test for Khiops + Coclustering | `os-decription`, `show-openmpi-errors` |

### Action Guidelines

- Inspect workflow `uses` steps for current action usage
- **Prefer extending existing actions** over duplicating steps across workflows
- Actions handle **platform-specific logic** (MPI setup, vcvars, Python detection) — keep this in the action, not in workflows
- **`build-khiops`** manages MPI installation per OS: `brew install openmpi` (macOS), `apt-get openmpi` (Linux), and the local `setup-intel-mpi` action (Windows)
- **`run-standard-tests`** runs different scopes: debug mode → Iris/IrisLight only; release mode → full Standard tests
- **`check-tag-version`** must be called early in release packaging workflows before building artifacts
- Keep action inputs minimal and well-documented; avoid adding inputs that duplicate workflow-level logic

## Trigger Strategy

Keep trigger behavior aligned with repository conventions:
- **PR-triggered workflows**: run only when relevant files change (source changes for tests, packaging/CMake changes for packaging)
- **Tag-triggered workflows**: packaging/release workflows
- **Manual workflows** (`workflow_dispatch`): heavy or exceptional jobs (macOS packaging, conda tests, container builds, tutorial publication)

`retry-release-jobs.yml` monitors the five packaging workflows with `workflow_run`.
After a failed first attempt triggered by a tag push, it retries failed jobs once;
GitHub also re-runs their dependent jobs. Manual runs and subsequent attempts are
not retried. The retry workflow must exist on the main branch. Its `push` filter
assumes the monitored workflows only run on push for tags; update the retry logic
if their triggers change, and update the monitored names if workflows are renamed.

KNI tutorial testing and publication are separate workflows:
- `test-kni-tutorial.yml` tests the locally maintained C, Java, and Python examples against the current KNI library on Linux and Windows.
- `update-kni-tutorial.yml` prepares and publishes the generated tutorial to the external KNI-tutorial repository; it is not a substitute for testing the examples.

When adding a new workflow or trigger:
- Use `paths` filters to avoid unnecessary CI load
- Prefer reusing existing trigger patterns before introducing new ones
- Ensure the trigger matches the expected development workflow (PR validation vs release artifact build)

## Test Workflows

Testing responsibilities:
- `run-unit-tests.yml`: unit tests and fast validation
- `run-standard-tests.yml`: end-to-end scenarios (Khiops, Coclustering, KNITransfer), serial and parallel paths
- `test-kni-tutorial.yml`: end-to-end checks of the KNI tutorial examples against the built library
- `pre-commit-checks.yml`: formatting and repository policy checks (`clang-format`, `black`, `cmake-format`, copyright, encoding)

Guidelines:
- Keep unit and integration scopes separated
- Ensure parallel test coverage remains explicit when relevant
- Keep per-platform matrices synchronized with supported platforms
- Keep the tutorial test's PR path filters aligned with its KNI source, example, script, and data inputs

## Packaging Workflows

Packaging responsibilities:
- `pack-pip.yml`: Python wheels (`khiops-core`, `khiops-kni`, `khiops-knitransfer`), including KNI standard tests and Python examples from the Khiops repository
- `pack-debian.yml`: DEB packages
- `pack-rpm.yml`: RPM packages
- `pack-nsis.yml`: Windows NSIS installer
- `pack-macos.yml`: signed and notarized macOS DMG

The Debian, RPM, and NSIS workflows validate their packaged KNI artifacts with the standard KNI tests.

Guidelines:
- Keep package naming/versioning consistent with `KHIOPS_VERSION`
- Keep packaging workflow logic aligned with CMake packaging files:
  - `packaging/install.cmake`
  - `packaging/packaging.cmake`
- Do not duplicate business logic in workflows when CMake/packaging scripts already implement it

## Platform Matrix and Compatibility

Supported CI targets include Windows, Linux, and macOS, with x64/ARM64 where applicable.

When changing matrices:
- Keep consistency with official support matrix
- Validate architecture-specific conditions (e.g., ARM64-specific container/image constraints)
- Avoid dropping existing platform coverage without explicit rationale

## Best Practices

- Prefer small, composable job steps over monolithic shell scripts
- Cache only stable dependencies; avoid stale build artifact reuse
- Keep workflow names and job names explicit and stable
- Use descriptive step names to ease CI debugging
- Keep secrets usage minimal and scoped per job

## Common Pitfalls

- Adding broad triggers (`on: [push, pull_request]`) without `paths` filters
- Duplicating build/test logic that already exists in scripts/CMake
- Diverging release/tag behavior across packaging workflows
- Changing matrix dimensions in one workflow but not the related ones
- Introducing platform-specific commands without proper conditionals

## Related Instruction Files

- CMake and CPack behavior: `.github/instructions/cmake-changes.instructions.md`
- Wheel packaging behavior: `.github/instructions/python-wheel.instructions.md`
- C++ build/test impacts: `.github/instructions/cpp-changes.instructions.md`
