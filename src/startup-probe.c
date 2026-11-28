/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#include "mz.h"

#include <SDL3/SDL.h>
#include <unicorn/unicorn.h>

#include <stdio.h>
#include <stdlib.h>

enum {
    REAL_MODE_SIZE = 1024 * 1024,
    LOAD_SEGMENT = 0x1000,
    CONVENTIONAL_END = 0xa000,
    INSTRUCTION_LIMIT = 10000
};

typedef struct {
    bool reached_interrupt;
    uc_err error;
} Trace;

static void trace_interrupt(uc_engine *cpu, uint32_t vector, void *user)
{
    Trace *trace = user;
    uint16_t ax = 0, bx = 0, cs = 0, ip = 0;
    int registers[] = { UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CS, UC_X86_REG_IP };
    void *values[] = { &ax, &bx, &cs, &ip };

    trace->error = uc_reg_read_batch(cpu, registers, values, SDL_arraysize(registers));
    if (trace->error == UC_ERR_OK) {
        printf("INT %02x at %04x:%04x AX=%04x BX=%04x\n",
               (unsigned)vector, cs, (uint16_t)(ip - 2), ax, bx);
        trace->reached_interrupt = true;
    }
    uc_err stop = uc_emu_stop(cpu);
    if (trace->error == UC_ERR_OK)
        trace->error = stop;
}

static bool run_to_interrupt(const uint8_t *image, const MzEntry *entry)
{
    uc_engine *cpu = NULL;
    uc_err error = uc_open(UC_ARCH_X86, UC_MODE_16, &cpu);
    if (error != UC_ERR_OK) {
        fprintf(stderr, "Unicorn: %s\n", uc_strerror(error));
        return false;
    }

    uint64_t image_address = LOAD_SEGMENT * 16;
    uint64_t psp_address = (uint64_t)entry->psp * 16;
    uint64_t start = (uint64_t)entry->cs * 16 + entry->ip;
    uint8_t psp[256] = { 0xcd, 0x20, CONVENTIONAL_END & 0xff, CONVENTIONAL_END >> 8 };
    psp[0x81] = '\r';

    int registers[] = {
        UC_X86_REG_CS, UC_X86_REG_IP, UC_X86_REG_SS, UC_X86_REG_SP,
        UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_EFLAGS
    };
    uint32_t flags = 0x0202;
    void *values[] = {
        (void *)&entry->cs, (void *)&entry->ip, (void *)&entry->ss, (void *)&entry->sp,
        (void *)&entry->psp, (void *)&entry->psp, &flags
    };
    Trace trace = {0};
    uc_hook hook;

    error = uc_mem_map(cpu, 0, REAL_MODE_SIZE, UC_PROT_ALL);
    if (error == UC_ERR_OK)
        error = uc_mem_write(cpu, psp_address, psp, sizeof(psp));
    if (error == UC_ERR_OK)
        error = uc_mem_write(cpu, image_address, image, entry->image_size);
    if (error == UC_ERR_OK)
        error = uc_reg_write_batch(cpu, registers, values, SDL_arraysize(registers));
    if (error == UC_ERR_OK)
        error = uc_hook_add(cpu, &hook, UC_HOOK_INTR, trace_interrupt, &trace, 1, 0);
    if (error == UC_ERR_OK)
        error = uc_emu_start(cpu, start, REAL_MODE_SIZE, 1000000, INSTRUCTION_LIMIT);
    if (error == UC_ERR_OK)
        error = trace.error;
    uc_close(cpu);

    if (error != UC_ERR_OK)
        fprintf(stderr, "Unicorn: %s\n", uc_strerror(error));
    else if (!trace.reached_interrupt)
        fprintf(stderr, "Guest reached the execution limit before any interrupt\n");

    return error == UC_ERR_OK && trace.reached_interrupt;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s STUNT.EXE\n", argv[0]);
        return 2;
    }

    size_t file_size;
    uint8_t *file = SDL_LoadFile(argv[1], &file_size);
    if (!file) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }

    size_t capacity = CONVENTIONAL_END * 16 - LOAD_SEGMENT * 16;
    uint8_t *image = malloc(capacity);
    if (!image) {
        SDL_free(file);
        fprintf(stderr, "Could not allocate the load image\n");
        return 1;
    }
    MzEntry entry;
    const char *error = mz_load_lz91(file, file_size, LOAD_SEGMENT, image, capacity, &entry);
    SDL_free(file);

    bool ok = false;
    if (error) {
        fprintf(stderr, "%s\n", error);
    } else {
        printf("%zu bytes, %zu relocations, entry %04x:%04x, stack %04x:%04x, PSP %04x\n",
               entry.image_size, entry.relocations, entry.cs, entry.ip,
               entry.ss, entry.sp, entry.psp);
        ok = run_to_interrupt(image, &entry);
    }

    free(image);
    return ok ? 0 : 1;
}
