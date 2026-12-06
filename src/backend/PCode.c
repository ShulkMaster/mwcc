#define CERROR_FILE "unknown.c"
#include "compiler/common.h"
#include "version.h"
#include "compiler/PCode.h"
#include "compiler/enode.h"
#include "compiler/objects.h"
#include "compiler/scopes.h"
#include "compiler/types.h"
#include "compiler/Alias.h"
#include "compiler/BE_elf.h"
#include "compiler/InterferenceGraph.h"
#include "compiler/LoopDetection.h"
#include "compiler/PCodeUtilities.h"

struct PCodeBlock **gPCodeBlockOrder;
unsigned int data_00587ffc;

#pragma options align = mac68k
static short next_label_number;
static SInt32 pcodeBlockOrderIndex;
#pragma options align = reset

void PCode_ResetBlocks(void)
{
    gPCodeBlocks = gCurrentBlock = NULL;
    next_label_number = gPCodeBlockCount = 0;
    data_00587ffc = 1;
#if VERSION >= VERSION_GC_1_3
    initialize_aliases();
#endif
}

PCodeInstruction *PCode_CloneInstruction(PCodeInstruction *instr)
{
    PCodeInstruction *clone;
    int i;
    if ((instr->flags & 0x200) && !(instr->flags & fRecordBit))
        clone = lalloc((instr->operand_count + 1) * sizeof(PCodeOperand) + sizeof(PCodeInstruction));
    else
        clone = lalloc(instr->operand_count * sizeof(PCodeOperand) + sizeof(PCodeInstruction));
    clone->opcode = instr->opcode;
    clone->flags = instr->flags;
    clone->operand_count = instr->operand_count;
    for (i = 0; i < instr->operand_count; i++)
        clone->operandData.operands[i] = instr->operandData.operands[i];
    return clone;
}

PCodeLabel *PCode_NewLabel(void)
{
    PCodeLabel *node;

    node = lalloc(sizeof(*node));
#if VERSION >= VERSION_GC_1_3
    memclrw(node, sizeof(*node));
#else
    node->next = NULL;
    node->target.pendingLinks = NULL;
    node->resolved = 0;
#endif
    node->number = next_label_number;
    ++next_label_number;
    return node;
}

PCodeBlock *PCode_CreateBlock(void)
{
    PCodeBlock *block;

    block = lalloc(sizeof(*block));
#if VERSION >= VERSION_GC_1_3
    memclrw(block, sizeof(*block));
#else
    block->next = NULL;
    block->prev = gCurrentBlock;
    block->labels = NULL;
    block->successors = NULL;
    block->predecessors = block->successors;
    block->reverse_instructions = NULL;
    block->instructions = block->reverse_instructions;
    block->line = -1;
    block->instruction_count = 0;
#endif
    block->execution_weight = data_00587ffc;
#if VERSION < VERSION_GC_1_3
    block->flags = 0;
#endif
    block->index = gPCodeBlockCount++;
    if (gCurrentBlock != NULL) {
        gCurrentBlock->next = block;
#if VERSION >= VERSION_GC_1_3
        block->prev = gCurrentBlock;
#endif
    } else {
        gPCodeBlocks = block;
    }
    gCurrentBlock = block;
    return block;
}

void PCode_ResolveLabel(PCodeBlock *target, PCodeLabel *entry)
{
    PCodeBlockLink *current;
    PCodeLabel *previous;
    PCodeBlockLink *next;
    current = entry->target.pendingLinks;
    while (current) {
        next = current->payload.pendingLinks;
        current->payload.block = target;
        current = next;
    }
    entry->target.block = target;
    entry->resolved = 1;
    previous = target->labels;
    entry->next = previous;
    target->labels = entry;
}

void PCode_AddSuccessor(PCodeBlock *block, PCodeLabel *name)
{
    PCodeBlockLink *entry;
    entry = lalloc(sizeof(PCodeBlockLink));
#if VERSION >= VERSION_GC_1_3
    memclrw(entry, sizeof(PCodeBlockLink));
#endif
    entry->payload = name->target;
    if (name->resolved == 0)
        name->target.pendingLinks = entry;
    entry->next = block->successors;
    block->successors = entry;
}

void PCode_BuildPredecessors(void)
{
    PCodeBlock *p;
    PCodeBlockLink *q;
    PCodeBlockLink *n;

    p = gPCodeBlocks;
    if (p != NULL) {
        do {
            q = p->successors;
            if (q != NULL) {
                do {
                    n = lalloc(sizeof(PCodeBlockLink));
#if VERSION >= VERSION_GC_1_3
                    memclrw(n, sizeof(PCodeBlockLink));
#endif
                    n->payload.block = p;
                    n->next = q->payload.block->predecessors;
                    q->payload.block->predecessors = n;
                    q = q->next;
                } while (q != NULL);
            }
            p = p->next;
        } while (p != NULL);
    }
}

