# Developer guide

This document is the entry point for people changing the FRAYSHIFT repository. It explains where to look and how to avoid treating plans, prototypes or static checks as verified implementation.

## 1. Repository and branches

- Canonical repository: <https://github.com/zouavi/FRAYSHIFT>
- `main` is the canonical development branch.
- `jeu-unreal` is an automatically synchronized mirror of `main`. Do not use it as a development branch or push to it manually.
- Do work on a dedicated branch and open a pull request against `main`.
- Do not delete, reset or rewrite branches or local work unless their contents have been inspected and the owner has approved the action.

The current branch rules and verification date are recorded in [GITHUB_BRANCH_PROTECTION.md](GITHUB_BRANCH_PROTECTION.md).

## 2. Sources of truth

Read only the documents relevant to the task, but use the correct authority:

| Question | Authoritative source |
|---|---|
| Approved features, exclusions and acceptance criteria | `spec/INDEX.md` and the relevant complete files in `spec/` |
| Mandatory phase order | [spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md](spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md) |
| Online identity, friends, local progression and privacy architecture | [DECISIONS_ZERO_DATA_2026-12-06.md](DECISIONS_ZERO_DATA_2026-12-06.md) |
| Verified progress, test evidence and blockers | [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md) |
| Current Unreal implementation state | [UNREAL.md](UNREAL.md) |
| Phase summary | [ROADMAP.md](ROADMAP.md) |
| Gameplay decisions and provisional tuning | [DECISIONS_GAMEPLAY_2026-11-25.md](DECISIONS_GAMEPLAY_2026-11-25.md) and [DECISIONS_ONLINE_MODES_2026-12-03.md](DECISIONS_ONLINE_MODES_2026-12-03.md) |
| Settings, free-content policy and licence decisions | [DECISIONS_SETTINGS_LICENSE_2026-11-28.md](DECISIONS_SETTINGS_LICENSE_2026-11-28.md) |
| Licences and asset provenance | [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), [LICENCE_DISTRIBUTION.md](LICENCE_DISTRIBUTION.md), [ASSET_PROVENANCE_AUDIT.md](ASSET_PROVENANCE_AUDIT.md) and [ASSET_PROVENANCE_MANIFEST.json](ASSET_PROVENANCE_MANIFEST.json) |

`CAHIER_DES_CHARGES_RIXE.md` is a generated mirror of `spec/`. Do not edit it directly. After editing the source specification, run:

```powershell
python Tools/split_spec.py join
python Tools/split_spec.py check
```

Search `spec/INDEX.md` and the decision records before proposing a feature. Check for existing, overlapping, rejected or deferred ideas. A proposal or recommendation is not owner approval to change scope, priorities, features or phases.

## 3. Start or resume a task

1. Inspect the local branch, HEAD, `git status`, local changes and Unreal version. Do not overwrite work you do not understand.
2. Fetch the remote and inspect `main`, the task branch, open pull requests and relevant CI runs.
3. Search `SUIVI_PHASES_RIXE.md` for the current phase, the related task and blockers. It is a large evidence log; do not read it all at once.
4. Read the relevant specification sections and dependencies in full.
5. Define the goal, acceptance criteria, files to touch and material risks before editing.
6. Implement the smallest coherent change within the approved scope.
7. Record exact commits, environment, commands, results, logs and limits. Mark unrun checks as **not run / not verified**.

## 4. Build and validation limits

The GitHub Actions workflow `Validate RIXE repository` checks specification consistency, project metadata, asset references and licensing classifications, Python tooling and asset-generator smoke tests.

A green CI run does **not** prove that:

- Unreal Engine compiles the project;
- Blueprints compile or load successfully in the editor;
- a packaged Windows build launches;
- multiplayer works between separate machines or over the Internet;
- a public matchmaking or dedicated-server service is operational.

For changes touching `Source/`, `Content/` or `Config/`, follow the Unreal build and Blueprint validation requirements in [CLAUDE.md](CLAUDE.md) and the project specification. Local PIE tests alone do not prove Internet readiness.

## 5. Rights, assets and secrets

- The approved project budget is EUR 0. Do not incur costs, make public releases, change licences or perform destructive/irreversible operations without explicit owner approval.
- Never apply PolyForm Noncommercial or CC BY-NC to Unreal Engine, Epic Examples, Fab assets, plugins or other third-party content.
- Fab source files under the Fab Standard licence must stay in the ignored local folders described in `.gitignore`. CC BY material needs its required attribution and licence record.
- Check every new or changed Unreal package against the provenance manifest and the documented licence workflow.
- Never commit EOS credentials, API tokens, private keys or local MCP settings. Use `Tools/eos_secrets.example.json` only as a blank template; keep real values in ignored local files or environment variables.
- The website (spec 83) lives in `website/` and is served from the `gh-pages` branch. After merging a change to it, and once the owner has read it, publish with `git push origin "$(git commit-tree origin/main:website -p origin/gh-pages -m "site: publish")":refs/heads/gh-pages`.
- The game has no paid skins, paid cosmetics, paid DLC, packs, premium currency or paid gameplay advantages.

Read [SECURITY.md](SECURITY.md) for vulnerability handling and local Unreal MCP safety.

## 6. Pull requests and releases

- Use the repository pull-request template and include the evidence required for the files changed.
- Required static CI must pass and the branch must be up to date before merging.
- Review the full diff and changed-file list. Do not merge work outside approved scope.
- Licence, security, decision, provenance, repository-rule and workflow changes require owner review as stated in [CLAUDE.md](CLAUDE.md).
- Do not claim a packaged build or release exists unless the artifact was actually produced, tested to the stated level and the exact download has been verified.

The detailed Claude Code agent instructions remain in [CLAUDE.md](CLAUDE.md). AI agents must read and follow that file before working in this repository.
