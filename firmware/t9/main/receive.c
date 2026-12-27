/* Receiver image (partition "rx"). Files arrive by PUT over a WPA2 network of the device, with a new password on each visit. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include "esp_attr.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_partition.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "nvs_flash.h"
#include "aot.h"
#include "run.h"
#include "arena.h"
#include "board.h"
#include "page.h"
#include "storage.h"
#include "t9.h"
#include "upload.h"
#include "user_store.h"
#include "uvol.h"

static const char *TAG = "receive";

#ifdef CONFIG_SPIRAM
#include "tc_aot.h"
int tc_host_aot_chip(void) { return TC_AOT_CHIP_ESP32S3; }      /* The user is asked for consent to ESP32-S3 machine code, because the engine image runs that code. */
#endif
enum { MAXF = 8, ASK_MS = 90000, JOB_WAIT_MS = 100000, DRAIN_MAX = 4 * 1024 * 1024 };

static SemaphoreHandle_t mu, upload_lock, job_done;
static tc_rx_file files[MAXF] TC_BIG_BSS;
static int nfiles, cur = -1;
static char ssid[16], pass[12];
static volatile int net_up, ask_file = -1;

static int add_file(const char *name, uint32_t total) {
    xSemaphoreTake(mu, portMAX_DELAY);
    if (nfiles == MAXF) { memmove(files, files + 1, sizeof files - sizeof files[0]); nfiles--; }
    tc_rx_file *f = &files[nfiles];
    memset(f, 0, sizeof *f);
    snprintf(f->name, sizeof f->name, "%s", name);
    f->total = total;
    f->state = TC_RX_FILE_ACTIVE;
    cur = nfiles++;
    xSemaphoreGive(mu);
    return cur;
}
static void set_result(int idx, int reason) {
    xSemaphoreTake(mu, portMAX_DELAY);
    if (idx >= 0 && idx < nfiles) { files[idx].state = reason ? TC_RX_FILE_REFUSED : TC_RX_FILE_DONE; files[idx].reason = (uint8_t)reason; if (!reason) files[idx].done = files[idx].total; }
    xSemaphoreGive(mu);
}

/* A received cart is checked on the engine task, which owns the buffers of the core. */
static struct { volatile int state; int idx; uint32_t len; int result; } job TC_BIG_BSS;       /* state: 0 none, 1 submitted, 2 answered, 3 abandoned by the server, 4 waiting for the user */
static uint32_t ask_since;
#ifdef T9_RX_DEBUG
static volatile int dbg_press;
#define DBG_PRESS(m) (dbg_press == (m) ? (dbg_press = 0, 1) : 0)
#else
#define DBG_PRESS(m) 0
#endif


static int cart_reason(int e) { ESP_LOGW(TAG, "the cart is refused: %s", tc_cart_err_name(e)); return e == TC_CART_TOO_NEW ? TC_RXR_TOO_NEW : TC_RXR_NOT_CART; }

static int32_t part_read(void *ctx, uint32_t off, uint8_t *dst, uint32_t n);
static int check_cart(const uint8_t *buf, uint32_t len, uint32_t file_len) {
    tc_cart_info ci;
    int e = tc_cart_parse(buf, len, &ci);
    if (e) return cart_reason(e);
    const tc_board *b = tc_board_now();
    const int body_is_data = (ci.flags & TC_CART_FLAG_BLOBS) || ci.type == TC_CART_DATA;
    const uint32_t raw_max = body_is_data ? b->body_max : b->pool;
    if (ci.type != TC_CART_DATA && !strcmp(ci.id, "launcher")) return TC_RXR_NAME;
    if (ci.load_len > b->file_max || ci.raw_len > raw_max || (!body_is_data && ci.load_len > b->pool)) return TC_RXR_BIG;
    if (ci.total_len > file_len) return cart_reason(TC_CART_TRUNCATED);
    if (ci.aot.part_len) {
        uint8_t *chunk = malloc(T9_UP_PIECE);
        e = chunk ? tc_cart_aot_check(&ci, part_read, NULL, chunk, T9_UP_PIECE) : TC_CART_TRUNCATED;
        free(chunk);
        if (e) return cart_reason(e);
    }
    if ((e = tc_cart_body(&ci, tc_arena_scratch(), b->body_max))) return cart_reason(e);
    if ((ci.flags & TC_CART_FLAG_BLOBS) && (e = tc_cart_blobs(tc_arena_scratch(), ci.raw_len, &(tc_blob_table){0}))) return cart_reason(e);
    return 0;
}

