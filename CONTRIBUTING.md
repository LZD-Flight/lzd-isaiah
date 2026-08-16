# Contributing to LZD-Isaiah

Thanks for helping improve LZD-Isaiah. Contributions involving flight-control authority are safety critical and must be reviewable, tested, and narrowly scoped.

## Before opening a pull request

1. Create a topic branch from the repository's default branch.
2. Keep upstream imports separate from LZD-Isaiah feature changes.
3. Add or update unit tests for protocol, parsing, timeout, state-machine, and control-authority changes.
4. Run `make checks` and `make test-all`.
5. Build the affected target; the initial supported target is `KAKUTEH7`.
6. Document propeller-off bench validation and any remaining risk.

Never remove upstream copyright or license notices. New source files should use `DEFAULT_LICENSE.md` as the header template and identify substantive LZD-Isaiah changes in commit history.

## Pull request checklist

- Explain the problem and safety impact.
- Describe the chosen behavior and failure mode.
- List test commands and exact hardware target.
- Include logs or traces when changing the companion protocol.
- Update `CHANGELOG.md` for user-visible behavior.
- Do not include secrets, personal flight logs, generated object files, or unrelated formatting changes.

For defects inherited unchanged from Betaflight, first confirm the behavior against the compatible upstream release and link the upstream issue or patch.
