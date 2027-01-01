# thengine agent guide

[architecture rules](docs/Architecture.md) regardless of which coding agent
is working in this repository. Start from the [public API index](docs/API/README.md);
inspect the real public headers for exact signatures and preserve compatibility.
For browser or mobile work, also read [the WebGPU guide](docs/Web.md).

## Working rules
- Code uses the public C++20 SDL-free API. Keep platform/backend calls
  inside the engine, keep game-specific rules inside games, and prefer
  extending existing systems over parallel implementations.
- The public API is frozen: additive compatible extensions only. Preserve
  older applications and explicitly retain deprecated interfaces.
- Keep GPU resources and reusable buffers alive across frames; allocate at
  load time, bound simulation work and observe backend capacity limits.
- For input changes, preserve genuine keyboard/mouse/controller interaction
  and test touch cancellation, focus, multi-contact ownership and fullscreen.
- Check nearby examples before implementing a feature: sandbox, vectorbox,
  animbox, linkotahti and ottiaiset.
- Build the changed targets, run relevant CTest tests and browser shell tests
  for web changes. Distinguish automated checks from real-device validation.
  Update the API and user documentation when a public capability changes.
- Persistent game data must follow the save versioning and migration rules in
  Architecture.md; preserve old saves and test migrations before release.
- User-facing documentation and error messages are in English.
- The optional skills in .agent/skills include some legacy game-specific
  examples. Apply those only to the appropriate project; they do not
  override the engine architecture rules.

## Git workflow (mandatory, check before editing any file)

Applies to every task and every agent. Details: docs/Architecture.md, "Git Workflow".

- Before the first edit, create a task branch in its own worktree and work only there:
  `git worktree add ../spacedrifter-task-<number> -b task-<number> master`
- The main checkout stays on `master`. Never edit task code in it, switch its branch, or commit task work to `master`.
- Merge into `master` only after Erno has accepted the task. Finishing the work or passing tests is not acceptance.
- After the merge, remove the worktree and delete the branch.

## Build sanity
- Absolutely no warnings or errors in the build. Everything must compile cleanly. Fix before committing, if necessary.

## Token efficiency (Säästöliekki, default)

- Start with targeted searches. Never dump entire files over ~200 lines. Inspect only matching symbols, relevant surrounding lines or diff hunks.
- Always read both required architecture documents in full, in sections if needed.
- Keep command output minimal. After code changes, build affected targets silently and show only errors and warnings.
- Run relevant tests and summarize results. Include only the log excerpts needed to diagnose failures.
- Prefer deterministic simulations for gameplay checks. Use screenshots or video when visual verification matters.
- Avoid unrelated refactoring and speculative investigation.
- Keep progress updates and final reports concise. Avoid repeating established context.
- Record key findings, test results and commit IDs in the relevant Storysmith task for handoff.
