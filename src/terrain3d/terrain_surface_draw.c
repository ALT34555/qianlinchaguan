#include "terrain_surface_draw.h"
#include "terrain_types.h"
#include "paint_surface.h"

enum { VERTS_PER_CHUNK = (CHUNK_CELLS + 1) * (CHUNK_CELLS + 1) };

void qlcg_terrain_queue_surface(TerrainRenderer *tr, TerrainDrawBatch *batch, int slot, bool far_lod) {
    const TerrainChunkGPU *g = &tr->chunks[slot];
    if (g->has_cutout) {
        if (g->cutout_idx_count) tr->cutout_slots[batch->cutout++] = (uint16_t)slot;
        return;
    }
    int i = batch->shared++;
    tr->md_count[i] = far_lod ? tr->terrain_lod_count : tr->terrain_idx_count;
    tr->md_index[i] = far_lod ? (void *)((size_t)tr->terrain_lod_off * sizeof(uint32_t)) : NULL;
    tr->md_base[i] = g->terrain_slot * VERTS_PER_CHUNK;
}

static void vertex_offset(size_t vertex, bool depth_only) {
    size_t base = vertex * sizeof(TerrainVert);
    if (depth_only) glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(TerrainVert),(void *)base);
    else qlcg_terrain_vertex_layout(base);
}

void qlcg_terrain_draw_surfaces(TerrainRenderer *tr, const TerrainDrawBatch *batch, bool depth_only) {
    if (!batch->shared && !batch->cutout) return;
    glBindVertexArray(tr->terrain_vao);
    glBindBuffer(GL_ARRAY_BUFFER,tr->terrain_vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,tr->terrain_ebo);
    if (batch->shared && glMultiDrawElementsBaseVertex) {
        glMultiDrawElementsBaseVertex(GL_TRIANGLES,tr->md_count,GL_UNSIGNED_INT,
                                     (const void *const *)tr->md_index,batch->shared,tr->md_base);
    } else {
        for (int i=0;i<batch->shared;i++) {
            vertex_offset(tr->md_base[i],depth_only);
            glDrawElements(GL_TRIANGLES,tr->md_count[i],GL_UNSIGNED_INT,tr->md_index[i]);
        }
    }
    for (int i=0;i<batch->cutout;i++) {
        const TerrainChunkGPU *g = &tr->chunks[tr->cutout_slots[i]];
        vertex_offset((size_t)g->terrain_slot * VERTS_PER_CHUNK,depth_only);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,g->cutout_ebo);
        glDrawElements(GL_TRIANGLES,g->cutout_idx_count,GL_UNSIGNED_INT,NULL);
    }
    if (batch->cutout || !glMultiDrawElementsBaseVertex) vertex_offset(0,depth_only);
    if (batch->cutout) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,tr->terrain_ebo);
}
