/* Grid searches: flood (flood_fill of scikit-image), distance field and shortest path. Ties break in neighbor order, so results are the same on every target. */
#include "algo.h"
#include "algo_cost.h"

enum { COST_MAX = 1000, INF = INT32_MAX };
static const int8_t DX[8] = {0, 1, 0, -1, 1, 1, -1, -1}, DY[8] = {-1, 0, 1, 0, -1, 1, 1, -1};

static int cells_of(const tc_view *v, int w) { return w > 0 ? (int)(v->n / (uint32_t)w) * w : 0; }

int tc_flood(tc_view *a, int w, int x, int y, const tc_cell *v, int diag, int32_t *stack) {
    int n = cells_of(a, w), h = w > 0 ? n / w : 0, es = tcv_size(a->kind);
    if (x < 0 || x >= w || y < 0 || y >= h) return 0;
    uint8_t now[4], target[4];
    tcv_encode(a->kind, v, now);
    int seed = y * w + x, count = 1, sp = 0;
    memcpy(target, a->p + (size_t)seed * es, (size_t)es);
    if (!memcmp(target, now, (size_t)es)) return 0;
    memcpy(a->p + (size_t)seed * es, now, (size_t)es);
    stack[sp++] = seed;
    while (sp) {
        int c = stack[--sp], cx = c % w, cy = c / w;
        for (int d = 0; d < (diag ? 8 : 4); d++) {
            int nx = cx + DX[d], ny = cy + DY[d];
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
            uint8_t *cell = a->p + (size_t)(ny * w + nx) * es;
            if (memcmp(cell, target, (size_t)es)) continue;
            memcpy(cell, now, (size_t)es);
            stack[sp++] = ny * w + nx;
            count++;
        }
    }
    tc_algo_units((uint64_t)count * TC_ALGO_FLOOD_CELL);
    return count;
}

typedef struct {
    const tc_view *grid, *cost;
    int w, h, diag, gx, gy, astar, size, expanded;
    int32_t *g, *parent, *pos, *heap;   /* pos: index in the heap (-1 unseen, -2 done). */
} search;

static int wall(const search *s, int x, int y) { return x < 0 || x >= s->w || y < 0 || y >= s->h || tcv_nonzero(s->grid, (uint32_t)(y * s->w + x)); }

static int step_cost(const search *s, int cell) {
    if (!s->cost) return 1;
    int32_t c = tcv_get(s->cost, (uint32_t)cell);
    return c < 1 ? 1 : c > COST_MAX ? COST_MAX : c;
}

static int guess(const search *s, int cell) {
    if (!s->astar) return 0;
    int dx = cell % s->w - s->gx, dy = cell / s->w - s->gy;
    dx = dx < 0 ? -dx : dx;
    dy = dy < 0 ? -dy : dy;
    return s->diag ? (dx > dy ? dx : dy) : dx + dy;
}

static int before(const search *s, int a, int b) {
    int fa = s->g[a] + guess(s, a), fb = s->g[b] + guess(s, b);
    if (fa != fb) return fa < fb;
    if (s->g[a] != s->g[b]) return s->g[a] > s->g[b];   /* Take the deeper cell first to look at fewer cells. */
    return a < b;
}

static void put(search *s, int i, int cell) { s->heap[i] = cell; s->pos[cell] = i; }

static void up(search *s, int i) {
    int cell = s->heap[i];
    while (i > 0 && before(s, cell, s->heap[(i - 1) / 2])) { put(s, i, s->heap[(i - 1) / 2]); i = (i - 1) / 2; }
    put(s, i, cell);
}

static void down(search *s, int i) {
    int cell = s->heap[i];
    for (;;) {
        int c = 2 * i + 1;
        if (c >= s->size) break;
        if (c + 1 < s->size && before(s, s->heap[c + 1], s->heap[c])) c++;
        if (!before(s, s->heap[c], cell)) break;
        put(s, i, s->heap[c]);
        i = c;
    }
    put(s, i, cell);
}

