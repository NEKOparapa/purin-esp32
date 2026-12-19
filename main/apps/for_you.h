#pragma once

#include <stdbool.h>
#include "cJSON.h"

enum { FOR_YOU_ROWS = 4, FOR_YOU_ID = 80 };
typedef enum { FEED_ALL, FEED_FILES, FEED_FOCUSES, FEED_ARCHIVED } feed_view_t;
typedef enum { FEED_LIST, FEED_READ, FEED_ARCHIVE, FEED_RESTORE, FEED_PAUSE, FEED_RESUME } feed_action_t;

typedef struct {
    const char *id, *title, *summary;
    int version; // Positive for follow-ups, zero for files.
    bool read, paused, enabled;
} feed_row_t;

typedef struct {
    feed_view_t view;
    int offset, total, files, focuses, count;
    bool enabled;
    feed_row_t rows[FOR_YOU_ROWS];
    cJSON *json; // Owns the strings referenced by rows.
} feed_page_t;

typedef struct {
    feed_action_t action;
    feed_view_t view;
    int offset, version;
    char id[FOR_YOU_ID];
} feed_request_t;

// Runs on a worker. Caller owns page->json and *content on success.
const char *for_you_fetch(const feed_request_t *request, feed_page_t *page, char **content);
