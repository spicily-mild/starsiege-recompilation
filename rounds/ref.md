# Task note: REF functions

A REF function's bytes equal the original's, but a call or a data reference goes somewhere else.
`bin/ssm tu FILE` prints, for each, what it refers to and where the original's reference goes.
Never change code inside a function that matches in bytes: the fix is in data, includes,
declarations, or which function is called.

- **Into the file's own `_DATA`/`_BSS`**: the statics or the string pool are not laid out as the
  original's. `bin/ssm data FILE` shows ours beside the original's and the first offset where they
  part; `bin/ssm data FILE --why` says which source line or include puts each pool entry there.
  Usual causes: include order (`<grdFile.h>` first gives `.dtb .dtf .sae`; `<simAction.h>` then
  `<grdFile.h>` gives `.sae .dtb .dtf`); statics not in the original's order; a literal that is not
  the original's text (`bin/ssm data 0xVA 64`); a literal first used earlier or later than in the
  original; an initialised static the original has in `_BSS` or the reverse; a static that belongs
  to another unit (its address is far from the file's others).
- **A call to another function than the original's**: `bin/ssm target 0xVA 40` and
  `state/functions.tsv` name the real callee: an overload, a base-class version, a template
  instance for another element type, or a stand-in with the same bytes: call the real one.
- **A global at another address**: two globals of ours that are one in the original, or one
  defined in the wrong unit.
- **`_STCON0_`/`_STDES0_`**: compiler-generated from the unit's globals with constructors, in
  definition order: fix the globals, not the function.

A reference to another file's symbol only settles in a full check: run `bin/ssm scan --check
--base HEAD` every few files. A REF you trace to the tool and not the source: say so with the two
addresses.
