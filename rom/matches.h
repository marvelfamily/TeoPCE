#ifndef TEOPCE_MATCHES_H
#define TEOPCE_MATCHES_H
#include "pack.h"
#include "recent.h"

#define MATCH_GROUPS ((CATALOG_MAX + 255) / 256)
#define COVERAGE_BYTES ((CATALOG_MAX + 7) / 8)

/* A catalog scan visits IDs in order. Each group stores the low bytes
 * of its matches; the group number supplies the high byte. Recent games
 * have a separate short list because their order is independent of ID. */
typedef struct {
    u8 ids[MATCH_GROUPS][256];
    u16 sizes[MATCH_GROUPS];
    u16 recent[RECENT_MAX];
    u8 by_recent;
} Matches;

void matches_reset(Matches *list, u8 by_recent);
void matches_append(Matches *list, u16 id);
u16 matches_at(const Matches *list, u16 position);
u16 matches_keep(Matches *list, u16 count, const u8 *coverage);
#endif
