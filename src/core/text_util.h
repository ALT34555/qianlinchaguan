/* UTF-8 安全字符串辅助 */
#ifndef QLCG_TEXT_UTIL_H
#define QLCG_TEXT_UTIL_H

#include <stddef.h>
#include <stdint.h>

size_t qlcg_u8_len(const char *s);
uint32_t qlcg_u8_floor(const char *s, uint32_t i);
/* 截断到完整码点，绝不留下残缺尾序列 */
void qlcg_u8_copy(char *dst, size_t cap, const char *src);

#endif /* QLCG_TEXT_UTIL_H */
