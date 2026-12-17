#include <stdio.h>
#include <string.h>
#include <x86emu.h>

#include <edos/dos.h>

static uint8_t memory[DOS_MEMORY_SIZE];
static int status = 1;

static int call_kernel(unsigned number, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    int result;
    __asm__ volatile ("int $0x80" : "=a"(result) :
                      "a"(number), "b"(a), "c"(b), "d"(c), "S"(d) : "memory", "cc");
    return result;
}

static unsigned guest_memory(x86emu_t *emu, u32 address, u32 *value, unsigned type)
{
    unsigned kind = type & ~255u;
    unsigned width = type & 255;
    unsigned bytes = width == X86EMU_MEMIO_8_NOPERM ? 1 :
                     width <= X86EMU_MEMIO_32 ? 1u << width : 0;
    unsigned offset = address - DOS_MEMORY_BASE;
    if (!bytes || kind >= X86EMU_MEMIO_I || offset >= sizeof(memory) ||
        bytes > sizeof(memory) - offset) {
        fputs(kind >= X86EMU_MEMIO_I ? "DOS: direct hardware I/O denied\n" :
                                     "DOS: address outside program memory\n", stderr);
        *value = 0;
        x86emu_stop(emu);
        return X86EMU_ACC_INVALID;
    }
    if (kind == X86EMU_MEMIO_W) {
        for (unsigned i = 0; i < bytes; ++i)
            memory[offset + i] = *value >> (8 * i);
    } else {
        *value = 0;
        for (unsigned i = 0; i < bytes; ++i)
            *value |= (uint32_t)memory[offset + i] << (8 * i);
    }
    return 0;
}

static void character(unsigned ch)
{
    putchar(ch);
    fflush(stdout);
}

static int console_string(x86emu_t *emu)
{
    unsigned offset = emu->x86.R_DS * 16u + emu->x86.R_DX - DOS_MEMORY_BASE;
    if (offset < sizeof(memory)) {
        unsigned length = sizeof(memory) - offset;
        if (length > 0x10000u - emu->x86.R_DX)
            length = 0x10000u - emu->x86.R_DX;
        const uint8_t *end = memchr(memory + offset, '$', length);
        if (end) {
            fwrite(memory + offset, 1, end - (memory + offset), stdout);
            fflush(stdout);
            emu->x86.R_AL = '$';
            return 1;
        }
    }
    emu->x86.R_AX = 5;
    emu->x86.R_FLG |= 1;
    return 1;
}

static int guest_interrupt(x86emu_t *emu, u8 vector, unsigned type)
{
    unsigned function = emu->x86.R_AH;
    if ((type & 255) != INTR_TYPE_SOFT) {
        fprintf(stderr, "DOS: CPU exception %02x\n", vector);
        x86emu_stop(emu);
        return 1;
    }
    if (vector == 0x20 || (vector == 0x21 && (function == 0 || function == 0x4c))) {
        status = vector == 0x21 && function == 0x4c ? emu->x86.R_AL : 0;
        x86emu_stop(emu);
        return 1;
    }
    if (vector == 0x10 && function == 0x0e) {
        character(emu->x86.R_AL);
        return 1;
    }
    if (vector == 0x16 && function == 0) {
        int key = getchar();
        emu->x86.R_AX = key == EOF ? 0 : (unsigned char)key;
        return 1;
    }
    if (vector == 0x21) {
        if (function == 2) {
            character(emu->x86.R_DL);
            emu->x86.R_AL = emu->x86.R_DL;
            return 1;
        }
        if (function == 9)
            return console_string(emu);
        if (function == 0x30) {
            emu->x86.R_AX = 4;
            emu->x86.R_BX = emu->x86.R_CX = 0;
            return 1;
        }
    }
    if (vector == 0x13 || vector == 0x21) {
        struct dos_frame frame = {
            emu->x86.R_AX, emu->x86.R_BX, emu->x86.R_CX, emu->x86.R_DX,
            emu->x86.R_SI, emu->x86.R_DI, emu->x86.R_DS, emu->x86.R_ES, emu->x86.R_FLG
        };
        if (!call_kernel(NtDosInterrupt, vector, (uintptr_t)&frame, 0, 0)) {
            emu->x86.R_AX = frame.ax;
            emu->x86.R_BX = frame.bx;
            emu->x86.R_CX = frame.cx;
            emu->x86.R_DX = frame.dx;
            emu->x86.R_FLG = (emu->x86.R_FLG & ~1u) | (frame.flags & 1);
            return 1;
        }
    }

    emu->x86.R_AX = 1;
    emu->x86.R_FLG |= 1;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 1;
    struct dos_start start;
    int result = call_kernel(NtDosLoadProgram, (uintptr_t)argv[1], (uintptr_t)argv[2],
                             (uintptr_t)memory, (uintptr_t)&start);
    if (result) {
        fprintf(stderr, "DOS: cannot load %s%s\n", argv[1], result == -13 ?
                " (launch from the DDOS console)" : " (missing or invalid COM/MZ image)");
        return 1;
    }

    x86emu_t *emu = x86emu_new(0, 0);
    if (!emu) {
        fputs("DOS: cannot allocate emulator\n", stderr);
        return 1;
    }
    x86emu_set_memio_handler(emu, guest_memory);
    x86emu_set_intr_handler(emu, guest_interrupt);
    x86emu_set_seg_register(emu, emu->x86.R_CS_SEL, start.cs);
    x86emu_set_seg_register(emu, emu->x86.R_SS_SEL, start.ss);
    x86emu_set_seg_register(emu, emu->x86.R_DS_SEL, DOS_MEMORY_BASE / 16);
    x86emu_set_seg_register(emu, emu->x86.R_ES_SEL, DOS_MEMORY_BASE / 16);
    emu->x86.R_EIP = start.ip;
    emu->x86.R_SP = start.sp;
    x86emu_run(emu, 0);
    x86emu_done(emu);
    return status;
}
