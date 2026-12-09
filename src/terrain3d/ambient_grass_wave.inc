static const int WAVE_CAP[2] = {WAVE_NEAR_CAP, WAVE_MID_CAP};
static const int WAVE_OFFSET[2] = {0, WAVE_NEAR_CAP};
static const float WAVE_DISTANCE[2] = {31.0f, 72.0f};

static float grass_distance(const RegionStream *stream, const GameSettings *s) {
    int chunks = qlcg_clampi(s->vegetation_distance, 0, stream->radius);
    return fminf(150.0f, (chunks + .5f) * CHUNK_SIZE);
}

static bool grass_enabled(const TerrainRenderer *tr, const TerrainVisualFrame *frame) {
    return frame->settings->ambient_grass && !frame->settings->scroll_style &&
           !tr->reflection_pass && !tr->hide_guild_grass;
}

static bool grass_wave_enabled(const TerrainRenderer *tr, const TerrainVisualFrame *frame) {
    return frame->settings->ambient_wind && !tr->build_camera && grass_enabled(tr, frame);
}

static void bind_grass_wind(GLuint program, const TerrainRenderer *tr,
                            const TerrainVisualFrame *frame, bool enabled) {
    float wind = enabled ? frame->grass_wind : 0.0f;
    glUniform1f(qlcg_gl_uniform(program, "uGrassWind"), wind);
    if (wind <= 0.0f) return;
    const double tau = 6.283185307179586;
    double cycle = fmod(frame->time, 8.0) * tau / 8.0;
    double along = .74 * tr->anchor_x - .67 * tr->anchor_z;
    double across = .67 * tr->anchor_x + .74 * tr->anchor_z;
    glUniform4f(qlcg_gl_uniform(program, "uGrassPhase"),
        (float)remainder(.20 * along - 2.0 * cycle, tau),
        (float)remainder(.105 * across, tau),
        (float)remainder(.07 * along - cycle, tau),
        (float)remainder(.17 * tr->anchor_x + .11 * tr->anchor_z + 3.0 * cycle, tau));
}

static GrassWaveClimate wave_climate(const RegionData *chunk, const MacroWorld *world, int forced) {
    GrassWaveClimate profile = {0};
    GrassClimate *grass = &profile.grass;
    *grass = grass_climate(chunk, world, forced);
    QlcgClimateSeason *climate = &grass->season;
    int center = (chunk->height / 2) * chunk->width + chunk->width / 2;
    float annual = chunk->temperatures ? chunk->temperatures[center] : grass->mean;
    float temperature = annual + grass->thermal_shift;
    float moisture = climate->moisture;
    if (forced >= 0) {
        float seasonal_moisture = cosf((forced - 1.25f) * (QLCG_PI * 0.5f));
        moisture = grass->moisture + 0.30f * climate->monsoon * seasonal_moisture;
    } else if (climate->seasonless) {
        if (annual - climate->amplitude >= 15.0f) {
            grass->phase = 1.0f;
            climate->season = 1;
        } else if (annual + climate->amplitude < 8.0f) {
            grass->phase = 3.0f;
            climate->season = 3;
        }
    }

    int season = (int)floorf(grass->phase);
    float blend = qlcg_smoothf(0.0f, 1.0f, grass->phase - season);
    int prev = (season + 4) % 4, next = (prev + 1) % 4;
    float growth = qlcg_lerpf(WORLD_DENSITY[prev], WORLD_DENSITY[next], blend);
    float height = qlcg_lerpf(qlcg_grass_seasons[prev].height, qlcg_grass_seasons[next].height, blend);
    float warm = qlcg_smoothf(-3.0f, 20.0f, temperature);
    float wet = qlcg_smoothf(0.14f, 0.72f, moisture);
    float salt = grass->saline ? 0.58f : 1.0f;
    profile.density = growth * (0.41f + 0.59f * warm) * (0.34f + 0.66f * wet) * salt;
    profile.scale = (0.65f + 0.35f * warm) * (0.67f + 0.33f * wet);
    profile.cover = fminf(1.0f, profile.density / QLCG_GRASS_RANK_SPAN) *
                    qlcg_smoothf(0.0f, 1.0f - QLCG_GRASS_RANK_SPAN, profile.density) *
                    height * profile.scale;
    static const float seasonal_dry[] = {0.10f, 0.0f, 0.65f, 1.0f};
    profile.dry = fminf(1.0f, 0.72f * (1.0f - wet) +
                              qlcg_lerpf(seasonal_dry[prev], seasonal_dry[next], blend));
    return profile;
}

