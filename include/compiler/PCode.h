#ifndef COMPILER_PCODE_H
#define COMPILER_PCODE_H

#include <stddef.h>
#include "version.h"
#include "compiler/common.h"

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 1)
struct BlockOrderEntry {
    struct PCodeBlock *block;
    struct PCodeBlockLink *cursor;
};
#pragma pack(pop)
#pragma pack(push, 2)
union PCodeOperandValue {
    struct PCodeLabel *label;
    short reg;
    int signed_value;
    signed long immediate_value;
    unsigned int unsigned_value;
};
#pragma pack(pop)
#define PCOp_GPR 0
#define PCOp_FPR 1
#define PCOp_SPR 2
#define PCOp_CRFIELD 3
#define PCOp_IMMEDIATE 4
#define PCOp_MEMORY 5
#define PCOp_LABEL 6
#define PCOp_VR 9
#if VERSION >= VERSION_GC_1_3
#define PCOp_REGISTER 0
#define PCOp_SYSREG 1
#define PCOp_IMMEDIATEOPERAND 2
#define PCOp_MEMORYOPERAND 3
#define PCOp_LABELOPERAND 4
#define PCOp_PLACEHOLDEROPERAND 6
#endif

#pragma pack(push, 2)
struct PCodeOperand {
    unsigned char kind;
    signed char flags;
    PCodeOperandValue value;
    struct Object *object;
    unsigned char unknown_0a[2];
};
struct PCodeArg {
    unsigned char kind;
#if VERSION >= VERSION_GC_1_3
    signed char arg;
#else
    unsigned char arg;
#endif
    union {
        struct {
#if VERSION >= VERSION_GC_1_3
            unsigned short effect;
#endif
            short reg;
        } reg;
        struct {
            int value;
            struct Object *obj;
        } imm;
        struct {
            int offset;
            struct Object *obj;
        } mem;
        struct {
            struct PCodeLabel *label;
        } label;
        struct {
            short offset;
            struct PCodeLabel *labelA;
            struct PCodeLabel *labelB;
        } labeldiff;
    } data;
};
struct PCodeLabelDifference {
    UInt8 kind;
    UInt8 negate;
    SInt16 addend;
    struct PCodeLabel *subtractLabel;
    struct PCodeLabel *addLabel;
};
#pragma pack(pop)
#if VERSION >= VERSION_GC_1_3
#define PC_OP_IS_LABEL(_op) ((_op)->kind == PCOp_LABELOPERAND)
#define PC_OP_IS_MEMORY(_op) ((_op)->kind == PCOp_MEMORYOPERAND)
#define PC_OP_IS_ANY_REGISTER(_op, _rclass) ((_op)->kind == PCOp_REGISTER && (_op)->arg == (_rclass))
#define PC_OP_REG_EFFECT(_op) ((_op)->data.reg.effect)
#define PC_OP_ADD_EFFECT(_op, _effect) ((_op)->data.reg.effect |= (_effect))
#else
#define PC_OP_IS_LABEL(_op) ((_op)->kind == PCOp_LABEL)
#define PC_OP_IS_MEMORY(_op) ((_op)->kind == PCOp_MEMORY)
#define PC_OP_IS_ANY_REGISTER(_op, _rclass) ((_op)->kind == (_rclass))
#define PC_OP_REG_EFFECT(_op) ((signed char)(_op)->arg)
#define PC_OP_ADD_EFFECT(_op, _effect) ((_op)->arg |= (_effect))
#endif
#define PC_OP_IS_READ_ANY_REGISTER(_op, _rclass)                                                                       \
    (PC_OP_IS_ANY_REGISTER(_op, _rclass) && (PC_OP_REG_EFFECT(_op) & PCodeOperand_Use))
#define PC_OP_IS_WRITE_ANY_REGISTER(_op, _rclass)                                                                      \
    (PC_OP_IS_ANY_REGISTER(_op, _rclass) && (PC_OP_REG_EFFECT(_op) & PCodeOperand_Definition))

