#ifndef QLCG_CAVE_DEPOSITS_H
#define QLCG_CAVE_DEPOSITS_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
struct MacroWorld;
uint8_t qlcg_cave_deposit_mask(const struct MacroWorld *w,uint32_t cave_id,uint8_t key,float anchor_x,float anchor_z);
bool qlcg_cave_deposit_take_element(struct MacroWorld *w,uint32_t cave_id,uint8_t key,
                                   float anchor_x,float anchor_z,unsigned element);
bool qlcg_cave_deposit_spent(const struct MacroWorld *w,uint32_t cave_id,uint8_t segment,float x,float z);
bool qlcg_cave_deposit_take(struct MacroWorld *w,uint32_t cave_id,uint8_t segment,float x,float z);
bool qlcg_cave_deposits_write(FILE *file,const struct MacroWorld *w);
bool qlcg_cave_deposits_read(FILE *file,long limit,struct MacroWorld *w);
#endif
