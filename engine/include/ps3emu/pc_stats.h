/* pc_stats.h -- the static city's counters (pc_city_vk.inc) name their rows through this interface. This port has no
 * debug tool that shows them: a slot is a number nobody reads, a switch is not listed anywhere. */
#ifndef PC_STATS_H
#define PC_STATS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { PC_STAT_COUNT, PC_STAT_LEVEL, PC_STAT_US };
typedef void (*pc_switch_fn)(int on);
static inline uint64_t* pc_stat_slot(const char* group, const char* name, const char* what, int kind)
{
    static uint64_t none;
    (void)group; (void)name; (void)what; (void)kind;
    return &none;
}
static inline void pc_stat_add(uint64_t* slot, uint64_t n) { __atomic_fetch_add(slot, n, __ATOMIC_RELAXED); }
static inline void pc_stat_set(uint64_t* slot, uint64_t v) { __atomic_store_n(slot, v, __ATOMIC_RELAXED); }
static inline void pc_switch_add(const char* env, const char* group, const char* what, int on, pc_switch_fn set)
{ (void)env; (void)group; (void)what; (void)on; (void)set; }
#ifdef __cplusplus
}
#endif
#endif
