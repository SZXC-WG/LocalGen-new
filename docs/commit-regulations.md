# Commit Guidelines

These guidelines define how commits should be structured and written in
**Local Generals.io (LocalGen v5)** to keep git history clear, searchable, and
easy to review. They are adapted from the shared conventions on `master`.

## Commit Message Format

Each commit message follows this structure:

```text
<type>(<scope>): <subject>

<body>

<footer>
```

- **`type`** *(required)*: Category describing the intent of the commit (see
  [Commit Types](#commit-types)).
- **`scope`** *(optional)*: Module or area affected (e.g., `game`, `replay`,
  `ui`, `web`, `config`, `maps`, `bot`, `docs`, `ci`). Omit parentheses if no
  specific scope applies.
- **`subject`** *(required)*: Concise summary of the change (at most **72
  characters**).
  - Use the **imperative present tense** (e.g., `add`, `fix`, `remove`,
    `simplify` — not `added` or `adding`).
  - Start with a lowercase letter (except proper nouns or acronyms).
  - Do not end with a trailing period.
- **`body`** *(optional)*: Explains *why* the change is needed and summarizes
  non-obvious implementation details. Wrap lines at 72 characters.
- **`footer`** *(optional)*: Issue references or breaking-change notes (e.g.,
  `Closes #42`, `BREAKING CHANGE: ...`).

## Commit Types

| Type | Purpose | Example |
| --- | --- | --- |
| `feat` | Add a new feature | `feat(game): support takeHalf moves` |
| `upd` | Update or enhance an existing feature | `upd(replay): use .lgr4 for replay files` |
| `fix` | Fix a bug | `fix(replay): correct turn stepping and rewind state` |
| `refactor` | Restructure code without changing behavior | `refactor(game): remove takeArmy from Move` |
| `docs` | Update documentation or comments | `docs(readme): update build instructions` |
| `style` | Formatting, whitespace, or lint-only edits | `style(ui): format headers with clang-format` |
| `chore` | Build scripts, versioning, dependencies, or maintenance | `chore: bump version to 4.4.0-dev` |
| `test` | Add or update tests / benchmarks | `test(game): cover half-army capture rounding` |
| `ci` | Continuous integration or packaging workflow changes | `ci: build v5.0 with UCRT64` |

### Good vs. Bad Examples

- **Good:** `feat(game): support half-army moves`
- **Good:** `fix(ui): reset half-army selection after focus changes`
- **Bad:** `Adding new modifier` *(missing type, non-imperative)*
- **Bad:** `fix stuff` *(too vague)*

## Commit Hygiene

- **Keep commits atomic and focused:** Each commit should represent one coherent
  logical change that compiles and can be reviewed or reverted independently.
- **Commit iteratively:** Break large features or refactors into reviewable
  steps rather than bundling unrelated changes into a single commit.
- **Avoid noise commits:** Avoid standalone commits for trivial typos or
  accidental formatting churn; fold them into the relevant commit.
- **Keep behavior and structure separate:** Do not mix behavior fixes, pure
  renames, architecture moves, and format upgrades in one commit.
- **Rebase and squash before merging:** Rebase feature branches onto `v5.0` and
  squash work-in-progress fixup commits before opening or merging a pull
  request so history stays clean and easy to bisect.
