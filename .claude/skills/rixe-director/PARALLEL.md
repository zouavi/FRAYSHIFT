# Parallel sessions

Use when the owner asks for several sessions working at the same time. The current session is lane A (coordinator) and writes one brief per other lane.

## Before starting lanes
- List sessions and worktrees. Files with uncommitted or unmerged work in another session are reserved.
- Give every lane an explicit file list ("edit only these") and the reserved list. One writer per file. A `.uasset`/`.umap` belongs to one lane at most; asset work needs the live editor, so only one lane does it.
- Give every lane its own SUIVI section range and its own port range (lane B 7781-7789, lane C 7791-7799; 7777 stays free for the owner).

## Every lane
- The app cuts a new session's worktree from the **local** `main`: before starting one, run `git fetch origin && git fetch . origin/main:main` (safe while `main` is checked out nowhere).
- Own worktree; branches `claude/<lane>-<item>` from fresh `origin/main`; one item = one branch = one PR.
- One Unreal process at a time on this PC. Take the lock before any build, commandlet or game launch and release it right after:
  `mkdir -p "D:/fps 5.8/Saved/RixeTeam" && mkdir "D:/fps 5.8/Saved/RixeTeam/ue.lock"` ... `rmdir "D:/fps 5.8/Saved/RixeTeam/ue.lock"`.
  Also check `tasklist` for Unreal processes of sessions that do not use the lock. A lock with no Unreal process running is stale. `Tools/verify.ps1` takes the lock itself and reclaims one whose holding script died; a hand-made lock is never reclaimed automatically.
- Stop only the processes you started (by PID), never `taskkill /IM`.
- Ship your own PRs only (see `FIELD_NOTES.md`); never update or merge another session's PR or branch.
- A SUIVI merge conflict is resolved by keeping both sections.
- Unreal is the slow part: after updating a branch from `main`, run `Tools/verify.ps1` again only if the merge brought changes under `Source/`, `Content/`, `Config/` or `fps.uproject`; otherwise CI is enough (state the verified commit in the PR body). Keep the same worktree from item to item so builds stay incremental.
- Between items check the plan usage (`get_usage`); commit and push often; above 95 % of the 5-hour window finish, push and write a short handoff.
- Item done: take the next approved item inside your own files. None left: say so and stop, do not invent scope.