static void job_step(uint32_t now_ms) {
    if (job.state == 1) {
        int r = TC_RXR_FAILED;
        uint8_t head[16];
        if (job.len >= sizeof head && t9_user_put_read(0, head, sizeof head) == (int32_t)sizeof head) {
            const uint64_t loaded = (uint64_t)(head[10] | head[11] << 8) + (head[12] | head[13] << 8 | (uint32_t)head[14] << 16 | (uint32_t)head[15] << 24);
            const uint32_t n = loaded < job.len ? (uint32_t)loaded : job.len;
            uint8_t *buf = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            if (!buf) buf = malloc(n);
            if (buf && t9_user_put_read(0, buf, n) == (int32_t)n) {
                r = check_cart(buf, n, job.len);
                const int code = !r && tc_cart_system_code(buf, n);
                ESP_LOGI(TAG, "cart check: reason %d, machine code %d", r, code);
                if (code) { job.state = 4; ask_file = job.idx; ask_since = now_ms; r = -1; }
            }
            free(buf);
        }
        if (r >= 0) { job.result = r; job.state = 2; xSemaphoreGive(job_done); }
    } else if (job.state == 4) {
        const int yes = tc_btnp(TC_BTN_A) || DBG_PRESS(1), no = tc_btnp(TC_BTN_B) || DBG_PRESS(2);
        if (yes || no || now_ms - ask_since > ASK_MS) { job.result = yes ? 0 : TC_RXR_DECLINED; job.state = 2; ask_file = -1; xSemaphoreGive(job_done); }
    }
}

typedef struct { httpd_req_t *req; int idx; uint32_t sent; int ranged; uint32_t need; } up_ctx;

