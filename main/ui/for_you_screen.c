#include "for_you_screen.h"
#include "eink_ui.h"
#include "for_you.h"
#include "home_graphics.h"
#include "reader_layout.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NAV_H = 64, LINE_GAP = 6, TEXT_PAD = 16 };
extern const uint8_t ui_sc_start[] asm("_binary_ui_sc_ttf_start");
extern const uint8_t ui_sc_end[] asm("_binary_ui_sc_ttf_end");

typedef struct {
    char *text;
    reader_layout_t layout;
    uint32_t index;
} document_t;

typedef struct {
    unsigned generation;
    feed_request_t request;
    feed_page_t page;
    char *title;
    int width, lines;
    document_t doc;
    const char *error;
} job_t;

static lv_obj_t *screen, *home;
static QueueHandle_t results;
static feed_page_t page;
static document_t doc;
static unsigned generation;
static int selected, saved_offset;
static feed_view_t saved_view;
static bool pending, reload, dirty;
static const char *message;

static void close_document(document_t *d)
{
    free(d->layout.starts);
    free(d->text);
    *d = (document_t){0};
}

static void release(job_t *job)
{
    cJSON_Delete(job->page.json);
    close_document(&job->doc);
    free(job->title);
    free(job);
}

static void worker(void *arg)
{
    job_t *job = arg;
    char *content = NULL;
    job->error = for_you_fetch(&job->request, &job->page, &content);
    if (content) {
        // The reader and the UI must not share Tiny TTF's mutable glyph cache.
        lv_font_t *font = lv_tiny_ttf_create_data(ui_sc_start, ui_sc_end - ui_sc_start, 22);
        if (font) font->fallback = LV_FONT_DEFAULT;
        document_t *d = &job->doc;
        int length = asprintf(&d->text, "%s\n\n%s", job->title, content);
        if (length < 0) d->text = NULL;
        if (!font || !d->text || !reader_layout_build(&d->layout, d->text, length, font,
                                                       job->width, job->lines))
            job->error = "排版失败，请重试";
        if (font) lv_tiny_ttf_destroy(font);
        free(content);
    }
    xQueueSend(results, &job, portMAX_DELAY);
    vTaskDelete(NULL);
}

static int text_width(void)
{
    return lv_display_get_horizontal_resolution(NULL) - 2 * EINK_PAD_X;
}

static int text_height(void)
{
    return lv_display_get_vertical_resolution(NULL) - EINK_TOP_BAR_H - NAV_H - 2 * TEXT_PAD;
}

static int text_lines(void)
{
    return (text_height() + LINE_GAP) / (lv_font_get_line_height(eink_body_font()) + LINE_GAP);
}

static void request(feed_action_t action, feed_view_t view, int offset)
{
    if (pending) return;
    job_t *job = results ? calloc(1, sizeof(*job)) : NULL;
    if (job) {
        job->generation = generation;
        job->request = (feed_request_t){.action = action, .view = view, .offset = offset};
        if (action != FEED_LIST) {
            const feed_row_t *row = &page.rows[selected];
            strlcpy(job->request.id, row->id, sizeof(job->request.id));
            job->request.version = row->version;
            if (action == FEED_READ) {
                job->title = strdup(row->title);
                job->width = text_width();
                job->lines = text_lines();
            }
        }
        pending = (action != FEED_READ || job->title) &&
                  xTaskCreate(worker, "for_you", 8192, job, 1, NULL) == pdPASS;
        if (!pending) release(job);
    }
    message = pending ? "正在读取…" : "内存不足，请重试";
    dirty = true;
}

static void back(lv_event_t *e)
{
    (void)e;
    message = NULL;
    if (doc.text && !pending) {
        close_document(&doc);
        dirty = true;
    } else if (page.view == FEED_ARCHIVED && !pending) {
        request(FEED_LIST, saved_view, saved_offset);
    } else {
        // A request may finish after the user leaves or opens the page again.
        ++generation;
        close_document(&doc);
        cJSON_Delete(page.json);
        page = (feed_page_t){0};
        lv_screen_load(home);
    }
}

static void switch_view(lv_event_t *e)
{
    if (pending || doc.text) return;
    feed_view_t view = (feed_view_t)(intptr_t)lv_event_get_user_data(e);
    if (view == FEED_ARCHIVED) {
        saved_view = page.view;
        saved_offset = page.offset;
    }
    request(FEED_LIST, view, 0);
}

static void refresh(lv_event_t *e)
{
    (void)e;
    if (!doc.text) request(FEED_LIST, page.view, 0);
}

