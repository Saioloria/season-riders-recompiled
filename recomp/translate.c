// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "translate.h"

#include <stdlib.h>
#include <string.h>

#include "body.h"
#include "catalog.h"
#include "digest.h"
#include "frames.h"
#include "output.h"

#define AFTER_CATALOG 0.45f
#define AFTER_STARTS 0.65f
#define AFTER_HOSTS 0.69f
#define AFTER_BODIES 0.95f

typedef struct {
    uint32_t address, host;
    bool alias, walked, done;
    walk_t walk;
    addresses_t resumes, aliases, cases;
    int offset;
    char *text;
    size_t size;
} item_t;

typedef struct {
    const translate_t *job;
    task_t *task;
    json_t *config;
    program_t program;
    tracer_t tracer;
    writer_t writer;
    range_t range;
    bool *lifted;
    uint32_t *owner, *place;
    item_t *items;
    size_t count, room;
    addresses_t outside;
    float part;
} translation_t;

static void close_config(void *data)
{
    json_free(data);
}

static void report(translation_t *translation, float part)
{
    if (translation->job->progress && part - translation->part >= 0.005f) {
        translation->part = part;
        translation->job->progress(part, translation->job->data);
    }
}

static item_t *item_at(translation_t *translation, uint32_t address)
{
    if (!in_code_range(&translation->program, address))
        return NULL;
    uint32_t place = translation->place[address - translation->range.start];
    return place ? &translation->items[place - 1] : NULL;
}

static void add_item(translation_t *translation, uint32_t address, bool alias)
{
    task_t *task = translation->task;
    if (!in_code_range(&translation->program, address) || item_at(translation, address))
        return;
    if (translation->count == translation->room) {
        translation->room = translation->room ? translation->room * 2 : 1024;
        translation->items = task_resize(task, translation->items, translation->room, sizeof *translation->items);
    }
    translation->items[translation->count++] = (item_t){.address = address, .alias = alias, .resumes = {.task = task}, .aliases = {.task = task}, .cases = {.task = task}};
    translation->place[address - translation->range.start] = (uint32_t)translation->count;
    translation->lifted[address - translation->range.start] = true;
}

static int by_address(const void *a, const void *b)
{
    uint32_t first = ((const item_t *)a)->address, second = ((const item_t *)b)->address;
    return (first > second) - (first < second);
}

static void sort_items(translation_t *translation)
{
    qsort(translation->items, translation->count, sizeof *translation->items, by_address);
    for (size_t i = 0; i < translation->count; i++)
        translation->place[translation->items[i].address - translation->range.start] = (uint32_t)i + 1;
}

static void read_addresses(const json_t *list, addresses_t *addresses)
{
    for (const json_t *item = json_first(list); item; item = json_next(item))
        addresses_add(addresses, json_number(item, 0));
    addresses_sort(addresses);
}

static void find_items(translation_t *translation)
{
    addresses_t entries = {.task = translation->task}, tables = {.task = translation->task};
    catalog_t catalog;
    read_addresses(json_find(translation->config, "extra_entries"), &entries);
    read_addresses(json_find(translation->config, "tables"), &tables);
    addresses_add(&entries, json_number(json_find(translation->config, "entry_point"), 0));
    catalog_find(&catalog, &translation->program, &entries);
    for (size_t i = 0; i < catalog.count; i++)
        if (!addresses_have(&tables, catalog.entries[i].address))
            add_item(translation, catalog.entries[i].address, catalog.entries[i].alias);
    for (size_t i = 0; i < entries.count; i++)
        add_item(translation, entries.list[i], false);
    sort_items(translation);
    task_give(translation->task, catalog.entries);
    addresses_give(&entries);
    addresses_give(&tables);
}

static void find_starts(translation_t *translation)
{
    tracer_t *tracer = &translation->tracer;
    addresses_t starts = {.task = translation->task}, splits = {.task = translation->task};
    for (size_t i = 0; i < translation->count; i++)
        if (!translation->items[i].alias) {
            addresses_add(&starts, translation->items[i].address);
            tracer->starts[translation->items[i].address - translation->range.start] = true;
        }
    find_splits(tracer, &starts, &splits);
    for (size_t i = 0; i < splits.count; i++)
        tracer->starts[splits.list[i] - translation->range.start] = false;
    addresses_give(&starts);
    addresses_give(&splits);
    for (size_t i = 0; i < translation->count; i++) {
        item_t *item = &translation->items[i];
        if (!find_frame(tracer, item->address, &item->resumes, &item->offset))
            item->resumes.count = 0;
    }
    for (size_t i = 0; i < translation->count; i++)
        for (size_t k = 0; k < translation->items[i].resumes.count; k++) {
            uint32_t address = translation->items[i].resumes.list[k];
            if (in_code_range(&translation->program, address))
                tracer->starts[address - translation->range.start] = false;
        }
}

static void walk_item(translation_t *translation, item_t *item)
{
    if (!item->walked)
        item->walk = trace(&translation->tracer, item->address, &item->resumes);
    item->walked = true;
}

static void find_hosts(translation_t *translation)
{
    uint32_t base = translation->range.start;
    for (size_t i = 0; i < translation->count; i++) {
        item_t *item = &translation->items[i];
        if (!translation->tracer.starts[item->address - base])
            continue;
        walk_item(translation, item);
        for (size_t k = 0; k < item->walk.reached.count; k++) {
            uint32_t *owner = &translation->owner[item->walk.reached.list[k] - base];
            if (!*owner)
                *owner = item->address;
        }
        report(translation, AFTER_STARTS + (AFTER_HOSTS - AFTER_STARTS) * (float)i / (float)translation->count);
    }
    for (size_t i = 0; i < translation->count; i++) {
        item_t *item = &translation->items[i];
        uint32_t owner = translation->owner[item->address - base];
        if (!owner || owner == item->address || translation->owner[owner - base] != owner)
            continue;
        item->host = owner;
        addresses_add(&item_at(translation, owner)->aliases, item->address);
    }
}

