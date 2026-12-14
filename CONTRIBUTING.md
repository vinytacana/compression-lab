# Contributing to Compression Lab

Thank you for contributing to Compression Lab. Please follow the conventions below to keep the repository clean, reviewable, and accurate.

## Language Conventions

- **Repository-facing content:** write all source code identifiers, comments, technical documentation, branch names, commit messages, issues, and pull requests in **English**.
- **Educational content:** user-facing teaching copy and educational UI labels target **Brazilian Portuguese**.

## Branching Workflow

- Create short-lived feature branches from an up-to-date `main` branch.
- Use descriptive branch names matching the nature of the change, such as:
  - `feat/<short-description>`
  - `fix/<short-description>`
  - `docs/<short-description>`
  - `chore/<short-description>`
  - `ci/<short-description>`
- Do not implement or commit feature work directly on `main`.

## Atomic Changes and Staging

- Keep each commit focused on one cohesive, reviewable change. Do not mix unrelated modifications in a single commit or split changes artificially per file.
- Once buildable software modules exist, include the corresponding tests with the implementation so every commit remains coherent and buildable.
- Stage explicit file paths (for example, `git add -- path/to/file`) and inspect `git diff --cached` before committing. Avoid broad staging commands that may capture unintended local files.

## Commit Messages

Use [Conventional Commits](https://www.conventionalcommits.org/) written in imperative English:

```text
<type>(<optional-scope>): <imperative summary>
```

Common types include:

- `feat`: new functionality
- `fix`: bug fix
- `test`: adding or correcting tests
- `docs`: documentation updates
- `refactor`: code restructuring without behavioral changes
- `perf`: performance improvements
- `build`: build system or dependency configuration
- `ci`: continuous integration configuration
- `chore`: repository maintenance tasks

Examples:

- `docs: introduce Compression Lab`
- `feat(core): implement byte histogram`
- `test(core): cover malformed HUF1 headers`

## Pull Requests

- Open one pull request per cohesive feature targeting `main`.
- Title the pull request using Conventional Commit format.
- Fill out every applicable section of [.github/pull_request_template.md](.github/pull_request_template.md).
- Mark incomplete pull requests as drafts and do not merge unfinished work.
- Do not merge without maintainer approval, and prefer preserving atomic commit history.

## Testing and Review Requirements

- Run all relevant build, formatting, and test checks before requesting review.
- Report only commands that were actually executed along with their observed outcomes; clearly disclose any skipped or not-yet-applicable checks.
- Never weaken assertions, disable compiler warnings, or fabricate measurements to obtain passing checks.
- Reviews check algorithmic correctness, edge cases, memory and input safety, test coverage, and accuracy of technical documentation.

## Attribution and Co-Authorship

Credit genuine collaborative work accurately:

- Use standard Git trailers separated from the commit subject/body by a blank line:

```text
Co-authored-by: Collaborator Name <email@example.com>
```

- Attach a `Co-authored-by` trailer **only** for confirmed joint authorial contributions (such as pair programming, joint algorithm design and implementation, or jointly written tests).
- Do not attach co-author trailers for uninvolved changes or review-only feedback, and ensure valid authorship metadata is preserved across merges.
