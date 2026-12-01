enum {
    BVP_HEADER=28, BVP_PAGE_ROW=12, BVP_MESH_ROW=24,
    BVP_VERTEX_BYTES=12, BVP_PAGE_VERTICES=4096,
    BVP_PAGE_BYTES=BVP_VERTEX_BYTES*BVP_PAGE_VERTICES,
    BVP_PACK_CACHE=8, BVP_PAGE_CACHE=64
};

typedef struct {
    uint32_t offset,bytes,crc;
    unsigned cache_slot;
} VertexPageRow;

typedef struct {
    uint32_t offset,vertices,indices,payload,bytes,crc;
} VertexMeshRow;

typedef struct {
    uint64_t fields[9];
} PackStamp;

typedef struct {
    char *name;
    PackStamp stamp;
    uint64_t generation,used;
    unsigned meshes,pages,unique_vertices,ref_width;
    VertexMeshRow *mesh;
    VertexPageRow *page;
} VertexPack;

typedef struct {
    uint64_t generation,used;
    unsigned index;
    uint8_t data[BVP_PAGE_BYTES];
} VertexPage;

static VertexPack vertex_packs[BVP_PACK_CACHE];
static VertexPage vertex_pages[BVP_PAGE_CACHE];
static uint64_t vertex_use;
static uint8_t vertex_planes[BVP_PAGE_BYTES],vertex_compressed[BVP_PAGE_BYTES];
static uint32_t vertex_crc_table[8][256];
static bool vertex_crc_ready;

static void ensure_vertex_crc(void) {
    uint32_t (*table)[256]=vertex_crc_table;
    if(!vertex_crc_ready) {
        for(unsigned i=0;i<256;i++) {
            uint8_t byte=(uint8_t)i;
            table[0][i]=qlcg_crc32(UINT32_MAX,&byte,1)^UINT32_MAX;
        }
        for(unsigned lane=1;lane<8;lane++) for(unsigned i=0;i<256;i++) {
            uint32_t crc=table[lane-1][i];
            table[lane][i]=table[0][crc&255]^(crc>>8);
        }
        vertex_crc_ready=true;
    }
}

static uint32_t vertex_crc_ready_calc(const uint8_t *data,unsigned size) {
    const uint32_t (*table)[256]=vertex_crc_table;
    uint32_t crc=UINT32_MAX;
    while(size>=8) {
        uint32_t a=read_u32(data)^crc;
        crc=table[7][a&255]^table[6][(a>>8)&255]^table[5][(a>>16)&255]^table[4][a>>24]^
            table[3][data[4]]^table[2][data[5]]^table[1][data[6]]^table[0][data[7]];
        data+=8;
        size-=8;
    }
    while(size--) crc=table[0][(crc^*data++)&255]^(crc>>8);
    return crc^UINT32_MAX;
}

static uint32_t vertex_crc(const uint8_t *data,unsigned size) {
    ensure_vertex_crc();
    return vertex_crc_ready_calc(data,size);
}

#ifdef _WIN32
static SRWLOCK vertex_lock=SRWLOCK_INIT;
static void lock_vertex_packs(void) { AcquireSRWLockExclusive(&vertex_lock); }
static void unlock_vertex_packs(void) { ReleaseSRWLockExclusive(&vertex_lock); }
static bool pack_stamp(FILE *file,PackStamp *stamp) {
    intptr_t fd=_get_osfhandle(_fileno(file));
    BY_HANDLE_FILE_INFORMATION info;
    if(fd==-1 || !GetFileInformationByHandle((HANDLE)fd,&info)) return false;
    *stamp=(PackStamp){{info.dwVolumeSerialNumber,info.nFileIndexHigh,info.nFileIndexLow,
        info.ftCreationTime.dwHighDateTime,info.ftCreationTime.dwLowDateTime,
        info.ftLastWriteTime.dwHighDateTime,info.ftLastWriteTime.dwLowDateTime,info.nFileSizeHigh,info.nFileSizeLow}};
    return true;
}
#else
static pthread_mutex_t vertex_lock=PTHREAD_MUTEX_INITIALIZER;
static void lock_vertex_packs(void) { pthread_mutex_lock(&vertex_lock); }
static void unlock_vertex_packs(void) { pthread_mutex_unlock(&vertex_lock); }
static bool pack_stamp(FILE *file,PackStamp *stamp) {
    struct stat info;
    if(fstat(fileno(file),&info)) return false;
    *stamp=(PackStamp){{(uint64_t)info.st_dev,(uint64_t)info.st_ino,(uint64_t)info.st_size,
        (uint64_t)info.st_mtim.tv_sec,(uint64_t)info.st_mtim.tv_nsec,
        (uint64_t)info.st_ctim.tv_sec,(uint64_t)info.st_ctim.tv_nsec}};
    return true;
}
#endif

