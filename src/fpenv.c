/* fpenv.c -- the port's floating point environment of the simulation (fpenv.h) */
#include "fpenv.h"
#include "netsum.h"

#define FPENV_MXCSR 0x1f80        /* the exceptions masked; round to nearest, no FTZ, no DAZ */
#define FPENV_MXCSR_FLAGS 0x3f    /* the sticky exception flags, which say nothing of the mode */
#define FPENV_X87 0x003f          /* the exceptions masked, round to nearest */
#define FPENV_X87_MODE 0x0c3f     /* the rounding control and the exception masks; the precision is Direct3D's */

static int fpenv_Traced;

void fpenv_Fix(void) {
  unsigned int csr;
  unsigned short cw, fixed;

  __asm__ volatile("stmxcsr %0" : "=m"(csr));
  __asm__ volatile("fnstcw %0" : "=m"(cw));
  fixed = (unsigned short)((cw & ~FPENV_X87_MODE) | FPENV_X87);
  if ((csr & ~FPENV_MXCSR_FLAGS) == FPENV_MXCSR && cw == fixed)
    return;
  if (!fpenv_Traced) {
    netsum_Trace("fpenv: MXCSR 0x%04x, x87 control 0x%04x found; set to 0x%04x, 0x%04x", csr, cw,
                 FPENV_MXCSR | (csr & FPENV_MXCSR_FLAGS), fixed);
    fpenv_Traced = 1;
  }
  csr = FPENV_MXCSR | (csr & FPENV_MXCSR_FLAGS);
  __asm__ volatile("ldmxcsr %0" : : "m"(csr));
  __asm__ volatile("fldcw %0" : : "m"(fixed));
}
