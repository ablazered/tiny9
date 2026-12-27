/* For a program with its own loop (run, asyncify). flip() ends the frame by unwinding the stack. The next update rewinds the stack. */
enum { NONE, RUNNING, UNWINDING, SUSPENDED, REWINDING, DONE };
static int co = NONE;
static u32 flip_ptr;
static void flip_hook(void) {
    if (co == REWINDING) { w2c_prog_asyncify_stop_rewind(&inst); co = RUNNING; }
    else { w2c_prog_asyncify_start_unwind(&inst, flip_ptr); co = UNWINDING; }
}
static void run_init(void) { flip_ptr = w2c_prog_flip_data(&inst); co = RUNNING; }
static void run_step(void) {
    if (co == DONE) return;
    if (co == SUSPENDED) { w2c_prog_asyncify_stop_unwind(&inst); w2c_prog_asyncify_start_rewind(&inst, flip_ptr); co = REWINDING; } else co = RUNNING;
    w2c_prog_run(&inst);
    co = co == UNWINDING ? SUSPENDED : DONE;
}
