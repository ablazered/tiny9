/* New API functions go at the end of the table (tools/api.def). A longer table is valid because the existing positions do not change. */
static const tc_aot_prog *prog_open(const tc_aot_host *h) {
    if (h->abi != TC_AOT_ABI || h->api_count < TC_AOT_API_COUNT) return NULL;
    H = h;
    wasm2c_prog_instantiate(&inst, &env);
    prog.fuel = (int32_t *)w2c_prog_0x5F_fuel(&inst);
    return &prog;
}

/* Entry the loader calls (esp_elf_request): argv[0] is the host struct, argv[1] receives the program. */
int tc_aot_entry(int argc, char **argv) {
    (void)argc;
    void **box = (void **)argv;
    box[1] = (void *)prog_open((const tc_aot_host *)box[0]);
    return 0;
}
