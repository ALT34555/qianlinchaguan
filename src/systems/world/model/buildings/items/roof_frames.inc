typedef struct {
    uint16_t width, depth; /* 厘米 */
    uint32_t rgb;
    uint8_t level;
} RoofFrameSpec;

static const RoofFrameSpec roof_frame_specs[] = {
#define FRAME_SPEC(i, w, d, rgb, pack, level) {w, d, rgb, level},
    ROOF_FRAME_VARIANTS(FRAME_SPEC)
#undef FRAME_SPEC
};

enum {
    ROOF_FRAME_HANDLE = QLCG_BUILDING_ITEM_GENERATED_BASE + ROOF_FRAME_ITEM_INDEX,
    ROOF_FRAME_PRIVATE_BASE = QLCG_BUILDING_ITEM_GENERATED_BASE + COUNT(shared_items)
};

_Static_assert(ROOF_FRAME_PRIVATE_BASE + COUNT(roof_frame_specs) - 1 <= UINT16_MAX, "roof frame handles");

#define FRAME_SPAN(cm) ((cm)*ROOF_FRAME_SPAN_CM < ROOF_FRAME_MIN_SPAN ? ROOF_FRAME_MIN_SPAN : (cm)*ROOF_FRAME_SPAN_CM)
#define FRAME_EXTENT(cm) (FRAME_SPAN(cm) + ROOF_FRAME_HALF_BEAM)
static const BuildingCollider roof_frame_colliders[][8] = {
#define FRAME_COLLIDERS(i, w, d, rgb, pack, level) ROOF_FRAME_BOXES(FRAME_SPAN(w), FRAME_SPAN(d)),
    ROOF_FRAME_VARIANTS(FRAME_COLLIDERS)
#undef FRAME_COLLIDERS
};
static const QlcgBuildingSocket roof_frame_socket[] = {
    {.name="socket_roof", .position={0, ROOF_FRAME_HEIGHT, 0}, .quaternion={0, 0, 0, 1}}
};
static const QlcgBuildingDraw roof_frame_draw[] = {{.count=ROOF_FRAME_INDICES}};
static const QlcgBuildingMaterialSpan roof_frame_material[] = {QLCG_MAT_RUN(ROOF_FRAME_INDICES/3, WOOD)};
static LpGeometry roof_frame_meshes[COUNT(roof_frame_specs)];
static const QlcgBuildingItem roof_frame_items[] = {
#define FRAME_ITEM(i, w, d, rgb, source_pack, level) \
    {.handle=ROOF_FRAME_PRIVATE_BASE+(i)-1, .category=QLCG_ITEM_FRAME, .model={ \
        .id=ROOF_FRAME_ITEM_ID, .name=ROOF_FRAME_ITEM_NAME, .unit_id=ROOF_FRAME_ITEM_ID, .kind=QLCG_BUILDING_ITEM, \
        .geometry=&roof_frame_meshes[i], .plot_size={2*FRAME_EXTENT(w), ROOF_FRAME_HEIGHT, 2*FRAME_EXTENT(d)}, \
        .bounds_min={-FRAME_EXTENT(w), 0, -FRAME_EXTENT(d)}, \
        .bounds_max={FRAME_EXTENT(w), ROOF_FRAME_HEIGHT, FRAME_EXTENT(d)}, \
        .sockets=roof_frame_socket, .socket_count=COUNT(roof_frame_socket), .draws=roof_frame_draw, \
        .draw_count=COUNT(roof_frame_draw), .pack=source_pack, .collider_data=roof_frame_colliders[i], \
        .collider_count=COUNT(roof_frame_colliders[i]), .material_spans=roof_frame_material, \
        .material_span_count=COUNT(roof_frame_material)}, .mount_width=(w)*.01f, .mount_depth=(d)*.01f},
    ROOF_FRAME_VARIANTS(FRAME_ITEM)
#undef FRAME_ITEM
};

static int roof_frame_index(int handle) {
    if (handle == ROOF_FRAME_HANDLE) return 0;
    if (handle < ROOF_FRAME_PRIVATE_BASE) return -1;
    int index=handle-ROOF_FRAME_PRIVATE_BASE+1;
    return index < COUNT(roof_frame_specs) ? index : -1;
}

static int roof_frame_handle(int index) {
    return index ? roof_frame_items[index].handle : ROOF_FRAME_HANDLE;
}

