/* openkal.task --- execution contexts, and the primitive they are built upon.
 *
 * Mutexes and condition variables are absent: they are constructions above the
 * primitive rather than facilities of the boundary, which is observable in any
 * C library that implements them. */
#ifndef OPENKAL_TASK_H
#define OPENKAL_TASK_H
#include "types.h"

struct kal_task { kal_uintptr h; };

/* Positions in kal_props(KAL_IFACE_TASK). */
#define KAL_TASK_PROP_PREEMPTIVE   ((kal_uintptr)1u << 0)
#define KAL_TASK_PROP_PARALLEL     ((kal_uintptr)1u << 1)
#define KAL_TASK_PROP_WAIT_TIMEOUT ((kal_uintptr)1u << 2)
/* A context started by kal_task_start observes the thread-local storage of the
 * toolchain that compiled the program: a variable declared thread_local has a
 * distinct instance in it, correctly initialised. The register convention that
 * delivers this belongs to openarch rather than to openkal, so the
 * specification reports whether the implementation's contexts have it rather
 * than providing an operation that establishes it. A C library ported onto
 * openkal keeps its per-context state in one such variable, and cannot be
 * ported onto an implementation that lacks the property. */
#define KAL_TASK_PROP_THREAD_LOCAL ((kal_uintptr)1u << 3)
/* kal_task_set_priority lowers a context's claim on the processors, and raises
 * it again where the environment lets it. Version 0.19. */
#define KAL_TASK_PROP_PRIORITY     ((kal_uintptr)1u << 4)
/* kal_task_interrupt runs a function in another context. Version 0.27.12. */
#define KAL_TASK_PROP_INTERRUPT    ((kal_uintptr)1u << 5)
/* kal_task_instructions answers, on an architecture whose processors do not
 * answer a program themselves. Version 0.27.13. */
#define KAL_TASK_PROP_INSTRUCTIONS ((kal_uintptr)1u << 6)

/* A context's claim on the processors (kal_task_set_priority). Version 0.19. */
#define KAL_TASK_PRIORITY_DEFAULT    ((kal_uintptr)0u)
#define KAL_TASK_PRIORITY_LOW        ((kal_uintptr)1u)
#define KAL_TASK_PRIORITY_BACKGROUND ((kal_uintptr)2u)

