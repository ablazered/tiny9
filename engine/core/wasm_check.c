/* Validates the bytes of a WebAssembly 1.0 module before wasm3 compiles them, following the validation of the WebAssembly specification (1.0, chapter 3 and its appendix "Validation Algorithm"). Type 0 means no type, or an unknown type in unreachable code. */
#include "wasm_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { I32 = 0x7F, I64 = 0x7E, F32 = 0x7D, F64 = 0x7C, NONE = 0 };
enum { VALUES_MAX = 2000, BLOCKS_MAX = 256, PARAMS_MAX = 255 };      /* wasm3 limits: d_m3MaxFunctionStackHeight (locals and operands together) and d_m3MaxBlockNesting */
enum { OP_BLOCK = 2, OP_LOOP = 3, OP_IF = 4, OP_ELSE = 5 };

typedef struct { uint8_t op, result, dead; uint16_t base; } block;
typedef struct {
    const uint8_t *bin, *p, *end;
    const char *why;                            /* The first error. Reads after an error return 0. */
    uint32_t *types, ntypes;                    /* Offset of each function type in the module, at its parameter count */
    uint32_t *funcs, nfuncs, nimports;          /* Type index of each function, imported functions first */
    uint8_t *globals; uint32_t nglobals;        /* Type of each global. Bit 7 marks a mutable global. */
    uint32_t table_min;
    int has_table, has_memory;
    uint16_t nlocals, top;                      /* v[0 .. nlocals): the types of the locals, v[nlocals .. top): of the operands */
    uint16_t nblocks;
    uint8_t v[VALUES_MAX];
    block b[BLOCKS_MAX + 1];
} check;

static void bad(check *c, const char *why) { if (!c->why) c->why = why; }

static uint8_t byte(check *c) {
    if (c->why) return 0;
    if (c->p >= c->end) { bad(c, "ends too early"); return 0; }
    return *c->p++;
}
static uint64_t leb(check *c, int bits, int is_signed) {
    uint64_t v = 0;
    for (int shift = 0; shift < bits; shift += 7) {
        const uint8_t x = byte(c);
        const int left = bits - shift;
        v |= (uint64_t)(x & 0x7F) << shift;
        if (x & 0x80) continue;
        if (left < 7) {
            const int over = (x & 0x7F) >> (is_signed ? left - 1 : left), all = 0x7F >> (is_signed ? left - 1 : left);
            if (over && !(is_signed && over == all)) bad(c, "number out of range");
        }
        if (is_signed && (x & 0x40) && shift + 7 < 64) v |= ~(uint64_t)0 << (shift + 7);
        return v;
    }
    bad(c, "number too long");
    return 0;
}
static uint32_t u32(check *c) { return (uint32_t)leb(c, 32, 0); }
static void skip(check *c, uint32_t n) {
    if (c->why) return;
    if (n > (uint32_t)(c->end - c->p)) bad(c, "ends too early"); else c->p += n;
}
static uint8_t value_type(check *c) {
    const uint8_t t = byte(c);
    if (t < F64 || t > I32) bad(c, "unknown value type");
    return t;
}
static void zero(check *c) { if (byte(c)) bad(c, "table or memory other than 0"); }
static uint32_t count(check *c, uint32_t least) {
    const uint32_t n = u32(c);
    if (!c->why && n > (uint32_t)(c->end - c->p) / least) bad(c, "more items than bytes");
    return c->why ? 0 : n;
}
static uint32_t limits(check *c, uint32_t most) {
    const uint8_t flag = byte(c);
    const uint32_t min = u32(c), max = flag == 1 ? u32(c) : most;
    if (flag > 1 || min > max || max > most) bad(c, "bad limits");
    return min;
}
static uint32_t constant(check *c, uint8_t type) {               /* an initial value: one constant (a global.get could name an imported global only, and there are none); the value of an i32 */
    uint32_t v = 0;
    if (byte(c) != 0x41 + (I32 - type)) bad(c, "initial value is not a constant of its type");
    if (type == I32) v = (uint32_t)leb(c, 32, 1); else if (type == I64) leb(c, 64, 1); else skip(c, type == F32 ? 4 : 8);
    if (byte(c) != 0x0B) bad(c, "initial value is not one constant");
    return v;
}
static void *table(check *c, uint32_t n, size_t size) {
    if (c->why || !n) return NULL;
    void *t = calloc(n, size);
    if (!t) bad(c, "not enough memory to check the module");
    return t;
}

