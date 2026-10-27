// GTE macros giving the executable's exact instruction sequences: $12-$14 as scratch; commands as .word after
// the two nops the executable has, so the assembler adds nothing.
#ifndef GTE_H
#define GTE_H

#define gte_SetRotMatrix(m) __asm__ volatile ( \
    "lw $12, 0(%0)\n\t" \
    "lw $13, 4(%0)\n\t" \
    "ctc2 $12, $0\n\t" \
    "ctc2 $13, $1\n\t" \
    "lw $12, 8(%0)\n\t" \
    "lw $13, 12(%0)\n\t" \
    "lw $14, 16(%0)\n\t" \
    "ctc2 $12, $2\n\t" \
    "ctc2 $13, $3\n\t" \
    "ctc2 $14, $4" \
    : : "r" (m) : "$12", "$13", "$14")

#define gte_SetTransMatrix(m) __asm__ volatile ( \
    "lw $12, 20(%0)\n\t" \
    "lw $13, 24(%0)\n\t" \
    "ctc2 $12, $5\n\t" \
    "lw $14, 28(%0)\n\t" \
    "ctc2 $13, $6\n\t" \
    "ctc2 $14, $7" \
    : : "r" (m) : "$12", "$13", "$14")

// RBK/GBK/BBK, each given 0-255 and shifted here
#define gte_SetBackColor(r0, r1, r2) __asm__ volatile ( \
    "sll $12, %0, 4\n\t" \
    "sll $13, %1, 4\n\t" \
    "sll $14, %2, 4\n\t" \
    "ctc2 $12, $13\n\t" \
    "ctc2 $13, $14\n\t" \
    "ctc2 $14, $15" \
    : : "r" (r0), "r" (r1), "r" (r2) : "$12", "$13", "$14")

// H: projection distance
#define gte_SetGeomScreen(h) __asm__ volatile ( \
    "ctc2 %0, $26" \
    : : "r" (h))

// column of a 3x3 short matrix (elements at bytes 0, 6, 12) -> IR
#define gte_ldclmv(p) __asm__ volatile ( \
    "lhu $12, 0(%0)\n\t" \
    "lhu $13, 6(%0)\n\t" \
    "lhu $14, 12(%0)\n\t" \
    "mtc2 $12, $9\n\t" \
    "mtc2 $13, $10\n\t" \
    "mtc2 $14, $11" \
    : : "r" (p) : "$12", "$13", "$14")

// IR -> column of a 3x3 short matrix
#define gte_stclmv(p) __asm__ volatile ( \
    "mfc2 $12, $9\n\t" \
    "mfc2 $13, $10\n\t" \
    "mfc2 $14, $11\n\t" \
    "sh $12, 0(%0)\n\t" \
    "sh $13, 6(%0)\n\t" \
    "sh $14, 12(%0)" \
    : : "r" (p) : "$12", "$13", "$14", "memory")

// low halves of a long vector's x, y, and its z -> V0
#define gte_ldlv0(p) __asm__ volatile ( \
    "lhu $13, 4(%0)\n\t" \
    "lhu $12, 0(%0)\n\t" \
    "sll $13, $13, 16\n\t" \
    "or $12, $12, $13\n\t" \
    "mtc2 $12, $0\n\t" \
    "lwc2 $1, 8(%0)" \
    : : "r" (p) : "$12", "$13")

#define gte_ldlvl(p) __asm__ volatile ( \
    "lwc2 $9, 0(%0)\n\t" \
    "lwc2 $10, 4(%0)\n\t" \
    "lwc2 $11, 8(%0)" \
    : : "r" (p))

#define gte_stlvl(p) __asm__ volatile ( \
    "swc2 $25, 0(%0)\n\t" \
    "swc2 $26, 4(%0)\n\t" \
    "swc2 $27, 8(%0)" \
    : : "r" (p) : "memory")

// MVMVA 0x049E012: rotate IR by the rotation matrix
#define gte_rtir() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A49E012")

#define gte_ldv3c(p) __asm__ volatile ( \
    "lwc2 $0, 0(%0)\n\t" \
    "lwc2 $1, 4(%0)\n\t" \
    "lwc2 $2, 8(%0)\n\t" \
    "lwc2 $3, 12(%0)\n\t" \
    "lwc2 $4, 16(%0)\n\t" \
    "lwc2 $5, 20(%0)" \
    : : "r" (p))

#define gte_stsxy3c(p) __asm__ volatile ( \
    "swc2 $12, 0(%0)\n\t" \
    "swc2 $13, 4(%0)\n\t" \
    "swc2 $14, 8(%0)" \
    : : "r" (p) : "memory")

