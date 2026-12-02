/* snapperdab_crc32(const void *data, size_t len) -> uint32_t
 * rdi = data, rsi = len. IEEE CRC-32 (poly 0xEDB88320), init ~0, final ~.
 */
    .text
    .globl snapperdab_crc32
    .type snapperdab_crc32, @function
snapperdab_crc32:
    mov     $0xFFFFFFFF, %eax
    test    %rsi, %rsi
    je      .Ldone
.Lbyte:
    movzbl  (%rdi), %edx
    xor     %edx, %eax
    mov     $8, %ecx
.Lbit:
    mov     %eax, %edx
    shr     $1, %eax
    and     $1, %edx
    neg     %edx              /* 0 or -1 */
    and     $0xEDB88320, %edx
    xor     %edx, %eax
    dec     %ecx
    jne     .Lbit
    inc     %rdi
    dec     %rsi
    jne     .Lbyte
.Ldone:
    not     %eax
    ret
    .size snapperdab_crc32, .-snapperdab_crc32

    .section .note.GNU-stack,"",@progbits