static const uint8_t *signature(const check *c, uint32_t at, uint32_t *n, uint8_t *result) {
    const uint8_t *p = c->bin + at;
    *n = *p & 0x7F; if (*p++ & 0x80) *n |= (uint32_t)(*p++ & 0x7F) << 7;      /* section_types limits the count to PARAMS_MAX and its encoding to 2 bytes. */
    const uint8_t *params = p;
    p += *n;
    *result = *p ? p[1] : NONE;
    return params;
}

static void push(check *c, uint8_t type) {
    if (c->top >= VALUES_MAX) bad(c, "too many locals and operands in a function");
    if (!c->why) c->v[c->top++] = type;
}
static uint8_t pop(check *c, uint8_t want) {                      /* want NONE: any type */
    if (c->why) return NONE;
    const block *b = &c->b[c->nblocks - 1];
    if (c->top == b->base) {
        if (!b->dead) bad(c, "operand missing");
        return want;
    }
    const uint8_t t = c->v[--c->top];
    if (want && t && t != want) bad(c, "operand of another type");
    return t ? t : want;
}
static void dead(check *c) {
    if (c->why) return;
    block *b = &c->b[c->nblocks - 1];
    c->top = b->base;
    b->dead = 1;
}
static void enter(check *c, uint8_t op, uint8_t result) {
    if (c->nblocks > BLOCKS_MAX) bad(c, "blocks nested too deeply");
    if (!c->why) c->b[c->nblocks++] = (block){ op, result, 0, c->top };
}
static block leave(check *c) {
    if (c->why) return (block){ 0 };
    const block b = c->b[c->nblocks - 1];
    if (b.result) pop(c, b.result);
    if (c->top != b.base) bad(c, "operands left at the end of a block");
    c->nblocks--;
    return b;
}
static uint8_t label(check *c) {
    const uint32_t depth = u32(c);
    if (c->why) return NONE;
    if (depth >= c->nblocks) { bad(c, "branch to a block that does not exist"); return NONE; }
    const block *b = &c->b[c->nblocks - 1 - depth];
    return b->op == OP_LOOP ? NONE : b->result;
}
static void call(check *c, uint32_t type_at) {
    uint32_t n;
    uint8_t result;
    const uint8_t *params = signature(c, type_at, &n, &result);
    while (n--) pop(c, params[n]);
    if (result) push(c, result);
}
static void address(check *c, uint32_t align_max) {
    if (u32(c) > align_max) bad(c, "alignment larger than the access");
    u32(c);
    if (!c->has_memory) bad(c, "memory access in a module without memory");
}

/* Numeric operators 0x45..0xC4. Each entry covers the opcodes up to `last`, with operands a and b (0: no b) and result r. */
static const struct { uint8_t last, a, b, r; } numeric[] = {
    {0x45, I32, 0, I32}, {0x4F, I32, I32, I32}, {0x50, I64, 0, I32}, {0x5A, I64, I64, I32}, {0x60, F32, F32, I32}, {0x66, F64, F64, I32},
    {0x69, I32, 0, I32}, {0x78, I32, I32, I32}, {0x7B, I64, 0, I64}, {0x8A, I64, I64, I64},
    {0x91, F32, 0, F32}, {0x98, F32, F32, F32}, {0x9F, F64, 0, F64}, {0xA6, F64, F64, F64},
    {0xA7, I64, 0, I32}, {0xA9, F32, 0, I32}, {0xAB, F64, 0, I32}, {0xAD, I32, 0, I64}, {0xAF, F32, 0, I64}, {0xB1, F64, 0, I64},
    {0xB3, I32, 0, F32}, {0xB5, I64, 0, F32}, {0xB6, F64, 0, F32}, {0xB8, I32, 0, F64}, {0xBA, I64, 0, F64}, {0xBB, F32, 0, F64},
    {0xBC, F32, 0, I32}, {0xBD, F64, 0, I64}, {0xBE, I32, 0, F32}, {0xBF, I64, 0, F64}, {0xC1, I32, 0, I32}, {0xC4, I64, 0, I64},
};
/* Loads and stores 0x28..0x3E: the value type and the log2 of the access size */
static const uint8_t access_type[] = { I32, I64, F32, F64, I32, I32, I32, I32, I64, I64, I64, I64, I64, I64, I32, I64, F32, F64, I32, I32, I64, I64, I64 };
static const uint8_t access_size[] = { 2, 3, 2, 3, 0, 0, 1, 1, 0, 0, 1, 1, 2, 2, 2, 3, 2, 3, 0, 1, 0, 1, 2 };

