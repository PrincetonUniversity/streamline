# Contributing

Thank you for contributing to Streamline. This repository is licensed under the
[MIT License](LICENSE), and all contributions are made under that license.
Please also follow the [Code of Conduct](CODE_OF_CONDUCT.md) in all project
interactions.

## Project development note

Streamline has been heavily *vibe-coded*: AI-assisted development has played a
substantial role in producing and refining the project. AI assistance is welcome,
but it does not replace contributor responsibility. Every pull request must be
meaningfully reviewed by a human before it is submitted for merge. This is a
review requirement, not an AI-use disclosure requirement.

## Where to Start

- Use the [GitHub issue tracker](https://github.com/PrincetonUniversity/streamline/issues)
  for reproducible bugs and concrete feature requests.
- Use [GitHub Discussions](https://github.com/PrincetonUniversity/streamline/discussions)
  for questions, design discussion, and general support.
- Check the [project wiki](https://github.com/PrincetonUniversity/streamline/wiki)
  for broader documentation and background material.

Issue creation is wired through the templates in `.github/ISSUE_TEMPLATE/`.
Please choose the template that best matches your report and fill it out as
completely as possible.

## Development Workflow

1. Fork the repository and clone your fork.
2. Create a focused branch from `main`.
3. Make the smallest coherent change that solves the problem.
4. Run the relevant tests locally.
5. Open a pull request against `main`.

All pull requests require meaningful human review before they are submitted for
merge, including pull requests containing AI-assisted changes.

Example:

```bash
git clone https://github.com/<username>/streamline
cd streamline
git checkout -b fix-short-description
```

Keep pull requests narrow in scope. If you are making a large change, open an
issue or discussion first so the approach can be reviewed before substantial
implementation work begins.

## Expectations for Changes

- Match the existing code style and naming conventions.
- Update documentation when behavior, interfaces, or workflows change.
- Add or extend tests when fixing bugs or adding functionality.
- Keep commits readable and logically grouped.

If your change addresses an issue, reference it in the pull request description
using a closing keyword such as `Fixes #42`.

## Build and Test

The project is built through `Makefile` targets at the repository root.

Build the solver:

```bash
make
```

Run the built-in self-test:

```bash
make test
```

Run regression tests:

```bash
make regression
python tests/regression/run_tests.py
python tests/regression/run_tests.py hydro
python tests/regression/run_tests.py pgen/presets
```

Run Python binding tests:

```bash
make pybind-test
```

Run style checks:

```bash
make style
```

Generate API documentation:

```bash
make docs
make docs-check
```

Run the full local validation suite:

```bash
make full-test
```

Not every change requires every target, but pull requests should describe the
commands that were run and any intentionally skipped checks.

## Documentation

Repository documentation currently lives in a few places:

- `README.md` for setup and high-level usage
- `gen_docs/` for the generated documentation landing page, getting-started guide,
  visual gallery, and Python bindings guide
- the GitHub Wiki for broader project documentation
- Doxygen output generated from source comments via `make docs`

When adding or changing user-visible behavior, update the relevant source of
documentation in the same pull request whenever practical.

## Pull Requests

Pull requests use `.github/PULL_REQUEST_TEMPLATE.md`. Before opening one:

- confirm the change is ready for review
- summarize the motivation and scope clearly
- list the validation you ran
- call out follow-up work or known limitations

Reviewers will use the diff, tests, and pull request description together. A
clear PR description shortens review time and reduces avoidable back-and-forth.
