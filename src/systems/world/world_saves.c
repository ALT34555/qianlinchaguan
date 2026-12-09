#include "systems/world/settlement/world_lot.h"
#include "systems/world/save_portable.h"
/* 五槽容器与版本检查 */
#include "systems/world/planet_macro.h"
#include "systems/world/world_internal.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/ecology/world_ice_save.h"
#include "systems/world/climate/world_precip_save.h"
#include "systems/world/hydrology/hydrology_archive.h"
#include "systems/world/astronomy/astronomy_events.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/world_infinite.h"
#include "core/text_util.h"
#include "core/math_util.h"
#include "core/i18n.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stddef.h>

_Static_assert(sizeof(SaveContainerHeader) == 112, "container header");
_Static_assert(offsetof(WorldCreatorOptions, world_name) == 0, "options name first");

/* 文件名禁用字符替换 */
static void sanitize_id_part(char *s) {
    for (char *p = s; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 || strchr("<>:\"/\\|?*", (int)c)) *p = '_';
    }
}

/* save_{名}_{尾}，世界名截断 */
static void build_save_id(char *id, size_t cap, const char *name, const char *tail) {
    size_t fixed = 5 + 1 + strlen(tail);
    size_t room = cap > fixed + 1 ? cap - fixed - 1 : 0;
    char safe[256];
    if (!name || !*name) name = "world";
    qlcg_u8_copy(safe, room + 1 < sizeof(safe) ? room + 1 : sizeof(safe), name);
    sanitize_id_part(safe);
    snprintf(id, cap, "save_%s_%s", safe, tail);
}

/* 新文件名占用判定 */
static bool save_id_exists(const char *id) {
    char path[1024];
    int n = snprintf(path, sizeof(path), "userdata/saves/%s.sav", id);
    return n < 0 || n >= sizeof(path) || qlcg_platform_exists(path);
}

/* 新建 id：同秒冲突追加序号 */
static void make_file_id(char *id, size_t cap, const char *name, uint32_t seed) {
    QlLocalTime st;
    qlcg_platform_local_time(&st);
    char suffix[40];
    snprintf(suffix, sizeof(suffix), "%02d%02d%02d_%u", st.hour, st.minute, st.second, seed);
    char base[64];
    build_save_id(base, sizeof(base), name, suffix);
    qlcg_u8_copy(id, cap < sizeof(base) ? cap : sizeof(base), base);
    char prefix[49];
    qlcg_u8_copy(prefix,sizeof(prefix),base);
    for (int n = 2; n < 100 && save_id_exists(id); n++)
        snprintf(id, cap, "%s_%d", prefix, n);
}

/* 磁盘头布局版本对应的字节数 */
static bool read_save_header_at(FILE *file, long base, SaveSlotInfo *slot) {
    return file && slot && base >= 0 && !fseek(file,base,SEEK_SET) &&
        qlcg_portable_header_read(file,slot,qlcg_file_size(file));
}

static bool write_save_header(FILE *file, const SaveSlotInfo *slot) {
    return qlcg_portable_header_write(file,slot);
}



/* 各类世界记录受槽尾约束 */
static bool save_tail_valid(FILE *file, const SaveSlotInfo *slot, long base, long end) {
    return !fseek(file,base+qlcg_portable_header_size(),SEEK_SET) &&
        qlcg_portable_body_read(file,NULL,&slot->opt,slot->delta_count,end);
}

/* 容器头读取：魔数与尺寸校验 */
enum { PORTABLE_DIRECTORY_BYTES=24+112+3*242 };
static bool container_fields(FILE *fp, SaveContainerHeader *h, bool reading) {
    QlCodec io=qlcg_codec(fp,reading,112);
    qlcg_io_bytes(&io,h->magic,4);
    h->version=(uint32_t)qlcg_io_uint(&io,h->version,4);
    h->slot_count=(uint32_t)qlcg_io_uint(&io,h->slot_count,4);
    h->header_bytes=(uint32_t)qlcg_io_uint(&io,h->header_bytes,4);
    for(int i=0;i<5;i++) h->offset[i]=qlcg_io_uint(&io,h->offset[i],8);
    for(int i=0;i<5;i++) h->size[i]=qlcg_io_uint(&io,h->size[i],8);
    qlcg_io_bytes(&io,h->present,5); qlcg_io_bytes(&io,h->kind,5); qlcg_io_bytes(&io,h->reserved,6);
    return io.ok;
}
static bool container_read_header(FILE *fp, SaveContainerHeader *h) {
    long end;
    if(!fp || !h || fseek(fp,0,SEEK_SET)) return false;
    memset(h,0,sizeof(*h));
    return qlcg_section_open(fp,"QPK4",qlcg_file_size(fp),&end) &&
        end==PORTABLE_DIRECTORY_BYTES && container_fields(fp,h,true) &&
        !memcmp(h->magic,QLCG_SAVE_PACK_MAGIC,4) && h->version==QLCG_SAVE_PACK_VERSION &&
        h->slot_count==QLCG_SAVE_SLOT_COUNT && h->header_bytes==PORTABLE_DIRECTORY_BYTES;
}

