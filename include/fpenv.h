/* The port's floating point environment of the simulation (src/fpenv.c). The shared arithmetic is SSE2's
   (docs/lockstep.md, deterministic math): its results follow MXCSR's rounding and its flush and denormal modes, which
   a driver, an overlay or a hook in the process can change on one machine. Direct3D 8's device sets the x87 unit to
   single precision (no D3DCREATE_FPU_PRESERVE); the simulation does no x87 arithmetic, but the rounding control is
   fixed there too. */
#ifndef FPENV_H
#define FPENV_H

/* sets MXCSR to round to nearest, no flush to zero, no denormals as zero, every exception masked, and the x87
   unit's rounding to nearest with its exceptions masked, keeping its precision; traces the first time either was
   found otherwise ("fpenv: ...") */
void fpenv_Fix(void);

#endif