#ifdef __cplusplus
extern "C" {
#endif

/* Starts a context.
 *
 * `entry' IS AN ADDRESS AT WHICH A CONTEXT BEGINS, NOT A FUNCTION THAT IS
 * CALLED, AND THE DIFFERENCE IS WHAT LETS THIS CROSS A BOUNDARY. An
 * implementation on the far side of one does not call into the program; it
 * establishes a context whose program counter is `entry' and whose first
 * argument is `arg', which is what a kernel's own context-creating primitive
 * does. Consequently:
 *
 *   - NO RETURN ADDRESS EXISTS. The started context has nothing to return to,
 *     and a caller shall not write an entry that relies on returning to
 *     anything. Returning from `entry' ends the context, which is the only
 *     defined thing that can happen and is not an error.
 *
 *   - `arg' is a value the started context receives, and is meaningful in the
 *     address space the context runs in --- which is the caller's, because that
 *     is what this interface provides. Copying an address space is
 *     `openkal.space'.
 *
 * The stack is provided by the implementation, and here its size is the
 * implementation's too; `kal_task_start_sized' states a least size. Where the
 * stack is remains the implementation's in both forms. An implementation across
 * a boundary allocates it too, so the crossed form asks for nothing the linked
 * form does not. */
int kal_task_start(void (*entry)(void*), void* arg, struct kal_task* out);

/* Starts a context whose stack is at least `stack_size' bytes. Version 0.16.
 *
 * Everything kal_task_start states holds, and in addition the started context,
 * asking kal_task_stack, is told a size of at least `stack_size'. An
 * implementation may provide more --- a size rounded to its granularity, or a
 * least size of its own below which it does not go --- and zero asks for
 * nothing beyond what kal_task_start provides.
 *
 * A LEAST SIZE AND NOT A SIZE, because a program that states one states what it
 * needs: a recursion that must not fault, a run-time that keeps frames of its
 * own. An implementation that rounded down would fault the program that asked,
 * and one that is required to honour a smaller request than its own default has
 * been required to do something no caller depends upon. The C library this
 * specification is implemented beneath asks for its own default on every
 * thread, and that default is smaller than what the implementations beneath it
 * provide; under an exact size every thread would have lost room by asking.
 *
 * A REQUEST THE ENVIRONMENT CANNOT MEET IS kal_err_no_memory. A stack is
 * memory, and an environment that bounds how large one may be bounds what is
 * available, which clause 3.1 calls a supply: the outcome is the one kal_alloc
 * reports when it is exhausted. It is not kal_err_not_supported. Every
 * environment that starts a context gives it a stack, so the operation is not
 * one some environments lack (clause 6.1), and an environment whose stacks are
 * of one size meets every request up to that size.
 *
 * THERE IS NO FORM THAT TAKES A REGION. An environment that allocates a
 * context's stack itself cannot run the context on a region it did not
 * allocate, and the interface would then contain an operation some
 * environments can never perform (clause 6.4). */
int kal_task_start_sized(void (*entry)(void*), void* arg, kal_uintptr stack_size,
                         struct kal_task* out);

/* Waits for a context to finish. A context is waited for at most once. */
int kal_task_join(struct kal_task);

/* Relinquishes the processor. An implementation without a scheduler returns
 * immediately, which is a supply and not a simulation. */
void kal_task_yield(void);

/* The identity of the calling context. Unique among contexts running at the
 * same moment; may be reused after one finishes. */
kal_uintptr kal_task_current(void);

/* The stack the CALLING context runs on: `base` is the lowest address it may
 * use and `size` its length in bytes, so the usable region is
 * [base, base + size). Version 0.15.
 *
 * IT ASKS ABOUT THE CALLER, AND TAKES NO HANDLE. A handle is meaningful in the
 * context of the party that obtained it (clause 7.2), and `kal_task_current'
 * reports an identity rather than a handle --- so a context is the one resource
 * its own code always stands on and can never hold. An enquiry taking a context
 * would have to be answered for a context the implementation does not control,
 * which is the registry clause 7.1 excludes; addressed this way, an
 * implementation answers only about the context it is running on.
 *
 * EVERY RESOURCE ANSWERS, WHICH IS WHAT ADMITS IT. Clause 6.4 refuses an
 * operation that some resources of an interface can never satisfy, and clause
 * 6.2 gives the shape a resource-varying property takes: an enquiry taking the
 * resource, which transfers nothing and which no resource can fail to answer.
 * A running context can find its own stack in every environment this interface
 * is provided for; one that cannot does not provide `openkal.task' (clause 3),
 * and there is no per-call refusal, which clause 6.1 forbids inside an
 * interface that is provided.
 *
 * WHAT SIZE MEANS. The region the implementation is prepared to vouch for as
 * usable by this context. Where an environment distinguishes a reservation it
 * will grow on demand from what is committed to it at this moment, this is the
 * reservation: a caller lays a guard below `base', or measures how much room
 * remains above it, and a bound that moved as the stack grew would answer the
 * second question wrongly and the first one not at all.
 *
 * `size' is never zero, because a running context has a stack. The answer does
 * not change while the context runs --- a stack that moved would belong to a
 * different context --- and it stops being meaningful when the context ends.
 *
 * A CALLER THAT WRITES BELOW `base' HAS LEFT THE REGION THIS NAMES, and what
 * the environment then does is its own affair: some fault, and some map what
 * was written. Naming the region is what this operation does; keeping off its
 * end is what a caller does with the answer. */
int kal_task_stack(void** base, kal_uintptr* size);

/* How many contexts this environment can run at the same moment, or zero where
 * it cannot say. Version 0.10.
 *
 * ADDED BECAUSE ITS ABSENCE WAS A WRONG ANSWER RATHER THAN A REFUSAL.
 * KAL_TASK_PROP_PARALLEL says WHETHER contexts run at the same moment and not
 * HOW MANY can, and a C library above has no other place to look --- so
 * `sysconf(_SC_NPROCESSORS_ONLN)' fell back to 1 and
 * `std::thread::hardware_concurrency()' answered 1, with no error. A program
 * sizing a pool of workers got one worker and no way to know. Measured: 1 here
 * against 32 on the same machine's own C library.
 *
 * ZERO IS "CANNOT SAY" AND IS NOT ONE. A caller must be able to tell an
 * environment that has one processor from one that will not answer, because the
 * two call for different behaviour: the first is a fact to size against, and
 * the second is a reason to ask the operator. An implementation that does not
 * claim KAL_TASK_PROP_PARALLEL answers 1, which is the truth there. */
kal_uintptr kal_task_parallelism(void);

/* How many physical cores those contexts run on, or zero where the environment
 * cannot say. Version 0.19.
 *
 * ADDED BECAUSE A PROGRAM THAT SIZES HEAVY WORK HAD NOTHING TO SIZE IT BY.
 * kal_task_parallelism counts the contexts that can run at once, and on a
 * processor that runs two on one core that is twice the cores. A pool of
 * compilations sized by it contends with itself for every core it has. A
 * compiler on an ok image, asking its C library and finding no answer, ran one
 * compilation at a time where the same machine's own program ran two.
 *
 * THE CORES OF THE PROCESSORS THIS PROGRAM MAY RUN ON, as kal_task_parallelism
 * counts the processors: a program confined to part of the machine is told the
 * part. Never more than kal_task_parallelism. Zero is "cannot say", as there:
 * a caller that gets it sizes by kal_task_parallelism, which is what it would
 * have done without this operation. */
kal_uintptr kal_task_cores(void);

/* Which instructions this program may use, beyond those every processor of its
 * architecture has: the value of the architecture's identification register
 * `word'. Version 0.27.13.
 *
 * ADDED BECAUSE A PROGRAM THAT IS BUILT ONCE HAD TO TAKE THE SLOWEST WAY. A
 * program built for one environment is told by that environment: a word its
 * kernel passes, a name it looks up. An image (clause 12) runs in all of them
 * and could ask none, and an AArch64 processor lets a program read none of the
 * registers that say. Measured on one machine: a SHA-256 of 199 MB/s where the
 * processor's own instructions make 2,331.
 *
 * IT IS THE ENVIRONMENT'S ANSWER AND NOT THE PROCESSOR'S. An instruction whose
 * registers the kernel does not keep for a context is one no program may use,
 * whatever the processor has; and where processors differ, a context is moved
 * between them, so what is answered holds on each this program may run on.
 *
 * `word' AND THE VALUE ARE THE ARCHITECTURE'S, so that an instruction defined
 * after this text needs no new version of it. On AArch64 `word' is the register
 * as the instruction that reads it encodes it,
 *
 *     op0 << 14 | op1 << 11 | CRn << 7 | CRm << 3 | op2
 *
 * 0xc030 for ID_AA64ISAR0_EL1, and the registers are those of op0 3, op1 0,
 * CRn 0 and CRm 4 to 7. A field of which the environment says nothing has the
 * value by which the architecture states that there is none of it, and a
 * register of which it says nothing is zero, as the architecture has it of one
 * it has not defined. Any other `word' is kal_err_invalid.
 *
 * An architecture whose processors answer a program themselves, as x86-64 does,
 * has nothing to be asked here: the implementation does not claim
 * KAL_TASK_PROP_INSTRUCTIONS and answers kal_err_not_supported, as one does
 * whose environment cannot say. A program then uses what every processor of the
 * architecture has, or asks the processor. The answer does not change while the
 * program runs. */
int kal_task_instructions(kal_uintptr word, kal_u64* out);

/* Sets the calling context's claim on the processors. Version 0.19.
 *
 * KAL_TASK_PRIORITY_DEFAULT is the claim a context starts with.
 * KAL_TASK_PRIORITY_LOW is work that may wait for interactive work.
 * KAL_TASK_PRIORITY_BACKGROUND is work that runs when nothing else wants the
 * processors --- an index, a cache being filled --- and may be slowed without
 * bound while they are busy. Each environment spells these its own way; the
 * three are what the environments this specification targets can all say.
 *
 * ADDED BECAUSE A PROGRAM'S BACKGROUND WORK COMPETED WITH WHAT ITS USER WAITED
 * FOR. A language server indexes a project while a person types in it; on its
 * own system it marks the indexing threads as background, and on an ok image
 * it had no way to say so.
 *
 * A CONTEXT LOWERED MAY BE UNABLE TO RISE AGAIN: an environment may let any
 * program lower its claim and only a privileged one raise it. That refusal is
 * kal_err_permission, and the context keeps its lower claim. An environment
 * without the operation does not claim KAL_TASK_PROP_PRIORITY and answers
 * kal_err_not_supported; any other value of `priority' is kal_err_invalid. */
int kal_task_set_priority(kal_uintptr priority);

/* Runs `fn(arg)' in the context `task' names, wherever that context is.
 * Version 0.27.12.
 *
 * ADDED BECAUSE A CONTEXT THAT COMPUTES ASKS NOBODY ANYTHING. Everything else
 * of this interface reaches a context that waits, or one that looks. A loop
 * that does neither goes on when its program is asked to end, when another
 * context has to have it stand still, and when a scheduler above wants the
 * processor back. Where a context executes is the environment's to change, and
 * no operation here composes it.
 *
 * `task' is an identity, as kal_task_current answers it, of a context of this
 * program that has not ended. Naming one that has ended, or none, is a mistake
 * of the caller's: the answer is kal_err_invalid where the implementation can
 * tell. The calling context may name itself; `fn' has run when this returns.
 *
 * kal_ok: `fn' runs once in that context, on its stack, unless the context ends
 * first. It runs at once where the context computes. Where the context waits in
 * an operation of openkal it runs then or as that wait ends, and the operation
 * does not learn of it (clause 7.5): it returns what it would have, no earlier.
 * The caller is not told when it ran; `fn' wakes a word for that.
 *
 * When `fn' returns, what was interrupted goes on with every register as it was.
 * `fn' may leave otherwise, for a place the context itself came through, and
 * nothing of the interruption remains. Another one that comes while `fn' runs
 * interrupts it in turn.
 *
 * WHAT `fn' MAY CALL. What was interrupted may hold anything: a lock of the
 * program's, and inside an operation of openkal what the implementation holds
 * there. So `fn' calls of openkal kal_task_wake, kal_task_interrupt,
 * kal_task_current and kal_exit, and leaves otherwise only where the context was
 * in no operation. An implementation holds nothing of a context's that is
 * outside of its operations, so a caller that knows the context to be outside
 * may have `fn' call them all.
 *
 * IT IS NO SIGNAL. There is no number, nothing a program sets for one, nothing
 * held back: those are a library's, above this. kal_err_again: the environment
 * keeps no more of them now. An environment without it does not claim
 * KAL_TASK_PROP_INTERRUPT and answers kal_err_not_supported. */
int kal_task_interrupt(kal_uintptr task, void (*fn)(void*), void* arg);

/* Suspends the calling context while the word at the given address holds the
 * given value, until another context wakes it or the timeout elapses. The
 * comparison and the suspension occur without an intervening opportunity for
 * the value to change unobserved. A timeout of zero denotes no timeout.
 *
 * kal_ok where another context woke it, and where the word held another value
 * already: the caller looks again at what it waits for. kal_err_again where the
 * timeout elapsed, and nowhere else: a C library above answers it as a wait that
 * timed out, and one that joins a context which ends at that moment would report
 * a failure (stated in version 0.27.8). */
int kal_task_wait(const kal_u32* word, kal_u32 expected,
                  kal_u64 timeout_ns);

/* Wakes at most count contexts suspended upon the given address and reports
 * how many were woken. A count of zero wakes none and is permitted. */
int kal_task_wake(const kal_u32* word, kal_uintptr count, kal_uintptr* woken);

#ifdef __cplusplus
}
#endif
#endif /* OPENKAL_TASK_H */