static bool container_finish(FILE *fp, SaveContainerHeader *h) {
    long end=ftell(fp);
    if(end<PORTABLE_DIRECTORY_BYTES || fseek(fp,0,SEEK_SET) || qlcg_section_begin(fp,"QPK4")!=0 || !container_fields(fp,h,false) ||
       fseek(fp,PORTABLE_DIRECTORY_BYTES,SEEK_SET) || !qlcg_section_finish(fp,0)) return false;
    return fseek(fp,end,SEEK_SET)==0;
}

/* 单槽边界与槽号校验 */
static bool container_slot_ok(const SaveContainerHeader *h, int i, long bytes) {
    if (!h->present[i] || h->kind[i] != (uint8_t)i) return false;
    if (h->offset[i] < h->header_bytes) return false;
    if (h->present[i]!=1 || h->size[i] < (uint64_t)qlcg_portable_header_size()) return false;
    if (h->offset[i] > (uint64_t)bytes) return false;
    if (h->size[i] > (uint64_t)bytes - h->offset[i]) return false;
    for(int j=0;j<5;j++) if(j!=i && h->present[j]) {
        if(h->offset[j]>(uint64_t)bytes || h->size[j]>(uint64_t)bytes-h->offset[j]) return false;
        if(h->offset[j]<h->offset[i]+h->size[i] && h->offset[i]<h->offset[j]+h->size[j]) return false;
    }
    return true;
}

typedef char ManualSlotNames[SAVE_SLOT_MANUAL_3][QLCG_SAVE_SLOT_NAME_BYTES];

static bool container_read_names(FILE *fp, ManualSlotNames names) {
    if(fseek(fp,24+112,SEEK_SET)) return false;
    QlCodec io=qlcg_codec(fp,true,3*242);
    for(int i=0;i<3;i++) qlcg_io_string(&io,names[i],240);
    return io.ok;
}

static bool container_write_start(FILE *fp, SaveContainerHeader *h, const SaveSlotMeta *slots) {
    memset(h, 0, sizeof(*h));
    memcpy(h->magic, QLCG_SAVE_PACK_MAGIC, 4);
    h->version = QLCG_SAVE_PACK_VERSION;
    h->slot_count = QLCG_SAVE_SLOT_COUNT;
    h->header_bytes = PORTABLE_DIRECTORY_BYTES;

    ManualSlotNames names = {0};
    for (int i = SAVE_SLOT_MANUAL_1; i <= SAVE_SLOT_MANUAL_3; i++) {
        if (!slots[i].name[0]) continue;
        qlcg_u8_copy(names[i - SAVE_SLOT_MANUAL_1], sizeof(names[0]), slots[i].name);
    }
    if(qlcg_section_begin(fp,"QPK4")!=0 || !container_fields(fp,h,false)) return false;
    QlCodec io=qlcg_codec(fp,false,3*242);
    for(int i=0;i<3;i++) qlcg_io_string(&io,names[i],240);
    return io.ok;
}

static void default_manual_name(char *buf, size_t cap, const SaveSlotInfo *info) {
    const char *world_name = info->opt.world_name[0] ? info->opt.world_name : info->world_name;
    int hour, minute;
    if (sscanf(info->saved_at_str, "%*4d-%*2d-%*2d %2d:%2d", &hour, &minute) == 2 &&
        hour >= 0 && hour < 24 && minute >= 0 && minute < 60) {
        snprintf(buf, cap, "%s_%02d%02d", world_name, hour, minute);
    } else {
        qlcg_u8_copy(buf, cap, world_name);
    }
}

static void slot_meta_fill(SaveSlotMeta *m, const SaveSlotInfo *info,
                           int kind, long offset, long size) {
    memset(m, 0, sizeof(*m));
    m->present = true;
    m->kind = (uint8_t)kind;
    m->offset = offset;
    m->size = size;
    m->disk_version = info->disk_version;
    m->year = info->year;
    m->month = info->month;
    m->day = info->day;
    qlcg_u8_copy(m->saved_at_str, sizeof(m->saved_at_str), info->saved_at_str);
    if (kind >= SAVE_SLOT_MANUAL_1 && kind <= SAVE_SLOT_MANUAL_3)
        default_manual_name(m->default_name, sizeof(m->default_name), info);
    m->unix_ms = info->unix_ms;
    m->delta_count = info->delta_count;
}

static bool slot_meta_newer(const SaveSlotMeta *a, const SaveSlotMeta *b) {
    int c = strcmp(a->saved_at_str, b->saved_at_str);
    if (c) return c > 0;
    return a->unix_ms > b->unix_ms;
}