static void free_vertex_index(VertexPack *pack) {
    free(pack->name);
    free(pack->mesh);
    free(pack->page);
    *pack=(VertexPack){0};
}

void qlcg_building_pack_clear(void) {
    lock_vertex_packs();
    for(unsigned i=0;i<BVP_PACK_CACHE;i++) free_vertex_index(&vertex_packs[i]);
    for(unsigned i=0;i<BVP_PAGE_CACHE;i++) vertex_pages[i].generation=vertex_pages[i].used=0;
    clear_recipe_index();
    vertex_use=0;
    unlock_vertex_packs();
}

static unsigned page_vertex_count(const VertexPack *pack,unsigned index) {
    unsigned remaining=pack->unique_vertices-index*BVP_PAGE_VERTICES;
    return remaining>BVP_PAGE_VERTICES?BVP_PAGE_VERTICES:remaining;
}

static bool record_payload(unsigned offset,unsigned bytes,unsigned decoded,unsigned file_size,
                           unsigned *previous_end) {
    if(!bytes || bytes>decoded || offset<*previous_end || offset>file_size || bytes>file_size-offset)
        return false;
    *previous_end=offset+bytes;
    return true;
}

static bool load_vertex_index(FILE *file,unsigned file_size,unsigned width,VertexPack *pack) {
    uint8_t header[BVP_HEADER];
    if(file_size<BVP_HEADER || !read_at(file,0,header,sizeof(header)) ||
       (memcmp(header,width==2?"BVP1":"BVP2",4) && memcmp(header,width==2?"BVI1":"BVI2",4))) return false;

    const unsigned meshes=read_u32(header+4), raw_size=read_u32(header+8);
    const unsigned unique=read_u32(header+12), pages=read_u32(header+20);
    const unsigned ref_width=read_u32(header+24);
    if(!meshes || meshes>MAX_ROWS || raw_size<4 || raw_size>QLCG_FILE_LIMIT ||
       !unique || unique>(raw_size-4)/BVP_VERTEX_BYTES || read_u32(header+16)!=BVP_PAGE_VERTICES ||
       pages!=(unique+BVP_PAGE_VERTICES-1)/BVP_PAGE_VERTICES || ref_width!=(unique<=65536?2u:4u))
        return false;
    const unsigned table_size=pages*BVP_PAGE_ROW+meshes*BVP_MESH_ROW;
    if(table_size>file_size-BVP_HEADER) return false;

    uint8_t *table=malloc(table_size);
    pack->mesh=malloc((size_t)meshes*sizeof(*pack->mesh));
    pack->page=malloc((size_t)pages*sizeof(*pack->page));
    if(!table || !pack->mesh || !pack->page || !read_at(file,BVP_HEADER,table,table_size)) {
        free(table);
        return false;
    }
    pack->meshes=meshes;pack->pages=pages;pack->unique_vertices=unique;pack->ref_width=ref_width;
    unsigned payload_end=BVP_HEADER+table_size, raw_end=4;
    bool ok=true;
    const uint8_t *row=table;
    for(unsigned i=0;ok && i<pages;i++,row+=BVP_PAGE_ROW) {
        VertexPageRow *entry=&pack->page[i];
        *entry=(VertexPageRow){read_u32(row),read_u32(row+4),read_u32(row+8),BVP_PAGE_CACHE};
        ok=record_payload(entry->offset,entry->bytes,page_vertex_count(pack,i)*BVP_VERTEX_BYTES,
                          file_size,&payload_end);
    }
    for(unsigned i=0;ok && i<meshes;i++,row+=BVP_MESH_ROW) {
        VertexMeshRow *entry=&pack->mesh[i];
        *entry=(VertexMeshRow){read_u32(row),read_u32(row+4),read_u32(row+8),read_u32(row+12),
            read_u32(row+16),read_u32(row+20)};
        const uint64_t index_bytes=(uint64_t)entry->indices*width;
        const uint64_t mesh_size=(uint64_t)entry->vertices*BVP_VERTEX_BYTES+index_bytes;
        const uint64_t filtered=(uint64_t)entry->vertices*ref_width+index_bytes;
        if(!entry->vertices || !entry->indices || entry->indices%3 || mesh_size>MAX_MESH ||
           entry->offset<raw_end || entry->offset>raw_size || mesh_size>raw_size-entry->offset) {
            ok=false;
        } else {
            raw_end=entry->offset+(unsigned)mesh_size;
            ok=record_payload(entry->payload,entry->bytes,(unsigned)filtered,file_size,&payload_end);
        }
    }
    free(table);
    return ok;
}