void PCode_UnlinkBlocksWithoutFlag4(void)
{
    PCodeBlock *p;

    SpillCode_BuildBlockOrder();
    p = gPCodeBlocks->next;
    while (p != NULL) {
        if ((p->flags & fVisited) == 0) {
            p->prev->next = p->next;
            if (p->next != NULL)
                p->next->prev = p->prev;
            p->flags |= fDeleted;
        }
        p = p->next;
    }
}

PCodeInstruction *PCode_AppendInstruction(PCodeBlock *block, PCodeInstruction *instruction)
{
    PCodeInstruction *tail;
    if (block->instructions) {
        instruction->next = NULL;
        tail = block->reverse_instructions;
        instruction->previous = tail;
        tail = block->reverse_instructions;
        tail->next = instruction;
        block->reverse_instructions = instruction;
    } else {
        block->reverse_instructions = instruction;
        tail = block->reverse_instructions;
        block->instructions = tail;
        instruction->previous = NULL;
        tail = instruction->previous;
        instruction->next = tail;
    }
    instruction->block = block;
    block->instruction_count += 1U;
    return tail;
}

void PCode_UnlinkInstruction(PCodeInstruction *instruction)
{
    PCodeBlock *owner;

    owner = instruction->block;
    if (instruction->previous != NULL) {
        instruction->previous->next = instruction->next;
    } else {
        owner->instructions = instruction->next;
    }
    if (instruction->next != NULL) {
        instruction->next->previous = instruction->previous;
    } else {
        owner->reverse_instructions = instruction->previous;
    }
    instruction->block = NULL;
    owner->instruction_count--;
    owner->flags &= ~fScheduled;
}

void PCode_InsertInstructionBefore(PCodeInstruction *h, PCodeInstruction *n)
{
    PCodeBlock *o = h->block;
    if (h->previous != NULL)
        h->previous->next = n;
    else
        o->instructions = n;
    n->next = h;
    n->previous = h->previous;
    h->previous = n;
#if VERSION >= VERSION_GC_1_3
    n->sourceoffset = h->sourceoffset;
#endif
    n->block = o;
    o->instruction_count++;
    o->flags &= ~fScheduled;
}

void PCode_InsertInstructionAfter(PCodeInstruction *h, PCodeInstruction *n)
{
    PCodeBlock *c = h->block;
    if (h->next != NULL)
        h->next->previous = n;
    else
        c->reverse_instructions = n;
    n->previous = h;
    n->next = h->next;
    h->next = n;
#if VERSION >= VERSION_GC_1_3
    n->sourceoffset = h->sourceoffset;
#endif
    n->block = c;
    c->instruction_count++;
    c->flags &= ~fScheduled;
}

void Operands_AllocateGPR(unsigned int flags)
{
    gCurrentBlock->reverse_instructions->flags |= flags;
}

unsigned int PCode_SetCodeOffsets(void)
{
    unsigned int total = 0;
    PCodeBlock *record = gPCodeBlocks;
    while (record != NULL) {
        record->code_offset = total;
        total += record->instruction_count * 4;
        record = record->next;
    }
    return total;
}

void SpillCode_BuildBlockOrder(void)
{
    PCodeBlock *block;
    PCodeBlock *successor;
    int depth;
    BlockOrderEntry *stack;
    PCodeBlockLink *link;
    PCodeBlock *current;

    gPCodeBlockOrder = lalloc(gPCodeBlockCount * sizeof(*gPCodeBlockOrder));
#if VERSION >= VERSION_GC_1_3
    memclrw(gPCodeBlockOrder, gPCodeBlockCount * sizeof(*gPCodeBlockOrder));
#endif
    pcodeBlockOrderIndex = gPCodeBlockCount;
    for (current = gPCodeBlocks; current != NULL; current = current->next) {
        current->flags &= ~fVisited;
    }
    stack = oalloc(gPCodeBlockCount * sizeof(*stack));
    depth = 0;
    gPCodeBlocks->flags |= fVisited;
    stack[0].block = gPCodeBlocks;
    stack[0].cursor = gPCodeBlocks->successors;
    depth++;
    while (depth != 0) {
        if ((link = stack[depth - 1].cursor) != NULL) {
            stack[depth - 1].cursor = link->next;
            successor = link->payload.block;
            if (!((block = successor)->flags & fVisited)) {
                block->flags |= fVisited;
                stack[depth].block = block;
                stack[depth].cursor = block->successors;
                depth++;
            }
        } else {
            block = stack[--depth].block;
            gPCodeBlockOrder[--pcodeBlockOrderIndex] = block;
        }
    }
    while (pcodeBlockOrderIndex != 0) {
        pcodeBlockOrderIndex--;
        gPCodeBlockOrder[pcodeBlockOrderIndex] = NULL;
    }
}