#define gte_stsz3c(p) __asm__ volatile ( \
    "swc2 $17, 0(%0)\n\t" \
    "swc2 $18, 4(%0)\n\t" \
    "swc2 $19, 8(%0)" \
    : : "r" (p) : "memory")

// RTPT 0x0280030 without the two nops: the code before must leave the GTE two instructions
#define gte_rtpt_b() __asm__ volatile ( \
    ".word 0x4A280030")

// RTPT as an instruction, not a word, so the assembler adds its own nop after a GTE load fewer than two
// instructions before it (one place in proj.c needs exactly that)
#define gte_rtpt_i() __asm__ volatile ( \
    "cop2 0x0280030")

// SXY0-2; the second is loaded last
#define gte_ldsxy3(r0, r1, r2) __asm__ volatile ( \
    "mtc2 %0, $12\n\t" \
    "mtc2 %2, $14\n\t" \
    "mtc2 %1, $13" \
    : : "r" (r0), "r" (r1), "r" (r2))

#define gte_ldv3(r0, r1, r2) __asm__ volatile ( \
    "lwc2 $0, 0(%0)\n\t" \
    "lwc2 $1, 4(%0)\n\t" \
    "lwc2 $2, 0(%1)\n\t" \
    "lwc2 $3, 4(%1)\n\t" \
    "lwc2 $4, 0(%2)\n\t" \
    "lwc2 $5, 4(%2)" \
    : : "r" (r0), "r" (r1), "r" (r2))

#define gte_ldv0(r0) __asm__ volatile ( \
    "lwc2 $0, 0(%0)\n\t" \
    "lwc2 $1, 4(%0)" \
    : : "r" (r0))

#define gte_stsxy3(r0, r1, r2) __asm__ volatile ( \
    "swc2 $12, 0(%0)\n\t" \
    "swc2 $13, 0(%1)\n\t" \
    "swc2 $14, 0(%2)" \
    : : "r" (r0), "r" (r1), "r" (r2) : "memory")

#define gte_stsz3(r0, r1, r2) __asm__ volatile ( \
    "swc2 $17, 0(%0)\n\t" \
    "swc2 $18, 0(%1)\n\t" \
    "swc2 $19, 0(%2)" \
    : : "r" (r0), "r" (r1), "r" (r2) : "memory")

// SZ3
#define gte_stsz(r0) __asm__ volatile ( \
    "swc2 $19, 0(%0)" \
    : : "r" (r0) : "memory")

// MAC0 after NCLIP
#define gte_stopz(r0) __asm__ volatile ( \
    "swc2 $24, 0(%0)" \
    : : "r" (r0) : "memory")

// NCLIP 0x1400006: winding of the three screen points
#define gte_nclip() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4B400006")

// NCLIP without the two nops: the code before must leave the GTE two instructions
#define gte_nclip_b() __asm__ volatile ( \
    ".word 0x4B400006")

// RTPT 0x0280030
#define gte_rtpt() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A280030")

// RTPS 0x0180001
#define gte_rtps() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A180001")

// MVMVA 0x0480012: rotate and translate V0
#define gte_rt() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A480012")

// MVMVA 0x0486012: rotate V0, no translation
#define gte_rtv0() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A486012")

// MVMVA 0x04A6012: V0 by the light matrix, no translation
#define gte_llv0() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A4A6012")

// MVMVA 0x04A6412: the same, the results kept at 0 or more (lm)
#define gte_llv0_lm() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A4A6412")

// OFX, OFY in whole pixels
#define gte_SetGeomOffset(r0, r1) __asm__ volatile ( \
    "sll $12, %0, 16\n\t" \
    "sll $13, %1, 16\n\t" \
    "ctc2 $12, $24\n\t" \
    "ctc2 $13, $25" \
    : : "r" (r0), "r" (r1) : "$12", "$13")

#define gte_SetTransVector(r0) __asm__ volatile ( \
    "lw $12, 0(%0)\n\t" \
    "lw $13, 4(%0)\n\t" \
    "lw $14, 8(%0)\n\t" \
    "ctc2 $12, $5\n\t" \
    "ctc2 $13, $6\n\t" \
    "ctc2 $14, $7" \
    : : "r" (r0) : "$12", "$13", "$14")

#define gte_ldv01c(r0) __asm__ volatile ( \
    "lwc2 $0, 0(%0)\n\t" \
    "lwc2 $1, 4(%0)\n\t" \
    "lwc2 $2, 8(%0)\n\t" \
    "lwc2 $3, 12(%0)" \
    : : "r" (r0))