static void keep_text(translation_t *translation, item_t *item, const char *ending)
{
    text_t *text = &translation->writer.lifter.text;
    text_add(text, "%s", ending);
    item->text = task_take(translation->task, text->size, 1);
    item->size = text->size;
    item->done = true;
    memcpy(item->text, text->data, text->size);
}

static void add_name(const translation_t *translation, text_t *name, uint32_t address)
{
    const char *hook = hooked_name(translation->config, address);
    if (hook)
        text_add(name, "lifted_%s_body", hook);
    else
        text_add(name, "sub_%08X", address);
}

static void translate_item(translation_t *translation, item_t *item)
{
    walk_item(translation, item);
    text_t name = {.task = translation->task};
    add_name(translation, &name, item->address);
    body_t body = {.name = name.data, .address = item->address, .walk = &item->walk, .resumes = &item->resumes, .aliases = &item->aliases, .frame_offset = item->offset};
    write_body(&translation->writer, &body, &translation->outside);
    for (size_t i = 0; item->aliases.count && i < translation->writer.cases.count; i++)
        addresses_add(&item->cases, translation->writer.cases.list[i]);
    for (size_t i = 0; i < item->walk.outside.count; i++)
        addresses_add(&translation->outside, item->walk.outside.list[i]);
    trace_give(&item->walk);
    keep_text(translation, item, "\n");
    task_give(translation->task, name.data);
}

static void translate_alias(translation_t *translation, item_t *item)
{
    const item_t *host = item_at(translation, item->host);
    if (!addresses_have(&host->cases, item->address)) {
        translate_item(translation, item);
        return;
    }
    text_t name = {.task = translation->task};
    add_name(translation, &name, host->address);
    write_alias(&translation->writer, item->address, name.data);
    keep_text(translation, item, "\n\n");
    task_give(translation->task, name.data);
}

static void translate_items(translation_t *translation)
{
    for (size_t i = 0; i < translation->count; i++) {
        if (!translation->items[i].host)
            translate_item(translation, &translation->items[i]);
        report(translation, AFTER_HOSTS + (AFTER_BODIES - AFTER_HOSTS) * (float)i / (float)translation->count);
    }
    for (size_t i = 0; i < translation->count; i++)
        if (translation->items[i].host)
            translate_alias(translation, &translation->items[i]);
    for (size_t before = translation->count;; before = translation->count) {
        addresses_t outside = translation->outside;
        translation->outside = (addresses_t){.task = translation->task};
        addresses_sort(&outside);
        for (size_t i = 0; i < outside.count; i++)
            add_item(translation, outside.list[i], false);
        addresses_give(&outside);
        if (translation->count == before)
            break;
        for (size_t i = before; i < translation->count; i++)
            translate_item(translation, &translation->items[i]);
    }
    sort_items(translation);
}

static void write_items(translation_t *translation)
{
    const char *engine = translation->job->engine;
    translated_t *list = task_take(translation->task, translation->count, sizeof *list);
    for (size_t i = 0; i < translation->count; i++)
        list[i] = (translated_t){translation->items[i].address, translation->items[i].text, translation->items[i].size};
    output_t output = {.task = translation->task, .folder = translation->job->folder, .config = translation->config,
        .engine = strncmp(engine, "engine-", 7) ? engine : engine + 7, .form = translation->job->form, .list = list, .count = translation->count};
    write_output(&output);
}

static void check_program(translation_t *translation)
{
    digest_t digest;
    char text[65];
    sha256_start(&digest);
    sha256_add(&digest, translation->program.file, translation->program.file_size);
    sha256_end(&digest, text);
    check_config(translation->task, translation->config, translation->job->form, text);
}

static void run(translation_t *translation)
{
    const translate_t *job = translation->job;
    task_t *task = translation->task;
    translation->config = json_read(job->config);
    if (!translation->config)
        task_stop(task, "cannot read %s", job->config);
    task_at_end(task, close_config, translation->config);
    program_open(&translation->program, task, job->exe);
    check_program(translation);
    translation->range = translation->program.code;
    size_t size = translation->range.end - translation->range.start;
    translation->lifted = task_take(task, size, sizeof *translation->lifted);
    translation->owner = task_take(task, size, sizeof *translation->owner);
    translation->place = task_take(task, size, sizeof *translation->place);
    translation->outside.task = task;
    find_items(translation);
    report(translation, AFTER_CATALOG);
    tracer_open(&translation->tracer, &translation->program);
    writer_open(&translation->writer, &translation->tracer, translation->lifted);
    find_starts(translation);
    report(translation, AFTER_STARTS);
    find_hosts(translation);
    translate_items(translation);
    write_items(translation);
    report(translation, 1.0f);
}

bool translate(const translate_t *job, char *error, size_t error_size)
{
    task_t task = {.error = error, .error_size = error_size};
    if (error_size)
        *error = 0;
    if (!job->exe || !job->config || !job->engine || !job->form || !job->folder)
        return false;
    if (setjmp(task.out)) {
        task_end(&task);
        return false;
    }
    translation_t *translation = task_take(&task, 1, sizeof *translation);
    translation->job = job;
    translation->task = &task;
    run(translation);
    task_end(&task);
    return true;
}
