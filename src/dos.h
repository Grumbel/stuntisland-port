/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#ifndef STUNT_DOS_H
#define STUNT_DOS_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <unicorn/unicorn.h>

enum { DOS_FILE_HANDLES = 32 };

typedef struct {
    uint16_t ax, bx, cx, dx, ds, es, cs, ip;
    uint32_t flags;
} DosRegs;

typedef struct {
    int root;
    uint16_t psp, end, next_segment, strategy, umb;
    uint8_t drive;
    uint32_t dta;
    FILE *files[DOS_FILE_HANDLES];
} Dos;

bool dos_interrupt(Dos *dos, uc_engine *cpu, DosRegs *regs);
void dos_close_files(Dos *dos);

#endif