#define gte_stsxy01(r0, r1) __asm__ volatile ( \
    "swc2 $12, 0(%0)\n\t" \
    "swc2 $13, 0(%1)" \
    : : "r" (r0), "r" (r1) : "memory")

#define gte_ReadRotMatrix(r0) __asm__ volatile ( \
    "cfc2 $12, $0\n\t" \
    "cfc2 $13, $1\n\t" \
    "sw $12, 0(%0)\n\t" \
    "sw $13, 4(%0)\n\t" \
    "cfc2 $12, $2\n\t" \
    "cfc2 $13, $3\n\t" \
    "cfc2 $14, $4\n\t" \
    "sw $12, 8(%0)\n\t" \
    "sw $13, 12(%0)\n\t" \
    "sw $14, 16(%0)\n\t" \
    "cfc2 $12, $5\n\t" \
    "cfc2 $13, $6\n\t" \
    "cfc2 $14, $7\n\t" \
    "sw $12, 20(%0)\n\t" \
    "sw $13, 24(%0)\n\t" \
    "sw $14, 28(%0)" \
    : : "r" (r0) : "$12", "$13", "$14", "memory")

#define gte_ldsv(r0) __asm__ volatile ( \
    "lhu $12, 0(%0)\n\t" \
    "lhu $13, 2(%0)\n\t" \
    "lhu $14, 4(%0)\n\t" \
    "mtc2 $12, $9\n\t" \
    "mtc2 $13, $10\n\t" \
    "mtc2 $14, $11" \
    : : "r" (r0) : "$12", "$13", "$14")

// IR, halfwords sign-extended
#define gte_ldsvs(r0) __asm__ volatile ( \
    "lh $12, 0(%0)\n\t" \
    "lh $13, 2(%0)\n\t" \
    "lh $14, 4(%0)\n\t" \
    "mtc2 $12, $9\n\t" \
    "mtc2 $13, $10\n\t" \
    "mtc2 $14, $11" \
    : : "r" (r0) : "$12", "$13", "$14")

// far colour FC, signed halfwords
#define gte_ldfcs(r0) __asm__ volatile ( \
    "lh $12, 0(%0)\n\t" \
    "lh $13, 2(%0)\n\t" \
    "lh $14, 4(%0)\n\t" \
    "ctc2 $12, $21\n\t" \
    "ctc2 $13, $22\n\t" \
    "ctc2 $14, $23" \
    : : "r" (r0) : "$12", "$13", "$14")

// IR0
#define gte_lddp(r0) __asm__ volatile ( \
    "mtc2 %0, $8" \
    : : "r" (r0))

// INTPL 0x0980011: IR moved towards FC by IR0 / 4096
#define gte_intpl() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A980011")

// INTPL without the two nops: the code before must leave the GTE two instructions
#define gte_intpl_b() __asm__ volatile ( \
    ".word 0x4A980011")

// FC's red and blue from a vector's x and z (signed halfwords); green kept
#define gte_ldfc_xz(r0) __asm__ volatile ( \
    "lh $12, 0(%0)\n\t" \
    "lh $14, 4(%0)\n\t" \
    "ctc2 $12, $21\n\t" \
    "ctc2 $14, $23" \
    : : "r" (r0) : "$12", "$14")

// IR1 and IR3 from a vector's x and z; IR2 kept
#define gte_ldir_xz(r0) __asm__ volatile ( \
    "lhu $12, 0(%0)\n\t" \
    "lhu $13, 4(%0)\n\t" \
    "mtc2 $12, $9\n\t" \
    "mtc2 $13, $11" \
    : : "r" (r0) : "$12", "$13")

// IR1 and IR3 into a vector's x and z, its y 0
#define gte_stir_xz(r0) __asm__ volatile ( \
    "mfc2 $12, $9\n\t" \
    "mfc2 $14, $11\n\t" \
    "sh $12, 0(%0)\n\t" \
    "sh $0, 2(%0)\n\t" \
    "sh $14, 4(%0)" \
    : : "r" (r0) : "$12", "$14", "memory")

// MAC0 after NCLIP -> register
#define gte_getopz(r0) __asm__ volatile ( \
    "mfc2 %0, $24" \
    : "=r" (r0))

// With the move's delay nop written in
#define gte_getopz_n(r0) __asm__ volatile ( \
    "mfc2 %0, $24\n\t" \
    "nop" \
    : "=r" (r0))

// LZCS: word whose leading zeros (ones if negative) are counted
#define gte_ldlzc(r0) __asm__ volatile ( \
    "mtc2 %0, $30" \
    : : "r" (r0))