static const uint8_t *wave_cover_tile(TerrainGrassWave *wave, const RegionStream *stream,
                                      const RegionData *chunk, const MacroWorld *w) {
    int x = chunk->center_cx % WAVE_CHUNKS, z = chunk->center_cz % WAVE_CHUNKS;
    if (x < 0) x += WAVE_CHUNKS;
    if (z < 0) z += WAVE_CHUNKS;
    GrassCoverTile *tile = &wave->tiles[z * WAVE_CHUNKS + x];
    const RegionChunkSlot *slot = &stream->slots[qlcg_stream_slot(chunk->center_cx, chunk->center_cz)];
    if (!tile->ready || tile->serial != slot->serial || tile->appearance != slot->appearance ||
        tile->mesh_revision != chunk->mesh_revision) {
        qlcg_region_grass_cover(chunk, w, tile->cover);
        tile->serial = slot->serial;
        tile->appearance = slot->appearance;
        tile->mesh_revision = chunk->mesh_revision;
        tile->ready = true;
    }
    return tile->cover;
}

void qlcg_grass_wave_sync_cover(TerrainGrassWave *wave, const TerrainRenderer *tr,
                                const RegionStream *stream, const MacroWorld *w,
                                const float camera[3]) {
    int cx = (int)floor((tr->anchor_x + camera[0]) / CHUNK_SIZE) - WAVE_CHUNKS / 2;
    int cz = (int)floor((tr->anchor_z + camera[2]) / CHUNK_SIZE) - WAVE_CHUNKS / 2;
    int bounds[4] = {cx, cz, cx + WAVE_CHUNKS - 1, cz + WAVE_CHUNKS - 1};
    uint64_t revision = grass_revision(tr, stream, bounds, true);
    int day = w->plant_calendar ? w->plant_calendar->jdn : 0;
    int forced = w->plant_season_forced ? qlcg_clampi(tr->plant_season, 0, 3) : -1;
    if (wave->world == w && wave->stream == stream && wave->stream_identity == stream->identity && wave->revision == revision &&
        wave->cx == cx && wave->cz == cz && wave->day == day && wave->forced == forced) return;

    if (wave->world != w || wave->stream != stream || wave->stream_identity != stream->identity) memset(wave->tiles, 0, sizeof(wave->tiles));
    uint8_t pixels[WAVE_MASK_SIZE * WAVE_MASK_SIZE * 2] = {0};
    memset(wave->cover, 0, sizeof(wave->cover));
    wave->painted_cover = false;
    for (int z = 0; z < WAVE_CHUNKS; ++z) for (int x = 0; x < WAVE_CHUNKS; ++x) {
        const RegionData *chunk = grass_chunk(tr, stream, cx + x, cz + z);
        if (!chunk) continue;
        GrassWaveClimate *climate = &wave->climates[z * WAVE_CHUNKS + x];
        *climate = wave_climate(chunk, w, forced);
        if (climate->cover <= 0.0f) continue;
        const uint8_t *tile = wave_cover_tile(wave, stream, chunk, w);
        for (int row = 0; row < CHUNK_CELLS; ++row) {
            int offset = (z * CHUNK_CELLS + row) * WAVE_MASK_SIZE + x * CHUNK_CELLS;
            const uint8_t *cover = tile + row * CHUNK_CELLS;
            memcpy(wave->cover + offset, cover, CHUNK_CELLS);
            for (int i = 0; i < CHUNK_CELLS; ++i) {
                int dst = 2 * (offset + i);
                float density = cover[i] * climate->cover;
                pixels[dst] = (uint8_t)(density + .5f);
                pixels[dst + 1] = (uint8_t)(density * climate->dry + .5f);
                wave->painted_cover |= pixels[dst] != 0;
            }
        }
    }
    bool allocate = !wave->texture;
    if (allocate) glGenTextures(1, &wave->texture);
    if (!wave->texture) return;
    glActiveTexture(GL_TEXTURE0 + WAVE_MASK_UNIT);
    glBindTexture(GL_TEXTURE_2D, wave->texture);
    if (allocate) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RG8, WAVE_MASK_SIZE, WAVE_MASK_SIZE, 0, GL_RG, GL_UNSIGNED_BYTE, pixels);
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, WAVE_MASK_SIZE, WAVE_MASK_SIZE, GL_RG, GL_UNSIGNED_BYTE, pixels);
    }
    glActiveTexture(GL_TEXTURE0);
    wave->world = w;
    wave->stream = stream;
    wave->stream_identity = stream->identity;
    wave->revision = revision;
    wave->cx = cx;
    wave->cz = cz;
    wave->day = day;
    wave->forced = forced;
    wave->geometry_ready = false;
}

