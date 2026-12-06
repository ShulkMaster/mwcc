#ifndef COMPILER_IROBITVECT_H
#define COMPILER_IROBITVECT_H

#include "compiler/common.h"
#include "version.h"

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 2)
struct BitVector {
    UInt32 size;
    UInt32 bits[1];
};
#pragma pack(pop)
extern void IroBitVect_ClearBitVector(BitVector *vector);
#if VERSION >= VERSION_GC_1_3
extern Boolean IroBitVect_ContainsSubset(BitVector *subset, BitVector *superset);
#else
extern int IroBitVect_ContainsSubset(BitVector *subset, BitVector *superset);
#endif
#if VERSION >= VERSION_GC_1_3
extern Boolean is_bitvector_empty(struct BitVector *values);
#else
extern unsigned int is_bitvector_empty(struct BitVector *values);
#endif
extern void IroBitVect_SetAllBits(BitVector *array);
extern void IroBitVect_CopyBitVector(BitVector *source, BitVector *destination);
extern void IroBitVect_Subtract(BitVector *source, BitVector *destination);
#if VERSION >= VERSION_GC_1_3
extern Boolean IroBitVect_AreEqual(BitVector *a, BitVector *b);
#else
extern int IroBitVect_AreEqual(BitVector *a, BitVector *b);
#endif
extern unsigned int IroBitVect_Intersects(BitVector *left, BitVector *right);
extern unsigned int IroBitVect_AllocateBitVector(BitVector **vector, unsigned int bitCount);
extern void IroBitVect_ClearBit(UInt32 bit, BitVector *vector);
extern void IroBitVect_Or(BitVector *sourceData, BitVector *destinationData);
extern void IroBitVect_Intersect(BitVector *source, BitVector *destination);

#ifdef __cplusplus
}
#endif

#endif
