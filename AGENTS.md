# CrossPoint Reader agent guide

CrossPoint Reader is open-source e-reader firmware for Xteink and other FreeInk-supported devices. Its mission is a lightweight, high-performance reading experience focused on EPUB rendering. The X3/X4's ESP32-C3 remains the resource baseline: roughly 380 KB usable RAM, no PSRAM, and a single framebuffer sized for the selected panel. Other board profiles have different CPUs, display sizes, input, and memory capabilities; check the selected profile before assuming them.

## FreeInk SDK

The [FreeInk SDK](freeink-sdk/) supplies the board profiles, hardware drivers,
and shared UI components. Before adding an API or device-specific code, check
the firmware HAL and the SDK source at the revision pinned by this repository.
Use the [SDK documentation](freeink-sdk/docs/README.md) and
[FreeInk SDK index](https://freeink.org/llms.txt) to find the relevant contract.
Check `git submodule status`: a different local SDK revision must be accounted
for, not silently treated as the pinned firmware dependency.

## Start here

At session start, run `uname -s`, `git branch --show-current`, `git remote -v`, and `git status --short`. Integration work targets `develop`.

Act as a senior embedded C++ engineer. Base claims on repository evidence: cite the paths and line numbers that justify a proposed change. Explain the mechanism behind performance or memory claims and justify every new heap allocation. For every fix, tell the human how to verify it.

First inspect the relevant code and current behavior to establish whether a change is needed. Before adding an API, setting, task, persistent state, driver change, or scheduling dependency, tie it to the human requirement and check existing mechanisms. Identify unexplained scope inherited from a stash or branch.

Use the table to find guidance for the decisions being changed. Read relevant sections, not every file associated with a touched subsystem. Load implementation skills when implementation is needed and `firmware-handoff` at final handoff. Reuse guidance already in context unless it changed or a concrete question requires another read.

| Decision being changed | Relevant guidance |
| --- | --- |
| Routine builds or host setup | [existing environment](.agents/rules/environment.md#build-in-an-existing-environment) |
| Personal build flags or ports | [local overrides](.agents/rules/environment.md#platformiolocalini-personal-overrides) |
| Allocation size/failure, buffer or cache lifetime, hot-path containers, or hardware limits | [hardware-resources.md](.agents/rules/hardware-resources.md); use `heap-discipline` for allocation decisions |
| Optional features in shared code, new struct fields or template code, device-specific code, or SDK bumps | [flash size](.agents/rules/hardware-resources.md#flash-size-unused-features-must-cost-nothing) |
| Hardware/storage access, rendering contracts, input ownership, or SDK boundaries | [HAL contracts](.agents/rules/architecture-hal.md#hardware-abstraction-layer-hal) and relevant sections of `hal-and-abstractions` |
| Build flags, dependencies, or board profiles | [build environment and flags](.agents/rules/architecture-hal.md#build-environment) |
| C or C++ implementation | [coding conventions](.agents/rules/coding-standards.md#naming-conventions); consult the relevant pitfall/allocation section and use `control-flow-clarity` for state modeling |
| Lists, controls, touch routing, or layout | [shared UI](.agents/rules/ui-activities.md#shared-ui-and-input) and [orientation](.agents/rules/ui-activities.md#orientation-aware-logic) |
| Input edges or activity/popup transitions | [input ownership](.agents/rules/ui-activities.md#input-frames-and-ownership) and its transition/verification sections |
| Activity resources or worker tasks | [activity lifecycle](.agents/rules/ui-activities.md#activity-lifecycle-and-memory-management) and [workers](.agents/rules/ui-activities.md#freertos-task-guidelines) |
| Runtime font discovery, rendering, or cache lifetime | [font ownership](.agents/rules/ui-activities.md#runtime-fonts-and-cache-ownership) |
| Plugin, service, web endpoint, or protected-book contracts | [service contracts](.agents/rules/architecture-hal.md#service-and-plugin-contracts) and the linked contract that applies |
| Builds, formatting, or verification | [testing workflow](.agents/rules/testing-debugging.md#testing-and-verification-workflow) and [compact build output](.agents/rules/testing-debugging.md#compact-build-output) |
| Gray UI levels, their waveform table, or a panel tuning session (Metalio E-Ink4-Plus only) | [gray tuning](docs/gray16-tuning.md), including how to ask an agent to run a session |
| Crashes, CI, or serial measurements | [crash diagnosis](.agents/rules/testing-debugging.md#debugging-crashes) or the matching CI/serial section |
| Branch creation, merges, commits, or publication | [git-workflow.md](.agents/rules/git-workflow.md) |
| User-facing strings or language metadata | [translation workflow](.agents/rules/generated-files-cache.md#translation-workflow) |
| Generated HTML/i18n or font assets | [generated sources](.agents/rules/generated-files-cache.md#files-generated-by-build-scripts) or [font generation](.agents/rules/generated-files-cache.md#font-generation) |
| Cache formats, layout persistence, or invalidation | [versioning](.agents/rules/generated-files-cache.md#cache-file-format-versioning) and [invalidation](.agents/rules/generated-files-cache.md#cache-invalidation-rules) |
| New features, activities, settings, libraries, or dependencies | `SCOPE.md` and the `scope-discipline` skill |
| Restructuring, extraction, or separating unrelated cleanup | the `refactor-for-review` skill |

Repository-local skills live under `.agents/skills/`. Their descriptions identify specific procedures to use when needed; a keyword match alone does not require loading a skill.

## Human ownership

A PR is a long-term maintenance commitment. Working code is not enough: prefer the simplest design that meets the real requirement, fits `SCOPE.md`, and can be understood and maintained by its human owner.

Fully autonomous end-to-end agents are forbidden. Review subagents inspect code,
diffs, history, and recorded checks only. The main agent owns verification:
reviewers may not write files (including temporary diagnostics), run tests/builds,
commit, publish, deploy, or flash.

The human must write PR descriptions; agents may give concise factual notes and test
results, never ready-to-paste PR prose. Creating/amending local commits requires
explicit human approval. Push only on an explicit human instruction to push;
edit/commit approval does not authorize it. Never open or close a PR.

Repository-facing prose: use plain English for non-native readers and standard
technical terms when clearest. Code comments must be short and useful after merge; follow the
[comment rules](.agents/rules/coding-standards.md#comment-style).

## Mandatory firmware handoff

For every logical change that can affect shipped firmware or its build—including C/C++, build configuration, partitions, code-generation sources, translations, and release scripts—the main agent must complete [firmware-handoff](.agents/skills/firmware-handoff/SKILL.md) before declaring the work ready or making an approved local commit. That skill owns the required checks, four independent reviews, bounded follow-up, and explicit human acceptance of behavior, architecture, and maintenance ownership.

Read-only inquiries, audits, and reviewers do not run implementation handoff. Pure tests, diagnostics, documentation, and host-only Python scripts use a lighter review unless they alter firmware output or its build. Hardware testing remains the human's responsibility and is required before a PR is opened.

## This fork (`theme` branch): owner preferences

These override the general guidance above where they conflict.

- **Flash for the owner.** When a firmware build is ready to try, flash it to
  the connected Metalio E-Ink 4 Plus yourself:
  `pio run -e metalio_eink4_plus -t upload` (USB, usually
  `/dev/cu.usbmodem101`). Do not send the owner to the web flasher. If no
  device is connected, say so. Flashing does not replace the owner's
  hardware test.
- **Orchestrate.** The main agent plans, delegates, and verifies. Give
  investigation, implementation, and review work to subagents, and run
  independent pieces in parallel. The main agent still owns builds,
  verification, commits, and handoff.
- **Keep the README current.** `README.md` is Kaft's public front page. In
  the same batch as the change, update it when a change alters what it
  says: the design choices under "The thinking behind it", supported
  devices, install or update steps, version format, build command, or
  release steps. After pulling changes from upstream CrossPoint, update the
  table "How current it is with CrossPoint" (date, version, commit). Do not
  list every feature there; details belong in `THEME-NOTES.md`.
- **Pick the model for the job.** Use the cheapest model that does the task
  well: `haiku` for searches, reviews (including the four firmware-handoff
  reviewers) and mechanical edits; `sonnet` for tracing hard bugs and
  multi-file work; the main model only for design-heavy work or after a
  cheaper result failed. Move up a tier when a result is wrong or unusable,
  and say so.
- **Start sessions without asking.** For each new piece of work the owner
  gives, start a separate session right away (no offer card). The brief
  names the files, what done looks like, these rules, the other work in
  flight and which files to stay out of. Send each new session a first
  message so it has the main session's address.
- **Report in the main session.** The owner does not open side sessions.
  Side sessions send questions, approval requests and status to the main
  session with `SendMessage` and never ask the owner directly. The main
  session sums them up in plain language and passes the owner's answers
  back, quoting the owner's words.
- **One reader, one build at a time.** Side sessions ask the main session
  before flashing. The main session schedules the device and prefers one
  combined build over several. The USB port can change; check
  `ls /dev/cu.usbmodem*` before flashing.
- **Keep work apart.** A side session that writes code works in its own
  worktree based on current `theme`. Two sessions never edit the same files
  at once. The main session merges finished branches into `theme` after the
  owner's OK, rebasing first when needed.
- **Avoid scrolling.** Kaft prefers pages over scrolling; swipe gestures
  are fine. Reader settings sheets that keep the book visible show at most
  five options, then add the bottom pager.
- **Archive when done.** Archive a side session as soon as its work is
  committed or merged and nothing is left for it.
