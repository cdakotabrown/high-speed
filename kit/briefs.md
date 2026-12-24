# Briefs to paste

Shortened from briefs that were really used. Fill in every `<...>`; delete lines that do not apply. An agent knows only its brief and the files it names. How to cut and check the work: [swarm.md](swarm.md).

**The common part.** Put this at the end of each brief except the audit:
```
Rules: docs/PORT.md (file ownership, limits of the machine) and the hard rules of CLAUDE.md bind you.
Scratch: build/scratch/<name>/ only. Own build folder: PCB=build/<name>. Never edit src/, never run make clean or make disasm.
Do not start agents. Do not commit. Commands of about a minute, each with a timeout; at most <3> processes at once.
Write findings into your document as you go; you may be cut off.
Never put bytes, text or pictures of the game into a tracked file.
Report as printed: PASS / FAIL / NODATA counts. Say what you did not test. If something contradicts this brief, say so.
```

## Scout
For one question, before the work is cut. Changes nothing.
```
Project <folder>: disassembly of the NES game High Speed (pinball). Read CLAUDE.md and docs/ROM.md. Read-only: change no file outside build/scratch/scout/.
Question: <where does a frame's logic end? which routine draws the level? what are the ranges of the systems in PRG bank 3?>
Use src/bank*.s (lines ending in ? never ran), tools/lua/watch.lua and tools/shots.py.
Report, under 300 words: the answer with addresses; the evidence for each point; what you only suppose; which routines to read next.
```

## Disassembly area
Phase 5, names and documents.
```
Project <folder>: disassembly of the NES game High Speed (pinball: <what the table asks of the player, one sentence>). Read docs/PORT.md, docs/kernel.md and kit/2-understand.md, phase 5.
Your range: PRG bank <..>, $<....>-$<....>, src/bank<..>.s. An address without its bank means nothing. Area name: "<name>"; if you find separate systems, give each a name nobody uses yet.
Known: <large routines, method tables, suspicions>.
Deliver:
1. docs/<area>.md after kit/templates.md: what each routine does, structures with offsets and units, tables, bugs of the original, dead code, open questions.
2. cfg/labels.d/<area>.txt and cfg/ram.d/<area>.txt. Only memory that is surely global; mark guesses "probably".
Prove meanings by watching and changing memory in the emulator, not by reading alone.
Prefer depth where it explains the game. Go on until the range is mapped, or say precisely why not.
Report, under 400 words plus lists: what the range is; key findings; names other areas need; code entry points the disassembly missed (bank, address, evidence); open questions.
```

## C port area
Phase 6. The document exists, or is written along with it.
```
Project <folder>: the NES game High Speed as readable C, checked against the ROM. Read kit/2-understand.md (phase 6), kit/verification.md, docs/<area>.md, and c/<model>.c with
c/tests/<model>.c, which are the model for style.
Your range: PRG bank <..>, $<....>-$<....>. You own c/<area>.c, c/<area>.h, c/tests/<area>.c, docs/<area>.md, cfg/labels.d/<area>.txt, cfg/ram.d/<area>.txt.
Port every routine: real names, original bank and address above each function, no transliterated gotos, no state in C variables, quirks kept and explained.
Test each one: python3 tools/functest.py <area>. NODATA is not a pass: find a scenario, force the situation, or compare on invented states with the ROM's code in the interpreter.
Routines of other areas: declare them extern in your header with their address. Do not write a second copy.
In a test, leave out only true scratch, with the reason beside it.
Report, under 400 words: PASS/FAIL/NODATA; routines not ported or not tested, and why; faults found in other areas (file, line, address, fix); bugs of the original.
```

## Ball, flippers, table
Phase 6. One owner for all of it; nobody else edits these files. The brief is advice: nobody has read this code yet, so correct it when the code says otherwise.
```
Project <folder>: the NES game High Speed. You own the ball: movement, collision with the table, flippers, bumpers, plunger, tilt. Read kit/2-understand.md ("The ball"), kit/verification.md, docs/kernel.md.
Known: <addresses of position and speed, who writes them (tools/lua/watch.lua)>.
You own c/ball.c, c/ball.h, c/tests/ball.c, docs/ball.md, cfg/labels.d/ball.txt, cfg/ram.d/ball.txt, tools/check_ball.py.
1. docs/ball.md: units and fraction bits of position and speed; the order of steps in a frame; how surfaces are stored; how a moving flipper acts; where a random number is drawn.
2. C with the same steps in the same order, integers only, every rounding, carry and overflow as in the ROM. No tidier formula, even if it "must be equal".
3. Function tests on captures of every target; then fuzz against the ROM's routine: every pixel of the table, a grid of speeds, all flipper positions.
4. Whole flights: ROM code and C from the same state, frame by frame until the ball drains; stop at the first difference.
5. Places where the original lets the ball through or holds it for ever: keep, document.
Report: comparisons made, first differences found and their cause; parts of the table never reached; states excluded, each with a reason.
```

