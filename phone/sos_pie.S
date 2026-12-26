/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The lens while it grows, with the ESP32-P4's vector unit: 16 bytes at a
 * time. The same sums as sos_px_mix2c() and sos_px_grow() (ui/sos_draw.h),
 * bit for bit. All rows begin on a multiple of 16; a block is 48 bytes, that
 * is 16 pixels.
 */
    .text

/* void sos_pie_mix2c(uint8_t *dst, const uint8_t *a, const uint8_t *b,
 *                    const uint8_t par[80], int blocks)
 * par: the three weights and 13 bytes nobody reads, 16 times 128 (it
 * rounds), the colour of 16 pixels */
    .balign 4
    .global sos_pie_mix2c
    .type sos_pie_mix2c, @function
sos_pie_mix2c:
    esp.vld.128.ip q2, a3, 16
    esp.vld.128.ip q3, a3, 16
    esp.vld.128.ip q4, a3, 16
    esp.vld.128.ip q5, a3, 16
    esp.vld.128.ip q6, a3, 16
    li a5, 8
1:
    .irp colour, q4, q5, q6
    esp.vld.128.ip q0, a1, 16
    esp.vld.128.ip q1, a2, 16
    esp.mov.u8.qacc q3
    esp.vsmulas.u8.qacc q0, q2, 0
    esp.vsmulas.u8.qacc q1, q2, 1
    esp.vsmulas.u8.qacc \colour, q2, 2
    esp.srcmb.u8.qacc q0, a5, 0
    esp.vst.128.ip q0, a0, 16
    .endr
    addi a4, a4, -1
    bnez a4, 1b
    ret
    .size sos_pie_mix2c, . - sos_pie_mix2c

/* void sos_pie_grow(uint8_t *dst, const uint8_t *src, const uint16_t *at,
 *                   const uint8_t *wa, const uint8_t *wb, int blocks, uint8_t buf[144])
 * buf: 128 bytes to work in (the first and the second pixels of a block, one
 * after the other), then 16 times 128. The processor reads and writes words
 * at any address. */
    .balign 4
    .global sos_pie_grow
    .type sos_pie_grow, @function
sos_pie_grow:
    addi t3, a6, 128
    esp.vld.128.ip q7, t3, 0
    li t5, 8
1:
    .irp i, 0, 2, 4, 6, 8, 10, 12, 14
    lhu t0, 2*\i(a2)
    lhu t1, 2*\i+2(a2)
    add t0, t0, a1
    add t1, t1, a1
    lw t2, 0(t0)
    lw t0, 3(t0)
    lw a7, 0(t1)
    lw t1, 3(t1)
    sw t2, 3*\i(a6)
    sw t0, 3*\i+64(a6)
    sw a7, 3*\i+3(a6)
    sw t1, 3*\i+67(a6)
    .endr
    addi a2, a2, 32
    mv t3, a6
    addi t4, a6, 64
    .rept 3
    esp.vld.128.ip q0, t3, 16
    esp.vld.128.ip q1, t4, 16
    esp.vld.128.ip q2, a3, 16
    esp.vld.128.ip q3, a4, 16
    esp.mov.u8.qacc q7
    esp.vmulas.u8.qacc q0, q2
    esp.vmulas.u8.qacc q1, q3
    esp.srcmb.u8.qacc q0, t5, 0
    esp.vst.128.ip q0, a0, 16
    .endr
    addi a5, a5, -1
    bnez a5, 1b
    ret
    .size sos_pie_grow, . - sos_pie_grow