static bool replaceable_slot(FILE *fp,const SaveContainerHeader *h,int slot) {
    if (fseek(fp,(long)h->offset[slot],SEEK_SET)) return false;
    char tag[4];
    QlCodec io=qlcg_codec(fp,true,QLCG_SECTION_HEADER);
    qlcg_io_bytes(&io,tag,sizeof(tag));
    uint32_t version=(uint32_t)qlcg_io_uint(&io,0,4);
    if(!io.ok || !qlcg_save_version_supported(version)) return false;
    if(!memcmp(tag,"QSV4",4)) return true;
    uint64_t size=qlcg_io_uint(&io,0,8);
    uint32_t crc=(uint32_t)qlcg_io_uint(&io,0,4);
    uint64_t reserved=qlcg_io_uint(&io,0,4);
    if(!io.ok || reserved || size!=(uint64_t)(qlcg_portable_header_size()-QLCG_SECTION_HEADER) ||
       size>h->size[slot]-QLCG_SECTION_HEADER) return false;
    uint8_t *data=malloc((size_t)size);
    if(!data) return false;
    bool ok=fread(data,1,(size_t)size,fp)==size && qlcg_crc32(0,data,(size_t)size)==crc;
    free(data);
    return ok;
}

/* 读取存档目录 */
static bool catalog_load_except(FILE *fp, long bytes, SaveFileInfo *file, int target) {
    memset(file, 0, sizeof(*file));
    SaveContainerHeader h;
    if(!container_read_header(fp,&h)) return false;
    int newest = -1;
    SaveSlotInfo newest_info;
    memset(&newest_info, 0, sizeof(newest_info));
    {
        ManualSlotNames names = {0};
        bool named = container_read_names(fp, names);
        if(!named) return false;
        for (int i = 0; i < QLCG_SAVE_SLOT_COUNT; i++) {
            if (!h.present[i]) continue;
            if (!container_slot_ok(&h, i, bytes)) return false;
            if (i==target) {
                if (!replaceable_slot(fp,&h,i)) return false;
                if (i>=SAVE_SLOT_MANUAL_1 && i<=SAVE_SLOT_MANUAL_3 &&
                    memchr(names[i-SAVE_SLOT_MANUAL_1],'\0',sizeof(names[0])))
                    qlcg_u8_copy(file->slots[i].name,sizeof(file->slots[i].name),names[i-SAVE_SLOT_MANUAL_1]);
                continue;
            }
            SaveSlotInfo info;
            if (h.size[i] < QLCG_SECTION_HEADER || !read_save_header_at(fp, (long)h.offset[i], &info))
                return false;
            if (info.delta_count < 0 || info.delta_count > MAX_MACRO_DELTAS) continue;
            slot_meta_fill(&file->slots[i], &info, i, (long)h.offset[i], (long)h.size[i]);
            if (named && i >= SAVE_SLOT_MANUAL_1 && i <= SAVE_SLOT_MANUAL_3) {
                const char *name = names[i - SAVE_SLOT_MANUAL_1];
                if (memchr(name, '\0', sizeof(names[0])))
                    qlcg_u8_copy(file->slots[i].name, sizeof(file->slots[i].name), name);
            }
            if (newest < 0 || slot_meta_newer(&file->slots[i], &file->slots[newest])) {
                newest = i;
                newest_info = info;
            }
        }
        file->container = true;
    }
    if (newest < 0) return target>=0 && h.present[target];
    file->newest_slot = newest;
    int present = 0;
    for (int i = 0; i < QLCG_SAVE_SLOT_COUNT; i++) if (file->slots[i].present) present++;
    file->present_count = present;

    qlcg_u8_copy(file->world_name, sizeof(file->world_name), newest_info.world_name);
    file->seed = newest_info.seed;
    file->play_mode = newest_info.play_mode;
    file->calendar_mode = newest_info.calendar_mode;
    file->macro_size_idx = newest_info.opt.macro_size_idx;
    file->chunks_per_cell = newest_info.opt.chunks_per_cell;
    qlcg_u8_copy(file->saved_at_str, sizeof(file->saved_at_str), newest_info.saved_at_str);
    file->unix_ms = newest_info.unix_ms;
    file->valid = true;
    return true;
}

static bool catalog_load(FILE *fp, long bytes, SaveFileInfo *file) {
    return catalog_load_except(fp,bytes,file,-1);
}

/* 存档按保存时间倒序，files[0] 即最新 */
static int file_saved_desc(const void *a, const void *b) {
    const SaveFileInfo *x = (const SaveFileInfo *)a;
    const SaveFileInfo *y = (const SaveFileInfo *)b;
    int c = strcmp(y->saved_at_str, x->saved_at_str);
    return c ? c : strcmp(y->id, x->id);
}