## Independent verifier
A second look by somebody who did not write it. Do not tell it what you expect.
```
Project <folder>. Somebody claims: "<claim, exactly as reported>". Find out whether it is true. You did not write this code; do not repair it.
Read the source and the test, not the report's explanation. Code: <files>. Original: PRG bank <..>, $<....>, src/bank<..>.s.
Try to break it: values at the edges (0, $7F/$80, $FF/$00, page borders), the carry on entry, index wrap, highest speed, empty and full tables, situations the captures lack.
Is the test able to fail? Spoil a copy in your scratch folder and see. Is something ignored that matters?
Report, under 300 words: holds / does not hold / cannot be decided, with the command and output that show it; the smallest failing case; what you did not look at.
```

## Test writer
```
Project <folder>. Goal: every routine in <c/...> is compared with the ROM's own code, or it is proven that nothing reaches it.
Read kit/verification.md, docs/coverage.md, and the project's function test, 6502 interpreter and fuzzer: <files>. You own <tools/check_....py, tools/fuzz/...>, not c/.
State measured today: <output>. Open: <gaps from the coverage tool>.
Run the ROM's routine in the interpreter and the C on the same invented memory; compare all 2 KiB of RAM, results, flags the callers use, and the order of register writes. Start from captures and change a few values the routine reads.
Count skipped calls: a routine whose calls are all skipped has not been tested. States the game cannot produce may be excluded, each with its reason next to it.
Decide for each difference: fault of the C, of the test, or an impossible state. Send faults of the C to the owner.
Quick form: one to two minutes in all, split into independent jobs, each with a timeout that ends the whole process group.
Report: table of check, comparisons, result; faults; gaps left, each with a reason.
```

## Parity
Phase 9, one agent for the whole time.
```
Project <folder>. Goal: the program behaves like the ROM, logic frame by logic frame, in every scenario of cfg/scenarios.json. Read kit/verification.md, kit/traps-nes.md, docs/kernel.md, docs/PORT.md.
State: <which scenarios pass, where the others differ first>.
You own pc/parity.*, tools/pclockstep.py, the Lua probe, cfg/scenarios.json, docs/parity.md.
1. For each first difference find the cause: the C, the probe or the scenario. Say which, and why.
2. Never exclude real state to get a pass. Each excluded byte: reason in the probe, evidence in docs/parity.md (overwrite it with random values in the original; the log must stay the same).
3. Compare pictures of every <200>th frame, too.
4. The ball's position and speed are compared after every frame. Whole games to the last ball, not only short runs.
5. Add scenarios until every stage, bonus round and menu has been visited; a scenario that does not get there fails.
Report: table of scenario, seeds, frames, result; causes; what is excluded; what is not covered.
```

## PC part
Phases 8 to 14: sound, video, state, frontend, assets, release.
```
You are `<part>` in a team of <n> turning High Speed (NES) into a PC program. Folder <folder>. Read docs/PORT.md (rules, owners, interfaces) and docs/<part>.md first. Teammates' addresses: build/ROSTER.txt.
Goal: <one sentence>. State now: <what works, what fails, with commands>.
Do: 1. <...> 2. <...> 3. a check, tools/check_<part>.py, that needs no window and exits with 1 on a fault. 4. docs/<part>.md: how it works, what was measured, what is untested.
You own: <files>. The interface to others is in docs/PORT.md; ask the lead before you change it.
In parity mode nothing you add may have an effect.
Report: what works, with check results; the interface as it is; what differs from the original; what is untested.
```

## Docs
```
Project <folder>. Make <docs/...md> true and readable for <somebody who knows the NES but not this project>. You own only that file.
Check each statement against source and tools; run each command you print. Take numbers from fresh output, with date. Delete what is out of date. Mark what nobody has verified.
Plain sentences, tables for lists of facts. No bytes, text or pictures of the game; no names, addresses or paths of persons.
Report: what was wrong and is corrected; what you could not verify.
```

## Audit
For ideas or for faults. Read-only.
```
Read-only audit of <folder>. Do not edit, create or delete files anywhere but in build/scratch/audit-<name>/. Do not commit.
Goal: <what would make this better for a player? | what is wrong in ...?>. Your part: <flow | controls | menus and files | picture and sound>, files <...>.
Use the program: scripted runs, pictures you look at. Rules that stand: the game's logic does not change in Enhanced, least of all the ball.
Check each finding in the code or in a picture and name file:line. Mark what you infer. Do not propose what exists.
Report, at most 900 words: ranked table (idea | what the player gets | file:line | size S/M/L | risk); then real faults with evidence; then rejected ideas, a line each.
```

## Successor
When an agent was cut off.
```
You are `<part>`. Your predecessor was cut off in the middle; you continue, you do not start over.
Read docs/PORT.md, docs/<part>.md, build/handoff/<part>.md (brief, last messages, half-done edits).
State I measured today: <commands and their output>. Open: 1. <...> 2. <...>
First check that the edit in <file> is complete and that everything builds.
```
