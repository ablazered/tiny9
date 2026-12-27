//
//  m3_exec_defs.h
//
//  Created by Steven Massey on 5/1/19.
//  Copyright © 2019 Steven Massey. All rights reserved.
//

#ifndef m3_exec_defs_h
#define m3_exec_defs_h

#include "m3_core.h"

d_m3BeginExternC

# define m3MemData(mem)                 (u8*)(((M3MemoryHeader*)(mem))+1)
# define m3MemRuntime(mem)              (((M3MemoryHeader*)(mem))->runtime)
# define m3MemInfo(mem)                 (&(((M3MemoryHeader*)(mem))->runtime->memory))

# define d_m3BaseOpSig                  pc_t _pc, m3stack_t _sp, M3MemoryHeader * _mem, m3reg_t _r0
# define d_m3BaseOpArgs                 _sp, _mem, _r0
# define d_m3BaseOpAllArgs              _pc, _sp, _mem, _r0
# define d_m3BaseOpDefaultArgs          0
# define d_m3BaseClearRegisters         _r0 = 0;

# define d_m3ExpOpSig(...)              d_m3BaseOpSig, __VA_ARGS__
# define d_m3ExpOpArgs(...)             d_m3BaseOpArgs, __VA_ARGS__
# define d_m3ExpOpAllArgs(...)          d_m3BaseOpAllArgs, __VA_ARGS__
# define d_m3ExpOpDefaultArgs(...)      d_m3BaseOpDefaultArgs, __VA_ARGS__
# define d_m3ExpClearRegisters(...)     d_m3BaseClearRegisters; __VA_ARGS__

# if d_m3HasFloat
#   define d_m3OpSig                d_m3ExpOpSig            (f64 _fp0)
#   define d_m3OpArgs               d_m3ExpOpArgs           (_fp0)
#   define d_m3OpAllArgs            d_m3ExpOpAllArgs        (_fp0)
#   define d_m3OpDefaultArgs        d_m3ExpOpDefaultArgs    (0.)
#   define d_m3ClearRegisters       d_m3ExpClearRegisters   (_fp0 = 0.;)
# else
#   define d_m3OpSig                d_m3BaseOpSig
#   define d_m3OpArgs               d_m3BaseOpArgs
#   define d_m3OpAllArgs            d_m3BaseOpAllArgs
#   define d_m3OpDefaultArgs        d_m3BaseOpDefaultArgs
#   define d_m3ClearRegisters       d_m3BaseClearRegisters
# endif

typedef m3ret_t (vectorcall * IM3Operation) (d_m3OpSig);

#define d_m3RetSig                  static inline m3ret_t vectorcall
#define d_m3Op(NAME)                M3_NO_UBSAN op_section d_m3RetSig op_##NAME (d_m3OpSig)

#define nextOpImpl()                ((IM3Operation)(* _pc))(_pc + 1, d_m3OpArgs)
#define jumpOpImpl(PC)              ((IM3Operation)(*  PC))( PC + 1, d_m3OpArgs)

/* tiny9 patch: every dispatched operation is counted (m3_ops, defined by the host), the unit of the chip cost model; a wasm3 operation costs about the same
 * wherever it is, a loop pass or a function entry (m3_fuel, the time budget) does not */
extern uint32_t m3_ops;
/* tiny9 patch: bounded native stack. An operation calls the next one, and a target without tail calls (the Xtensa windowed ABI) keeps a frame for every operation since the last
 * loop pass, so a long straight run of code went deep (750 frames at the first draw of a 19 KB module).
 * The operations that start a run of calls (op_Entry, op_Loop: the "catchers") record the address of their own frame. A chained operation whose frame is d_m3ChainBudget bytes below
 * it stops the run: it saves the state of the next operation (m3_resume) and returns m3Unwind, every frame in between returns it unchanged, and the catcher continues from the saved state
 * on its own, shallow frame. op_Call, op_CallIndirect and op_Loop do the same at the lower d_m3CallBudget, so a nested call or loop starts from a shallow frame as well: the stack of n
 * nested calls is n * (d_m3CallBudget + the frames of the call) instead of n * (a whole run). A target that has tail calls never crosses either limit.
 * Below m3_stack_floor (the lowest frame address an operation may have, set by the host: the lowest stack address plus room for the C calls of an import; 0 = no check) the
 * program traps instead of overflowing the task's stack. d_m3ChainBudget 0 turns the splitting off (the web build has tail calls, and its frame addresses are not those of the C stack) */
#ifndef d_m3ChainBudget
#   if defined(__wasm__)
#       define d_m3ChainBudget      0
#   else
#       define d_m3ChainBudget      2048
#   endif
#endif
#ifndef d_m3CallBudget
#   define d_m3CallBudget           256
#endif
extern uintptr_t m3_stack_floor;
extern uintptr_t m3_chain_floor, m3_call_floor;     /* the limits of the innermost catcher: its frame address less the budgets (neither below m3_stack_floor); 0 outside */
typedef struct { pc_t pc; m3stack_t sp; M3MemoryHeader * mem; m3reg_t r0; f64 fp0; } M3Resume;
extern M3Resume m3_resume;
#define m3Unwind                    ((m3ret_t) & m3_resume)
m3ret_t m3_SwitchChain (pc_t i_pc, m3stack_t i_sp, M3MemoryHeader * i_mem, m3reg_t i_r0, f64 i_fp0);
#if d_m3HasFloat
#   define d_m3SavedFp              _fp0
#   define d_m3ResumedFp            , m3_resume.fp0
#else
#   define d_m3SavedFp              0.
#   define d_m3ResumedFp
#endif
#define m3FrameAddress()            ((uintptr_t) __builtin_frame_address (0))
#define m3SwitchAt(PC)              return m3_SwitchChain ((PC), _sp, _mem, _r0, d_m3SavedFp)
#define m3ChainCheck(PC)            if (UNLIKELY (m3FrameAddress () < m3_chain_floor)) m3SwitchAt (PC)
#define m3CallCheck()               if (UNLIKELY (m3FrameAddress () < m3_call_floor)) m3SwitchAt (_pc - 1)
#define nextOpDirect()              do { m3_ops++; m3ChainCheck (_pc); return nextOpImpl(); } while (0)
#define jumpOpDirect(PC)            do { m3_ops++; m3ChainCheck ((pc_t)(PC)); return jumpOpImpl((pc_t)(PC)); } while (0)

/* a catcher: m3ChainEnter before the first operation of its run, m3ChainRun for the run itself (continues after an unwind), m3ChainLeave when the run is over */
#define m3ChainEnter()              uintptr_t outerChainFloor = m3_chain_floor, outerCallFloor = m3_call_floor; m3_SetChainFloors (m3FrameAddress ())
#define m3ChainLeave()              m3_chain_floor = outerChainFloor; m3_call_floor = outerCallFloor
#define m3ChainRun(R, FIRST)        for (R = (FIRST); UNLIKELY (R == m3Unwind); R = ((IM3Operation)(* m3_resume.pc))(m3_resume.pc + 1, m3_resume.sp, m3_resume.mem, m3_resume.r0 d_m3ResumedFp))
void m3_SetChainFloors (uintptr_t i_frame);

d_m3EndExternC

#endif // m3_exec_defs_h
