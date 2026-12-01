enum {
    RECIPE_FOOTER=16, RECIPE_ROW=20, RECIPE_CACHE=4, RECIPE_INSTANCE_WORDS=23,
    RECIPE_SOURCE_COUNT=128, RECIPE_SOURCE_BYTES=8*1024*1024,
    RECIPE_PAGE_CACHE=8, RECIPE_PAGE_BYTES=32*1024, RECIPE_PAGE_MEMBERS=32
};
_Static_assert(sizeof(float)==sizeof(uint32_t),"binary32 vertices");

typedef struct { unsigned offset,payload,stored,decoded,crc; } RecipeRow;
typedef struct { unsigned dict_start,dict_size,dict_count; RecipeRow row; PackStamp stamp; bool stamped; } RecipeLocation;
typedef struct {
    PackStamp stamp;
    RecipeLocation location;
    unsigned count;
    RecipeRow *rows;
} RecipeIndex;
typedef struct { PackStamp stamp; RecipeRow row; uint8_t *data; } RecipePage;

static RecipeIndex recipe_indices[RECIPE_CACHE];
static RecipePage recipe_pages[RECIPE_PAGE_CACHE];
static unsigned recipe_next;
static unsigned recipe_page_next;
static void clear_recipe_sources(void);

static void clear_recipe_index(void) {
    for(unsigned i=0;i<RECIPE_CACHE;i++) {
        free(recipe_indices[i].rows);
        recipe_indices[i]=(RecipeIndex){0};
    }
    recipe_next=0;
    for(unsigned i=0;i<RECIPE_PAGE_CACHE;i++) {
        free(recipe_pages[i].data);
        recipe_pages[i]=(RecipePage){0};
    }
    recipe_page_next=0;
    clear_recipe_sources();
}

static bool recipe_id(const uint8_t *name,unsigned length) {
    if(length<=5 || length>=QLCG_BUILDING_ITEM_ID_BYTES || memcmp(name,"item_",5)) return false;
    for(unsigned i=5;i<length;i++) {
        unsigned ch=name[i];
        if((ch<'a' || ch>'z') && (ch<'0' || ch>'9') && ch!='_') return false;
    }
    return true;
}

static bool same_recipe_page(const RecipeRow *a,const RecipeRow *b) {
    return a->payload==b->payload && a->stored==b->stored && a->decoded==b->decoded;
}

static bool load_recipe_index(FILE *file,unsigned size,RecipeIndex *index) {
    uint8_t footer[RECIPE_FOOTER],number[4];
    if(size<RECIPE_FOOTER || !read_at(file,size-RECIPE_FOOTER,footer,sizeof(footer)) ||
       memcmp(footer,"BRF1",4)) return false;
    unsigned dict_start=read_u32(footer+4),row_start=read_u32(footer+8),count=read_u32(footer+12);
    if(dict_start<HEADER_SIZE || row_start<dict_start || row_start-dict_start<4 || !count || count>MAX_ROWS ||
       (uint64_t)row_start+(uint64_t)count*RECIPE_ROW+RECIPE_FOOTER!=size ||
       !read_at(file,dict_start,number,sizeof(number))) return false;
    unsigned dict_count=read_u32(number),dict_end=dict_start+4;
    if(!dict_count || dict_count>MAX_ROWS) return false;
    for(unsigned i=0;i<dict_count;i++) {
        uint8_t length,name[QLCG_BUILDING_ITEM_ID_BYTES];
        if(dict_end>=row_start || fread(&length,1,1,file)!=1 || length>=sizeof(name) ||
           length>row_start-dict_end-1 || fread(name,1,length,file)!=length || !recipe_id(name,length))
            return false;
        dict_end+=1+length;
    }
    if(fseek(file,row_start,SEEK_SET)) return false;
    RecipeRow *rows=malloc((size_t)count*sizeof(*rows));
    if(!rows) return false;
    unsigned previous=3,payload_end=dict_end;
    for(unsigned i=0;i<count;i++) {
        uint8_t bytes[RECIPE_ROW];
        if(fread(bytes,1,sizeof(bytes),file)!=sizeof(bytes)) {free(rows);return false;}
        RecipeRow row={read_u32(bytes),read_u32(bytes+4),read_u32(bytes+8),read_u32(bytes+12),read_u32(bytes+16)};
        if(row.offset<=previous || row.offset>QLCG_FILE_LIMIT || row.payload<dict_end || row.payload>row_start ||
           !row.stored || row.stored>MAX_MESH || row.stored>row_start-row.payload ||
           (row.payload<payload_end && (!i || !same_recipe_page(&row,&rows[i-1]))) ||
           row.decoded<8 || row.decoded%4 || row.decoded>MAX_MESH) {free(rows);return false;}
        rows[i]=row;
        previous=row.offset;
        payload_end=row.payload+row.stored;
    }
    index->rows=rows;
    index->count=count;
    index->location=(RecipeLocation){.dict_start=dict_start,.dict_size=dict_end-dict_start,.dict_count=dict_count};
    return true;
}

