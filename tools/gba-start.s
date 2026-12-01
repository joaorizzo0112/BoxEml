.syntax unified
.cpu arm7tdmi
.arm
.section .header,"ax"
.global _start
_start:
 b entry
 .space 156
 .ascii "NEON FIELD  "
 .ascii "ADMO"
 .ascii "00"
 .byte 0x96,0,0
 .space 7
 .byte 0,0,0,0
.section .text.start,"ax"
entry:
 ldr sp,=0x03007f00
 ldr r0,=_sidata
 ldr r1,=_sdata
 ldr r2,=_edata
2: cmp r1,r2
 ldrlo r3,[r0],#4
 strlo r3,[r1],#4
 blo 2b
 ldr r1,=_sbss
 ldr r2,=_ebss
 mov r3,#0
3: cmp r1,r2
 strlo r3,[r1],#4
 blo 3b
 bl main
1: b 1b