static void instruction(check *c) {
    const uint8_t op = byte(c);
    uint32_t i;
    uint8_t t;
    if (c->why) return;
    if (op >= 0x45 && op <= 0xC4) {
        int k = 0;
        while (op > numeric[k].last) k++;
        if (numeric[k].b) pop(c, numeric[k].b);
        pop(c, numeric[k].a);
        push(c, numeric[k].r);
        return;
    }
    if (op >= 0x28 && op <= 0x3E) {
        address(c, access_size[op - 0x28]);
        t = access_type[op - 0x28];
        if (op >= 0x36) pop(c, t);
        pop(c, I32);
        if (op < 0x36) push(c, t);
        return;
    }
    switch (op) {
    case 0x00: dead(c); break;
    case 0x01: break;
    case OP_BLOCK: case OP_LOOP: case OP_IF:
        t = byte(c);
        if (t == 0x40) t = NONE; else if (t < F64 || t > I32) bad(c, "block with parameters or several results");
        if (op == OP_IF) pop(c, I32);
        enter(c, op, t);
        break;
    case OP_ELSE: {
        const block b = leave(c);
        if (b.op != OP_IF) bad(c, "else without if");
        enter(c, OP_ELSE, b.result);
    } break;
    case 0x0B: {
        const block b = leave(c);
        if (b.op == OP_IF && b.result) bad(c, "if with a result and without else");
        if (!c->nblocks) { if (c->p != c->end) bad(c, "code after the end of a function"); }
        else if (b.result) push(c, b.result);
    } break;
    case 0x0C: t = label(c); if (t) pop(c, t); dead(c); break;
    case 0x0D: pop(c, I32); t = label(c); if (t) { pop(c, t); push(c, t); } break;
    case 0x0E:
        pop(c, I32);
        i = count(c, 1);
        t = label(c);
        while (i-- && !c->why) if (label(c) != t) bad(c, "labels of a branch table with other types");
        if (t) pop(c, t);
        dead(c);
        break;
    case 0x0F: if (c->b[0].result) pop(c, c->b[0].result); dead(c); break;
    case 0x10:
        i = u32(c);
        if (i >= c->nfuncs) bad(c, "call of a function that does not exist"); else call(c, c->types[c->funcs[i]]);
        break;
    case 0x11:
        i = u32(c); zero(c);
        if (!c->has_table) bad(c, "call through a table that does not exist");
        pop(c, I32);
        if (i >= c->ntypes) bad(c, "function type that does not exist"); else call(c, c->types[i]);
        break;
    case 0x1A: pop(c, NONE); break;
    case 0x1B: pop(c, I32); t = pop(c, NONE); t = pop(c, t); push(c, t); break;
    case 0x20: case 0x21: case 0x22:
        i = u32(c);
        if (i >= c->nlocals) { bad(c, "local that does not exist"); break; }
        if (op != 0x20) pop(c, c->v[i]);
        if (op != 0x21) push(c, c->v[i]);
        break;
    case 0x23: case 0x24:
        i = u32(c);
        if (i >= c->nglobals) { bad(c, "global that does not exist"); break; }
        if (op == 0x23) push(c, c->globals[i] & 0x7F);
        else if (!(c->globals[i] & 0x80)) bad(c, "write to an immutable global");
        else pop(c, c->globals[i] & 0x7F);
        break;
    case 0x3F: case 0x40:
        zero(c);
        if (!c->has_memory) bad(c, "memory access in a module without memory");
        if (op == 0x40) pop(c, I32);
        push(c, I32);
        break;
    case 0x41: leb(c, 32, 1); push(c, I32); break;
    case 0x42: leb(c, 64, 1); push(c, I64); break;
    case 0x43: skip(c, 4); push(c, F32); break;
    case 0x44: skip(c, 8); push(c, F64); break;
    case 0xFC:
        i = byte(c);
        if (i < 8) { pop(c, i & 2 ? F64 : F32); push(c, i & 4 ? I64 : I32); break; }    /* saturating conversions */
        if (i == 10) { zero(c); zero(c); } else if (i == 11) zero(c); else { bad(c, "unknown instruction"); break; }
        if (!c->has_memory) bad(c, "memory access in a module without memory");
        pop(c, I32); pop(c, I32); pop(c, I32);
        break;
    default: bad(c, "unknown instruction");
    }
}

