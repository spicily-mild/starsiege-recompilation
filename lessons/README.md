# Lessons

What workers found out about getting Borland C++ 5.02 to emit the original's bytes. One file per
topic. Every entry starts with **what you see in `ssm diff` or `ssm data`** (the instructions, the
register or slot that differs, the verdict line, the pool bytes), because that is what you have
when you need it; then the cause and the source form that fixes it; then one to three functions it
was confirmed on.

    grep -rn "fstp st(0)" lessons/        # search by the instructions in front of you
    grep -rn "sbb" lessons/               # or a fragment of them
    grep -rn "_STCON0_" lessons/          # or the symbol a verdict names

| file | about |
|---|---|
| `inlines.md` | engine, record and runtime inlines, point and matrix forms, temporaries and struct copies |
| `registers.md` | which variable gets a register: the budget, locals that should or should not exist, probe hits |
| `frames.md` | frame size and slot order: arrays, declaration order, inline parameters, dead slots |
| `control-flow.md` | `&&` and nested `if`, `||` joins, early returns, `continue`, ternaries, loops, `switch`, arithmetic shape |
| `types.md` | `bool` and `UInt8`, `int` and `Int32`, typed members against `void *` and views, bit-pattern floats |
| `data.md` | a file's statics, string pool and constants; REF on `_DATA`/`_BSS` |
| `units.md` | the original's translation units: pool lead and include order, header statics and the series, `_STCON0_`, registrations, folding files |
| `structure.md` | twins and Tribes, members against free functions, missing, invented and forwarding functions, vtables, constructors |
| `tool.md` | how `ssm` behaves and where it misleads |
| `rules.tsv` | the mechanical lessons as rewrites `bin/ssm sweep NAME` tries tree-wide |

Each file opens with a line listing its `##` headings; related symptoms sit together under one.

## Adding one

While you work, add a line as soon as something is confirmed by a function reaching MATCH or
clearly improving:

    bin/ssm lesson '<topic>: `<what the diff shows>` -> <cause; the source form>. (<function>, <file>)'

It goes to an inbox that every checkout on the machine shares, so workers running now see it
(`bin/ssm lesson` prints it).

Do not add guesses, and do not repeat what a topic file already says: grep first. Between rounds
the coordinator moves the shared inbox into `inbox.md` here and then into the topic files, merges
duplicates and deletes what a later function contradicted. A lesson goes into a topic file, never
into `AGENTS.md`, which keeps only the ten that pay most often.