static int u_recv(void *c, void *buf, size_t n) {
    up_ctx *u = c;
    for (;;) {
        int r = httpd_req_recv(u->req, buf, n);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (r > 0) u->sent += (uint32_t)r;
        return r;
    }
}
static int u_open(void *c, const char *part) {
    up_ctx *u = c;
    char name[T9_UP_NAME_MAX + 1];
    snprintf(name, sizeof name, "%.*s", (int)(strlen(part) - 5), part);
    return t9_user_put_begin(name, (uint32_t)u->req->content_len, &u->need) ? -1 : 0;
}
static int u_write(void *c, const void *b, size_t n) { (void)c; return t9_user_put_write(b, (uint32_t)n); }
static int u_close(void *c) { (void)c; return 0; }
static int u_rename(void *c, const char *from, const char *to) { (void)c; (void)from; (void)to; return t9_user_put_end(1); }
static void u_remove(void *c, const char *name) { (void)c; (void)name; t9_user_put_end(0); }
static uint64_t u_room(void *c) { (void)c; return t9_user_put_room(); }
static int u_admit(void *c, const char *name, const uint8_t *first, size_t n) {
    char ext[16], target[TC_CART_ID_MAX + 1];
    up_ctx *u = c;
    const uint64_t len = u->req->content_len;
    if (n >= 4 && !memcmp(first, "TCRT", 4)) {
        if (n >= 16 && first[4] == TC_CART_FORMAT_VERSION && first[5] == TC_CART_DATA && (first[6] & TC_CART_FLAG_RANGED)
            && (uint64_t)(first[10] | first[11] << 8) + (first[12] | first[13] << 8 | (uint32_t)first[14] << 16 | (uint32_t)first[15] << 24) == len) { u->ranged = 1; return 0; }   /* The decision uses only the fixed 16 bytes, because the rest of the header can arrive in a later piece. */
        const uint64_t loaded = n >= 16 ? (uint64_t)(first[10] | first[11] << 8) + (first[12] | first[13] << 8 | (uint32_t)first[14] << 16 | (uint32_t)first[15] << 24) : len;   /* Only the header and the body count toward file_max, not a machine-code part after them. */
        return (loaded < len ? loaded : len) > tc_board_now()->file_max ? TC_RXR_BIG : 0;
    }
    if (t9_up_ext(name, ext)) return TC_RXR_NO_PROG;
    if (!strcmp(ext, "t9")) return TC_RXR_NOT_CART;
    return t9_user_program_for_ext(ext, target) ? TC_RXR_NO_PROG : 0;
}
/* A ranged cart does not fit in memory, so the CRC is computed in pieces. A ranged cart has no machine code. */
static int32_t part_read(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { (void)ctx; return t9_user_put_read(off, dst, n); }
static int check_ranged(uint32_t len) {
    int e = TC_CART_TRUNCATED;
    uint8_t *hdr = malloc(TC_STORE_LIST_HDR_MAX), *chunk = malloc(T9_UP_PIECE);
    const uint32_t hn = len < TC_STORE_LIST_HDR_MAX ? len : TC_STORE_LIST_HDR_MAX;
    tc_cart_info ci;
    if (hdr && chunk && t9_user_put_read(0, hdr, hn) == (int32_t)hn && !(e = tc_cart_parse_header(hdr, hn, &ci)))
        e = !(ci.flags & TC_CART_FLAG_RANGED) || ci.total_len != len ? TC_CART_BAD_FIELD : tc_cart_crc_stream(&ci, part_read, NULL, chunk, T9_UP_PIECE);
    free(hdr); free(chunk);
    return e ? cart_reason(e) : 0;
}
static int u_finish(void *c, const char *name, const char *part, int is_cart) {
    up_ctx *u = c;
    (void)name; (void)part;
    if (!is_cart) return 0;
    if (u->ranged) return check_ranged((uint32_t)u->req->content_len);
    job.len = (uint32_t)u->req->content_len;
    job.idx = u->idx;
    job.state = 1;
    if (xSemaphoreTake(job_done, pdMS_TO_TICKS(JOB_WAIT_MS)) != pdTRUE) { job.state = 3; return TC_RXR_DECLINED; }
    job.state = 0;
    return job.result;
}
static void u_progress(void *c, uint32_t done, uint32_t total) {
    up_ctx *u = c;
    (void)total;
    xSemaphoreTake(mu, portMAX_DELAY);
    if (u->idx < nfiles) files[u->idx].done = done;
    xSemaphoreGive(mu);
}

static void reply_json(httpd_req_t *r, int ok, int reason) {
    char out[160];
    httpd_resp_set_type(r, "application/json");
    if (ok) snprintf(out, sizeof out, "{\"ok\":true}");
    else snprintf(out, sizeof out, "{\"ok\":false,\"reason\":\"%s\"}", reason == -1 ? "not allowed now" : tc_receive_reason(reason, TC_LANG_EN));
    httpd_resp_sendstr(r, out);
}

static void drain(httpd_req_t *r, size_t left) {                        /* The body of a refused file is read and discarded, so that the browser gets the answer and not a connection error. */
    static uint8_t junk[512];
    if (left > DRAIN_MAX) { httpd_resp_set_hdr(r, "Connection", "close"); return; }
    while (left) { int n = httpd_req_recv(r, (char *)junk, left < sizeof junk ? left : sizeof junk); if (n == HTTPD_SOCK_ERR_TIMEOUT) continue; if (n <= 0) break; left -= (size_t)n; }
}

static void clock_from(httpd_req_t *r);
static esp_err_t put_file(httpd_req_t *r) {
    char q[128 + 16], raw[3 * T9_UP_NAME_MAX + 8], name[T9_UP_NAME_MAX + 1];
    clock_from(r);
    const size_t len = r->content_len;
    if (httpd_req_get_url_query_str(r, q, sizeof q) || httpd_query_key_value(q, "n", raw, sizeof raw) || t9_up_name(raw, name)) { reply_json(r, 0, TC_RXR_NAME); drain(r, len); return ESP_OK; }
    if (xSemaphoreTake(upload_lock, 0) != pdTRUE) { reply_json(r, 0, TC_RXR_BUSY); drain(r, len); return ESP_OK; }
    up_ctx u = { r, add_file(name, (uint32_t)len), 0, 0, 0 };
    uint8_t *piece = malloc(T9_UP_PIECE);
    if (!piece) { reply_json(r, 0, TC_RXR_FAILED); drain(r, len); xSemaphoreGive(upload_lock); return ESP_OK; }
    t9_up_io io = { u_recv, u_open, u_write, u_close, u_rename, u_remove, u_room, u_admit, u_finish, u_progress, piece, &u };
    int64_t t0 = esp_timer_get_time();
    const int reason = t9_up_put(&io, name, len, UINT32_MAX);
    if (reason && reason != TC_RXR_FAILED) drain(r, r->content_len > (size_t)u.sent ? r->content_len - (size_t)u.sent : 0);
    set_result(u.idx, reason);
    ESP_LOGI(TAG, "UPLOAD %s %u bytes %lld ms %s%s", name, (unsigned)len, (long long)((esp_timer_get_time() - t0) / 1000), reason ? "refused: " : "ok", reason ? tc_receive_reason(reason, TC_LANG_EN) : "");
    free(piece);
    if (reason == TC_RXR_ROOM) {                                        /* The volume is not compacted and a file needs one contiguous run of free sectors, so the error message gives both sizes. */
        char out[200];
        snprintf(out, sizeof out, "{\"ok\":false,\"reason\":\"no free piece of the volume is long enough: %u KB needed, the longest is %u KB; delete something\"}",
                 (unsigned)((len + UVOL_HDR + 4095) / 4096 * 4), (unsigned)(t9_user_put_room() / 1024));
        httpd_resp_set_type(r, "application/json");
        httpd_resp_sendstr(r, out);
    } else reply_json(r, !reason, reason);
    xSemaphoreGive(upload_lock);
    return ESP_OK;
}

static esp_err_t get_root(httpd_req_t *r) { httpd_resp_set_type(r, "text/html"); return httpd_resp_send(r, PAGE, sizeof PAGE - 1); }

static esp_err_t get_storage(httpd_req_t *r) {
    clock_from(r);
    t9_storage_item *items = heap_caps_malloc(sizeof *items * T9_ST_ITEMS_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!items) items = malloc(sizeof *items * T9_ST_ITEMS_MAX);
    if (!items) return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "memory");
    t9_storage_totals t;
    const int n = t9_storage_scan(items, &t);
    static const char *const kind[T9_ST_KINDS] = { "builtin", "cart", "data", "file", "saves", "snapshot" };
    char line[512];
    httpd_resp_set_type(r, "application/json");
    snprintf(line, sizeof line, "{\"volumes\":[{\"name\":\"user files\",\"total\":%llu,\"used\":%llu},{\"name\":\"carts of the device\",\"total\":%llu,\"used\":%llu},{\"name\":\"saves\",\"total\":%llu,\"used\":%llu}],\"items\":[",
             (unsigned long long)t.user_total, (unsigned long long)(t.user_total - t.user_free), (unsigned long long)t.carts_total, (unsigned long long)t.carts_used, (unsigned long long)t.saves_total, (unsigned long long)t.saves_used);
    httpd_resp_sendstr_chunk(r, line);
    for (int i = 0; i < n; i++) {
        snprintf(line, sizeof line, "%s{\"key\":\"%s\",\"name\":\"%s\",\"kind\":\"%s\",\"program\":\"%s\",\"saves\":\"%s\",\"bytes\":%u,\"deletable\":%s}", i ? "," : "", items[i].key, items[i].name, kind[items[i].kind], items[i].program, items[i].saves,
                 (unsigned)items[i].bytes, items[i].deletable ? "true" : "false");
        httpd_resp_sendstr_chunk(r, line);
    }
    free(items);
    httpd_resp_sendstr_chunk(r, "]}");
    return httpd_resp_sendstr_chunk(r, NULL);
}