/* 扫描 userdata/saves 下的存档文件 */
int qlcg_saves_scan(SaveFileInfo *out_files, int max_files) {
    if (!out_files || max_files <= 0) return 0;
    QlDirectoryEntry e;
    QlDirectory *dir = qlcg_platform_dir_open("userdata/saves");
    int count = 0, oldest = 0;
    while (qlcg_platform_dir_next(dir, &e)) {
        size_t len = strlen(e.name);
        if (e.directory || len <= 4 || qlcg_stricmp(e.name + len - 4, ".sav")) continue;
        char path[2048];
        snprintf(path, sizeof(path), "userdata/saves/%s", e.name);
        FILE *fp = qlcg_platform_fopen(path, "rb");
        if (!fp) continue;
        long bytes = qlcg_file_size(fp);
        SaveFileInfo info;
        if (bytes > 0 && catalog_load(fp, bytes, &info)) {
            qlcg_u8_copy(info.file_path, sizeof(info.file_path), path);
            char base[1024];
            snprintf(base, sizeof(base), "%s", e.name);
            size_t n = strlen(base);
            if (n > 4 && qlcg_stricmp(base + n - 4, ".sav") == 0) base[n - 4] = '\0';
            qlcg_u8_copy(info.id, sizeof(info.id), base);
            if (count < max_files) {
                if (!count || file_saved_desc(&info, &out_files[oldest]) > 0) oldest = count;
                out_files[count++] = info;
            } else if (file_saved_desc(&info, &out_files[oldest]) < 0) {
                out_files[oldest] = info;
                for (int i = 0; i < count; i++)
                    if (file_saved_desc(&out_files[i], &out_files[oldest]) > 0) oldest = i;
            }
        }
        fclose(fp);
    }
    qlcg_platform_dir_close(dir);
    /* 文件名序与时间无关，统一按保存时间倒序 */
    if (count > 1) qsort(out_files, (size_t)count, sizeof(SaveFileInfo), file_saved_desc);
    return count;
}

/* 读指定槽的完整头与文件内偏移 */
bool qlcg_saves_load_slot(const SaveFileInfo *file, int slot, SaveSlotInfo *out,
                          long *out_offset, long *out_size) {
    if (!file || !file->valid || !out) return false;
    if (slot < 0 || slot >= QLCG_SAVE_SLOT_COUNT) return false;
    if (!file->slots[slot].present || !qlcg_save_version_supported(file->slots[slot].disk_version) ||
        file->slots[slot].size < qlcg_portable_header_size()) return false;
    FILE *fp = qlcg_platform_fopen(file->file_path, "rb");
    if (!fp) return false;
    bool ok = read_save_header_at(fp, file->slots[slot].offset, out);
    if(ok) ok=save_tail_valid(fp,out,file->slots[slot].offset,file->slots[slot].offset+file->slots[slot].size);
    fclose(fp);
    if (!ok) return false;
    qlcg_u8_copy(out->file_path, sizeof(out->file_path), file->file_path);
    qlcg_u8_copy(out->id, sizeof(out->id), file->id);
    if (out_offset) *out_offset = file->slots[slot].offset;
    if (out_size) *out_size = file->slots[slot].size;
    return true;
}

/* 手动槽默认：空槽优先，满则最早 */
static int pick_manual_slot(const SaveFileInfo *file) {
    if (!file || !file->valid) return SAVE_SLOT_MANUAL_1;
    for (int i = SAVE_SLOT_MANUAL_1; i <= SAVE_SLOT_MANUAL_3; i++)
        if (!file->slots[i].present) return i;
    int best = SAVE_SLOT_MANUAL_1;
    for (int i = SAVE_SLOT_MANUAL_2; i <= SAVE_SLOT_MANUAL_3; i++)
        if (strcmp(file->slots[i].saved_at_str, file->slots[best].saved_at_str) < 0) best = i;
    return best;
}

static bool copy_slot(FILE *in,const SaveSlotMeta *meta,FILE *out,QlcgSaveShares *shares) {
    long head=qlcg_portable_header_size();
    return head>=QLCG_SECTION_HEADER && head<=meta->size &&
        qlcg_file_copy_range(in,meta->offset,head,out) &&
        qlcg_portable_body_copy(in,meta->offset+meta->size,out,shares);
}

/* 写入后校验容器与目标槽尾段 */
static bool verify_container(const char *path, int target) {
    FILE *fp = qlcg_platform_fopen(path, "rb");
    if (!fp) return false;
    long bytes = qlcg_file_size(fp);
    SaveContainerHeader h;
    bool ok = bytes > 0 && container_read_header(fp, &h);
    ManualSlotNames names;
    if (ok) ok = container_read_names(fp, names);
    int present = 0;
    for (int i = 0; ok && i < QLCG_SAVE_SLOT_COUNT; i++) {
        if (!h.present[i]) continue;
        if (!container_slot_ok(&h, i, bytes)) { ok = false; break; }
        SaveSlotInfo info;
        if (!read_save_header_at(fp, (long)h.offset[i], &info)) { ok = false; break; }
        present++;
        if ((target < 0 || i == target) &&
            !save_tail_valid(fp, &info, (long)h.offset[i],
                             (long)h.offset[i] + (long)h.size[i])) {
            ok = false;
        }
    }
    fclose(fp);
    return ok && present > 0;
}

bool qlcg_saves_verify_file(const char *path) { return verify_container(path,-1); }

