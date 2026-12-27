//
//  m3_exec.c
//
//  Created by Steven Massey on 4/17/19.
//  Copyright © 2019 Steven Massey. All rights reserved.
//

#include "m3_env.h"
#include "m3_exec.h"
#include "m3_compile.h"

/* tiny9 patch: bounded native stack (m3_exec_defs.h) */
uintptr_t m3_stack_floor;
uintptr_t m3_chain_floor, m3_call_floor;
M3Resume m3_resume;

void m3_SetChainFloors (uintptr_t i_frame)
{
    uintptr_t floor = d_m3ChainBudget ? i_frame - d_m3ChainBudget : 0;
    m3_chain_floor = floor < m3_stack_floor ? m3_stack_floor : floor;
    floor = d_m3ChainBudget ? i_frame - d_m3CallBudget : 0;
    m3_call_floor = floor < m3_stack_floor ? m3_stack_floor : floor;         /* a loop that starts with a loop runs no chained operation in between: this check is the only one */
}

/* an operation found its frame below the limit of its run: trap below the stack floor, else save the state of the operation that is next and let the run unwind to its catcher */
m3ret_t m3_SwitchChain (pc_t i_pc, m3stack_t i_sp, M3MemoryHeader * i_mem, m3reg_t i_r0, f64 i_fp0)
{
    if (m3FrameAddress () < m3_stack_floor)
        return m3Err_trapNativeStack;
    m3_resume = (M3Resume) { i_pc, i_sp, i_mem, i_r0, i_fp0 };
    return m3Unwind;
}


# if d_m3EnableOpProfiling
//--------------------------------------------------------------------------------------------------------
static M3ProfilerSlot s_opProfilerCounts [d_m3ProfilerSlotMask + 1] = {};

void  ProfileHit  (cstr_t i_operationName)
{
    u64 ptr = (u64) i_operationName;

    M3ProfilerSlot * slot = & s_opProfilerCounts [ptr & d_m3ProfilerSlotMask];

    if (slot->opName)
    {
        if (slot->opName != i_operationName)
        {
            m3_Abort ("profiler slot collision; increase d_m3ProfilerSlotMask");
        }
    }

    slot->opName = i_operationName;
    slot->hitCount++;
}


void  m3_PrintProfilerInfo  ()
{
    M3ProfilerSlot dummy;
    M3ProfilerSlot * maxSlot = & dummy;

    do
    {
        maxSlot->hitCount = 0;

        for (u32 i = 0; i <= d_m3ProfilerSlotMask; ++i)
        {
            M3ProfilerSlot * slot = & s_opProfilerCounts [i];

            if (slot->opName)
            {
                if (slot->hitCount > maxSlot->hitCount)
                    maxSlot = slot;
            }
        }

        if (maxSlot->opName)
        {
            fprintf (stderr, "%13llu  %s\n", maxSlot->hitCount, maxSlot->opName);
            maxSlot->opName = NULL;
        }
    }
    while (maxSlot->hitCount);
}

# else

void  m3_PrintProfilerInfo  () {}

# endif