static int query_key(httpd_req_t *r, char *q, size_t qn, char *key, size_t kn) {
    char raw[100];
    if (httpd_req_get_url_query_str(r, q, qn) || httpd_query_key_value(q, "k", raw, sizeof raw)) return -1;
    size_t j = 0;
    for (size_t i = 0; raw[i] && j < kn - 1; i++) {
        if (raw[i] == '%' && raw[i + 1] && raw[i + 2]) { char h[3] = { raw[i + 1], raw[i + 2], 0 }; key[j++] = (char)strtol(h, NULL, 16); i += 2; }
        else key[j++] = raw[i];
    }
    key[j] = 0;
    return 0;
}

static void clock_from(httpd_req_t *r) {
    char q[200], t[24];
    if (httpd_req_get_url_query_str(r, q, sizeof q) || httpd_query_key_value(q, "t", t, sizeof t)) return;
    const long long ms = atoll(t);
    if (ms < 1767225600000LL || ms > 4102444800000LL) return;
    const struct timeval tv = { .tv_sec = (time_t)(ms / 1000), .tv_usec = (suseconds_t)(ms % 1000 * 1000) };
    settimeofday(&tv, NULL);
}

static esp_err_t get_file(httpd_req_t *r) {
    char q[200], key[100], disp[160];
    uint32_t size;
    if (query_key(r, q, sizeof q, key, sizeof key) || t9_storage_size(key, &size)) return httpd_resp_send_err(r, HTTPD_404_NOT_FOUND, "no such file");
    const char *name = key[1] == '/' ? key + 2 : key;
    snprintf(disp, sizeof disp, "attachment; filename=\"%s%s\"", name, key[1] == '/' ? "" : ".t9");
    httpd_resp_set_type(r, "application/octet-stream");
    httpd_resp_set_hdr(r, "Content-Disposition", disp);
    uint8_t *piece = malloc(T9_UP_PIECE);
    if (!piece) return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "memory");
    esp_err_t e = ESP_OK;
    for (uint32_t off = 0; off < size && e == ESP_OK; off += T9_UP_PIECE) {
        const uint32_t n = size - off < T9_UP_PIECE ? size - off : T9_UP_PIECE;
        e = t9_storage_read(key, off, piece, n) == (int32_t)n ? httpd_resp_send_chunk(r, (const char *)piece, n) : ESP_FAIL;
    }
    free(piece);
    ESP_LOGI(TAG, "GET %s %u bytes: %s", key, (unsigned)size, e == ESP_OK ? "ok" : "failed");
    return e == ESP_OK ? httpd_resp_send_chunk(r, NULL, 0) : e;
}