#define PC_B 0
#define PC_BL 1
#define PC_BC 2
#define PC_BCLR 3
#define PC_BCCTR 4
#define PC_BT 5
#define PC_BTLR 6
#define PC_BTCTR 7
#define PC_BF 8
#define PC_BFLR 9
#define PC_BFCTR 10
#define PC_BDNZ 11
#define PC_BDNZT 12
#define PC_BDNZF 13
#define PC_BDZ 14
#define PC_BDZT 15
#define PC_BDZF 16
#define PC_BLR 17
#define PC_BCTR 18
#define PC_BCTRL 19
#define PC_BLRL 20
#define PC_LBZ 21
#define PC_LBZU 22
#define PC_LBZX 23
#define PC_LBZUX 24
#define PC_LHZ 25
#define PC_LHZU 26
#define PC_LHZX 27
#define PC_LHZUX 28
#define PC_LHA 29
#define PC_LHAU 30
#define PC_LHAX 31
#define PC_LHAUX 32
#define PC_LHBRX 33
#define PC_LWZ 34
#define PC_LWZU 35
#define PC_LWZX 36
#define PC_LWZUX 37
#define PC_LWBRX 38
#define PC_LMW 39
#define PC_STB 40
#define PC_STBU 41
#define PC_STBX 42
#define PC_STBUX 43
#define PC_STH 44
#define PC_STHU 45
#define PC_STHX 46
#define PC_STHUX 47
#define PC_STHBRX 48
#define PC_STW 49
#define PC_STWU 50
#define PC_STWX 51
#define PC_STWUX 52
#define PC_STWBRX 53
#define PC_STMW 54
#define PC_DCBF 55
#define PC_DCBST 56
#define PC_DCBT 57
#define PC_DCBTST 58
#define PC_DCBZ 59
#define PC_ADD 60
#define PC_ADDC 61
#define PC_ADDE 62
#define PC_ADDI 63
#define PC_ADDIC 64
#define PC_ADDICR 65
#define PC_ADDIS 66
#define PC_ADDME 67
#define PC_ADDZE 68
#define PC_DIVW 69
#define PC_DIVWU 70
#define PC_MULHW 71
#define PC_MULHWU 72
#define PC_MULLI 73
#define PC_MULLW 74
#define PC_NEG 75
#define PC_SUBF 76
#define PC_SUBFC 77
#define PC_SUBFE 78
#define PC_SUBFIC 79
#define PC_SUBFME 80
#define PC_SUBFZE 81
#define PC_CMPI 82
#define PC_CMP 83
#define PC_CMPLI 84
#define PC_CMPL 85
#define PC_ANDI 86
#define PC_ANDIS 87
#define PC_ORI 88
#define PC_ORIS 89
#define PC_XORI 90
#define PC_XORIS 91
#define PC_AND 92
#define PC_OR 93
#define PC_XOR 94
#define PC_NAND 95
#define PC_NOR 96
#define PC_EQV 97
#define PC_ANDC 98
#define PC_ORC 99
#define PC_EXTSB 100
#define PC_EXTSH 101
#define PC_CNTLZW 102
#define PC_RLWINM 103
#define PC_RLWNM 104
#define PC_RLWIMI 105
#define PC_SLW 106
#define PC_SRW 107
#define PC_SRAWI 108
#define PC_SRAW 109
#define PC_CRAND 110
#define PC_CRANDC 111
#define PC_CREQV 112
#define PC_CRNAND 113
#define PC_CRNOR 114
#define PC_CROR 115
#define PC_CRORC 116
#define PC_CRXOR 117
#define PC_MCRF 118
#define PC_MTXER 119
#define PC_MTCTR 120
#define PC_MTLR 121
#define PC_MTCRF 122
#define PC_MTMSR 123
#define PC_MTSPR 124
#define PC_MFMSR 125
#define PC_MFSPR 126
#define PC_MFXER 127
#define PC_MFCTR 128
#define PC_MFLR 129
#define PC_MFCR 130
#define PC_MFFS 131
#define PC_MTFSF 132
#define PC_EIEIO 133
#define PC_ISYNC 134
#define PC_SYNC 135
#define PC_RFI 136
#define PC_LI 137
#define PC_LIS 138
#define PC_MR 139
#define PC_NOP 140
#define PC_NOT 141
#define PC_LFS 142
#define PC_LFSU 143
#define PC_LFSX 144
#define PC_LFSUX 145
#define PC_LFD 146
#define PC_LFDU 147
#define PC_LFDX 148
#define PC_LFDUX 149
#define PC_STFS 150
#define PC_STFSU 151
#define PC_STFSX 152
#define PC_STFSUX 153
#define PC_STFD 154
#define PC_STFDU 155
#define PC_STFDX 156
#define PC_STFDUX 157
#define PC_FMR 158
#define PC_FABS 159
#define PC_FNEG 160
#define PC_FNABS 161
#define PC_FADD 162
#define PC_FADDS 163
#define PC_FSUB 164
#define PC_FSUBS 165
#define PC_FMUL 166
#define PC_FMULS 167
#define PC_FDIV 168
#define PC_FDIVS 169
#define PC_FMADD 170
#define PC_FMADDS 171
#define PC_FMSUB 172
#define PC_FMSUBS 173
#define PC_FNMADD 174
#define PC_FNMADDS 175
#define PC_FNMSUB 176
#define PC_FNMSUBS 177
#define PC_FRES 178
#define PC_FRSQRTE 179
#define PC_FSEL 180
#define PC_FRSP 181
#define PC_FCTIW 182
#define PC_FCTIWZ 183
#define PC_FCMPU 184
#define PC_FCMPO 185
#define PC_LWARX 186
#define PC_LSWI 187
#define PC_LSWX 188
#define PC_STFIWX 189
#define PC_STSWI 190
#define PC_STSWX 191
#define PC_STWCX 192
#define PC_ECIWX 193
#define PC_ECOWX 194
#define PC_DCBI 195
#define PC_ICBI 196
#define PC_MCRFS 197
#define PC_MCRXR 198
#define PC_MFTB 199
#define PC_MFSR 200
#define PC_MTSR 201
#define PC_MFSRIN 202
#define PC_MTSRIN 203
#define PC_MTFSB0 204
#define PC_MTFSB1 205
#define PC_MTFSFI 206
#define PC_SC 207
#define PC_FSQRT 208
#define PC_FSQRTS 209
#define PC_TLBIA 210
#define PC_TLBIE 211
#define PC_TLBLD 212
#define PC_TLBLI 213
#define PC_TLBSYNC 214
#define PC_TW 215
#define PC_TRAP 216
#define PC_TWI 217
#define PC_OPWORD 218
#define PC_MFROM 219
#define PC_DSA 220
#define PC_ESA 221
#define PC_DCCCI 222
#define PC_DCREAD 223
#define PC_ICBT 224
#define PC_ICCCI 225
#define PC_ICREAD 226
#define PC_RFCI 227
#define PC_TLBRE 228
#define PC_TLBSX 229
#define PC_TLBWE 230
#define PC_WRTEE 231
#define PC_WRTEEI 232
#define PC_MFDCR 233
#define PC_MTDCR 234
#define PC_DCBA 235
#if VERSION >= VERSION_GC_1_3
#define PC_ISELGT 236
#define PC_ISELEQ 237
#define PC_ISELLT 238
#define PC_ISEL_COUNT 3
#else
#define PC_ISEL_COUNT 0
#endif
#define PC_DSS (236 + PC_ISEL_COUNT)
#define PC_DSSALL (237 + PC_ISEL_COUNT)
#define PC_DST (238 + PC_ISEL_COUNT)
#define PC_DSTT (239 + PC_ISEL_COUNT)
#define PC_DSTST (240 + PC_ISEL_COUNT)
#define PC_DSTSTT (241 + PC_ISEL_COUNT)
#define PC_LVEBX (242 + PC_ISEL_COUNT)
#define PC_LVEHX (243 + PC_ISEL_COUNT)
#define PC_LVEWX (244 + PC_ISEL_COUNT)
#define PC_LVSL (245 + PC_ISEL_COUNT)
#define PC_LVSR (246 + PC_ISEL_COUNT)
#define PC_LVX (247 + PC_ISEL_COUNT)
#define PC_LVXL (248 + PC_ISEL_COUNT)
#define PC_STVEBX (249 + PC_ISEL_COUNT)
#define PC_STVEHX (250 + PC_ISEL_COUNT)
#define PC_STVEWX (251 + PC_ISEL_COUNT)
#define PC_STVX (252 + PC_ISEL_COUNT)
#define PC_STVXL (253 + PC_ISEL_COUNT)
#define PC_MFVSCR (254 + PC_ISEL_COUNT)
#define PC_MTVSCR (255 + PC_ISEL_COUNT)
#define PC_VADDCUW (256 + PC_ISEL_COUNT)
#define PC_VADDFP (257 + PC_ISEL_COUNT)
#define PC_VADDSBS (258 + PC_ISEL_COUNT)
#define PC_VADDSHS (259 + PC_ISEL_COUNT)
#define PC_VADDSWS (260 + PC_ISEL_COUNT)
#define PC_VADDUBM (261 + PC_ISEL_COUNT)
#define PC_VADDUBS (262 + PC_ISEL_COUNT)
#define PC_VADDUHM (263 + PC_ISEL_COUNT)
#define PC_VADDUHS (264 + PC_ISEL_COUNT)
#define PC_VADDUWM (265 + PC_ISEL_COUNT)
#define PC_VADDUWS (266 + PC_ISEL_COUNT)
#define PC_VAND (267 + PC_ISEL_COUNT)
#define PC_VANDC (268 + PC_ISEL_COUNT)
#define PC_VAVGSB (269 + PC_ISEL_COUNT)
#define PC_VAVGSH (270 + PC_ISEL_COUNT)
#define PC_VAVGSW (271 + PC_ISEL_COUNT)
#define PC_VAVGUB (272 + PC_ISEL_COUNT)
#define PC_VAVGUH (273 + PC_ISEL_COUNT)
#define PC_VAVGUW (274 + PC_ISEL_COUNT)
#define PC_VCFSX (275 + PC_ISEL_COUNT)
#define PC_VCFUX (276 + PC_ISEL_COUNT)
#define PC_VCMPBFP (277 + PC_ISEL_COUNT)
#define PC_VCMPEQFP (278 + PC_ISEL_COUNT)
#define PC_VCMPEQUB (279 + PC_ISEL_COUNT)
#define PC_VCMPEQUH (280 + PC_ISEL_COUNT)
#define PC_VCMPEQUW (281 + PC_ISEL_COUNT)
#define PC_VCMPGEFP (282 + PC_ISEL_COUNT)
#define PC_VCMPGTFP (283 + PC_ISEL_COUNT)
#define PC_VCMPGTSB (284 + PC_ISEL_COUNT)
#define PC_VCMPGTSH (285 + PC_ISEL_COUNT)
#define PC_VCMPGTSW (286 + PC_ISEL_COUNT)
#define PC_VCMPGTUB (287 + PC_ISEL_COUNT)
#define PC_VCMPGTUH (288 + PC_ISEL_COUNT)
#define PC_VCMPGTUW (289 + PC_ISEL_COUNT)
#define PC_VCTSXS (290 + PC_ISEL_COUNT)
#define PC_VCTUXS (291 + PC_ISEL_COUNT)
#define PC_VEXPTEFP (292 + PC_ISEL_COUNT)
#define PC_VLOGEFP (293 + PC_ISEL_COUNT)
#define PC_VMAXFP (294 + PC_ISEL_COUNT)
#define PC_VMAXSB (295 + PC_ISEL_COUNT)
#define PC_VMAXSH (296 + PC_ISEL_COUNT)
#define PC_VMAXSW (297 + PC_ISEL_COUNT)
#define PC_VMAXUB (298 + PC_ISEL_COUNT)
#define PC_VMAXUH (299 + PC_ISEL_COUNT)
#define PC_VMAXUW (300 + PC_ISEL_COUNT)
#define PC_VMINFP (301 + PC_ISEL_COUNT)
#define PC_VMINSB (302 + PC_ISEL_COUNT)
#define PC_VMINSH (303 + PC_ISEL_COUNT)
#define PC_VMINSW (304 + PC_ISEL_COUNT)
#define PC_VMINUB (305 + PC_ISEL_COUNT)
#define PC_VMINUH (306 + PC_ISEL_COUNT)
#define PC_VMINUW (307 + PC_ISEL_COUNT)
#define PC_VMRGHB (308 + PC_ISEL_COUNT)
#define PC_VMRGHH (309 + PC_ISEL_COUNT)
#define PC_VMRGHW (310 + PC_ISEL_COUNT)
#define PC_VMRGLB (311 + PC_ISEL_COUNT)
#define PC_VMRGLH (312 + PC_ISEL_COUNT)
#define PC_VMRGLW (313 + PC_ISEL_COUNT)
#define PC_VMULESB (314 + PC_ISEL_COUNT)
#define PC_VMULESH (315 + PC_ISEL_COUNT)
#define PC_VMULEUB (316 + PC_ISEL_COUNT)
#define PC_VMULEUH (317 + PC_ISEL_COUNT)
#define PC_VMULOSB (318 + PC_ISEL_COUNT)
#define PC_VMULOSH (319 + PC_ISEL_COUNT)
#define PC_VMULOUB (320 + PC_ISEL_COUNT)
#define PC_VMULOUH (321 + PC_ISEL_COUNT)
#define PC_VNOR (322 + PC_ISEL_COUNT)
#define PC_VOR (323 + PC_ISEL_COUNT)
#define PC_VPKPX (324 + PC_ISEL_COUNT)
#define PC_VPKSHSS (325 + PC_ISEL_COUNT)
#define PC_VPKSHUS (326 + PC_ISEL_COUNT)
#define PC_VPKSWSS (327 + PC_ISEL_COUNT)
#define PC_VPKSWUS (328 + PC_ISEL_COUNT)
#define PC_VPKUHUM (329 + PC_ISEL_COUNT)
#define PC_VPKUHUS (330 + PC_ISEL_COUNT)
#define PC_VPKUWUM (331 + PC_ISEL_COUNT)
#define PC_VPKUWUS (332 + PC_ISEL_COUNT)
#define PC_VREFP (333 + PC_ISEL_COUNT)
#define PC_VRFIM (334 + PC_ISEL_COUNT)
#define PC_VRFIN (335 + PC_ISEL_COUNT)
#define PC_VRFIP (336 + PC_ISEL_COUNT)
#define PC_VRFIZ (337 + PC_ISEL_COUNT)
#define PC_VRLB (338 + PC_ISEL_COUNT)
#define PC_VRLH (339 + PC_ISEL_COUNT)
#define PC_VRLW (340 + PC_ISEL_COUNT)
#define PC_VRSQRTEFP (341 + PC_ISEL_COUNT)
#define PC_VSL (342 + PC_ISEL_COUNT)
#define PC_VSLB (343 + PC_ISEL_COUNT)
#define PC_VSLH (344 + PC_ISEL_COUNT)
#define PC_VSLO (345 + PC_ISEL_COUNT)
#define PC_VSLW (346 + PC_ISEL_COUNT)
#define PC_VSPLTB (347 + PC_ISEL_COUNT)
#define PC_VSPLTH (348 + PC_ISEL_COUNT)
#define PC_VSPLTW (349 + PC_ISEL_COUNT)
#define PC_VSPLTISB (350 + PC_ISEL_COUNT)
#define PC_VSPLTISH (351 + PC_ISEL_COUNT)
#define PC_VSPLTISW (352 + PC_ISEL_COUNT)
#define PC_VSR (353 + PC_ISEL_COUNT)
#define PC_VSRAB (354 + PC_ISEL_COUNT)
#define PC_VSRAH (355 + PC_ISEL_COUNT)
#define PC_VSRAW (356 + PC_ISEL_COUNT)
#define PC_VSRB (357 + PC_ISEL_COUNT)
#define PC_VSRH (358 + PC_ISEL_COUNT)
#define PC_VSRO (359 + PC_ISEL_COUNT)
#define PC_VSRW (360 + PC_ISEL_COUNT)
#define PC_VSUBCUW (361 + PC_ISEL_COUNT)
#define PC_VSUBFP (362 + PC_ISEL_COUNT)
#define PC_VSUBSBS (363 + PC_ISEL_COUNT)
#define PC_VSUBSHS (364 + PC_ISEL_COUNT)
#define PC_VSUBSWS (365 + PC_ISEL_COUNT)
#define PC_VSUBUBM (366 + PC_ISEL_COUNT)
#define PC_VSUBUBS (367 + PC_ISEL_COUNT)
#define PC_VSUBUHM (368 + PC_ISEL_COUNT)
#define PC_VSUBUHS (369 + PC_ISEL_COUNT)
#define PC_VSUBUWM (370 + PC_ISEL_COUNT)
#define PC_VSUBUWS (371 + PC_ISEL_COUNT)
#define PC_VSUMSWS (372 + PC_ISEL_COUNT)
#define PC_VSUM2SWS (373 + PC_ISEL_COUNT)
#define PC_VSUM4SBS (374 + PC_ISEL_COUNT)
#define PC_VSUM4SHS (375 + PC_ISEL_COUNT)
#define PC_VSUM4UBS (376 + PC_ISEL_COUNT)
#define PC_VUPKHPX (377 + PC_ISEL_COUNT)
#define PC_VUPKHSB (378 + PC_ISEL_COUNT)
#define PC_VUPKHSH (379 + PC_ISEL_COUNT)
#define PC_VUPKLPX (380 + PC_ISEL_COUNT)
#define PC_VUPKLSB (381 + PC_ISEL_COUNT)
#define PC_VUPKLSH (382 + PC_ISEL_COUNT)
#define PC_VXOR (383 + PC_ISEL_COUNT)
#define PC_VMADDFP (384 + PC_ISEL_COUNT)
#define PC_VMHADDSHS (385 + PC_ISEL_COUNT)
#define PC_VMHRADDSHS (386 + PC_ISEL_COUNT)
#define PC_VMLADDUHM (387 + PC_ISEL_COUNT)
#define PC_VMSUMMBM (388 + PC_ISEL_COUNT)
#define PC_VMSUMSHM (389 + PC_ISEL_COUNT)
#define PC_VMSUMSHS (390 + PC_ISEL_COUNT)
#define PC_VMSUMUBM (391 + PC_ISEL_COUNT)
#define PC_VMSUMUHM (392 + PC_ISEL_COUNT)
#define PC_VMSUMUHS (393 + PC_ISEL_COUNT)
#define PC_VNMSUBFP (394 + PC_ISEL_COUNT)
#define PC_VPERM (395 + PC_ISEL_COUNT)
#define PC_VSEL (396 + PC_ISEL_COUNT)
#define PC_VSLDOI (397 + PC_ISEL_COUNT)
#define PC_VMR (398 + PC_ISEL_COUNT)
#define PC_VMRP (399 + PC_ISEL_COUNT)
#define PC_PSQ_L (400 + PC_ISEL_COUNT)
#define PC_PSQ_LU (401 + PC_ISEL_COUNT)
#define PC_PSQ_LX (402 + PC_ISEL_COUNT)
#define PC_PSQ_LUX (403 + PC_ISEL_COUNT)
#define PC_PSQ_ST (404 + PC_ISEL_COUNT)
#define PC_PSQ_STU (405 + PC_ISEL_COUNT)
#define PC_PSQ_STX (406 + PC_ISEL_COUNT)
#define PC_PSQ_STUX (407 + PC_ISEL_COUNT)
#define PC_DCBZ_L (408 + PC_ISEL_COUNT)
#define PC_PS_ADD (409 + PC_ISEL_COUNT)
#define PC_PS_SUB (410 + PC_ISEL_COUNT)
#define PC_PS_MUL (411 + PC_ISEL_COUNT)
#define PC_PS_DIV (412 + PC_ISEL_COUNT)
#define PC_PS_MADD (413 + PC_ISEL_COUNT)
#define PC_PS_MSUB (414 + PC_ISEL_COUNT)
#define PC_PS_NMADD (415 + PC_ISEL_COUNT)
#define PC_PS_NMSUB (416 + PC_ISEL_COUNT)
#define PC_PS_RES (417 + PC_ISEL_COUNT)
#define PC_PS_SEL (418 + PC_ISEL_COUNT)
#define PC_PS_ABS (419 + PC_ISEL_COUNT)
#define PC_PS_NABS (420 + PC_ISEL_COUNT)
#define PC_PS_NEG (421 + PC_ISEL_COUNT)
#define PC_PS_MR (422 + PC_ISEL_COUNT)
#define PC_PS_RSQRTE (423 + PC_ISEL_COUNT)
#define PC_PS_CMPU0 (424 + PC_ISEL_COUNT)
#define PC_PS_CMPO0 (425 + PC_ISEL_COUNT)
#define PC_PS_CMPU1 (426 + PC_ISEL_COUNT)
#define PC_PS_CMPO1 (427 + PC_ISEL_COUNT)
#define PC_PS_MERGE00 (428 + PC_ISEL_COUNT)
#define PC_PS_MERGE01 (429 + PC_ISEL_COUNT)
#define PC_PS_MERGE10 (430 + PC_ISEL_COUNT)
#define PC_PS_MERGE11 (431 + PC_ISEL_COUNT)
#define PC_PS_SUM0 (432 + PC_ISEL_COUNT)
#define PC_PS_SUM1 (433 + PC_ISEL_COUNT)
#define PC_PS_MULS0 (434 + PC_ISEL_COUNT)
#define PC_PS_MULS1 (435 + PC_ISEL_COUNT)
#define PC_PS_MADDS0 (436 + PC_ISEL_COUNT)
#define PC_PS_MADDS1 (437 + PC_ISEL_COUNT)
#define PC_SLE (438 + PC_ISEL_COUNT)
#define PC_SLEQ (439 + PC_ISEL_COUNT)
#define PC_SLIQ (440 + PC_ISEL_COUNT)
#define PC_SLLIQ (441 + PC_ISEL_COUNT)
#define PC_SLLQ (442 + PC_ISEL_COUNT)
#define PC_SLQ (443 + PC_ISEL_COUNT)
#define PC_SRAIQ (444 + PC_ISEL_COUNT)
#define PC_SRAQ (445 + PC_ISEL_COUNT)
#define PC_SRE (446 + PC_ISEL_COUNT)
#define PC_SREA (447 + PC_ISEL_COUNT)
#define PC_SREQ (448 + PC_ISEL_COUNT)
#define PC_SRIQ (449 + PC_ISEL_COUNT)
#define PC_SRLIQ (450 + PC_ISEL_COUNT)
#define PC_SRLQ (451 + PC_ISEL_COUNT)
#define PC_SRQ (452 + PC_ISEL_COUNT)
#define PC_MASKG (453 + PC_ISEL_COUNT)
#define PC_MASKIR (454 + PC_ISEL_COUNT)
#define PC_LSCBX (455 + PC_ISEL_COUNT)
#define PC_DIV (456 + PC_ISEL_COUNT)
#define PC_DIVS (457 + PC_ISEL_COUNT)
#define PC_DOZ (458 + PC_ISEL_COUNT)
#define PC_MUL (459 + PC_ISEL_COUNT)
#define PC_NABS (460 + PC_ISEL_COUNT)
#define PC_ABS (461 + PC_ISEL_COUNT)
#define PC_CLCS (462 + PC_ISEL_COUNT)
#define PC_DOZI (463 + PC_ISEL_COUNT)
#define PC_RLMI (464 + PC_ISEL_COUNT)
#define PC_RRIB (465 + PC_ISEL_COUNT)
#define PC_PENTRY (466 + PC_ISEL_COUNT)
#define PC_PEXIT (467 + PC_ISEL_COUNT)

