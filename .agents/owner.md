# Owner workflow (maxvoltar/kaft-crosspoint only)

These rules are for the Kaft owner's own setup: their device, their sessions
and their repository. Read this file only when `git remote get-url origin`
is `https://github.com/maxvoltar/kaft-crosspoint.git` (or the same repository
over SSH). Forks of Kaft skip it.

They add to the root `AGENTS.md` and `.agents/rules/kaft.md`, and override
them where they conflict.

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
  `ls /dev/cu.usbmodem*` before flashing. Never run two `pio run` at once
  across sessions or subagents: they share `~/.platformio`, and two builds
  installing a tool at the same time can break it. Build only
  `-e metalio_eink4_plus`: the default env needs another version of the
  same `toolchain-riscv32-esp` package, and switching envs breaks it.
- **Keep work apart.** A side session that writes code works in its own
  worktree based on current `theme`. Two sessions never edit the same files
  at once. The main session merges finished branches into `theme` after the
  owner's OK, rebasing first when needed.
- **No scrolling in sheets.** A menu that fills only part of the screen (most
  reader settings) turns pages: at most 60% of the screen height in portrait
  and 80% in landscape, with the bottom pager. Lists that fill the screen top
  to bottom (the chapter picker, the Unread tab) scroll.
- **Archive when done.** Archive a side session as soon as its work is
  committed or merged and nothing is left for it.