static bool find_recipe(FILE *file,unsigned size,unsigned offset,RecipeLocation *out) {
    PackStamp stamp;
    RecipeIndex local={0},*index=&local;
    bool cacheable=pack_stamp(file,&stamp);
    if(cacheable) lock_vertex_packs();
    if(cacheable) {
        for(unsigned i=0;i<RECIPE_CACHE;i++) {
            RecipeIndex *candidate=&recipe_indices[i];
            if(candidate->rows && !memcmp(&candidate->stamp,&stamp,sizeof(stamp))) {index=candidate;break;}
        }
    }
    bool ok=index!=&local || load_recipe_index(file,size,&local);
    if(ok && cacheable && index==&local) {
        index=&recipe_indices[recipe_next++%RECIPE_CACHE];
        free(index->rows);
        *index=local;
        index->stamp=stamp;
        local.rows=NULL;
    }
    if(ok) {
        *out=index->location;
        if(cacheable) {out->stamp=stamp;out->stamped=true;}
        unsigned low=0,high=index->count;
        while(low<high) {
            unsigned mid=low+(high-low)/2;
            if(index->rows[mid].offset<offset) low=mid+1;
            else high=mid;
        }
        if(low<index->count && index->rows[low].offset==offset) out->row=index->rows[low];
    }
    if(cacheable) unlock_vertex_packs();
    free(local.rows);
    return ok;
}

static bool decode_recipe_payload(FILE *file,const RecipeLocation *recipe,uint8_t *decoded) {
    const RecipeRow *row=&recipe->row;
    bool may_cache=recipe->stamped && row->decoded<=RECIPE_PAGE_BYTES;
    if(may_cache) {
        lock_vertex_packs();
        for(unsigned i=0;i<RECIPE_PAGE_CACHE;i++) {
            const RecipePage *page=&recipe_pages[i];
            if(!page->data || !same_recipe_page(&page->row,row) ||
               memcmp(&recipe->stamp,&page->stamp,sizeof(page->stamp))) continue;
            memcpy(decoded,page->data,row->decoded);
            unlock_vertex_packs();
            return true;
        }
        unlock_vertex_packs();
    }
    uint8_t *stored=malloc(row->stored);
    bool ok=stored && read_at(file,row->payload,stored,row->stored) &&
        qlcg_inflate_raw(stored,row->stored,decoded,row->decoded);
    free(stored);
    if(ok && may_cache && !memcmp(decoded,"BPG1",4)) {
        uint8_t *copy=malloc(row->decoded);
        if(copy) {
            memcpy(copy,decoded,row->decoded);
            lock_vertex_packs();
            RecipePage *page=&recipe_pages[recipe_page_next++%RECIPE_PAGE_CACHE];
            free(page->data);
            *page=(RecipePage){recipe->stamp,*row,copy};
            unlock_vertex_packs();
        }
    }
    return ok;
}

typedef struct { const uint8_t *at,*end; } RecipeReader;