static esp_err_t post_delete(httpd_req_t *r) {
    char q[200], key[100], sv[4];
    int ok = 0;
    if (!query_key(r, q, sizeof q, key, sizeof key)) {
        const int saves = !httpd_query_key_value(q, "saves", sv, sizeof sv) && sv[0] == '1';
        ok = t9_storage_delete(key, saves) == 0;
        ESP_LOGI(TAG, "DELETE %s saves=%d: %s", key, saves, ok ? "ok" : "failed");
    }
    reply_json(r, ok, TC_RXR_FAILED);
    return ESP_OK;
}

static esp_err_t redirect_root(httpd_req_t *r, httpd_err_code_t e) {      /* Any other address, such as the connectivity check of a phone, is redirected to the page. iOS also needs a response body. */
    (void)e;
    httpd_resp_set_status(r, "303 See Other");
    httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/");
    return httpd_resp_send(r, "portal", HTTPD_RESP_USE_STRLEN);
}

static httpd_handle_t server;
static TaskHandle_t dns;
static volatile int dns_stop;
static esp_netif_t *ap_netif;
static int net_started;

static void dns_task(void *arg) {
    (void)arg;
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_ANY) };
    struct timeval tv = { 0, 300000 };
    if (s >= 0 && !bind(s, (struct sockaddr *)&a, sizeof a)) {
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        uint8_t m[256];
        while (!dns_stop) {
            struct sockaddr_in from;
            socklen_t fl = sizeof from;
            int n = recvfrom(s, m, sizeof m - 16, 0, (struct sockaddr *)&from, &fl);
            if (n < 17 || (m[2] & 0x80)) continue;
            int q = 12;
            while (q < n && m[q]) q += m[q] + 1;
            q += 5;
            if (q > n) continue;
            m[2] = 0x84; m[3] = 0; m[6] = 0; m[7] = 1; m[8] = m[9] = m[10] = m[11] = 0;
            static const uint8_t ans[] = { 0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 192, 168, 4, 1 };
            memcpy(m + q, ans, sizeof ans);
            sendto(s, m, q + sizeof ans, 0, (struct sockaddr *)&from, fl);
        }
    }
    if (s >= 0) close(s);
    dns = NULL;
    vTaskDelete(NULL);
}

