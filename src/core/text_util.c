/* UTF-8 安全字符串辅助 */
#include "core/text_util.h"
#include <string.h>

size_t qlcg_u8_len(const char *s) {
    return (s && s[0]) ? strlen(s) : 0;
}

uint32_t qlcg_u8_floor(const char *s, uint32_t i) {
    size_t n = qlcg_u8_len(s);
    if ((size_t)i > n) i = (uint32_t)n;
    while (i > 0 && ((unsigned char)s[i] & 0xC0u) == 0x80u) i--;
    return i;
}

void qlcg_u8_copy(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t n = strlen(src);
    if (n >= cap) n = qlcg_u8_floor(src, (uint32_t)(cap - 1));
    memmove(dst, src, n);
    dst[n] = '\0';
}