static bool select_recipe_program(const RecipeRow *row,const uint8_t *decoded,RecipeReader *out) {
    *out=(RecipeReader){decoded,decoded+row->decoded};
    if(memcmp(decoded,"BPG1",4)) return true;
    unsigned count=read_u32(decoded+4);
    if(!count || count>RECIPE_PAGE_MEMBERS || row->decoded>RECIPE_PAGE_BYTES || count>(row->decoded-8)/12)
        return false;
    const uint8_t *table=decoded+8;
    unsigned previous=3,next=8+count*12;
    for(unsigned i=0;i<count;i++) {
        const uint8_t *member=table+12*i;
        unsigned offset=read_u32(member),begin=read_u32(member+4),length=read_u32(member+8);
        if(offset<=previous || begin!=next || length<8 || length%4 || length>row->decoded-next) return false;
        previous=offset;
        next+=length;
    }
    if(next!=row->decoded) return false;
    unsigned low=0,high=count;
    while(low<high) {
        unsigned mid=low+(high-low)/2;
        if(read_u32(table+mid*12)<row->offset) low=mid+1;
        else high=mid;
    }
    const uint8_t *member=table+low*12;
    if(low==count || read_u32(member)!=row->offset) return false;
    const uint8_t *program=decoded+read_u32(member+4);
    *out=(RecipeReader){program,program+read_u32(member+8)};
    return true;
}
typedef struct {
    PackStamp stamp;
    unsigned offset,vertices,indices,bytes,refs;
    uint64_t used;
    uint8_t *mesh;
} RecipeMesh;
typedef struct {
    FILE *file;
    PackStamp stamp;
    unsigned size;
    uint8_t magic[4];
    bool stamped;
} RecipeInput;
typedef struct { const QlcgBuildingItem *item; RecipeMesh *mesh; } RecipeSource;
typedef struct { const uint8_t *name; RecipeSource source; bool owns_mesh; } RecipeItem;
typedef struct {
    RecipeSource source;
    int64_t position[9],translation[3],normal[9];
    const uint8_t *palette;
    unsigned colors;
} RecipeInstance;

static const char recipe_source_path[]="content/data/world/building_items.blm";
static RecipeMesh *recipe_sources[RECIPE_SOURCE_COUNT];
static unsigned recipe_source_size;
static uint64_t recipe_source_use;

static void release_recipe_source(RecipeMesh *mesh) {
    if(!--mesh->refs) {free(mesh->mesh);free(mesh);}
}

static void drop_recipe_source(unsigned slot) {
    RecipeMesh *mesh=recipe_sources[slot];
    if(!mesh) return;
    recipe_source_size-=mesh->bytes;
    recipe_sources[slot]=NULL;
    release_recipe_source(mesh);
}

static void clear_recipe_sources(void) {
    for(unsigned i=0;i<RECIPE_SOURCE_COUNT;i++) drop_recipe_source(i);
    recipe_source_use=0;
}

static RecipeMesh *cached_recipe_source(const PackStamp *stamp,const QlcgBuildingItem *item) {
    for(unsigned i=0;i<RECIPE_SOURCE_COUNT;i++) {
        RecipeMesh *mesh=recipe_sources[i];
        if(mesh && mesh->offset==item->offset && mesh->vertices==item->vertices && mesh->indices==item->indices &&
           !memcmp(stamp,&mesh->stamp,sizeof(*stamp))) {
            mesh->used=++recipe_source_use;
            mesh->refs++;
            return mesh;
        }
    }
    return NULL;
}

static unsigned recipe_source_slot(void) {
    unsigned pick=0;
    for(unsigned i=0;i<RECIPE_SOURCE_COUNT;i++) {
        if(!recipe_sources[i]) return i;
        if(recipe_sources[i]->used<recipe_sources[pick]->used) pick=i;
    }
    return pick;
}

