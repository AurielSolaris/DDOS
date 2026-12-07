bits 16
section .entry progbits alloc exec nowrite align=1
global _start
extern qemu_ram_kib
extern kernel_main, __bss_start, __bss_end, load_protected_idt, restore_protected_idt
extern x86_domains_configure, x86_native_configure

KERNEL_BASE equ 0x10000
KERNEL_SEGMENT equ KERNEL_BASE >> 4
DOMAIN_ARENA_OFFSET equ 0x30000
CODE32 equ 0x08
DATA32 equ 0x10
CODE16 equ 0x18
DATA16 equ 0x20

_start:
    cli
    cld
    mov ax, cs
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov esp, 0xfff0
    xor eax, eax
    mov di, __bss_start
    mov cx, __bss_end
    sub cx, di
    rep stosb

    mov [boot_drive], dl
    push ds
    int 0x12
    pop ds
    movzx eax, ax
    shl eax, 10
    mov [conventional_end], eax
    mov ah, 0x88
    push ds
    int 0x15
    pop ds
    jc .no_extended
    mov [extended_kib], ax
.no_extended:
    in al, 0x92
    and al, 0xfe
    or al, 2
    out 0x92, al

    lgdt [gdtr]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp dword CODE32:protected_entry

section .text progbits alloc exec nowrite align=1
bits 32
global platform_putc, platform_getc, platform_try_getc, platform_clear, platform_read
global platform_cursor, platform_erase_line
global platform_ram_kib
global platform_has_mouse, platform_mouse_pending, platform_mouse_read
global platform_uses_bios, platform_boot_option

protected_entry:
    mov ax, DATA32
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov eax, KERNEL_BASE
    call load_protected_idt
    mov eax, [conventional_end]
    sub eax, KERNEL_BASE + DOMAIN_ARENA_OFFSET
    jc .kernel
    sub esp, 4
    push eax
    push dword DOMAIN_ARENA_OFFSET
    push dword KERNEL_BASE
    call x86_domains_configure
    add esp, 16
    movzx eax, word [extended_kib]
    shl eax, 10
    sub esp, 8
    push eax
    push dword 0x100000 - KERNEL_BASE
    call x86_native_configure
    add esp, 16
.kernel:
    call kernel_main
.halt:
    hlt
    jmp .halt

platform_putc:
    mov eax, [esp + 4]
    mov ecx, putc
    jmp call_bios

platform_getc:
    mov ecx, getc
    jmp call_bios

platform_try_getc:
    mov ecx, try_getc
    jmp call_bios

platform_clear:
    mov ecx, clear
    jmp call_bios

platform_cursor:
    mov dh, [esp + 4]
    mov dl, [esp + 8]
    mov ecx, cursor
    jmp call_bios

platform_erase_line:
    mov ecx, erase_line
    jmp call_bios

platform_read:
    mov eax, [esp + 4]
    mov edx, [esp + 8]
    mov ecx, read
    jmp call_bios

platform_ram_kib:
    jmp qemu_ram_kib

platform_has_mouse:
platform_mouse_pending:
platform_mouse_read:
platform_boot_option:
    xor eax, eax
    ret

platform_uses_bios:
    mov eax, 1
    ret

call_bios:
    pushad
    jmp CODE16:protected16

bits 16
protected16:
    mov si, DATA16
    mov ds, si
    mov es, si
    mov fs, si
    mov gs, si
    mov ss, si
    mov esi, cr0
    and esi, ~1
    mov cr0, esi
    jmp KERNEL_SEGMENT:real_entry

real_entry:
    mov si, cs
    mov ds, si
    mov es, si
    mov fs, si
    mov gs, si
    mov ss, si
    lidt [real_idtr]
    sti
    call cx
    cli
    cld
    mov esi, cr0
    or esi, 1
    mov cr0, esi
    jmp dword CODE32:protected_return

bits 32
protected_return:
    mov si, DATA32
    mov ds, si
    mov es, si
    mov fs, si
    mov gs, si
    mov ss, si
    mov [esp + 28], eax
    call restore_protected_idt
    popad
    ret

bits 16
putc:
    out 0xe9, al
    pushad
    push ds
    push es
    cmp al, 32
    jb .teletype
    push ax
    mov bl, 7
    test ah, 1
    jz .attribute
    mov bl, 0x70
.attribute:
    xor bh, bh
    mov cx, 1
    mov ah, 9
    int 0x10
    pop ax
.teletype:
    mov ah, 0x0e
    mov bx, 0x0007
    int 0x10
    pop es
    pop ds
    popad
    ret

service_keyboard:
    ; A PIC reinitialization at a native task switch can discard a
    ; keyboard IRQ edge while the byte is still in the 8042.
    cli
    in al, 0x64
    and al, 0x21
    cmp al, 1
    jne .done
    mov al, 0x0a
    out 0x20, al
    in al, 0x20
    test al, 2
    jnz .done
    int 0x09
.done:
    sti
    ret

getc:
    call service_keyboard
    xor ax, ax
    int 0x16
    movzx eax, ax
    ret

try_getc:
    call service_keyboard
    mov ah, 1
    int 0x16
    jnz getc
    xor eax, eax
    ret

clear:
    mov ax, 0x0003
    int 0x10
    ret

cursor:
    xor bh, bh
    mov ah, 2
    int 0x10
    ret

erase_line:
    xor bh, bh
    mov ah, 3
    int 0x10
    mov cx, 80
    sub cl, dl
    mov ax, 0x0920
    mov bx, 7
    int 0x10
    ret

read:
    mov bx, dx
    xor dx, dx
    mov cx, 18
    div cx
    mov cl, dl
    inc cl
    mov dh, al
    and dh, 1
    shr ax, 1
    mov ch, al
    mov dl, [boot_drive]
    mov ax, 0x0201
    int 0x13
    setnc al
    movzx eax, al
    ret

section .rodata
align 8
gdt:
    dq 0
    dq 0x00cf9a010000ffff
    dq 0x00cf92010000ffff
    dq 0x00009a010000ffff
    dq 0x000092010000ffff
gdt_end:
gdtr:
    dw gdt_end - gdt - 1
    dd KERNEL_BASE + gdt
real_idtr:
    dw 0x3ff
    dd 0

section .bss nobits alloc noexec write align=4
conventional_end resd 1
extended_kib resw 1
boot_drive resb 1