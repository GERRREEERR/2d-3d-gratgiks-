format MS64 COFF
section '.text' code readable executable align 16
public blur_pixel_asm
; Microsoft x64 ABI: color, velocity, x, y, factor, output.
blur_pixel_asm:
    mov r10, [rsp+48]
    movss xmm0, [rsp+40]
    imul eax, r9d, 960
    add eax, r8d
    movsxd rax, eax
    movq xmm1, [rdx+rax*8]
    shufps xmm0, xmm0, 0
    mulps xmm1, xmm0
    movaps xmm2, xmm1
    mulps xmm2, xmm2
    haddps xmm2, xmm2
    comiss xmm2, [quarter]
    jb .raw
    comiss xmm2, [maxsq]
    jbe .bounded
    sqrtss xmm2, xmm2
    movss xmm0, [maxlen]
    divss xmm0, xmm2
    shufps xmm0, xmm0, 0
    mulps xmm1, xmm0
.bounded:
    sub rsp, 104
    movaps [rsp], xmm6
    movaps [rsp+16], xmm7
    movaps [rsp+32], xmm8
    movaps [rsp+48], xmm9
    movaps [rsp+64], xmm10
    movaps [rsp+80], xmm11
    ; xy origin, displacement and sample coefficient.
    pxor xmm6, xmm6
    cvtsi2ss xmm6, r8d
    pxor xmm0, xmm0
    cvtsi2ss xmm0, r9d
    unpcklps xmm6, xmm0
    movaps xmm7, xmm1
    movaps xmm8, [startk]
    xorps xmm9, xmm9
    mov r11d, 17
.loop:
    movaps xmm0, xmm7
    mulps xmm0, xmm8
    addps xmm0, xmm6
    maxps xmm0, [zeros]
    minps xmm0, [limits]
    cvttps2dq xmm1, xmm0
    cvtdq2ps xmm2, xmm1
    subps xmm0, xmm2
    ; xmm10 = tx, xmm11 = ty, broadcast across RGB.
    movaps xmm10, xmm0
    shufps xmm10, xmm10, 0
    movaps xmm11, xmm0
    shufps xmm11, xmm11, 0x55
    movd eax, xmm1
    pextrd edx, xmm1, 1
    ; Byte offsets for four neighbors, clamped at right/bottom.
    imul r8d, edx, 960
    add r8d, eax
    lea r8, [r8+r8*2]
    lea r8, [rcx+r8*4]
    mov r9, r8
    cmp eax, 959
    je .right
    add r9, 12
.right:
    xor eax, eax
    cmp edx, 539
    je .bottom
    mov eax, 11520
.bottom:
    ; Safe 12-byte RGB loads, including the final pixel.
    movq xmm0, [r8]
    insertps xmm0, [r8+8], 0x20
    movq xmm1, [r9]
    insertps xmm1, [r9+8], 0x20
    movq xmm2, [r8+rax]
    insertps xmm2, [r8+rax+8], 0x20
    movq xmm3, [r9+rax]
    insertps xmm3, [r9+rax+8], 0x20
    ; Bilinear interpolation: a + (b-a)*t, RGB in parallel.
    subps xmm1, xmm0
    mulps xmm1, xmm10
    addps xmm0, xmm1
    subps xmm3, xmm2
    mulps xmm3, xmm10
    addps xmm2, xmm3
    subps xmm2, xmm0
    mulps xmm2, xmm11
    addps xmm0, xmm2
    addps xmm9, xmm0
    addps xmm8, [stepk]
    dec r11d
    jnz .loop
    mulps xmm9, [inv17]
    movq [r10], xmm9
    extractps dword [r10+8], xmm9, 2
    movaps xmm6, [rsp]
    movaps xmm7, [rsp+16]
    movaps xmm8, [rsp+32]
    movaps xmm9, [rsp+48]
    movaps xmm10, [rsp+64]
    movaps xmm11, [rsp+80]
    add rsp, 104
    ret
.raw:
    lea rax, [rax+rax*2]
    mov rdx, [rcx+rax*4]
    mov [r10], rdx
    mov edx, [rcx+rax*4+8]
    mov [r10+8], edx
    ret
align 16
zeros: dd 0.0,0.0,0.0,0.0
limits: dd 959.0,539.0,0.0,0.0
startk: dd -0.5,-0.5,-0.5,-0.5
stepk: dd 0.0625,0.0625,0.0625,0.0625
inv17: dd 0.0588235294117647,0.0588235294117647,0.0588235294117647,0.0588235294117647
quarter: dd 0.25
maxsq: dd 4900.0
maxlen: dd 70.0