static bool open_recipe_input(RecipeInput *input) {
    input->file=qlcg_platform_fopen(recipe_source_path,"rb");
    if(!input->file) return false;
    long size=qlcg_file_size(input->file);
    if(size<4 || size>QLCG_FILE_LIMIT || !read_at(input->file,0,input->magic,sizeof(input->magic)) ||
       (memcmp(input->magic,"BVP1",4) && memcmp(input->magic,"BLZ1",4) && memcmp(input->magic,"BLM1",4)))
        return false;
    input->size=(unsigned)size;
    input->stamped=pack_stamp(input->file,&input->stamp);
    return true;
}

static RecipeMesh *load_recipe_source(RecipeInput *input,const QlcgBuildingItem *item) {
    uint64_t raw_size=(uint64_t)item->vertices*12+(uint64_t)item->indices*2;
    if(item->offset<4 || !item->vertices || item->vertices>65536 || !item->indices || item->indices%3 ||
       raw_size>MAX_MESH || (!input->file && !open_recipe_input(input))) return NULL;
    RecipeMesh *entry=NULL;
    if(input->stamped) {
        lock_vertex_packs();
        entry=cached_recipe_source(&input->stamp,item);
        unlock_vertex_packs();
        if(entry) return entry;
    }
    unsigned size=(unsigned)raw_size;
    uint8_t *mesh;
    if(!memcmp(input->magic,"BVP1",4)) {
        mesh=read_vertex_pack(input->file,recipe_source_path,input->size,item->offset,item->vertices,item->indices,2,size);
    } else {
        mesh=malloc(size);
        if(mesh) {
            bool ok=!memcmp(input->magic,"BLZ1",4)
                ? read_packed(input->file,input->size,item->offset,item->vertices,item->indices,2,12,size,mesh)
                : (uint64_t)item->offset+size<=input->size && read_at(input->file,item->offset,mesh,size);
            if(!ok) {free(mesh);mesh=NULL;}
        }
    }
    if(!mesh) return NULL;
    entry=malloc(sizeof(*entry));
    if(!entry) {free(mesh);return NULL;}
    *entry=(RecipeMesh){input->stamp,item->offset,item->vertices,item->indices,size,1,0,mesh};
    if(input->stamped && size<=RECIPE_SOURCE_BYTES) {
        lock_vertex_packs();
        RecipeMesh *older=cached_recipe_source(&input->stamp,item);
        if(older) {
            release_recipe_source(entry);
            entry=older;
        } else {
            unsigned slot=recipe_source_slot();
            drop_recipe_source(slot);
            while(recipe_source_size>RECIPE_SOURCE_BYTES-size) {
                unsigned next=0;
                for(unsigned i=0;i<RECIPE_SOURCE_COUNT;i++) if(recipe_sources[i] &&
                   (!recipe_sources[next] || recipe_sources[i]->used<recipe_sources[next]->used)) next=i;
                drop_recipe_source(next);
            }
            recipe_sources[slot]=entry;
            recipe_source_size+=size;
            entry->refs++;
            entry->used=++recipe_source_use;
        }
        unlock_vertex_packs();
    }
    return entry;
}

static bool recipe_words(RecipeReader *reader,unsigned count,const uint8_t **bytes) {
    if(count>(size_t)(reader->end-reader->at)/4) return false;
    *bytes=reader->at;
    reader->at+=(size_t)count*4;
    return true;
}

static int64_t signed_word(const uint8_t *bytes) {
    return (int64_t)(read_u32(bytes)^UINT32_C(0x80000000))-INT64_C(0x80000000);
}

static unsigned recipe_index_value(const uint8_t *p,unsigned width) {
    return width==4?read_u32(p):p[0]|((unsigned)p[1]<<8);
}

static void write_lanes(uint8_t *bytes,unsigned width,uint32_t value) {
    for(unsigned j=0;j<width;j++) bytes[j]=(uint8_t)(value>>(j*8));
}

static int64_t recipe_transform(const int64_t *row,const int *value) {
    int64_t sum=row[0]*value[0]+row[1]*value[1]+row[2]*value[2]+32768;
    return sum>=0?sum/65536:(sum-65535)/65536;
}