static VertexPack *get_vertex_pack(FILE *file,const char *name,unsigned size,unsigned width,VertexPack *local) {
    PackStamp stamp;
    if(!pack_stamp(file,&stamp)) {
        if(!load_vertex_index(file,size,width,local)) return NULL;
        local->generation=++vertex_use;
        return local;
    }

    VertexPack *slot=&vertex_packs[0];
    for(unsigned i=0;i<BVP_PACK_CACHE;i++) {
        VertexPack *pack=&vertex_packs[i];
        if(pack->name && !strcmp(pack->name,name)) {
            if(!memcmp(&pack->stamp,&stamp,sizeof(stamp))) {
                pack->used=++vertex_use;
                return pack;
            }
            slot=pack;
            break;
        }
        if(pack->used<slot->used) slot=pack;
    }
    free_vertex_index(slot);
    size_t length=strlen(name)+1;
    slot->name=malloc(length);
    if(!slot->name || !load_vertex_index(file,size,width,slot)) {
        free_vertex_index(slot);
        return NULL;
    }
    memcpy(slot->name,name,length);
    slot->stamp=stamp;
    slot->generation=slot->used=++vertex_use;
    return slot;
}

static const VertexMeshRow *vertex_mesh(const VertexPack *pack,unsigned offset) {
    unsigned low=0,high=pack->meshes;
    while(low<high) {
        const unsigned mid=low+(high-low)/2;
        if(pack->mesh[mid].offset<offset) low=mid+1;
        else high=mid;
    }
    return low<pack->meshes && pack->mesh[low].offset==offset?&pack->mesh[low]:NULL;
}

static bool read_filtered(FILE *file,unsigned offset,unsigned stored,uint8_t *filtered,
                          unsigned decoded,uint8_t *compressed) {
    if(stored==decoded) return read_at(file,offset,filtered,decoded);
    return compressed && read_at(file,offset,compressed,stored) &&
        qlcg_inflate_raw(compressed,stored,filtered,decoded);
}

static const uint8_t *get_vertex_page(FILE *file,VertexPack *pack,unsigned index) {
    VertexPageRow *row=&pack->page[index];
    if(row->cache_slot<BVP_PAGE_CACHE) {
        VertexPage *cached=&vertex_pages[row->cache_slot];
        if(cached->generation==pack->generation && cached->index==index) {
            cached->used=++vertex_use;
            return cached->data;
        }
    }
    unsigned slot=0;
    for(unsigned i=1;i<BVP_PAGE_CACHE;i++) if(vertex_pages[i].used<vertex_pages[slot].used) slot=i;
    VertexPage *page=&vertex_pages[slot];
    const unsigned count=page_vertex_count(pack,index);
    const unsigned bytes=count*BVP_VERTEX_BYTES;
    if(!read_filtered(file,row->offset,row->bytes,vertex_planes,bytes,vertex_compressed)) return NULL;
    page->generation=page->used=0;
    for(unsigned i=0;i<count;i++)
        for(unsigned lane=0;lane<BVP_VERTEX_BYTES;lane++)
            page->data[i*BVP_VERTEX_BYTES+lane]=vertex_planes[lane*count+i];
    if(vertex_crc(page->data,bytes)!=row->crc) return NULL;
    row->cache_slot=slot;
    page->generation=pack->generation;page->used=++vertex_use;page->index=index;
    return page->data;
}