static void open_row(lv_event_t *e)
{
    if (pending || doc.text) return;
    selected = (int)(intptr_t)lv_event_get_user_data(e);
    const feed_row_t *row = &page.rows[selected];
    if (!row->version) {
        request(FEED_READ, page.view, page.offset);
        return;
    }
    const char *state = !row->enabled || row->paused ? "已暂停" : "正在跟进";
    int length = asprintf(&doc.text, "%s\n\n%s\n\n下一步\n%s", state, row->title, row->summary);
    if (length < 0) doc.text = NULL;
    message = NULL;
    if (!doc.text || !reader_layout_build(&doc.layout, doc.text, length, eink_body_font(),
                                           text_width(), text_lines())) {
        close_document(&doc);
        message = "排版失败，请重试";
    }
    dirty = true;
}

static void change(lv_event_t *e)
{
    if (pending || !doc.text) return;
    request((feed_action_t)(intptr_t)lv_event_get_user_data(e), page.view, page.offset);
}

static void turn(lv_event_t *e)
{
    if (pending) return;
    int direction = (int)(intptr_t)lv_event_get_user_data(e);
    if (doc.text) {
        int index = (int)doc.index + direction;
        if (index >= 0 && (uint32_t)index < doc.layout.count) doc.index = index;
        dirty = true;
    } else {
        int offset = page.offset + direction * FOR_YOU_ROWS;
        if (offset >= 0 && offset < page.total) request(FEED_LIST, page.view, offset);
    }
}