static void body(check *c, uint32_t type_at) {
    uint32_t n;
    uint8_t result;
    const uint8_t *params = signature(c, type_at, &n, &result);
    c->top = c->nlocals = c->nblocks = 0;
    for (uint32_t i = 0; i < n; i++) push(c, params[i]);
    for (uint32_t runs = count(c, 2); runs-- && !c->why;) {
        uint32_t k = u32(c);
        const uint8_t t = value_type(c);
        if (k > VALUES_MAX) bad(c, "too many locals and operands in a function");
        while (k-- && !c->why) push(c, t);
    }
    c->nlocals = c->top;
    enter(c, OP_BLOCK, result);
    while (c->nblocks && !c->why) instruction(c);
}

static void section_types(check *c) {
    const uint32_t n = count(c, 3);
    c->types = table(c, n, sizeof *c->types);
    for (; c->ntypes < n && !c->why; c->ntypes++) {
        if (byte(c) != 0x60) bad(c, "unknown kind of type");
        c->types[c->ntypes] = (uint32_t)(c->p - c->bin);
        const uint8_t *at = c->p;
        uint32_t params = count(c, 1);
        if (params > PARAMS_MAX || c->p - at > 2) bad(c, "too many parameters");
        while (params-- && !c->why) value_type(c);
        const uint8_t results = byte(c);
        if (results > 1) bad(c, "function with several results");
        if (results) value_type(c);
    }
}
static void section_imports(check *c, uint32_t declared) {
    const uint32_t n = count(c, 4);
    c->funcs = table(c, n + declared, sizeof *c->funcs);
    while (c->nfuncs < n && !c->why) {
        skip(c, u32(c)); skip(c, u32(c));
        if (byte(c)) bad(c, "import of something other than a function");
        const uint32_t t = u32(c);
        if (t >= c->ntypes) bad(c, "function type that does not exist");
        if (!c->why) c->funcs[c->nfuncs++] = t;
    }
    c->nimports = c->nfuncs;
}
static void section_functions(check *c) {
    const uint32_t n = count(c, 1);
    if (!c->nimports) { free(c->funcs); c->funcs = table(c, n, sizeof *c->funcs); }
    for (uint32_t i = 0; i < n && !c->why; i++) {
        const uint32_t t = u32(c);
        if (t >= c->ntypes) bad(c, "function type that does not exist");
        if (!c->why) c->funcs[c->nfuncs++] = t;
    }
}
static void section_globals(check *c) {
    const uint32_t n = count(c, 4);
    c->globals = table(c, n, 1);
    for (; c->nglobals < n && !c->why; c->nglobals++) {
        const uint8_t t = value_type(c), mutable = byte(c);
        if (mutable > 1) bad(c, "bad global");
        constant(c, t);
        if (!c->why) c->globals[c->nglobals] = (uint8_t)(t | mutable << 7);
    }
}
static void section_exports(check *c) {
    for (uint32_t n = count(c, 3); n-- && !c->why;) {
        skip(c, u32(c));
        const uint8_t kind = byte(c);
        const uint32_t i = u32(c), have = kind == 0 ? c->nfuncs : kind == 1 ? (uint32_t)c->has_table : kind == 2 ? (uint32_t)c->has_memory : kind == 3 ? c->nglobals : 0;
        if (i >= have) bad(c, "export of something that does not exist");
    }
}
static void section_start(check *c) {
    const uint32_t i = u32(c);
    uint32_t n = 1;
    uint8_t result = NONE;
    if (!c->why && i < c->nfuncs) signature(c, c->types[c->funcs[i]], &n, &result);
    if (n || result) bad(c, "bad start function");
}
static void section_elements(check *c) {
    for (uint32_t n = count(c, 5); n-- && !c->why;) {
        if (u32(c)) bad(c, "table or memory other than 0");
        const uint32_t at = constant(c, I32), k = count(c, 1);
        if (!c->has_table || at > c->table_min || k > c->table_min - at) bad(c, "table elements outside the table");
        for (uint32_t i = 0; i < k && !c->why; i++) if (u32(c) >= c->nfuncs) bad(c, "table element that does not exist");
    }
}
static void section_code(check *c) {
    const uint8_t *const section_end = c->end;
    const uint32_t n = count(c, 3);
    if (n != c->nfuncs - c->nimports) bad(c, "number of function bodies differs");
    for (uint32_t i = 0; i < n && !c->why; i++) {
        const uint32_t size = u32(c);
        if (size > (uint32_t)(section_end - c->p)) bad(c, "ends too early");
        if (c->why) break;
        c->end = c->p + size;
        body(c, c->types[c->funcs[c->nimports + i]]);
        c->end = section_end;
    }
}
static void section_data(check *c) {
    for (uint32_t n = count(c, 5); n-- && !c->why;) {
        if (u32(c)) bad(c, "table or memory other than 0");
        constant(c, I32);
        skip(c, u32(c));
        if (!c->has_memory) bad(c, "data in a module without memory");
    }
}
static void section_custom(check *c) {                            /* Checks the function names (subsection 1 of "name") because wasm3 reads them. */
    const uint32_t n = u32(c);
    const uint8_t *name = c->p;
    skip(c, n);
    if (c->why || n != 4 || memcmp(name, "name", 4)) { if (!c->why) c->p = c->end; return; }
    while (c->p < c->end && !c->why) {
        const uint8_t kind = byte(c);
        const uint32_t size = u32(c);
        const uint8_t *const section_end = c->end, *const start = c->p;
        skip(c, size);
        if (c->why || kind != 1) continue;
        c->end = c->p; c->p = start;
        for (uint32_t k = count(c, 2); k-- && !c->why;) { u32(c); skip(c, u32(c)); }
        c->p = c->end; c->end = section_end;
    }
}