bool qlcg_saves_import_file(const char *source, char *out_path, size_t capacity) {
    FILE *in=qlcg_platform_fopen(source,"rb"); if(!in) return false;
    long bytes=qlcg_file_size(in); fclose(in); if(bytes<=0) return false;
    qlcg_platform_mkdir("userdata"); qlcg_platform_mkdir("userdata/saves");
    char path[260],temporary[280]; QlLocalTime time; qlcg_platform_local_time(&time);
    bool available=false;
    for(int i=0;i<100;i++) {
        snprintf(path,sizeof(path),"userdata/saves/import_%04d%02d%02d_%02d%02d%02d_%d.sav",time.year,time.month,time.day,time.hour,time.minute,time.second,i);
        snprintf(temporary,sizeof(temporary),"%s.new",path);
        if(!qlcg_platform_exists(path) && !qlcg_platform_exists(temporary)) { available=true; break; }
    }
    if(!available || !out_path || strlen(path)>=capacity || !qlcg_platform_copy(source,temporary)) return false;
    bool ok=verify_container(temporary,-1);
    if(ok) { FILE *fp=qlcg_platform_fopen(temporary,"r+b"); ok=fp && qlcg_platform_sync(fp); if(fp) fclose(fp); }
    if(ok) ok=qlcg_platform_replace(temporary,path)==0;
    if(!ok) qlcg_platform_remove(temporary); else qlcg_u8_copy(out_path,capacity,path);
    return ok;
}

/* 填槽头：世界状态与视点 */
static void fill_slot_info(SaveSlotInfo *slot, const MacroWorld *w, const CalendarClock *clk,
                           const AtlasDisplayState *atlas_st, float px, float py, float pz,
                           float yaw, float pitch, bool flying, bool menu_auto_pause,
                           const char *id, const char *path, const char *name) {
    memset(slot, 0, sizeof(*slot));
    slot->valid = true;

    slot->disk_version = QLCG_SAVE_VERSION;
    qlcg_u8_copy(slot->world_name, sizeof(slot->world_name), name);
    qlcg_u8_copy(slot->ren_ming, sizeof(slot->ren_ming), w->opt.ren_ming);
    slot->main_color    = w->opt.faction_main_color;
    slot->play_mode     = w->opt.play_mode;
    slot->seed          = w->opt.seed;
    slot->calendar_mode = clk->mode;
    slot->unix_ms       = clk->unix_ms;

    CalendarSnapshot snap;
    qlcg_calendar_snapshot(clk, 480, &snap);
    if (clk->mode == CALENDAR_YUAN) {
        slot->year = snap.yuan.year; slot->month = snap.yuan.month; slot->day = snap.yuan.day;
    } else {
        slot->year = snap.gregorian.year; slot->month = snap.gregorian.month; slot->day = snap.gregorian.day;
    }

    QlLocalTime st;
    qlcg_platform_local_time(&st);
    snprintf(slot->saved_at_str, sizeof(slot->saved_at_str), "%04d-%02d-%02d %02d:%02d:%02d",
             st.year, st.month, st.day, st.hour, st.minute, st.second);

    qlcg_u8_copy(slot->id, sizeof(slot->id), id);
    qlcg_u8_copy(slot->file_path, sizeof(slot->file_path), path);
    slot->player_x = px; slot->player_y = py; slot->player_z = pz;
    slot->player_yaw = yaw; slot->player_pitch = pitch;
    slot->flying = flying;
    slot->spirit_walk = w->spirit_walk;
    slot->opt = w->opt;
    slot->opt.calendar_mode = slot->calendar_mode;
    qlcg_init_atlas_display(&slot->atlas_display);
    if (atlas_st) slot->atlas_display = *atlas_st;
    qlcg_normalize_atlas_display(&slot->atlas_display);
    /* 玄虚：生存模式强制回填创建值，悠游保存当前设置 */
    if (w->opt.play_mode == PLAY_MODE_SURVIVAL) {
        slot->mystery_time_speed     = w->opt.creation_time_speed;
        slot->mystery_menu_auto_pause = false;
    } else {
        slot->mystery_time_speed     = clk ? clk->time_speed : w->opt.creation_time_speed;
        slot->mystery_menu_auto_pause = menu_auto_pause;
    }
    slot->delta_count = w->delta_count;
}