static void recipe_float(uint8_t *out,double value) {
    float component=(float)value;
    uint32_t bits;
    memcpy(&bits,&component,sizeof(bits));
    write_lanes(out,4,bits);
}

static void predict_vertex(uint8_t *prediction,const RecipeInstance *instance,const uint8_t *source,unsigned stride) {
    int position[3],normal[3];
    for(unsigned a=0;a<3;a++) {
        position[a]=(int)(recipe_index_value(source+a*2,2)^0x8000u)-32768;
        normal[a]=(source[6+a]^0x80)-128;
    }
    for(unsigned a=0;a<3;a++) {
        int64_t p=recipe_transform(instance->position+3*a,position)+instance->translation[a];
        int64_t n=recipe_transform(instance->normal+3*a,normal);
        n=n<-127?-127:n>127?127:n;
        if(stride==12) {
            write_lanes(prediction+2*a,2,(uint32_t)p);
            prediction[6+a]=(uint8_t)n;
        } else {
            recipe_float(prediction+4*a,(double)p/1000.0);
            recipe_float(prediction+12+4*a,(double)n/127.0);
        }
    }
    unsigned rgb=source[9]|((unsigned)source[10]<<8)|((unsigned)source[11]<<16);
    for(unsigned i=0;i<instance->colors;i++) {
        const uint8_t *pair=instance->palette+8*i;
        if(read_u32(pair)==rgb) {rgb=read_u32(pair+4);break;}
    }
    write_lanes(prediction+stride-3,3,rgb);
}

static bool recipe_instances(RecipeReader *reader,const uint8_t *dictionary,const uint8_t *dict_end,RecipeItem *items,
                             RecipeInstance *instances,unsigned count,unsigned dict_count,RecipeInput *input) {
    for(unsigned i=0;i<dict_count;i++) {
        if(dictionary==dict_end || *dictionary>dict_end-dictionary-1 || !recipe_id(dictionary+1,*dictionary))
            return false;
        items[i].name=dictionary;
        dictionary+=1+*dictionary;
    }
    if(dictionary!=dict_end) return false;
    for(unsigned i=0;i<count;i++) {
        const uint8_t *record,*palette;
        if(!recipe_words(reader,RECIPE_INSTANCE_WORDS,&record)) return false;
        unsigned dict=read_u32(record),colors=read_u32(record+88);
        if(dict>=dict_count || colors>UINT32_MAX/2 || !recipe_words(reader,2*colors,&palette)) return false;
        for(unsigned c=0;c<colors;c++) {
            if((read_u32(palette+8*c)|read_u32(palette+8*c+4))>0xffffffu) return false;
        }
        RecipeItem *source=&items[dict];
        if(!source->source.mesh) {
            const uint8_t *name=source->name;
            char id[QLCG_BUILDING_ITEM_ID_BYTES];
            memcpy(id,name+1,*name);
            id[*name]='\0';
            const QlcgBuildingItem *item=qlcg_building_item_find(id);
            if(!item || !item->offset || !item->vertices || !item->indices) return false;
            for(unsigned j=0;j<dict_count;j++) if(items[j].source.item==item) {
                source->source=items[j].source;
                break;
            }
            if(!source->source.mesh) {
                RecipeMesh *mesh=load_recipe_source(input,item);
                if(!mesh) return false;
                source->source=(RecipeSource){item,mesh};
                source->owns_mesh=true;
            }
        }
        RecipeInstance *entry=&instances[i];
        entry->source=source->source;
        for(unsigned j=0;j<9;j++) {
            entry->position[j]=signed_word(record+4+4*j);
            entry->normal[j]=signed_word(record+52+4*j);
        }
        for(unsigned j=0;j<3;j++) entry->translation[j]=signed_word(record+40+4*j);
        entry->palette=palette;
        entry->colors=colors;
    }
    return true;
}