static int search_run(search *s, int start) {
    int nn = s->w * s->h;
    for (int i = 0; i < nn; i++) { s->g[i] = INF; s->pos[i] = -1; }
    s->g[start] = 0;
    s->parent[start] = -1;
    s->size = 0;
    s->heap[s->size++] = start;
    s->pos[start] = 0;
    while (s->size) {
        int c = s->heap[0], cx = c % s->w, cy = c / s->w;
        s->size--;
        s->expanded++;
        if (s->size) { put(s, 0, s->heap[s->size]); down(s, 0); }
        s->pos[c] = -2;
        if (s->astar && cx == s->gx && cy == s->gy) return 1;
        for (int d = 0; d < (s->diag ? 8 : 4); d++) {
            int nx = cx + DX[d], ny = cy + DY[d];
            if (wall(s, nx, ny)) continue;
            if (d >= 4 && (wall(s, cx + DX[d], cy) || wall(s, cx, cy + DY[d]))) continue;
            int nb = ny * s->w + nx, ng = s->g[c] + step_cost(s, nb);
            if (s->pos[nb] == -2 || ng >= s->g[nb]) continue;
            s->g[nb] = ng;
            s->parent[nb] = c;
            if (s->pos[nb] < 0) { s->heap[s->size] = nb; s->pos[nb] = s->size++; }
            up(s, s->pos[nb]);
        }
    }
    return 0;
}

static void begin(search *s, const tc_view *grid, const tc_view *cost, int w, int diag, int32_t *scratch) {
    int nn = cells_of(grid, w);
    s->grid = grid; s->cost = cost; s->w = w; s->h = w > 0 ? nn / w : 0; s->diag = diag;
    s->g = scratch; s->parent = scratch + nn; s->pos = scratch + 2 * nn; s->heap = scratch + 3 * nn;
}

static int bfs(search *s, int start) {
    int nn = s->w * s->h, head = 0, tail = 0;
    for (int i = 0; i < nn; i++) s->g[i] = INF;
    s->g[start] = 0;
    s->heap[tail++] = start;
    while (head < tail) {
        int c = s->heap[head++], cx = c % s->w, cy = c / s->w;
        for (int d = 0; d < (s->diag ? 8 : 4); d++) {
            int nx = cx + DX[d], ny = cy + DY[d];
            if (wall(s, nx, ny) || (d >= 4 && (wall(s, nx, cy) || wall(s, cx, ny)))) continue;
            if (s->g[ny * s->w + nx] != INF) continue;
            s->g[ny * s->w + nx] = s->g[c] + 1;
            s->heap[tail++] = ny * s->w + nx;
        }
    }
    return tail;
}

int tc_distmap(tc_view *out, const tc_view *grid, const tc_view *cost, int w, int tx, int ty, int diag, int32_t *scratch) {
    search s = {0};
    begin(&s, grid, cost, w, diag, scratch);
    int nn = s.w * s.h, reached = 0;
    for (int i = 0; i < nn; i++) tcv_put_int(out, (uint32_t)i, -1);
    if (wall(&s, tx, ty)) return 0;
    if (cost) { search_run(&s, ty * w + tx); for (int i = 0; i < nn; i++) reached += s.g[i] != INF; }
    else reached = bfs(&s, ty * w + tx);
    for (int i = 0; i < nn; i++) if (s.g[i] != INF) tcv_put_int(out, (uint32_t)i, s.g[i]);
    tc_algo_units((uint64_t)nn * TC_ALGO_DISTMAP_GRID + (uint64_t)reached * TC_ALGO_DISTMAP_REACHED);
    return reached;
}

int tc_astar(const tc_view *grid, const tc_view *cost, int w, int sx, int sy, int gx, int gy, int diag, int32_t *scratch) {
    search s = {0};
    begin(&s, grid, cost, w, diag, scratch);
    if (wall(&s, sx, sy) || wall(&s, gx, gy)) return 0;
    s.astar = 1; s.gx = gx; s.gy = gy;
    int found = search_run(&s, sy * w + sx);
    tc_algo_units((uint64_t)s.w * (uint32_t)s.h * TC_ALGO_ASTAR_GRID + (uint64_t)s.expanded * TC_ALGO_ASTAR_EXPANDED);
    if (!found) return 0;
    int len = 0, c = gy * w + gx;
    for (; c >= 0; c = s.parent[c]) len++;
    int32_t *path = s.heap;
    for (int i = len - 1, p = gy * w + gx; i >= 0; i--, p = s.parent[p]) path[i] = p;
    return len;
}
