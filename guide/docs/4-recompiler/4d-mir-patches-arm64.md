# 4d. MIR patches and ARM64

!!! note "Not written yet"
    This chapter is a stub. Every chapter follows the same shape: what you
    will learn, how the hardware behaves, how we found it out, how our code
    does it, try it, what went wrong.

## Drawn from TECHNICAL.md

**Sections**:

- Logical immediates in MIR's ARM64 back end
- A byte-swap instruction in MIR
- Why the inlined helpers did not help on ARM64: MIR's ARM64 code

**Folded in**:

- Block entry on ARM64 after steps 1-3: arriving at a block, not its prologue

**What went wrong (case boxes)**:

- Scud on ARM64: a NaN's sign differs between the interpreter and translated code
- Scud crashed on ARM64: MIR's leaf functions and x18
