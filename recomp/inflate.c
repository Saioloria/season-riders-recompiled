#include "inflate.h"

#include <stdlib.h>
#include <string.h>

#define WINDOW 32768u
#define INPUT 65536u
#define LONGEST 15
#define QUICK 10
#define LENGTHS 288
#define DISTANCES 32

typedef struct {
    uint16_t quick[1 << QUICK];
    uint16_t counts[LONGEST + 1], symbols[LENGTHS];
} codes_t;

typedef struct {
    const flow_t *flow;
    uint8_t *input, *window;
    size_t input_size, input_at, at;
    uint64_t bits;
    unsigned bit_count, missing;
    bool failed;
    codes_t lengths, distances;
} state_t;

static bool ran_out(const state_t *state)
{
    return state->missing * 8 > state->bit_count;
}

static void fill(state_t *state)
{
    state->failed |= ran_out(state);
    while (state->bit_count <= 48) {
        if (state->input_at == state->input_size && !state->missing) {
            state->input_size = state->flow->read(state->flow->data, state->input, INPUT);
            state->input_at = 0;
        }
        uint64_t byte = 0;
        if (state->input_at < state->input_size)
            byte = state->input[state->input_at++];
        else
            state->missing++;
        state->bits |= byte << state->bit_count;
        state->bit_count += 8;
    }
}

static unsigned take(state_t *state, unsigned count)
{
    if (state->bit_count < count)
        fill(state);
    unsigned value = (unsigned)(state->bits & ((1ull << count) - 1));
    state->bits >>= count;
    state->bit_count -= count;
    return value;
}

static bool flush(state_t *state)
{
    bool ok = state->flow->write(state->flow->data, state->window, state->at);
    state->at = 0;
    return ok;
}

static bool put(state_t *state, uint8_t byte)
{
    state->window[state->at++] = byte;
    return state->at < WINDOW || flush(state);
}

static bool make_codes(codes_t *codes, const uint8_t *lengths, int count)
{
    uint16_t offsets[LONGEST + 1] = {0};
    int left = 1;
    memset(codes, 0, sizeof *codes);
    for (int i = 0; i < count; i++)
        codes->counts[lengths[i]]++;
    codes->counts[0] = 0;
    for (int length = 1; length <= LONGEST; length++) {
        left = left * 2 - codes->counts[length];
        if (left < 0)
            return false;
    }
    for (int length = 1; length < LONGEST; length++)
        offsets[length + 1] = (uint16_t)(offsets[length] + codes->counts[length]);
    for (int i = 0; i < count; i++)
        if (lengths[i])
            codes->symbols[offsets[lengths[i]]++] = (uint16_t)i;
    unsigned code = 0, index = 0;
    for (unsigned length = 1; length <= QUICK; length++, code <<= 1) {
        for (unsigned i = 0; i < codes->counts[length]; i++, code++, index++) {
            unsigned turned = 0;
            for (unsigned bit = 0; bit < length; bit++)
                turned |= (code >> bit & 1) << (length - 1 - bit);
            for (; turned < 1u << QUICK; turned += 1u << length)
                codes->quick[turned] = (uint16_t)(codes->symbols[index] << 4 | length);
        }
    }
    return true;
}