/* 保存到指定槽；file_id 空则新建文件 */
bool qlcg_saves_write_slot_named(MacroWorld *w, const CalendarClock *clk,
                           const AtlasDisplayState *atlas_st,
                           float px, float py, float pz, float yaw, float pitch, bool flying,
                           bool menu_auto_pause,
                           const char *file_id, const char *save_name, int slot_kind, const char *slot_name,
                           char *out_id, size_t id_cap, int *out_slot,
                           char *out_msg, size_t msg_cap) {
    if (!w || !out_msg || msg_cap == 0) return false;
    out_msg[0] = '\0';
    qlcg_platform_mkdir("userdata");
    qlcg_platform_mkdir("userdata/saves");

    char id[64];
    char path[300];
    const char *name = (save_name && *save_name) ? save_name : w->opt.world_name;
    if (!file_id || !*file_id) {
        make_file_id(id, sizeof(id), name, w->opt.seed);
    } else {
        if (strchr(file_id, '/') || strchr(file_id, '\\') || strlen(file_id) >= sizeof(id)) {
            snprintf(out_msg, msg_cap, "%s", tr("saves.err.container"));
            return false;
        }
        qlcg_u8_copy(id, sizeof(id), file_id);
    }
    snprintf(path, sizeof(path), "userdata/saves/%s.sav", id);

    if (clk) qlcg_terrain_edit_clock_all(w,clk->unix_ms);
    SaveSlotInfo slot;
    fill_slot_info(&slot, w, clk, atlas_st, px, py, pz, yaw, pitch, flying,
                   menu_auto_pause, id, path, name);

    int target = slot_kind;
    if (target != SAVE_SLOT_MANUAL_ANY && (target < 0 || target >= QLCG_SAVE_SLOT_COUNT))
        target = SAVE_SLOT_MANUAL_1;
    FILE *old = qlcg_platform_fopen(path, "rb");
    SaveFileInfo old_cat;
    memset(&old_cat, 0, sizeof(old_cat));
    if (old) {
        long bytes = qlcg_file_size(old);
        bool old_ok = bytes > 0 && catalog_load_except(old,bytes,&old_cat,target);
        for (int i = 0; old_ok && i < QLCG_SAVE_SLOT_COUNT; i++) {
            if (i==target || !old_cat.slots[i].present) continue;
            SaveSlotInfo check_info;
            old_ok = qlcg_save_version_supported(old_cat.slots[i].disk_version) &&
                     read_save_header_at(old, old_cat.slots[i].offset, &check_info) &&
                     save_tail_valid(old, &check_info, old_cat.slots[i].offset,
                                     old_cat.slots[i].offset + old_cat.slots[i].size);
        }
        if (!old_ok) {
            fclose(old);
            snprintf(out_msg, msg_cap, "%s", tr("saves.err.container"));
            return false;
        }
    }

    if (target == SAVE_SLOT_MANUAL_ANY) target = pick_manual_slot(old ? &old_cat : NULL);
    if (slot_name && target >= SAVE_SLOT_MANUAL_1 && target <= SAVE_SLOT_MANUAL_3)
        qlcg_u8_copy(old_cat.slots[target].name, sizeof(old_cat.slots[target].name), slot_name);

    char tmp_path[sizeof(path) + sizeof(".new")];
    snprintf(tmp_path, sizeof(tmp_path), "%s.new", path);
    FILE *fp = qlcg_platform_fopen(tmp_path, "w+b");
    if (!fp) {
        if (old) fclose(old);
        snprintf(out_msg, msg_cap, "%s", tr("saves.err.noDir"));
        return false;
    }
    SaveContainerHeader h;
    QlcgSaveShares shares={0};
    bool ok = container_write_start(fp, &h, old_cat.slots);
    for (int i = 0; ok && i < QLCG_SAVE_SLOT_COUNT; i++) {
        long off = ftell(fp);
        if (off < 0) { ok = false; break; }
        if (i == target) {
            h.offset[i] = (uint64_t)off;
            ok = write_save_header(fp,&slot) && qlcg_portable_body_write_shared(fp,w,&shares);
        } else if (old && old_cat.slots[i].present) {
            h.offset[i] = (uint64_t)off;
            ok = copy_slot(old,&old_cat.slots[i],fp,&shares);
        } else {
            continue;
        }
        long end=ftell(fp);
        if (end<off) ok=false;
        if (ok) h.size[i]=(uint64_t)(end-off);
        h.present[i] = 1;
        h.kind[i] = (uint8_t)i;
    }
    if (ok) ok = container_finish(fp,&h);
    if (ok) ok=qlcg_platform_sync(fp);
    if (fclose(fp) != 0) ok = false;
    if (old) fclose(old);
    if (ok) ok = verify_container(tmp_path, target);
    if (ok && qlcg_platform_replace(tmp_path, path) != 0) ok = false;
    if (!ok) {
        qlcg_platform_remove(tmp_path);
        snprintf(out_msg, msg_cap, "%s", tr("saves.err.incomplete"));
        return false;
    }

    if (out_id && id_cap) qlcg_u8_copy(out_id, id_cap, id);
    if (out_slot) *out_slot = target;
    if (target == SAVE_SLOT_QUICK)
        snprintf(out_msg, msg_cap, tr("saves.ok.quick"), slot.world_name);
    else if (target == SAVE_SLOT_AUTO)
        snprintf(out_msg, msg_cap, tr("saves.ok.auto"), slot.world_name);
    else {
        SaveSlotMeta *meta = &old_cat.slots[target];
        default_manual_name(meta->default_name, sizeof(meta->default_name), &slot);
        snprintf(out_msg, msg_cap, tr("saves.ok.manual"), target, qlcg_save_slot_display_name(meta));
    }
    return true;
}

