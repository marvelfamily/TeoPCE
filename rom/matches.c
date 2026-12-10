#include "matches.h"
#include <string.h>

void matches_reset(Matches *list, u8 by_recent) {
    memset(list->sizes, 0, sizeof(list->sizes));
    list->by_recent = by_recent;
    if (by_recent) memset(list->recent, 0xff, sizeof(list->recent));
}

/* Called once per matching catalog row, in ascending ID order. */
void matches_append(Matches *list, u16 id) {
    u8 group = (u8)(id >> 8);
    list->ids[group][list->sizes[group]++] = (u8)id;
}

u16 matches_at(const Matches *list, u16 position) {
    u8 group;
    if (list->by_recent)
        return position < RECENT_MAX ? list->recent[position] : 0xffff;
    for (group = 0; group < MATCH_GROUPS; ++group) {
        if (position < list->sizes[group])
            return ((u16)group << 8) | list->ids[group][position];
        position -= list->sizes[group];
    }
    return 0xffff;
}

/* This bank stays mapped while the cheat reader uses its own ROM bank. */
#ifdef __CC65__
#pragma code-name(push, "BNK00")
#endif
static u8 covered(const u8 *coverage, u16 id) {
    return coverage[id >> 3] & (1u << (id & 7));
}

u16 matches_keep(Matches *list, u16 count, const u8 *coverage) {
    u16 i, kept, total = 0;
    u8 group, *ids;
    if (list->by_recent) {
        for (i = 0; i < count; ++i)
            if (covered(coverage, list->recent[i]))
                list->recent[total++] = list->recent[i];
        return total;
    }
    for (group = 0; group < MATCH_GROUPS; ++group) {
        ids = list->ids[group];
        kept = 0;
        for (i = 0; i < list->sizes[group]; ++i)
            if (covered(coverage, ids[i])) ids[kept++] = ids[i];
        list->sizes[group] = kept;
        total += kept;
        coverage += 32;
    }
    return total;
}

#ifdef __CC65__
#pragma code-name(pop)
#endif