#if VERSION >= VERSION_GC_1_3
#define fIsBranch 0x1
#define fIsRead 0x2
#define fIsWrite 0x4
#define fIsCall 0x8
#define fIsMove 0x10
#define fIsPtrOp 0x20
#define fIsConst 0x40
#define fIsVolatile 0x80
#define fSideEffects 0x100
#define fIsArgInit 0x8000
#define fPCodeFlag20000 0x20000
#define fPCodeFlag40000 0x40000
#define fOverflow 0x800000
#define fLink 0x1000000
#define fUpdatesPtr 0x2000000
#define fAbsolute 0x10000000
#define fSetsCarry 0x10000000
#define fRecordBit 0x20000000
#else
#define fIsBranch 0x4
#define fIsRead 0x8
#define fIsWrite 0x10
#define fIsCall 0x20
#define fIsPtrOp 0x40
#define fRecordBit 0x80
#define fSetsCarry 0x100
#define fSideEffects 0x400
#define fIsMove 0x800
#define fLink 0x4000
#define fUpdatesPtr 0x8000
#define fIsConst 0x10000
#define fIsVolatile 0x20000
#define fAbsolute 0x40000
#define fOverflow 0x80000
#endif
#if VERSION >= VERSION_GC_1_3
#define PCODE_FLAG_SET_T(_instr) (((_instr)->flags & (fIsBranch | fIsCall)) ? (_instr)->flags : 0)
#define PCODE_FLAG_SET_F(_instr) (((_instr)->flags & (fIsBranch | fIsCall)) ? 0 : (_instr)->flags)
#else
#define PCODE_FLAG_SET_T(_instr) ((_instr)->flags)
#define PCODE_FLAG_SET_F(_instr) ((_instr)->flags)
#endif
#define fCallerSPRelative 0x400000
#define fIsLive 0x800000