static uint32_t plane_delta(const uint8_t *plane,unsigned count,unsigned i,unsigned width,uint32_t previous) {
    uint32_t delta=plane[i]|((uint32_t)plane[count+i]<<8);
    if(width==2) return (uint16_t)(previous+delta);
    delta|=((uint32_t)plane[2*count+i]<<16)|((uint32_t)plane[3*count+i]<<24);
    return previous+delta;
}

static bool expand_vertex_mesh(FILE *file,VertexPack *pack,const VertexMeshRow *mesh,
                               unsigned width,const uint8_t *filtered,uint8_t *raw) {
    unsigned *heads=calloc(pack->pages,sizeof(*heads));
    if(!heads) return false;
    const unsigned vertices=mesh->vertices, indices=mesh->indices;
    uint32_t ref=0;
    for(unsigned i=0;i<vertices;i++) {
        ref=plane_delta(filtered,vertices,i,pack->ref_width,ref);
        if(ref>=pack->unique_vertices) {free(heads);return false;}
        unsigned page=ref/BVP_PAGE_VERTICES;
        uint8_t *vertex=raw+i*BVP_VERTEX_BYTES;
        memcpy(vertex,&ref,sizeof(ref));
        memcpy(vertex+sizeof(ref),&heads[page],sizeof(*heads));
        heads[page]=i+1;
    }

    const uint8_t *index_plane=filtered+vertices*pack->ref_width;
    uint8_t *output=raw+vertices*BVP_VERTEX_BYTES;
    uint32_t index=0;
    for(unsigned i=0;i<indices;i++) {
        index=plane_delta(index_plane,indices,i,width,index);
        if(index>=vertices) {free(heads);return false;}
        for(unsigned lane=0;lane<width;lane++) output[i*width+lane]=(uint8_t)(index>>(lane*8));
    }

    bool ok=true;
    for(unsigned page=0;page<pack->pages;page++) {
        unsigned link=heads[page];
        if(!link) continue;
        const uint8_t *data=get_vertex_page(file,pack,page);
        if(!data) {ok=false;break;}
        while(link) {
            uint8_t *vertex=raw+(link-1)*BVP_VERTEX_BYTES;
            memcpy(&ref,vertex,sizeof(ref));
            memcpy(&link,vertex+sizeof(ref),sizeof(link));
            memcpy(vertex,data+(ref%BVP_PAGE_VERTICES)*BVP_VERTEX_BYTES,BVP_VERTEX_BYTES);
        }
    }
    free(heads);
    return ok;
}

static uint8_t *read_vertex_pack(FILE *file,const char *name,unsigned file_size,unsigned offset,
                                 unsigned vertices,unsigned indices,unsigned width,unsigned raw_size) {
    lock_vertex_packs();
    VertexPack local={0};
    VertexPack *pack=get_vertex_pack(file,name,file_size,width,&local);
    const VertexMeshRow *mesh=pack?vertex_mesh(pack,offset):NULL;
    uint8_t *raw=NULL;
    if(mesh && mesh->vertices==vertices && mesh->indices==indices) {
        unsigned decoded=vertices*pack->ref_width+indices*width;
        uint8_t *filtered=malloc(decoded);
        uint8_t *compressed=mesh->bytes==decoded?NULL:malloc(mesh->bytes);
        if(filtered && read_filtered(file,mesh->payload,mesh->bytes,filtered,decoded,compressed)) {
            raw=malloc(raw_size);
            if(raw && (!expand_vertex_mesh(file,pack,mesh,width,filtered,raw) ||
                       vertex_crc(raw,raw_size)!=mesh->crc)) {
                free(raw);
                raw=NULL;
            }
        }
        free(filtered);
        free(compressed);
    }
    free_vertex_index(&local);
    unlock_vertex_packs();
    return raw;
}