bool qlcg_saves_write_slot(MacroWorld *w, const CalendarClock *clk,
                           const AtlasDisplayState *atlas_st,
                           float px, float py, float pz, float yaw, float pitch, bool flying,
                           bool menu_auto_pause, const char *file_id, const char *save_name,
                           int slot_kind, char *out_id, size_t id_cap, int *out_slot,
                           char *out_msg, size_t msg_cap) {
    return qlcg_saves_write_slot_named(w, clk, atlas_st, px, py, pz, yaw, pitch, flying,
                                      menu_auto_pause, file_id, save_name, slot_kind, NULL,
                                      out_id, id_cap, out_slot, out_msg, msg_cap);
}

bool qlcg_saves_restore_deltas(MacroWorld *w, const SaveSlotInfo *slot, long offset, long size) {
    if (!w || !slot || !qlcg_save_version_supported(slot->disk_version) || offset<0 || size<=0 ||
        offset>QLCG_FILE_LIMIT-size) return false;
    FILE *fp=qlcg_platform_fopen(slot->file_path,"rb"); if(!fp) return false;
    bool ok=!fseek(fp,offset+qlcg_portable_header_size(),SEEK_SET) &&
        qlcg_portable_body_read(fp,w,&slot->opt,slot->delta_count,offset+size);
    fclose(fp);
    if (ok) qlcg_terrain_edit_clock_all(w,slot->unix_ms);
    return ok;
}

/* 先读河线，再生成基础世界 */
bool qlcg_saves_read_rivers(MacroWorld *w,const SaveSlotInfo *slot,long offset,long size) {
    if(!w || !slot || !qlcg_save_version_supported(slot->disk_version) || offset<0 || size<=0 ||
       offset>QLCG_FILE_LIMIT-size) return false;
    FILE *fp=qlcg_platform_fopen(slot->file_path,"rb"); if(!fp) return false;
    bool ok=!fseek(fp,offset+qlcg_portable_header_size(),SEEK_SET) && qlcg_portable_rivers(fp,w,offset+size);
    fclose(fp);
    return ok;
}

/* 改名时保留各槽内容 */
static bool rename_save(const char *file_path, int target, const char *new_name,
                        char *out_msg, size_t msg_cap) {
    if (out_msg && msg_cap) out_msg[0] = '\0';
    if (!file_path || !new_name || (target < 0 && !*new_name)) {
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.nameRequired"));
        return false;
    }
    FILE *fp = qlcg_platform_fopen(file_path, "rb");
    if (!fp) {
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.renameFailed"));
        return false;
    }
    long bytes = qlcg_file_size(fp);
    SaveFileInfo cat;
    if (bytes <= 0 || !catalog_load(fp, bytes, &cat)) {
        fclose(fp);
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.renameFailed"));
        return false;
    }
    if (target >= 0 && !cat.slots[target].present) {
        fclose(fp);
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.renameFailed"));
        return false;
    }

    char tmp_path[320];
    snprintf(tmp_path, sizeof(tmp_path), "%s.new", file_path);

    FILE *out = qlcg_platform_fopen(tmp_path, "w+b");
    if (!out) { fclose(fp); return false; }
    if (target >= 0)
        qlcg_u8_copy(cat.slots[target].name, sizeof(cat.slots[target].name), new_name);
    SaveContainerHeader h;
    bool ok = container_write_start(out, &h, cat.slots) &&
              qlcg_file_copy_range(fp,PORTABLE_DIRECTORY_BYTES,bytes-PORTABLE_DIRECTORY_BYTES,out);
    for (int i = 0; ok && i < QLCG_SAVE_SLOT_COUNT; i++) {
        const SaveSlotMeta *meta = &cat.slots[i];
        if (!meta->present) continue;
        if (target < 0) {
            SaveSlotInfo info;
            if (!read_save_header_at(fp,meta->offset,&info)) {ok=false;break;}
            qlcg_u8_copy(info.world_name,sizeof(info.world_name),new_name);
            qlcg_u8_copy(info.opt.world_name,sizeof(info.opt.world_name),new_name);
            ok=!fseek(out,meta->offset,SEEK_SET) && write_save_header(out,&info) &&
               ftell(out)==meta->offset+qlcg_portable_header_size();
        }
        h.offset[i] = (uint64_t)meta->offset;
        h.size[i] = (uint64_t)meta->size;
        h.present[i] = 1;
        h.kind[i] = (uint8_t)i;
    }
    if (ok) ok=!fseek(out,bytes,SEEK_SET);
    if (ok) ok = container_finish(out,&h);
    if (ok) ok=qlcg_platform_sync(out);
    if (fclose(out) != 0) ok = false;
    fclose(fp);
    if (ok) ok = verify_container(tmp_path, -1);
    if (!ok || qlcg_platform_replace(tmp_path, file_path) != 0) {
        qlcg_platform_remove(tmp_path);
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.renameFailed"));
        return false;
    }
    if (out_msg) {
        if (target < 0) snprintf(out_msg, msg_cap, tr("saves.renamed"), new_name);
        else snprintf(out_msg, msg_cap, "%s", tr("saves.slotRenamed"));
    }
    return true;
}