#pragma pack(push, 2)
struct PCodeInstruction {
    struct PCodeInstruction *next;
    struct PCodeInstruction *previous;
    struct PCodeBlock *block;
    int definitionStart;
    int useStart;
#if VERSION >= VERSION_GC_1_3
    unsigned int flags;
    struct Alias *alias;
    SInt32 sourceoffset;
    short opcode;
#else
    short opcode;
    unsigned int flags;
#endif
    short operand_count;
    union {
        PCodeOperand operands[1];
        PCodeArg args[1];
    } operandData;
};
#pragma pack(pop)
#pragma pack(push, 2)
union PCodeBlockTarget {
    struct PCodeBlock *block;
    struct PCodeBlockLink *pendingLinks;
};
struct PCodeBlockLink {
    struct PCodeBlockLink *next;
    union PCodeBlockTarget payload;
};
#pragma pack(pop)
#pragma pack(push, 2)
struct PCodeBlock {
    struct PCodeBlock *next;
    struct PCodeBlock *prev;
    struct PCodeLabel *labels;
    PCodeBlockLink *predecessors;
    PCodeBlockLink *successors;
    PCodeInstruction *instructions;
    PCodeInstruction *reverse_instructions;
    int index;
#if VERSION < VERSION_GC_1_3
    int line;
#endif
    int code_offset;
    int execution_weight;
    short instruction_count;
#if VERSION >= VERSION_GC_1_3
    unsigned short flags;
#else
    short flags;
#endif
};
#pragma pack(pop)
#define fIsProlog 0x1
#define fIsEpilogue 0x2
#define fVisited 0x4
#define fScheduled 0x8
#if VERSION >= VERSION_GC_1_3
#define fDeleted 0x20
#define fPCBlockStatement 0x4000
#define fPCBlockFuncLevelAsm 0x8000
#else
#define fDeleted 0x10
#define fPCBlockStatement 0x40
#define fPCBlockFuncLevelAsm 0x20
#endif
#pragma options align = mac68k
struct PCodeLabel {
    struct PCodeLabel *next;
    union PCodeBlockTarget target;
    UInt16 resolved;
    UInt16 number;
};
#pragma options align = reset
extern unsigned int data_00587ffc;
extern unsigned int PCode_SetCodeOffsets(void);
extern void Operands_AllocateGPR(unsigned int flags);
extern void PCode_InsertInstructionAfter(PCodeInstruction *h, PCodeInstruction *n);
extern void PCode_UnlinkInstruction(PCodeInstruction *instruction);
extern PCodeInstruction *PCode_AppendInstruction(PCodeBlock *block, PCodeInstruction *instruction);
extern void PCode_ResolveLabel(PCodeBlock *target, PCodeLabel *entry);
extern void PCode_UnlinkBlocksWithoutFlag4(void);
extern void PCode_BuildPredecessors(void);
extern void PCode_AddSuccessor(PCodeBlock *block, PCodeLabel *name);
extern PCodeBlock *PCode_CreateBlock(void);
extern void PCode_InsertInstructionBefore(PCodeInstruction *h, PCodeInstruction *n);
extern PCodeInstruction *PCode_CloneInstruction(PCodeInstruction *instr);
extern PCodeLabel *PCode_NewLabel(void);
#if VERSION >= VERSION_GC_1_3
extern int is_location_independent(PCodeInstruction *instr);
#endif
extern void PCode_ResetBlocks(void);
extern void SpillCode_BuildBlockOrder(void);
extern struct PCodeBlock **gPCodeBlockOrder;

#ifdef __cplusplus
}
#endif

#endif