static void module(check *c, uint32_t len) {
    static const uint8_t order[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 10 };      /* Section 12 (the number of data segments) comes before the code section. */
    static const uint8_t head[8] = { 0, 'a', 's', 'm', 1, 0, 0, 0 };
    const uint8_t *const module_end = c->bin + len;
    uint32_t last = 0;
    int code = 0;
    if (len < 8 || memcmp(c->bin, head, 8)) { bad(c, "is not a WebAssembly 1.0 module"); return; }
    c->p += 8;
    while (c->p < module_end && !c->why) {
        const uint8_t id = byte(c);
        const uint32_t size = u32(c);
        if (id > 12) bad(c, "unknown section");
        if (!c->why && size > (uint32_t)(module_end - c->p)) bad(c, "ends too early");
        if (c->why) return;
        if (id && order[id] <= last) { bad(c, "sections out of order"); return; }
        if (id) last = order[id];
        c->end = c->p + size;
        switch (id) {
        case 0: section_custom(c); break;
        case 1: section_types(c); break;
        case 2: {                                                 /* Looks ahead to the function section, because one table holds both the imported and the declared functions. */
            const uint8_t *const at = c->p, *const end = c->end;
            uint32_t more = 0;
            for (c->p = end, c->end = module_end; c->p < module_end && !c->why;) {
                const uint8_t next = byte(c);
                const uint32_t n = u32(c);
                if (next == 3) more = count(c, 1);
                if (next) break;
                skip(c, n);
            }
            c->p = at; c->end = end;
            section_imports(c, more);
        } break;
        case 3: section_functions(c); break;
        case 4: if (count(c, 3) > 1) bad(c, "more than one table"); else if (c->p < c->end) { if (byte(c) != 0x70) bad(c, "bad table"); c->table_min = limits(c, 0xFFFFFFFFu); c->has_table = 1; } break;
        case 5: if (count(c, 2) > 1) bad(c, "more than one memory"); else if (c->p < c->end) { limits(c, 65536); c->has_memory = 1; } break;
        case 6: section_globals(c); break;
        case 7: section_exports(c); break;
        case 8: section_start(c); break;
        case 9: section_elements(c); break;
        case 10: section_code(c); code = 1; break;
        case 11: section_data(c); break;
        case 12: u32(c); break;
        }
        if (c->p != c->end) bad(c, "section of another length");
        c->end = module_end;
    }
    if (!code && c->nfuncs > c->nimports) bad(c, "functions without code");
}

const char *tc_wasm_check(const uint8_t *bin, uint32_t len) {
    static char text[120];
    check *c = calloc(1, sizeof *c);
    if (!c) return "not enough memory to check the module";
    c->bin = c->p = bin;
    c->end = bin + len;
    module(c, len);
    if (c->why) snprintf(text, sizeof text, "damaged module: %s (byte %u)", c->why, (unsigned)(c->p - bin));
    const char *const why = c->why ? text : NULL;
    free(c->types); free(c->funcs); free(c->globals); free(c);
    return why;
}