void qlcg_terrain_grass_ground(TerrainRenderer *tr, const RegionData *reg, const MacroWorld *w,
                               const TerrainVisualFrame *frame, GLuint program) {
    GLint cover = qlcg_gl_uniform(program, "uGrassCover");
    bool enabled = grass_wave_enabled(tr, frame);
    TerrainGrassWave *wave = NULL;
    if (enabled) {
        if (!tr->grass) tr->grass = calloc(1, sizeof(*tr->grass));
        if (tr->grass && !tr->grass->wave) tr->grass->wave = calloc(1, sizeof(*tr->grass->wave));
        wave = tr->grass ? tr->grass->wave : NULL;
        if (wave) qlcg_grass_wave_sync_cover(wave, tr, reg->stream, w, frame->camera);
    }
    bool draw_cover = wave && wave->texture && wave->painted_cover;
    bind_grass_wind(program, tr, frame, draw_cover);
    if (draw_cover) {
        glActiveTexture(GL_TEXTURE0 + WAVE_MASK_UNIT);
        glBindTexture(GL_TEXTURE_2D, wave->texture);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(qlcg_gl_uniform(program, "uGrassCoverTex"), WAVE_MASK_UNIT);
        glUniform4f(cover, (float)((double)wave->cx * CHUNK_SIZE - tr->anchor_x),
            (float)((double)wave->cz * CHUNK_SIZE - tr->anchor_z),
            1.0f / (WAVE_CHUNKS * CHUNK_SIZE), grass_distance(reg->stream, frame->settings));
    } else glUniform4f(cover, 0, 0, 0, 0);
}

static bool wave_geometry_init(TerrainGrassWave *wave, const QlcgGrassMesh *mesh) {
    if (wave->vbo[0]) return true;
    if (!wave->instances)
        wave->instances = malloc((WAVE_NEAR_CAP + WAVE_MID_CAP) * sizeof(*wave->instances));
    if (!wave->instances) return false;
    glGenBuffers(2, wave->vbo);
    glGenVertexArrays(2, wave->vao);
    if (!wave->vbo[0] || !wave->vbo[1] || !wave->vao[0] || !wave->vao[1]) {
        qlcg_gl_delete_buffers(2, wave->vbo);
        qlcg_gl_delete_vertex_arrays(2, wave->vao);
        wave->vbo[0] = wave->vbo[1] = wave->vao[0] = wave->vao[1] = 0;
        return false;
    }
    for (int lod = 0; lod < 2; ++lod) {
        glBindVertexArray(wave->vao[lod]);
        glBindBuffer(GL_ARRAY_BUFFER, mesh->vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)(3 * sizeof(float)));
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh->ibo);
        glBindBuffer(GL_ARRAY_BUFFER, wave->vbo[lod]);
        grass_attributes();
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return true;
}