static int net_start(void) {
    if (net_started) return 0;
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); e = nvs_flash_init(); }
    esp_netif_init();
    esp_event_loop_create_default();
    if (t9_user_mount()) { ESP_LOGE(TAG, "the user volume cannot be used"); return -1; }
    ap_netif = esp_netif_create_default_wifi_ap();
    wifi_init_config_t ic = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&ic)) return -1;
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    static const char alpha[] = "abcdefghjkmnpqrstuvwxyz23456789";
    for (int i = 0; i < 8; i++) pass[i] = alpha[esp_random() % (sizeof alpha - 1)];
    pass[8] = 0;
    snprintf(ssid, sizeof ssid, "T9-%02X%02X", mac[4], mac[5]);
    wifi_config_t ap = { .ap = { .channel = 6, .max_connection = 2, .authmode = WIFI_AUTH_WPA2_PSK } };
    snprintf((char *)ap.ap.ssid, sizeof ap.ap.ssid, "%s", ssid);
    ap.ap.ssid_len = (uint8_t)strlen(ssid);
    snprintf((char *)ap.ap.password, sizeof ap.ap.password, "%s", pass);
    if (esp_wifi_set_mode(WIFI_MODE_AP) || esp_wifi_set_config(WIFI_IF_AP, &ap) || esp_wifi_start()) return -1;
    httpd_config_t c = HTTPD_DEFAULT_CONFIG();
    c.max_open_sockets = 4; c.lru_purge_enable = true; c.stack_size = 8192; c.recv_wait_timeout = 20; c.send_wait_timeout = 20; c.max_uri_handlers = 6;
    if (httpd_start(&server, &c)) return -1;
    const httpd_uri_t u[] = {
        { .uri = "/", .method = HTTP_GET, .handler = get_root },
        { .uri = "/put", .method = HTTP_PUT, .handler = put_file },
        { .uri = "/api/storage", .method = HTTP_GET, .handler = get_storage },
        { .uri = "/api/delete", .method = HTTP_POST, .handler = post_delete },
        { .uri = "/get", .method = HTTP_GET, .handler = get_file },
    };
    for (size_t i = 0; i < sizeof u / sizeof u[0]; i++) httpd_register_uri_handler(server, &u[i]);
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, redirect_root);
    dns_stop = 0;
    if (xTaskCreate(dns_task, "dns", 3072, NULL, 4, &dns) != pdPASS) ESP_LOGE(TAG, "no memory for the DNS task: a phone does not open the page by itself (open http://192.168.4.1)");
    net_started = 1;
    net_up = 1;
    ESP_LOGI(TAG, "RECEIVE SCREEN: network %s password %s address http://192.168.4.1 | QR WIFI:T:WPA;S:%s;P:%s;; | free heap %u, largest block %u, free PSRAM %u", ssid, pass, ssid, pass,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return 0;
}