static lv_obj_t *bar(int height)
{
    lv_obj_t *obj = lv_obj_create(screen);
    eink_style_clean_box(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(obj, LV_PCT(100), height);
    lv_obj_set_style_pad_hor(obj, EINK_PAD_X, 0);
    lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return obj;
}

static void navigation(int index, int count)
{
    lv_obj_t *nav = bar(NAV_H);
    if (message) {
        eink_label(nav, message, eink_small_font(), LV_TEXT_ALIGN_LEFT);
        return;
    }
    if (count <= 1) return;
    lv_obj_t *prev = eink_outline_button(nav, "上一页", eink_small_font(), 46, turn, (void *)(intptr_t)-1);
    lv_obj_t *label = eink_label(nav, "", eink_small_font(), LV_TEXT_ALIGN_CENTER);
    lv_label_set_text_fmt(label, "%d / %d", index + 1, count);
    lv_obj_t *next = eink_outline_button(nav, "下一页", eink_small_font(), 46, turn, (void *)1);
    lv_obj_set_state(prev, LV_STATE_DISABLED, index == 0);
    lv_obj_set_state(next, LV_STATE_DISABLED, index + 1 >= count);
}

static void render_document(void)
{
    const feed_row_t *row = &page.rows[selected];
    lv_obj_t *slot;
    eink_top_bar_font(screen, row->version ? "跟进" : "资料", eink_heading_font(), back, &slot);
    const char *label = page.view == FEED_ARCHIVED ? "移出归档" : "归档";
    feed_action_t action = page.view == FEED_ARCHIVED ? FEED_RESTORE : FEED_ARCHIVE;
    if (row->version) {
        action = row->paused ? FEED_RESUME : FEED_PAUSE;
        label = row->paused ? "恢复跟进" : "暂停跟进";
    }
    if (!row->version || row->enabled) {
        lv_obj_t *control = eink_outline_button(slot, label, eink_small_font(), 44, change,
                                                (void *)(intptr_t)action);
        lv_obj_set_state(control, LV_STATE_DISABLED, pending);
    }
    char *copy = reader_layout_text(&doc.layout, doc.text, doc.index);
    lv_obj_t *body = eink_label(screen, copy ? copy : "内存不足，请返回重试",
                                eink_body_font(), LV_TEXT_ALIGN_LEFT);
    free(copy);
    lv_obj_set_size(body, LV_PCT(100), 0);
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_pad_hor(body, EINK_PAD_X, 0);
    lv_obj_set_style_pad_ver(body, TEXT_PAD, 0);
    lv_obj_set_style_text_line_space(body, LINE_GAP, 0);
    navigation(doc.index, doc.layout.count);
}

static void tab(lv_obj_t *tabs, feed_view_t view, const char *name, int count)
{
    char text[32];
    if (count) snprintf(text, sizeof(text), "%s %d", name, count);
    else strlcpy(text, name, sizeof(text));
    lv_obj_t *button = eink_pill_button(tabs, text, eink_body_font(), 48, false, switch_view,
                                        (void *)(intptr_t)view);
    lv_obj_set_width(button, 0);
    lv_obj_set_flex_grow(button, 1);
    lv_obj_set_state(button, LV_STATE_CHECKED, page.view == view);
}

static void preview(lv_obj_t *entry, const char *text, const lv_font_t *font, int lines)
{
    lv_obj_t *label = eink_label(entry, text, font, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_text_line_space(label, 3, 0);
    lv_obj_set_style_max_height(label, lines * lv_font_get_line_height(font) + (lines - 1) * 3, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
}

static void render_row(lv_obj_t *rows, int index)
{
    const feed_row_t *row = &page.rows[index];
    lv_obj_t *entry = lv_button_create(rows);
    eink_style_clean_box(entry);
    lv_obj_remove_flag(entry, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(entry, LV_PCT(100), 134);
    lv_obj_set_style_border_side(entry, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(entry, 1, 0);
    lv_obj_set_style_border_color(entry, lv_color_black(), 0);
    lv_obj_set_style_border_width(entry, 3, LV_STATE_PRESSED);
    lv_obj_set_flex_flow(entry, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(entry, 6, 0);
    lv_obj_set_flex_align(entry, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    const char *type = row->read ? "资料" : "资料  ·  未读";
    if (row->version) type = row->paused || !row->enabled ? "跟进  ·  已暂停" : "正在跟进";
    preview(entry, type, eink_small_font(), 1);
    preview(entry, row->title, eink_body_font(), 1);
    preview(entry, row->summary, eink_small_font(), 2);
    lv_obj_add_event_cb(entry, open_row, LV_EVENT_CLICKED, (void *)(intptr_t)index);
}

static void render_list(void)
{
    lv_obj_t *slot;
    bool archived = page.view == FEED_ARCHIVED;
    eink_top_bar_font(screen, archived ? "已归档" : "为你", eink_heading_font(), back, &slot);
    eink_refresh_button(slot, refresh);
    if (!archived) {
        lv_obj_t *archive = lv_button_create(slot);
        eink_style_clean_box(archive);
        lv_obj_set_size(archive, 48, 48);
        lv_obj_center(home_glyph(archive, HOME_ARCHIVE, 28));
        lv_obj_add_event_cb(archive, switch_view, LV_EVENT_CLICKED, (void *)FEED_ARCHIVED);
        lv_obj_t *tabs = bar(72);
        lv_obj_set_style_pad_column(tabs, 12, 0);
        tab(tabs, FEED_ALL, "全部", 0);
        tab(tabs, FEED_FILES, "资料", page.files);
        tab(tabs, FEED_FOCUSES, "跟进", page.focuses);
    }
    lv_obj_t *rows = lv_obj_create(screen);
    eink_style_clean_box(rows);
    lv_obj_remove_flag(rows, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(rows, LV_PCT(100), 0);
    lv_obj_set_flex_grow(rows, 1);
    lv_obj_set_style_pad_hor(rows, EINK_PAD_X, 0);
    if (!page.count) {
        static const char *const empty[] = {
            "资料和跟进事项会出现在这里", "还没有准备好的资料", "暂无跟进事项", "还没有归档的资料"
        };
        lv_obj_t *label = eink_label(rows, message ? message : empty[page.view],
                                     eink_body_font(), LV_TEXT_ALIGN_CENTER);
        lv_obj_set_width(label, LV_PCT(100));
        lv_obj_center(label);
    } else {
        lv_obj_set_flex_flow(rows, LV_FLEX_FLOW_COLUMN);
        for (int i = 0; i < page.count; ++i) render_row(rows, i);
        navigation(page.offset / FOR_YOU_ROWS, (page.total - 1) / FOR_YOU_ROWS + 1);
    }
}

static void sync_screen(lv_timer_t *timer)
{
    (void)timer;
    job_t *job;
    if (pending && xQueueReceive(results, &job, 0) == pdTRUE) {
        pending = false;
        if (job->generation == generation) {
            message = job->error;
            if (!message) {
                if (job->request.action == FEED_LIST) {
                    cJSON_Delete(page.json);
                    page = job->page;
                    job->page.json = NULL;
                } else if (job->request.action == FEED_READ) {
                    page.rows[selected].read = true;
                    doc = job->doc;
                    job->doc = (document_t){0};
                } else {
                    close_document(&doc);
                    reload = true;
                }
            }
            dirty = true;
        }
        release(job);
    }
    if (lv_screen_active() != screen) return;
    if (reload && !pending) {
        reload = false;
        request(FEED_LIST, page.view, page.offset);
    }
    if (dirty) {
        dirty = false;
        lv_obj_clean(screen);
        if (doc.text) render_document();
        else render_list();
    }
}

void for_you_screen_open(lv_obj_t *origin)
{
    home = origin;
    if (!screen) {
        screen = lv_obj_create(NULL);
        eink_style_screen(screen);
        lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
        lv_timer_create(sync_screen, 150, NULL);
    }
    if (!results) results = xQueueCreate(1, sizeof(job_t *));
    reload = dirty = true;
    message = "正在读取…";
    lv_screen_load(screen);
    sync_screen(NULL);
}
