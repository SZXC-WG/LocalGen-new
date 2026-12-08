# Commit Guidelines

These guidelines define how commits should be structured and written in **Local Generals.io (LocalGen v6)** to keep git history clear, searchable, and easy to review.

## Commit Message Format

Each commit message follows this structure:

```text
<type>(<scope>): <subject>

<body>

<footer>
```

- **`type`** *(required)*: Category describing the intent of the commit (see [Commit Types](#commit-types)).
- **`scope`** *(optional)*: Module or area affected (e.g., `core`, `ui`, `vision`, `mapgen`, `modifiers`, `bots`, `simulator`, `docs`, `ci`). Omit parentheses if no specific scope applies.
- **`subject`** *(required)*: Concise summary of the change (at most **72 characters**).
  - Use the **imperative present tense** (e.g., `add`, `fix`, `remove`, `simplify` — not `added` or `adding`).
  - Start with a lowercase letter (except proper nouns or acronyms).
  - Do not end with a trailing period.
- **`body`** *(optional)*: Explains *why* the change is needed and summarizes non-obvious implementation details. Wrap lines at 72 characters.
- **`footer`** *(optional)*: Issue references or breaking-change notes (e.g., `Closes #42`, `BREAKING CHANGE: ...`).

## Commit Types

| Type | Purpose | Example |
| --- | --- | --- |
| `feat` | Add a new feature | `feat(localGame): add modifier selector` |
| `upd` | Update or enhance an existing feature | `upd(vision): reveal desert tile types at any time` |
| `fix` | Fix a bug | `fix(vision): correct observatory vision range` |
| `refactor` | Restructure code without changing behavior | `refactor(core): decouple Board into BasicBoard and Vision` |
| `docs` | Update documentation or comments | `docs(readme): update macOS DMG packaging steps` |
| `style` | Formatting, whitespace, or lint-only edits | `style(ui): format headers with clang-format` |
| `chore` | Build scripts, versioning, dependencies, or maintenance | `chore: bump version to 6.0.0-dev` |
| `test` | Add or update tests / benchmarks | `test(core): verify move priority under Slippery` |
| `ci` | Continuous integration or packaging workflow changes | `ci: add ARM64 Windows MSVC build target` |

### Good vs. Bad Examples

- **Good:** `feat(core): support Fading Smog modifier`
- **Good:** `fix(mapgen): correct city state starting army`
- **Bad:** `Adding new modifier` *(missing type, non-imperative)*
- **Bad:** `fix stuff` *(too vague)*

## Commit Hygiene

- **Keep commits atomic and focused:** Each commit should represent one coherent logical change that compiles and can be reviewed or reverted independently.
- **Commit iteratively:** Break large features or refactors into reviewable steps rather than bundling unrelated changes into a single commit.
- **Avoid noise commits:** Avoid standalone commits for trivial typos or accidental formatting churn; fold them into the relevant commit.
- **Rebase and squash before merging:** Rebase feature branches onto `master` and squash work-in-progress fixup commits before opening or merging a pull request so history stays clean and linear.