void t9_receive_stop(void) {
    if (!net_started) return;
    net_up = 0;
    if (server) { httpd_stop(server); server = NULL; }
    dns_stop = 1;
    for (int i = 0; i < 20 && dns; i++) vTaskDelay(pdMS_TO_TICKS(50));
    esp_wifi_stop();
    esp_wifi_deinit();
    if (ap_netif) { esp_netif_destroy_default_wifi(ap_netif); ap_netif = NULL; }
    net_started = 0;
    nfiles = 0;
    ask_file = -1;
    memset(&job, 0, sizeof job);
    ESP_LOGI(TAG, "receive screen closed: Wi-Fi stopped");
}

static void rx_init(void) {
    if (!mu) { mu = xSemaphoreCreateMutex(); upload_lock = xSemaphoreCreateMutex(); job_done = xSemaphoreCreateBinary(); }
    if (!net_started) net_start();
}
static void rx_update(void) {
    job_step(t9_last_now);
    if (ask_file < 0 && (tc_btnp(TC_BTN_B) || DBG_PRESS(2))) tc_request_exit();
}
static int last_logged;
static void rx_draw(void) {
    tc_rx_view v;
    tc_rx_file copy[MAXF];
    xSemaphoreTake(mu, portMAX_DELAY);
    memcpy(copy, files, sizeof copy);
    v.nfiles = nfiles;
    xSemaphoreGive(mu);
    v.ssid = net_up ? ssid : NULL; v.password = pass; v.address = "http://192.168.4.1"; v.files = copy; v.ask = ask_file;
    tc_receive_draw(&v);
    const int sig = v.nfiles * 1000 + (v.nfiles ? copy[v.nfiles - 1].state * 100 + (int)(copy[v.nfiles - 1].done * 100ULL / (copy[v.nfiles - 1].total ? copy[v.nfiles - 1].total : 1)) / 10 : 0) + (ask_file >= 0) * 100000;
    if (sig != last_logged) {
        last_logged = sig;
        for (int i = 0; i < v.nfiles; i++) ESP_LOGI(TAG, "SCREEN file %s %u/%u %s %s", copy[i].name, (unsigned)copy[i].done, (unsigned)copy[i].total,
            copy[i].state == TC_RX_FILE_ACTIVE ? "receiving" : copy[i].state == TC_RX_FILE_DONE ? "installed" : "refused:", copy[i].state == TC_RX_FILE_REFUSED ? tc_receive_reason(copy[i].reason, TC_LANG_EN) : "");
        if (ask_file >= 0) ESP_LOGI(TAG, "SCREEN asks about machine code of %s: A installs, B does not", copy[ask_file].name);
    }
}
static const tc_program rx_prog = { rx_init, rx_update, rx_draw };

/* The screen buffers are in PSRAM, because Wi-Fi and HTTP need the internal RAM. */
void *tc_host_screen(size_t need) {
    static void *block;
    static size_t have;
    if (need > have) {
        heap_caps_free(block);
        block = heap_caps_aligned_alloc(16, need, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        have = block ? need : 0;
    }
    return block;
}

void t9_receive_claim_boot(void) {
    const esp_partition_t *ota = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, NULL);
    if (ota) esp_partition_erase_range(ota, 0, ota->size);           /* Without valid otadata, the bootloader runs the factory image (the engine image). */
}
void t9_receive_run(void) { tc_set_program_id("receive"); tc_run(&rx_prog); }
int tc_host_can_receive(void) { return 0; }
void tc_host_receive_open(void) {}
void t9_receive_leave(void) {
    t9_receive_stop();
    esp_restart();
}
#ifdef T9_RX_DEBUG
void t9_receive_debug_press(int which) { dbg_press = which; }
void t9_receive_debug_dump(void) {
    printf("RX net=%d ssid=%s pass=%s files=%d ask=%d free_heap=%u largest=%u free_psram=%u\n", net_up, ssid, pass, nfiles, ask_file, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    for (int i = 0; i < nfiles; i++) printf("RX file %s %u/%u state=%d reason=%d\n", files[i].name, (unsigned)files[i].done, (unsigned)files[i].total, files[i].state, files[i].reason);
}
#endif