// LZCR
#define gte_stlzc(r0) __asm__ volatile ( \
    "swc2 $31, 0(%0)" \
    : : "r" (r0) : "memory")

#define gte_stsv(r0) __asm__ volatile ( \
    "mfc2 $12, $9\n\t" \
    "mfc2 $13, $10\n\t" \
    "mfc2 $14, $11\n\t" \
    "sh $12, 0(%0)\n\t" \
    "sh $13, 2(%0)\n\t" \
    "sh $14, 4(%0)" \
    : : "r" (r0) : "$12", "$13", "$14", "memory")

// SXY2
#define gte_stsxy(r0) __asm__ volatile ( \
    "swc2 $14, 0(%0)" \
    : : "r" (r0) : "memory")

// L11-L33 from a MATRIX's rotation part
#define gte_SetLightMatrix(r0) __asm__ volatile ( \
    "lw $12, 0(%0)\n\t" \
    "lw $13, 4(%0)\n\t" \
    "ctc2 $12, $8\n\t" \
    "ctc2 $13, $9\n\t" \
    "lw $12, 8(%0)\n\t" \
    "lw $13, 12(%0)\n\t" \
    "lw $14, 16(%0)\n\t" \
    "ctc2 $12, $10\n\t" \
    "ctc2 $13, $11\n\t" \
    "ctc2 $14, $12" \
    : : "r" (r0) : "$12", "$13", "$14")

// LR1-LB3 from a MATRIX's rotation part
#define gte_SetColorMatrix(r0) __asm__ volatile ( \
    "lw $12, 0(%0)\n\t" \
    "lw $13, 4(%0)\n\t" \
    "ctc2 $12, $16\n\t" \
    "ctc2 $13, $17\n\t" \
    "lw $12, 8(%0)\n\t" \
    "lw $13, 12(%0)\n\t" \
    "lw $14, 16(%0)\n\t" \
    "ctc2 $12, $18\n\t" \
    "ctc2 $13, $19\n\t" \
    "ctc2 $14, $20" \
    : : "r" (r0) : "$12", "$13", "$14")

// colour + code word -> RGB
#define gte_ldrgb(r0) __asm__ volatile ( \
    "lwc2 $6, 0(%0)" \
    : : "r" (r0))

// NCT 0x0D80420 without the two nops: the code before must leave the GTE two instructions
#define gte_nct_b() __asm__ volatile ( \
    ".word 0x4AD80420")

#define gte_strgb3(r0, r1, r2) __asm__ volatile ( \
    "swc2 $20, 0(%0)\n\t" \
    "swc2 $21, 0(%1)\n\t" \
    "swc2 $22, 0(%2)" \
    : : "r" (r0), "r" (r1), "r" (r2) : "memory")

// SXY0-2 into a POLY_GT4's first three corners
#define gte_stsxy3_gt4(r0) __asm__ volatile ( \
    "swc2 $12, 8(%0)\n\t" \
    "swc2 $13, 20(%0)\n\t" \
    "swc2 $14, 32(%0)" \
    : : "r" (r0) : "memory")

// V0-V2 from six registers (xy, then z, of each)
#define gte_ldv3_reg(r0, r1, r2, r3, r4, r5) __asm__ volatile ( \
    "mtc2 %0, $0\n\t" \
    "mtc2 %1, $1\n\t" \
    "mtc2 %2, $2\n\t" \
    "mtc2 %3, $3\n\t" \
    "mtc2 %4, $4\n\t" \
    "mtc2 %5, $5" \
    : : "r" (r0), "r" (r1), "r" (r2), "r" (r3), "r" (r4), "r" (r5))

// V0-V2 from five registers, V2's z from p's third vertex
#define gte_ldv3_reg5(r0, r1, r2, r3, r4, p) __asm__ volatile ( \
    "mtc2 %0, $0\n\t" \
    "mtc2 %1, $1\n\t" \
    "mtc2 %2, $2\n\t" \
    "mtc2 %3, $3\n\t" \
    "mtc2 %4, $4\n\t" \
    "lwc2 $5, 20(%5)" \
    : : "r" (r0), "r" (r1), "r" (r2), "r" (r3), "r" (r4), "r" (p))

// SXY0, SXY1, SXY2 one at a time
#define gte_stsxy0(r0) __asm__ volatile ( \
    "swc2 $12, 0(%0)" \
    : : "r" (r0) : "memory")
#define gte_stsxy1(r0) __asm__ volatile ( \
    "swc2 $13, 0(%0)" \
    : : "r" (r0) : "memory")
