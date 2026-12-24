# Working with many agents

For the lead: the session that talks to the user. Briefs to paste: [briefs.md](briefs.md).

## First: is the user's word there?
A group of agents, and any workflow, needs the user's own words ("use a swarm", "up to 8 agents"). If they are missing, work alone and tell the user the sentence from the README. An agreed number is a ceiling, not a goal.

## When not to use agents
- Phases 1 to 4. They are a chain: each step needs the one before. Two agents on the disassembler get in each other's way.
- The kernel (reset, NMI, IRQ, main loop, bank switching). One mind, first, since everybody builds on its names.
- One bug. The one who knows the code finds it sooner than three who must learn it.
- Anything you can check yourself with a few commands.
- When the answer decides what the next question is.

Use them for: address ranges after the kernel is documented; parts of the PC program after the interfaces are written; long test campaigns; a second, unprejudiced look; audits.

## Cutting the work
**Phases 5 and 6: by PRG bank and address range.** On a SNES game eight agents with 8 to 16 KB of code each worked. An NES game has far less code: count the decoded bytes first; three or four agents are
probably enough. The **ball** (movement, flippers, table collision) is one area with one owner, wherever its code lies. A range is a start, not a border of systems: the agent names the areas it finds and says which routines
belong to a neighbour. Give each brief what is known already: big routines, jump tables, suspicions.

**Phases 8 to 14: by part**, with an interface each: `parity`, `checks`, `sound`, `assets`, `video`, `state`, `frontend`, `release`. **Write `docs/PORT.md` first**: rules, table of parts, who owns which
files, function signatures between them. Most collisions are avoided there or nowhere.

A good piece: has one goal, a check that says when it is reached, files nobody else writes, and needs at most one other piece that is not finished.

## Files
- **Each file has one owner.** Others read it and send the owner their finding: file, line, original address, proposed fix, evidence.
- Shared things are **folders with a file for each area**: `cfg/labels.d/<area>.txt`, `cfg/ram.d/<area>.txt`, `c/<area>.c`, `docs/<area>.md`. Then nobody edits the same file.
- Only the lead edits: `CLAUDE.md`, `Makefile`, `docs/PORT.md`, the disassembler, the shared headers, the status table.
- Only the lead runs what changes everybody's files: `make disasm`, `make clean`, any git command that writes.
- Each agent has its **own build folder** (`make pc PCB=build/<name>`) and its own scratch folder (`build/scratch/<name>/`). Never `/tmp` for large files.
- A file that every build picks up by itself (`pc/*.c`) goes into the tree only when it compiles and runs.

## Shared rules for the machine
Write them into `docs/PORT.md`; the briefs point there.
- Emulator runs go through `tools/mesen.py`, which gives out places (six) for the whole machine. The lock files lie at a **fixed** path; if each agent has its own temporary folder and the locks move with it, the
  limit is gone. That happened.
- At most two or three processes for each agent; fewer if `free -m` shows under 3000 MB available. Look at the load before a long run.
- Commands last about a minute. Longer work is split into independent pieces that run side by side. **Every loop has an end and every wait a limit** (`timeout`): one endless loop ran for ten hours.
- Know what `/tmp` is. On many systems it is memory: two Wine folders (1.2 GB each) and sound recordings filled it and probably brought the whole machine down once, with eight agents at work.
- Prefer cleaning up with narrow commands inside the own scratch folder. `rm -rf` elsewhere can wait for a permission that nobody sees.

## Starting
1. `make`, `make test`: note what passes *before* the agents start.
2. Write the briefs, all of them, side by side. Read them as if you knew nothing. Do two own the same file? Does one wait for another?
3. Start them together, in one message. If agents can message each other, write a list of names and **addresses** into `build/ROSTER.txt`; a role name alone does not reach anybody.
4. Tell the user who does what.

While they run, do not do their work. Answer questions; decide between two owners quickly; watch memory, load and disk. If one shows no sign of life, look at its last command: it may be waiting for permission, and then only the
user can help.

## A report is a claim
Each report must have: the result in a line; files made; test results **as printed**, with PASS, FAIL and NODATA; what was not tested and why; names other areas need; missed code entries; faults found in other people's files; open
questions. Nothing about how hard it was.

Check it before you pass it on:

| claim | check |
|---|---|
| "all tests pass" | run the command yourself, on the present tree. Is the *number* of tests plausible? |
| "no differences" | how many comparisons, over what? Read the list of what is ignored. Did it grow since the start? |
| "routine X is verified" | spoil the C (change a constant) and see the test fail. A test that never fails is no test |
| "cannot be reached" | ask for the address and the reason. Look for a table that points there |
| "a bug of the original" | show it in the emulator with the original ROM and the same input |
| "finished" | `git status`: only its own files? Does everything still build *together*? |
| "it was already like that" | compare with the state you noted before the start |
| a document | take three statements and look them up in the disassembly |

Useful surprises from our reports: a fuzzer whose interpreter lacked one instruction had silently skipped several routines. Two areas had both defined the same function, so each passed alone and the whole
did not link. Parallel test runs overwrote each other's build and produced failures that were none.

If a check fails, send the output back to the same agent; it knows the ground. When a piece is accepted, tell the user what was found and *what you checked yourself*.

## Bringing it together
After each round, alone: `make`, everything linked together, `make test`. Add the missed code entries, `make disasm`, `make`, and tell the areas whose ranges grew. Update the status table. Offer the
user a commit.

## When it stops in the middle
Sessions end without warning. Keep that cheap:
- Agents keep their findings in `docs/<area>.md` as they go, not at the end.
- Tools that turned out useful move from scratch into `tools/` at once.
- After a break, first look at what is there: does the tree build? Which files changed last? Write for each unfinished piece `build/handoff/<name>.md`: its brief, last messages, half-done edits, open points.
- Then start **successors**: "your predecessor was cut off; you continue, you do not start over", with the state *you measured* and a numbered list of what is open.