static bool recipe_runs(RecipeReader reader,const RecipeInstance *instances,unsigned instance_count,
                        uint8_t *raw,unsigned vertices,unsigned indices,unsigned width,unsigned stride,uint8_t *seen) {
    const uint8_t *word;
    if(!recipe_words(&reader,1,&word)) return false;
    unsigned runs=read_u32(word),previous=0;
    if(!runs || (size_t)(reader.end-reader.at)!=(uint64_t)runs*20) return false;
    uint8_t *corners=raw+(size_t)stride*vertices;
    for(unsigned i=0;i<indices;i++) if(recipe_index_value(corners+(size_t)width*i,width)>=vertices) return false;
    for(unsigned r=0;r<runs;r++) {
        const uint8_t *run=reader.at+20*r;
        unsigned start=read_u32(run),count=read_u32(run+4),idx=read_u32(run+8),first=read_u32(run+12);
        if(start<previous || start>indices || !count || count>indices-start || idx>=instance_count) return false;
        const RecipeInstance *instance=&instances[idx];
        const QlcgBuildingItem *item=instance->source.item;
        if(first>item->indices || count>item->indices-first) return false;
        const uint8_t *source=instance->source.mesh->mesh;
        const uint8_t *origin=source+(size_t)12*item->vertices+2*(size_t)first;
        int64_t bias=signed_word(run+16);
        for(unsigned j=0;j<count;j++) {
            unsigned from=recipe_index_value(origin+2*j,2);
            if(from>=item->vertices) return false;
            uint8_t *corner=corners+(size_t)width*(start+j);
            unsigned to=recipe_index_value(corner,width);
            if(bias!=INT32_MIN) {
                int64_t decoded=(to+from+bias)%vertices;
                to=(unsigned)(decoded<0?decoded+vertices:decoded);
                write_lanes(corner,width,to);
            }
            uint8_t mask=(uint8_t)(1u<<(to%8));
            if(seen[to/8]&mask) continue;
            seen[to/8]|=mask;
            uint8_t prediction[27],*out=raw+(size_t)stride*to;
            predict_vertex(prediction,instance,source+12*(size_t)from,stride);
            for(unsigned k=0;k<stride;k++) out[k]^=prediction[k];
        }
        previous=start+count;
    }
    return true;
}

static bool restore_recipe(FILE *file,const RecipeLocation *recipe,uint8_t *raw,unsigned vertices,
                           unsigned indices,unsigned width,unsigned stride,unsigned size) {
    const RecipeRow *row=&recipe->row;
    uint8_t *decoded=malloc(row->decoded),*dictionary=malloc(recipe->dict_size);
    RecipeItem *items=calloc(recipe->dict_count,sizeof(*items));
    uint8_t *seen=calloc((vertices+7)/8,1);
    RecipeInstance *instances=NULL;
    RecipeInput input={0};
    unsigned count=0;
    RecipeReader reader={0};
    bool ok=decoded && dictionary && items && seen &&
        read_at(file,recipe->dict_start,dictionary,recipe->dict_size) &&
        decode_recipe_payload(file,recipe,decoded) && select_recipe_program(row,decoded,&reader);
    if(ok) {
        count=read_u32(reader.at);
        ok=count && count<=(size_t)(reader.end-reader.at-8)/(4*RECIPE_INSTANCE_WORDS);
        reader.at+=4;
    }
    if(ok) {
        instances=calloc(count,sizeof(*instances));
        ok=instances && read_u32(dictionary)==recipe->dict_count &&
            recipe_instances(&reader,dictionary+4,dictionary+recipe->dict_size,items,instances,count,recipe->dict_count,&input) &&
            recipe_runs(reader,instances,count,raw,vertices,indices,width,stride,seen);
    }
    if(items) {
        lock_vertex_packs();
        if(ok) ensure_vertex_crc();
        for(unsigned i=0;i<recipe->dict_count;i++) if(items[i].owns_mesh) release_recipe_source(items[i].source.mesh);
        unlock_vertex_packs();
    }
    if(ok) ok=vertex_crc_ready_calc(raw,size)==row->crc;
    if(input.file) fclose(input.file);
    free(instances);
    free(seen);
    free(items);
    free(dictionary);
    free(decoded);
    return ok;
}
