# 4c. Linking and the dispatcher

!!! note "Not written yet"
    This chapter is a stub. Every chapter follows the same shape: what you
    will learn, how the hardware behaves, how we found it out, how our code
    does it, try it, what went wrong.

## Drawn from TECHNICAL.md

**Sections**:

- Block linking: blocks run one after another in the dispatcher
- The helpers as macros: no calls in translated code
- The code-hit test with two lookups
- The poll skip for rotated loops; no chain break at loops it never takes

**What we tried and why it went**:

- Blocks that run on past a bc not taken: fewer calls, no faster
