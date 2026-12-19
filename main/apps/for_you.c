#include "for_you.h"
#include "terminal_http.h"
#include "terminal_network.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *field(const cJSON *obj, const char *name)
{
    return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, name));
}

static int number(const cJSON *obj, const char *name)
{
    const cJSON *n = cJSON_GetObjectItemCaseSensitive(obj, name);
    if (!cJSON_IsNumber(n) || n->valuedouble != n->valueint || n->valueint < 0) return -1;
    return n->valueint;
}

static bool parse_rows(feed_page_t *page, bool focus)
{
    const cJSON *items = cJSON_GetObjectItemCaseSensitive(page->json, focus ? "focuses" : "materials");
    if (!cJSON_IsArray(items)) return false;
    const cJSON *item;
    cJSON_ArrayForEach(item, items) {
        if (page->count == FOR_YOU_ROWS) return false;
        feed_row_t *row = &page->rows[page->count++];
        row->id = field(item, "id");
        row->title = field(item, focus ? "goal" : "name");
        row->summary = field(item, focus ? "next_step" : "summary");
        if (!row->id || !*row->id || strlen(row->id) >= FOR_YOU_ID ||
            strspn(row->id, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != strlen(row->id) ||
            !row->title || !*row->title || !row->summary) return false;
        if (focus) {
            const char *state = field(item, "status");
            row->version = number(item, "version");
            if (row->version < 1 || !state || (strcmp(state, "active") && strcmp(state, "paused"))) return false;
            row->paused = !strcmp(state, "paused");
            row->enabled = page->enabled || cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "standalone"));
        } else {
            const cJSON *read = cJSON_GetObjectItemCaseSensitive(item, "read");
            const cJSON *archive = cJSON_GetObjectItemCaseSensitive(item, "archived");
            if (!cJSON_IsBool(read) || !cJSON_IsBool(archive) ||
                !!cJSON_IsTrue(archive) != (page->view == FEED_ARCHIVED)) return false;
            row->read = cJSON_IsTrue(read);
        }
    }
    return true;
}

static bool parse_page(feed_page_t *page)
{
    const cJSON *root = page->json;
    const cJSON *enabled = cJSON_GetObjectItemCaseSensitive(root, "enabled");
    page->enabled = cJSON_IsTrue(enabled);
    page->files = number(root, "material_count");
    page->focuses = number(root, "focus_count");
    page->total = number(root, "total");
    page->offset = number(root, "offset");
    if (!cJSON_IsBool(enabled) || page->files < 0 || page->focuses < 0 ||
        page->offset < 0 || page->offset > page->total || page->offset % FOR_YOU_ROWS ||
        !parse_rows(page, false) || !parse_rows(page, true)) return false;
    int left = page->total - page->offset;
    return page->count == (left < FOR_YOU_ROWS ? left : FOR_YOU_ROWS);
}

const char *for_you_fetch(const feed_request_t *r, feed_page_t *page, char **content)
{
    if (!terminal_configured()) return "请先在设置中配对设备";
    if (terminal_network_mode() == TERMINAL_NETWORK_OFF) return "网络已关闭，请在设置中联网";
    char path[160], reason[80];
    static const char *const views[] = {"all", "materials", "focuses", "archived"};
    static const char *const actions[] = {"", "read", "archive", "restore", "pause", "resume"};
    if (r->action == FEED_LIST) {
        snprintf(path, sizeof(path), "/v1/for-you?view=%s&offset=%d&limit=%d",
                 views[r->view], r->offset, FOR_YOU_ROWS);
    } else if (r->action == FEED_PAUSE || r->action == FEED_RESUME) {
        snprintf(path, sizeof(path), "/v1/for-you/focuses/%s/%d/%s", r->id, r->version, actions[r->action]);
    } else {
        snprintf(path, sizeof(path), "/v1/for-you/materials/%s/%s", r->id, actions[r->action]);
    }
    if (terminal_network_acquire() != ESP_OK) return "未能连接，请检查网络后重试";
    int status = 0;
    // A 64 KiB UTF-8 document can expand to six bytes per character in JSON.
    size_t limit = r->action == FEED_READ ? 400 * 1024 : 64 * 1024;
    cJSON *json = terminal_http_json_bounded(reason, sizeof(reason),
        r->action == FEED_LIST ? HTTP_METHOD_GET : HTTP_METHOD_POST, path, NULL, 200, limit, &status);
    terminal_network_release();
    if (!json) {
        if (status == 401 || status == 403) return "请检查设备配对和服务版本";
        if (status == 404 || status == 409) return "内容已变化，请返回列表刷新";
        return "加载失败，请检查网络后重试";
    }
    const char *error = NULL;
    if (r->action == FEED_LIST) {
        *page = (feed_page_t){.view = r->view, .json = json};
        if (parse_page(page)) return NULL;
        *page = (feed_page_t){0};
        error = "列表格式有误，请检查服务版本";
    } else if (r->action == FEED_READ) {
        const char *text = field(json, "content");
        if (!text || strlen(text) > 65536) error = "资料内容无效";
        else if (!(*content = strdup(text))) error = "内存不足，请重试";
    }
    cJSON_Delete(json);
    return error;
}