static void wave_chunk_geometry(TerrainGrassWave *wave, const RegionData *chunk, int tile_x, int tile_z,
                                float ox, float oz, const float camera[3], const float ranges[2],
                                uint32_t world_seed) {
    const GrassWaveClimate *climate = &wave->climates[tile_z * WAVE_CHUNKS + tile_x];
    float rank_limit = climate->density * (255.0f / QLCG_GRASS_RANK_SPAN);
    uint32_t seed = world_seed ^ (uint32_t)chunk->center_cx * 73856093u ^ (uint32_t)chunk->center_cz * 19349663u;
    static const float density[2] = {21.0f, 4.0f};
    for (int z = 0; z < CHUNK_CELLS; ++z) for (int x = 0; x < CHUNK_CELLS; ++x) {
        int at = (tile_z * CHUNK_CELLS + z) * WAVE_MASK_SIZE + tile_x * CHUNK_CELLS + x;
        float cover = wave->cover[at] / 255.0f;
        if (cover < .06f) continue;
        float cx = ox + (x + .5f) * TERRAIN_GRID - CHUNK_SIZE * .5f - camera[0];
        float cz = oz + (z + .5f) * TERRAIN_GRID - CHUNK_SIZE * .5f - camera[2];
        uint32_t site = seed ^ (uint32_t)(z * CHUNK_CELLS + x) * 0x9e3779b9u;
        for (int lod = 0; lod < 2; ++lod) {
            float range = ranges[lod] + TERRAIN_GRID;
            if (cx * cx + cz * cz > range * range) continue;
            int n = (int)(density[lod] * cover + .5f);
            for (int i = 0; i < n && wave->count[lod] < WAVE_CAP[lod]; ++i) {
                uint32_t h = qlcg_hash_u32(site ^ (uint32_t)(i + 1 + lod * 37) * 0x85ebca6bu);
                uint8_t rank = (uint8_t)(1u + qlcg_hash_u32(h) % 255u);
                if (rank >= rank_limit) continue;
                float lx = (x + ((h & 65535u) + .5f) / 65536.0f) * TERRAIN_GRID - CHUNK_SIZE * .5f;
                float lz = (z + ((h >> 16) + .5f) / 65536.0f) * TERRAIN_GRID - CHUNK_SIZE * .5f;
                float dx = ox + lx - camera[0], dz = oz + lz - camera[2];
                if (dx * dx + dz * dz > ranges[lod] * ranges[lod]) continue;
                float bed = qlcg_region_height_at(chunk, lx, lz);
                if (bed < qlcg_region_water_at(chunk, lx, lz) + .05f) continue;
                float scale = (.70f + ((h >> 13) & 255u) * (.78f / 255.0f) + .12f * lod) * climate->scale;
                GrassTuft tuft = {lx, bed, lz, scale, h, rank, WATER_KIND_DRY};
                int index = WAVE_OFFSET[lod] + wave->count[lod]++;
                QlcgGrassInstance *instance = &wave->instances[index];
                grass_instance(instance, &tuft, chunk, &climate->grass, ox, oz);
                instance->water[3] = climate->density;
                static const float straw[] = {174.0f, 146.0f, 87.0f};
                float dry = .46f * climate->dry * (1.0f - instance->tip[3] / 255.0f);
                for (int ch = 0; ch < 3; ++ch)
                    instance->tip[ch] = (uint8_t)(qlcg_lerpf(instance->tip[ch], straw[ch], dry) + .5f);
            }
        }
    }
}