static int decode(state_t *state, const codes_t *codes)
{
    if (state->bit_count < LONGEST)
        fill(state);
    unsigned quick = codes->quick[state->bits & ((1u << QUICK) - 1)];
    if (quick) {
        state->bits >>= quick & 15;
        state->bit_count -= quick & 15;
        return (int)(quick >> 4);
    }
    int code = 0, first = 0, index = 0;
    for (int length = 1; length <= LONGEST; length++) {
        code |= (int)take(state, 1);
        int count = codes->counts[length];
        if (code - count < first)
            return codes->symbols[index + code - first];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    state->failed = true;
    return -1;
}

static bool copy_back(state_t *state, unsigned length, unsigned distance, uint64_t written)
{
    if (distance > WINDOW || distance > written)
        return false;
    while (length) {
        size_t from = (state->at - distance) & (WINDOW - 1), room = WINDOW - (state->at > from ? state->at : from), part = length < room ? length : room;
        const uint8_t *source = state->window + from;
        uint8_t *target = state->window + state->at;
        for (size_t i = 0; i < part; i++)
            target[i] = source[i];
        state->at += part;
        length -= (unsigned)part;
        if (state->at == WINDOW && !flush(state))
            return false;
    }
    return true;
}

static bool read_codes(state_t *state, uint64_t *written)
{
    static const uint16_t length_base[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t length_more[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t distance_base[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const uint8_t distance_more[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    while (!state->failed) {
        int symbol = decode(state, &state->lengths);
        if (symbol < 0)
            return false;
        if (symbol < 256) {
            if (!put(state, (uint8_t)symbol))
                return false;
            ++*written;
            continue;
        }
        if (symbol == 256)
            return true;
        if ((symbol -= 257) >= 29)
            return false;
        unsigned length = length_base[symbol] + take(state, length_more[symbol]);
        int far_symbol = decode(state, &state->distances);
        if (far_symbol < 0 || far_symbol >= 30)
            return false;
        unsigned distance = distance_base[far_symbol] + take(state, distance_more[far_symbol]);
        if (!copy_back(state, length, distance, *written))
            return false;
        *written += length;
    }
    return false;
}

static bool read_stored(state_t *state, uint64_t *written)
{
    take(state, state->bit_count & 7);
    unsigned size = take(state, 16), check = take(state, 16);
    if ((size ^ check) != 0xFFFF)
        return false;
    *written += size;
    for (; size && !state->failed; size--)
        if (!put(state, (uint8_t)take(state, 8)))
            return false;
    return !state->failed;
}

static bool fixed_codes(state_t *state)
{
    uint8_t lengths[LENGTHS];
    for (int i = 0; i < LENGTHS; i++)
        lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    if (!make_codes(&state->lengths, lengths, LENGTHS))
        return false;
    memset(lengths, 5, 30);
    return make_codes(&state->distances, lengths, 30);
}

static bool dynamic_codes(state_t *state)
{
    static const uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t lengths[LENGTHS + DISTANCES] = {0};
    int length_count = (int)take(state, 5) + 257, distance_count = (int)take(state, 5) + 1, code_count = (int)take(state, 4) + 4, index = 0;
    if (length_count > 286 || distance_count > 30)
        return false;
    for (int i = 0; i < code_count; i++)
        lengths[order[i]] = (uint8_t)take(state, 3);
    if (!make_codes(&state->lengths, lengths, 19))
        return false;
    memset(lengths, 0, sizeof lengths);
    while (index < length_count + distance_count) {
        int symbol = decode(state, &state->lengths);
        if (symbol < 0 || state->failed)
            return false;
        if (symbol < 16) {
            lengths[index++] = (uint8_t)symbol;
            continue;
        }
        if (symbol == 16 && !index)
            return false;
        uint8_t value = symbol == 16 ? lengths[index - 1] : 0;
        int repeat = symbol == 16 ? 3 + (int)take(state, 2) : symbol == 17 ? 3 + (int)take(state, 3) : 11 + (int)take(state, 7);
        if (index + repeat > length_count + distance_count)
            return false;
        memset(lengths + index, value, (size_t)repeat);
        index += repeat;
    }
    return lengths[256] && make_codes(&state->lengths, lengths, length_count) && make_codes(&state->distances, lengths + length_count, distance_count);
}

static bool run(state_t *state)
{
    uint64_t written = 0;
    for (bool last = false; !last;) {
        last = take(state, 1);
        unsigned kind = take(state, 2);
        bool ok = kind == 0 ? read_stored(state, &written)
                : kind == 1 ? fixed_codes(state) && read_codes(state, &written)
                : kind == 2 ? dynamic_codes(state) && read_codes(state, &written) : false;
        if (!ok || state->failed)
            return false;
    }
    return !ran_out(state) && flush(state);
}

bool inflate_stream(const flow_t *flow)
{
    state_t *state = calloc(1, sizeof *state);
    bool ok = false;
    if (state) {
        state->flow = flow;
        state->input = malloc(INPUT);
        state->window = malloc(WINDOW);
        ok = state->input && state->window && run(state);
        free(state->input);
        free(state->window);
    }
    free(state);
    return ok;
}

typedef struct {
    const uint8_t *packed;
    size_t packed_size, room, size;
    uint8_t *output;
} block_t;

static size_t read_block(void *data, uint8_t *bytes, size_t size)
{
    block_t *block = data;
    size = size < block->packed_size ? size : block->packed_size;
    memcpy(bytes, block->packed, size);
    block->packed += size;
    block->packed_size -= size;
    return size;
}

static bool write_block(void *data, const uint8_t *bytes, size_t size)
{
    block_t *block = data;
    if (size > block->room - block->size)
        return false;
    memcpy(block->output + block->size, bytes, size);
    block->size += size;
    return true;
}

bool inflate_block(const uint8_t *packed, size_t packed_size, uint8_t *output, size_t room, size_t *size)
{
    block_t block = {packed, packed_size, room, 0, output};
    flow_t flow = {read_block, write_block, &block};
    bool ok = inflate_stream(&flow);
    *size = block.size;
    return ok;
}