static const QlcgBuildingItem *roof_frame_from_handle(int handle) {
    int index=roof_frame_index(handle);
    return index > 0 ? &roof_frame_items[index] : NULL;
}

static bool roof_frame_available(int handle, int level) {
    int index=roof_frame_index(handle);
    return index >= 0 && level >= roof_frame_specs[index].level;
}

int qlcg_building_item_card_handle(int handle) {
    int basis;
    if (qlcg_building_item_fit_info(handle,&basis,NULL,NULL,NULL)) handle=basis;
    return roof_frame_index(handle) >= 0 ? ROOF_FRAME_HANDLE : handle;
}

int qlcg_building_item_next_frame(int handle, int level) {
    int index=roof_frame_index(handle);
    if (index < 0) return -1;
    for (int step=1; step < COUNT(roof_frame_specs); step++) {
        int next=(index+step)%COUNT(roof_frame_specs);
        if (level >= roof_frame_specs[next].level) return roof_frame_handle(next);
    }
    return -1;
}

bool qlcg_building_item_frame_size(int handle, unsigned *width_cm, unsigned *depth_cm) {
    int index=roof_frame_index(handle);
    if (index < 0) return false;
    if (width_cm) *width_cm=roof_frame_specs[index].width;
    if (depth_cm) *depth_cm=roof_frame_specs[index].depth;
    return true;
}

bool qlcg_building_item_frame_beam(int handle,int slot,BuildingCollider *beam) {
    if((unsigned)slot>=4 || !beam) return false;
    int base;
    if(qlcg_building_item_fit_info(handle,&base,NULL,NULL,NULL)) {
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(handle);
        return base==ROOF_FRAME_HANDLE && item && qlcg_building_stored_collider(&item->model,4+slot,beam);
    }
    int index=roof_frame_index(handle);
    if (index<0) return false;
    *beam=roof_frame_colliders[index][4+slot];
    return true;
}

int qlcg_building_item_frame_handle(unsigned width_cm, unsigned depth_cm) {
    for (int i=0; i < COUNT(roof_frame_specs); i++)
        if (roof_frame_specs[i].width == width_cm && roof_frame_specs[i].depth == depth_cm)
            return roof_frame_handle(i);
    return -1;
}

bool qlcg_building_item_load_frame(int handle) {
    int index=roof_frame_index(handle);
    if (index <= 0) return false;
    LpGeometry *geometry=&roof_frame_meshes[index];
    if (geometry->index_count) return true;
    if (!qlcg_extra_load(ROOF_FRAME_HANDLE)) return false;

    const LpGeometry *source=shared_items[ROOF_FRAME_ITEM_INDEX].model.geometry;
    const RoofFrameSpec *spec=&roof_frame_specs[index],*basis=&roof_frame_specs[0];
    const float shift_x=(float)(FRAME_SPAN(spec->width)-FRAME_SPAN(basis->width));
    const float shift_z=(float)(FRAME_SPAN(spec->depth)-FRAME_SPAN(basis->depth));
    const size_t attributes=3u*(size_t)source->vertex_count;
    float *positions=malloc(attributes*sizeof(*positions));
    unsigned char *colors=malloc(attributes);
    if (!positions || !colors) {
        free(positions);
        free(colors);
        return false;
    }
    for (int i=0; i < source->vertex_count; i++) {
        const float *point=source->positions+3*i;
        float *out=positions+3*i;
        /* 端点只沿所属象限外移，梁宽、柱高和法向保持一致。 */
        out[0]=point[0]+(point[0] < 0 ? -shift_x : shift_x);
        out[1]=point[1];
        out[2]=point[2]+(point[2] < 0 ? -shift_z : shift_z);
        colors[3*i]=(unsigned char)(spec->rgb >> 16);
        colors[3*i+1]=(unsigned char)(spec->rgb >> 8);
        colors[3*i+2]=(unsigned char)spec->rgb;
    }
    *geometry=*source;
    geometry->positions=positions;
    geometry->colors=colors;
    return true;
}

static void roof_frames_free(void) {
    for (int i=1; i < COUNT(roof_frame_meshes); i++) {
        free(roof_frame_meshes[i].positions);
        free(roof_frame_meshes[i].colors);
        roof_frame_meshes[i]=(LpGeometry){0};
    }
}

#undef FRAME_EXTENT
#undef FRAME_SPAN