static void wave_sync_geometry(TerrainGrassWave *wave, const TerrainGrass *grass,
                               const TerrainRenderer *tr, const float camera[3], float distance) {
    float dx = camera[0] - wave->x, dz = camera[2] - wave->z;
    if (wave->geometry_ready && wave->distance == distance && wave->anchor_x == tr->anchor_x &&
        wave->anchor_z == tr->anchor_z && dx*dx + dz*dz < GRASS_CACHE_STEP * GRASS_CACHE_STEP) return;
    wave->count[0] = wave->count[1] = 0;
    wave->view_ready = false;
    if (!wave->painted_cover || !wave_geometry_init(wave, &grass->mesh)) return;
    float ranges[2] = {fminf(distance, WAVE_DISTANCE[0]) + GRASS_CACHE_STEP,
                       fminf(distance, WAVE_DISTANCE[1]) + GRASS_CACHE_STEP};
    const RegionStream *stream = wave->stream;
    for (int i = 0; i < stream->offset_count; ++i) {
        RegionStreamOffset offset = stream->offsets[i];
        if (offset.distance2 > 25) break;
        int cx = stream->center_cx + offset.x, cz = stream->center_cz + offset.z;
        int x = cx - wave->cx, z = cz - wave->cz;
        if (x < 0 || x >= WAVE_CHUNKS || z < 0 || z >= WAVE_CHUNKS) continue;
        const RegionData *chunk = grass_chunk(tr, stream, cx, cz);
        if (!chunk || !chunk->colors) continue;
        float ox = (float)((double)chunk->center_x - tr->anchor_x);
        float oz = (float)((double)chunk->center_z - tr->anchor_z);
        float bx = fmaxf(0.0f, fabsf(ox - camera[0]) - CHUNK_SIZE * .5f);
        float bz = fmaxf(0.0f, fabsf(oz - camera[2]) - CHUNK_SIZE * .5f);
        if (bx*bx + bz*bz > ranges[1] * ranges[1]) continue;
        wave_chunk_geometry(wave, chunk, x, z, ox, oz, camera, ranges, wave->world->opt.seed);
    }
    wave->geometry_ready = true;
    wave->x = camera[0];
    wave->z = camera[2];
    wave->distance = distance;
    wave->anchor_x = tr->anchor_x;
    wave->anchor_z = tr->anchor_z;
}

static void wave_sync_view(TerrainGrassWave *wave, const float camera[3], const float view[16],
                            float distance) {
    if (wave->view_ready && !memcmp(wave->view, view, sizeof(wave->view)) &&
        !memcmp(wave->camera, camera, sizeof(wave->camera))) return;
    wave->visible_count[0] = wave->visible_count[1] = 0;
    if (!wave->count[0] && !wave->count[1]) return;
    if (!wave->visible)
        wave->visible = malloc((WAVE_NEAR_CAP > WAVE_MID_CAP ? WAVE_NEAR_CAP : WAVE_MID_CAP) *
                               sizeof(*wave->visible));

    TerrainFrustum frustum;
    qlcg_frustum_set(&frustum, view);
    for (int lod = 0; lod < 2; ++lod) {
        const QlcgGrassInstance *source = wave->instances + WAVE_OFFSET[lod];
        int count = wave->count[lod];
        if (wave->visible) {
            const float end = fminf(distance, WAVE_DISTANCE[lod]) + .02f;
            count = 0;
            for (int i = 0; i < wave->count[lod]; ++i) {
                const QlcgGrassInstance *grass = source + i;
                float x = grass->x - camera[0], z = grass->z - camera[2];
                // 包住草尖的最大风摆
                float radius = 2.0f * grass->scale + .05f;
                if (x*x + z*z < end*end &&
                    qlcg_frustum_sphere(&frustum, x, grass->y - camera[1], z, radius))
                    wave->visible[count++] = *grass;
            }
            source = wave->visible;
        }
        if (count) {
            glBindBuffer(GL_ARRAY_BUFFER, wave->vbo[lod]);
            glBufferData(GL_ARRAY_BUFFER, count * sizeof(*source), source, GL_STREAM_DRAW);
        }
        wave->visible_count[lod] = count;
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    memcpy(wave->view, view, sizeof(wave->view));
    memcpy(wave->camera, camera, sizeof(wave->camera));
    wave->view_ready = true;
}

static void grass_wave_free(TerrainGrassWave *wave) {
    if (!wave) return;
    qlcg_gl_delete_vertex_arrays(2, wave->vao);
    qlcg_gl_delete_buffers(2, wave->vbo);
    qlcg_gl_delete_textures(1, &wave->texture);
    free(wave->instances);
    free(wave->visible);
    free(wave);
}
