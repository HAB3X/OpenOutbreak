# Integration branch log (agent "integrate", 2026-12-08)

Branch `integration`, cut from openoutbreak-launcher (045d281). Each feature branch is merged in one at a time; this file lists every conflict,
the files, how it was resolved and any behaviour change. Nothing is merged back into the launcher or an agent's branch; nothing is pushed.

## How the merges were made
- Several agents branched from a snapshot commit of the lead's working copy ("Base code from the lead's working copy": aeeeaef, 7c3710b, d5df8a8;
  all three have the identical tree). The launcher has the later, committed state of those same files (b84bea1 and after), so a plain merge
  reports add/add conflicts in files nobody on the branch touched (rules.cpp, cheats.cpp, native_settings.cpp, mods.cpp ...). Before merging such a
  branch the snapshot commit is merged first with `-s ours` (the launcher's content stays; the snapshot becomes the common ancestor), so the real
  merge is a three-way merge of the agent's own changes against the launcher's. No content is lost: the snapshot is older than the launcher's.

## Merges, in order