#define gte_stsxy2(r0) __asm__ volatile ( \
    "swc2 $14, 0(%0)" \
    : : "r" (r0) : "memory")

// MAC1, MAC2, MAC3 one at a time (longs)
#define gte_stlvnl0(r0) __asm__ volatile ( \
    "swc2 $25, 0(%0)" \
    : : "r" (r0) : "memory")
#define gte_stlvnl1(r0) __asm__ volatile ( \
    "swc2 $26, 0(%0)" \
    : : "r" (r0) : "memory")
#define gte_stlvnl2(r0) __asm__ volatile ( \
    "swc2 $27, 0(%0)" \
    : : "r" (r0) : "memory")

// NCS 0x0C8041E: light one normal (V0)
#define gte_ncs() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4AC8041E")

// RGB2, the last colour made
#define gte_strgb(r0) __asm__ volatile ( \
    "swc2 $22, 0(%0)" \
    : : "r" (r0) : "memory")

// FC from three registers
#define gte_ldfcdir(r0, r1, r2) __asm__ volatile ( \
    "ctc2 %0, $21\n\t" \
    "ctc2 %1, $22\n\t" \
    "ctc2 %2, $23" \
    : : "r" (r0), "r" (r1), "r" (r2))

// DPCS 0x0780010: RGB moved towards FC by IR0 / 4096
#define gte_dpcs() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A780010")

// VXY0 only (VZ0 kept)
#define gte_ldvxy0(r0) __asm__ volatile ( \
    "lwc2 $0, 0(%0)" \
    : : "r" (r0))

// MVMVA 0x0480012: V0 by the rotation matrix, with the translation
#define gte_rtv0tr() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4A480012")

// IR1, IR2 as two halfwords
#define gte_stir12(r0) __asm__ volatile ( \
    "mfc2 $12, $9\n\t" \
    "mfc2 $13, $10\n\t" \
    "sh $12, 0(%0)\n\t" \
    "sh $13, 2(%0)" \
    : : "r" (r0) : "$12", "$13", "memory")

// RGB2 into the word 4 bytes on from r0
#define gte_strgb4(r0) __asm__ volatile ( \
    "swc2 $22, 4(%0)" \
    : : "r" (r0) : "memory")

// RGB2, the last colour made, into a word
#define gte_strgb_m(m) __asm__ volatile ( \
    "swc2 $22, %0" \
    : "=m" (m))

// RGB from a word
#define gte_ldrgb_m(m) __asm__ volatile ( \
    "lwc2 $6, %0" \
    : : "m" (m))

// RGB0 and RGB1 from words
#define gte_ldrgb01_m(m0, m1) __asm__ volatile ( \
    "lwc2 $20, %0\n\t" \
    "lwc2 $21, %1" \
    : : "m" (m0), "m" (m1))

// RGB0 to RGB2 from words
#define gte_ldrgb012_m(m0, m1, m2) __asm__ volatile ( \
    "lwc2 $20, %0\n\t" \
    "lwc2 $21, %1\n\t" \
    "lwc2 $22, %2" \
    : : "m" (m0), "m" (m1), "m" (m2))

#define gte_strgb01_m(m0, m1) __asm__ volatile ( \
    "swc2 $20, %0\n\t" \
    "swc2 $21, %1" \
    : "=m" (m0), "=m" (m1))

#define gte_strgb012_m(m0, m1, m2) __asm__ volatile ( \
    "swc2 $20, %0\n\t" \
    "swc2 $21, %1\n\t" \
    "swc2 $22, %2" \
    : "=m" (m0), "=m" (m1), "=m" (m2))

// DPCT 0x0F8002A: RGB0 to RGB2 moved towards FC by IR0 / 4096
#define gte_dpct() __asm__ volatile ( \
    "nop\n\t" \
    "nop\n\t" \
    ".word 0x4AF8002A")

// DPCS without its two nops
#define gte_dpcs_b() __asm__ volatile ( \
    ".word 0x4A780010")

// RGB0-RGB2 into three words in a row
#define gte_strgb3c(r0) __asm__ volatile ( \
    "swc2 $20, 0(%0)\n\t" \
    "swc2 $21, 4(%0)\n\t" \
    "swc2 $22, 8(%0)" \
    : : "r" (r0) : "memory")

// RGB from a register
#define gte_ldrgb_r(r0) __asm__ volatile ( \
    "mtc2 %0, $6" \
    : : "r" (r0))

// One more instruction's wait before a command
#define gte_nop() __asm__ volatile ( \
    "nop")

#endif