bool qlcg_saves_rename(const char *file_path, const char *new_name,
                       char *out_msg, size_t msg_cap) {
    return rename_save(file_path, -1, new_name, out_msg, msg_cap);
}

bool qlcg_saves_rename_slot(const char *file_path, int slot, const char *name,
                           char *out_msg, size_t msg_cap) {
    if (slot < SAVE_SLOT_MANUAL_1 || slot > SAVE_SLOT_MANUAL_3) {
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.renameFailed"));
        return false;
    }
    return rename_save(file_path, slot, name, out_msg, msg_cap);
}

/* 将所选槽复制为单槽悠游存档 */
bool qlcg_saves_copy_to_leisure(const SaveFileInfo *file, int slot,
                                char *out_msg, size_t msg_cap) {
    if (!file || !file->valid) return false;
    if (slot < 0 || slot >= QLCG_SAVE_SLOT_COUNT) slot = file->newest_slot;
    if (!file->slots[slot].present) {
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.err.deltaRead"));
        return false;
    }
    FILE *in = qlcg_platform_fopen(file->file_path, "rb");
    if (!in) {
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.err.deltaRead"));
        return false;
    }
    long off = file->slots[slot].offset;
    long size = file->slots[slot].size;
    SaveSlotInfo copy;
    if (!read_save_header_at(in, off, &copy) || !save_tail_valid(in, &copy, off, off + size)) {
        fclose(in);
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.err.deltaRead"));
        return false;
    }
    copy.play_mode = PLAY_MODE_LEISURE;
    copy.opt.play_mode = PLAY_MODE_LEISURE;
    const char *sfx = tr("saves.copySuffix");
    char nm[240];
    size_t keep = sizeof(nm) - 1;
    if (strlen(sfx) < keep) keep -= strlen(sfx);
    qlcg_u8_copy(nm, keep + 1, copy.world_name);
    strncat(nm, sfx, sizeof(nm) - strlen(nm) - 1);
    qlcg_u8_copy(copy.world_name, sizeof(copy.world_name), nm);
    qlcg_u8_copy(copy.opt.world_name, sizeof(copy.opt.world_name), nm);

    char id[64],prefix[49];
    qlcg_u8_copy(prefix,sizeof(prefix),file->id);
    snprintf(id, sizeof(id), "%s_leisure", prefix);
    qlcg_u8_copy(prefix,41,file->id);
    for (int n = 2; n < 100 && save_id_exists(id); n++)
        snprintf(id, sizeof(id), "%s_leisure_%d", prefix, n);
    char path[300];
    snprintf(path, sizeof(path), "userdata/saves/%s.sav", id);
    qlcg_u8_copy(copy.id, sizeof(copy.id), id);
    qlcg_u8_copy(copy.file_path, sizeof(copy.file_path), path);

    char tmp_path[320];
    snprintf(tmp_path, sizeof(tmp_path), "%s.new", path);
    FILE *out = qlcg_platform_fopen(tmp_path, "w+b");
    if (!out) {
        fclose(in);
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.err.convert"));
        return false;
    }
    SaveContainerHeader h;
    SaveSlotMeta slots[QLCG_SAVE_SLOT_COUNT] = {0};
    qlcg_u8_copy(slots[SAVE_SLOT_MANUAL_1].name, sizeof(slots[SAVE_SLOT_MANUAL_1].name),
               file->slots[slot].name);
    bool ok = container_write_start(out, &h, slots);
    long slot_off = ftell(out);
    ok = ok && slot_off >= 0 && write_save_header(out,&copy) &&
         !fseek(in,off+qlcg_portable_header_size(),SEEK_SET) && qlcg_portable_body_copy(in,off+size,out,NULL);
    long slot_end = ftell(out);
    if (ok && slot_end < slot_off) ok = false;
    if (ok) {
        h.offset[SAVE_SLOT_MANUAL_1] = (uint64_t)slot_off;
        h.size[SAVE_SLOT_MANUAL_1] = (uint64_t)(slot_end - slot_off);
        h.present[SAVE_SLOT_MANUAL_1] = 1;
        h.kind[SAVE_SLOT_MANUAL_1] = SAVE_SLOT_MANUAL_1;
        ok = container_finish(out,&h);
    }
    if (ok) ok=qlcg_platform_sync(out);
    if (fclose(out) != 0) ok = false;
    fclose(in);
    if (!ok) {
        qlcg_platform_remove(tmp_path);
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.err.convertWrite"));
        return false;
    }
    if (!verify_container(tmp_path,-1) || qlcg_platform_replace(tmp_path, path) != 0) {
        qlcg_platform_remove(tmp_path);
        if (out_msg) snprintf(out_msg, msg_cap, "%s", tr("saves.err.convert"));
        return false;
    }
    if (out_msg) snprintf(out_msg, msg_cap, tr("saves.ok.copied"), copy.world_name);
    return true;
}
