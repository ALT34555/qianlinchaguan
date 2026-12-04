#include "build_internal.h"
#include "ui/ui_sprite.h"
#include <math.h>
#include <stdio.h>

static const uint32_t colors[]={0x5289b4,0x98749e,0xbf5141,0xd79a50,0xf0d27d,0x619568,0xffffff,0x252a31};
static const int materials[]={QLCG_BMAT_BAMBOO,QLCG_BMAT_WOOD,QLCG_BMAT_GLASS,QLCG_BMAT_STONE,QLCG_BMAT_IRON,QLCG_BMAT_CLOTH};
static const int texture_choices[]={
    QLCG_MATERIAL_TEXTURE_NONE,QLCG_BMAT_WOOD,QLCG_BMAT_BAMBOO,
    QLCG_BMAT_CLOTH,QLCG_BMAT_STONE,QLCG_BMAT_BRICK,
    QLCG_BMAT_TILE,QLCG_BMAT_ROPE,QLCG_BMAT_THATCH,
    QLCG_BMAT_LEATHER,QLCG_BMAT_FUR,QLCG_BMAT_IRON,
    QLCG_BMAT_EARTH,QLCG_BMAT_PLASTER,QLCG_BMAT_WATER
};
enum { MATERIAL_LIST_Y=87, MATERIAL_ROW=30, MATERIAL_EDITOR_HEADER=28, MATERIAL_TEXTURE_ROW=30, MATERIAL_CONTROL_ROW=26 };

const char *build_material_label(int material) {
    const QlcgBuildingMaterialInfo *info=qlcg_building_material_info(material);
    char key[48];
    snprintf(key,sizeof(key),"build.surface.%s",info->key);
    return tr(key);
}

static const char *texture_label(int texture) {
    return texture==QLCG_MATERIAL_TEXTURE_NONE?tr("build.texture.none"):build_material_label(texture);
}

static int family_members(int family,int *members) {
    int count=0;
    for (int i=0;i<QLCG_BMAT_COUNT;i++) {
        if ((int)qlcg_building_material_info(i)->family!=family) continue;
        if (members) members[count]=i;
        count++;
    }
    return count;
}

BuildSurfaceHud build_surface_layout(UiContext *ui,const BuildHud *hud) {
    BuildSurfaceHud float_ui={0};
    const BuildSurface *edit=&build.surface;
    const QlcgSettlementPart *part=build_surface_selected();
    if (hud->unit<=0 || build.styles || !part) return float_ui;
    bool entrance=build_lot()->type==LOT_CUSTOM && qlcg_lot_entrance_candidate(part->model);
    int entrance_h=entrance?30:0;
    float left=hud->left.x+hud->left.w+8*hud->unit,right=hud->right.x-8*hud->unit;
    float top=hud->left.y,bottom=(hud->dock.h?hud->dock.y:hud->toggle.y)-6*hud->unit;
    int picker_height=edit->picker==SURFACE_COLOR?196:166,editor_height=0;
    if(edit->picker==SURFACE_MATERIAL) {
        const MacroWorld *home=qlcg_lot_material_world(build.world);
        int saved=(int)home->saved_material_count;
        bool custom=edit->family==SURFACE_CUSTOM_FAMILY;
        int rows=custom?qlcg_clampi(saved,0,SURFACE_PRESETS_PER_PAGE):(family_members(edit->family,NULL)+1)/2;
        int texture_rows=((int)(sizeof(texture_choices)/sizeof(*texture_choices))+2)/3;
        picker_height=edit->texture_picker?32+texture_rows*31+7:
            MATERIAL_LIST_Y+rows*MATERIAL_ROW+7+(custom && saved>SURFACE_PRESETS_PER_PAGE?28:0);
        editor_height=MATERIAL_EDITOR_HEADER;
        if(edit->editor_open) {
            bool textured=qlcg_material_texture(build_surface_controls(),edit->material)!=QLCG_MATERIAL_TEXTURE_NONE;
            int sliders=QLCG_MCTL_COUNT-(textured?0:1);
            editor_height+=MATERIAL_TEXTURE_ROW+sliders*MATERIAL_CONTROL_ROW+36;
        }
    }
    float height=fmaxf(190+entrance_h,picker_height+(editor_height?editor_height+6:0));
    float u=fminf(hud->unit,fminf((right-left)/(editor_height?406:384),(bottom-top)/height));
    if (u<=0) return float_ui;
    int quick=qlcg_clampi((int)(((bottom-top)/u-81-entrance_h)/35)-1,2,6);
    float w=144*u,h=(81+(quick+1)*35+entrance_h)*u,gap=10*u;
    float picker_w=edit->picker==SURFACE_MATERIAL?246*u:edit->picker==SURFACE_COLOR?212*u:0;
    float picker_h=picker_height*u;
    float sx=(left+right)*.5f,sy=(top+bottom)*.5f;
    bool projected=edit->has_point && build_project(ui,edit->point[0],edit->point[1],edit->point[2],&sx,&sy);
    float room_left=sx-left,room_right=right-sx;
    float extra=picker_w>0?picker_w+gap:0;
    float edge=26*u,need=w+extra+edge;
    bool on_left=room_left>=need || (room_right<need && room_left>=room_right);
    float x=on_left?qlcg_clampf(sx-edge-w,left+extra,right-w):qlcg_clampf(sx+edge,left,right-w-extra);
    float y=qlcg_clampf(sy-h*.49f,top,bottom-h);
    float picker_y=qlcg_clampf(y+28*u,top,bottom-picker_h-(editor_height?editor_height+6:0)*u);
    float_ui.panel=(UiRect){x,y,w,h};
    if (picker_w>0) {
        float_ui.picker=(UiRect){on_left?x-picker_w-gap:x+w+gap,picker_y,picker_w,picker_h};
        if(editor_height) {
            float_ui.editor=(UiRect){float_ui.picker.x,picker_y+picker_h+6*u,picker_w,editor_height*u};
            float px=build_font(ui,10,23*u);
            float_ui.material_value_width=ui_text_width_px(ui,UI_FACE_BODY,px,false,"100%")+4*u;
        }
    }
    float_ui.unit=u;float_ui.quick=quick;float_ui.entrance=entrance;
    float_ui.x=sx;float_ui.y=sy;
    float_ui.connected=projected && sx>=hud->safe.x && sx<hud->safe.x+hud->safe.w && sy>=top && sy<bottom;
    return float_ui;
}

static QlcgSavedMaterial builtin_sample(int material) {
    QlcgMaterialControls controls=qlcg_surface_controls(0,material,0);
    return (QlcgSavedMaterial){qlcg_material_pack(controls),(uint8_t)material,controls.texture_depth};
}

static void material_swatch(UiContext *ui,UiRect r,QlcgSavedMaterial material,uint32_t color) {
    if(!build_material_thumbnail(ui,r,material,color)) {
        char name[48];
        snprintf(name,sizeof(name),"build-mat-%s",qlcg_building_material_info(material.material)->key);
        ui_sprite_icon(ui,ui_sprite_by_name(name),r.x,r.y,r.w,UINT32_MAX);
    }
    ui_draw_border(ui,r.x,r.y,r.w,r.h,1,tk_of(ui,QL_LINE));
}

static UiRect strip_cell(UiRect col,float u,int row) {
    return (UiRect){col.x+6*u,col.y+(23+row*35)*u,32*u,32*u};
}

static void selected_cell(UiContext *ui,UiRect r,float u) {
    ui_draw_border(ui,r.x-2*u,r.y-2*u,r.w+4*u,r.h+4*u,2*u,tk_of(ui,QL_PRIMARY_UI));
    ui_draw_border(ui,r.x,r.y,r.w,r.h,fmaxf(1,u),tk_of(ui,QL_SURFACE_HI));
}

static void elbow(UiContext *ui,float x,float y,float tx,float ty,float thickness,uint32_t ink) {
    float mid=(x+tx)*.5f;
    ui_draw_line(ui,x,y,mid,y,thickness,ink);
    if (fabsf(y-ty)>.1f) ui_draw_line(ui,mid,y,mid,ty,thickness,ink);
    ui_draw_line(ui,mid,ty,tx,ty,thickness,ink);
}

static void color_picker(UiContext *ui,UiRect box,float u) {
    float pad=8*u,gap=3*u,w=box.w-2*pad;
    uint32_t dye=(uint32_t)build.surface.draft.slots[build.surface.source]&QLCG_DYE_MASK;
    ui_draw_rect(ui,box.x+pad,box.y+pad,w,21*u,ui_rgb_hex(build.surface.rgb,255));
    float swatch=(w-7*gap)/8;
    for (int i=0;i<8;i++) {
        int index=(i+6)%8;
        uint32_t rgb=colors[index];
        UiRect r={box.x+pad+i*(swatch+gap),box.y+34*u,swatch,20*u};
        ui_draw_rect(ui,r.x,r.y,r.w,r.h,ui_rgb_hex(rgb,255));
        bool selected=!(dye&QLCG_DYE_FACTION) && rgb==build.surface.rgb;
        ui_draw_border(ui,r.x,r.y,r.w,r.h,selected?2*u:1,tk_of(ui,selected?QL_PRIMARY_UI:QL_LINE));
        if (build_hit(ui,r) && ui->mouse_clicked) {build_surface_stage(0,rgb,true);ui_pointer_consume(ui);}
    }
    static const uint32_t faction_dyes[]={QLCG_DYE_FACTION_MAIN,QLCG_DYE_FACTION_TRIM};
    static const char *const faction_labels[]={"build.color.factionMain","build.color.factionTrim"};
    float half=(w-gap)*.5f;
    for(int i=0;i<2;i++) {
        UiRect r={box.x+pad+i*(half+gap),box.y+59*u,half,24*u};
        bool selected=dye==faction_dyes[i];
        if(build_button(ui,r,NULL,BI_NONE,selected)) build_surface_stage(0,faction_dyes[i],true);
        uint32_t rgb=qlcg_surface_dye_rgb(faction_dyes[i],build.faction->main_color,build.faction->trim_color);
        ui_draw_rect(ui,r.x+4*u,r.y+5*u,14*u,14*u,ui_rgb_hex(rgb,255));
        ui_draw_border(ui,r.x+4*u,r.y+5*u,14*u,14*u,1,tk_of(ui,QL_LINE));
        build_text(ui,(UiRect){r.x+21*u,r.y,r.w-24*u,r.h},11,selected,true,tr(faction_labels[i]),
            tk_of(ui,selected?QL_ON_PRIMARY:QL_INK));
    }
    for (int i=0;i<3;i++) {
        UiRect row={box.x+pad,box.y+(89+33*i)*u,w,28*u};
        build_panel(ui,row,QL_SURFACE_HI);
        int shift=16-8*i,value=(build.surface.rgb>>shift)&255;
        float end=18*u,left=row.x+49*u,right=row.x+row.w-23*u;
        if (build_button(ui,(UiRect){left,row.y+4*u,end,20*u},"−",BI_NONE,false)) value--;
        float level=(float)qlcg_clampi(value,0,255);
        build_slider(ui,(UiRect){left+end+3*u,row.y,right-left-end-6*u,row.h},i+1,&level,0,255);
        value=(int)lroundf(level);
        if (build_button(ui,(UiRect){right,row.y+4*u,end,20*u},"+",BI_NONE,false)) value++;
        value=qlcg_clampi(value,0,255);
        unsigned previous=(build.surface.rgb>>shift)&255;
        if ((unsigned)value!=previous)
            build_surface_stage(0,(build.surface.rgb&~(255u<<shift))|((uint32_t)value<<shift),true);
        char label[16];
        snprintf(label,sizeof(label),"%c %d","RGB"[i],value);
        build_text(ui,(UiRect){row.x+5*u,row.y,44*u,row.h},11,true,false,label,tk_of(ui,QL_INK));
    }
}

static bool material_entry(UiContext *ui,UiRect r,float u,QlcgSavedMaterial material,const char *label,bool selected) {
    bool hover=build_hit(ui,r);
    build_panel(ui,r,selected?QL_PRIMARY_UI:QL_SURFACE_HI);
    if(hover && !selected) ui_draw_rect(ui,r.x,r.y,r.w,r.h,tk_of(ui,QL_PRIMARY_SOFT));
    material_swatch(ui,(UiRect){r.x+3*u,r.y+3*u,20*u,20*u},material,qlcg_building_material_rgb(material.material));
    build_text(ui,(UiRect){r.x+28*u,r.y,r.w-32*u,r.h},11,true,false,label,
        tk_of(ui,selected?QL_ON_PRIMARY:QL_INK));
    if(!hover || !ui->mouse_clicked) return false;
    ui_pointer_consume(ui);
    return true;
}

static QlcgSavedMaterial texture_sample(int texture) {
    QlcgMaterialControls controls=qlcg_surface_controls(0,QLCG_BMAT_OTHER,0);
    controls.texture=(uint8_t)(texture+1);
    uint8_t depth=texture==QLCG_MATERIAL_TEXTURE_NONE?0:QLCG_MATERIAL_CONTROL_MAX;
    return (QlcgSavedMaterial){qlcg_material_pack(controls),QLCG_BMAT_OTHER,depth};
}

static void texture_picker(UiContext *ui,UiRect box,float u) {
    BuildSurface *edit=&build.surface;
    QlcgMaterialControls controls=build_surface_controls();
    int selected=qlcg_material_texture(controls,edit->material);
    uint32_t ink=tk_of(ui,QL_INK);
    build_text(ui,(UiRect){box.x+8*u,box.y+4*u,box.w-16*u,24*u},11,true,false,tr("build.control.texture"),ink);
    float width=(box.w-24*u)/3.f;
    for(int i=0;i<(int)(sizeof(texture_choices)/sizeof(*texture_choices));i++) {
        int texture=texture_choices[i];
        UiRect button={box.x+8*u+(i%3)*(width+4*u),box.y+(32+(i/3)*31)*u,width,26*u};
        if(!material_entry(ui,button,u,texture_sample(texture),texture_label(texture),texture==selected)) continue;
        if(texture!=selected) {
            controls.texture=(uint8_t)(texture+1);
            if(texture==QLCG_MATERIAL_TEXTURE_NONE) controls.texture_depth=0;
            build_surface_adjust(controls);
        }
        edit->texture_picker=false;
    }
}

static void saved_material_picker(UiContext *ui,UiRect box,float u) {
    BuildSurface *edit=&build.surface;
    const MacroWorld *home=qlcg_lot_material_world(build.world);
    int count=(int)home->saved_material_count;
    int last=count?(count-1)/SURFACE_PRESETS_PER_PAGE:0;
    if(last && build_hit(ui,box) && ui->wheel_delta) edit->preset_page+=ui->wheel_delta<0?1:-1;
    edit->preset_page=qlcg_clampi(edit->preset_page,0,last);
    int first=edit->preset_page*SURFACE_PRESETS_PER_PAGE;
    for(int i=0;i<SURFACE_PRESETS_PER_PAGE && first+i<count;i++) {
        unsigned index=(unsigned)(first+i);
        char label[64];
        snprintf(label,sizeof(label),"%s %u",tr("build.family.custom"),index+1);
        UiRect row={box.x+8*u,box.y+(MATERIAL_LIST_Y+i*MATERIAL_ROW)*u,box.w-16*u,26*u};
        if(material_entry(ui,row,u,home->saved_materials[index],label,edit->saved_material==index+1))
            build_surface_use_material(index);
    }
    if(last) {
        UiRect back={box.x+8*u,box.y+box.h-28*u,25*u,22*u},next=back;
        next.x=box.x+box.w-33*u;
        if(build_button(ui,back,NULL,BI_LEFT,false) && edit->preset_page>0) edit->preset_page--;
        if(build_button(ui,next,NULL,BI_RIGHT,false) && edit->preset_page<last) edit->preset_page++;
    }
}

static void material_picker(UiContext *ui,UiRect box,float u) {
    float pad=8*u,gap=4*u,region_w=box.w-2*pad;
    int family=build.surface.family;
    for (int i=0;i<=QLCG_BMAT_FAMILY_OTHER;i++) {
        char key[48];
        snprintf(key,sizeof(key),"build.family.%s",qlcg_building_material_family_key(i));
        float w=(region_w-2*gap)/3;
        UiRect r={box.x+pad+(i%3)*(w+gap),box.y+pad+(i/3)*26*u,w,22*u};
        if (build_button(ui,r,tr(key),BI_NONE,i==family) && i!=family) {
            int next[QLCG_BMAT_COUNT];
            if (family_members(i,next)) build_surface_stage(next[0],0,false);
        }
    }
    UiRect custom={box.x+pad,box.y+60*u,region_w,22*u};
    if(build_button(ui,custom,tr("build.family.custom"),BI_NONE,family==SURFACE_CUSTOM_FAMILY) &&
       family!=SURFACE_CUSTOM_FAMILY) {
        build.surface.family=SURFACE_CUSTOM_FAMILY;
        build.surface.editor_open=true;
    }
    if(family==SURFACE_CUSTOM_FAMILY) {saved_material_picker(ui,box,u);return;}
    int members[QLCG_BMAT_COUNT];
    int count=family_members(family,members);
    for (int i=0;i<count;i++) {
        int material=members[i];
        float w=(region_w-gap)*.5f;
        UiRect r={box.x+pad+(i%2)*(w+gap),box.y+(MATERIAL_LIST_Y+(i/2)*MATERIAL_ROW)*u,w,26*u};
        if(material_entry(ui,r,u,builtin_sample(material),build_material_label(material),material==build.surface.material))
            build_surface_stage(material,0,false);
    }
}

static void material_editor(UiContext *ui,UiRect box,float u,float value_width) {
    const char *const labels[QLCG_MCTL_COUNT]={
        "build.control.textureDepth","build.control.transparency","build.control.reflectivity",
        "build.control.smoothness","build.control.emission"
    };
    BuildSurface *edit=&build.surface;
    bool expanded=box.h>(MATERIAL_EDITOR_HEADER+1)*u;
    build_panel(ui,box,QL_SURFACE);
    UiRect head={box.x+5*u,box.y+4*u,box.w-10*u,22*u};
    if(build_button(ui,head,tr("build.materialEditor"),expanded?BI_UP:BI_DOWN,false)) {
        edit->editor_open=!expanded;
        edit->texture_picker=false;
    }
    if(!expanded) return;
    QlcgMaterialControls controls=build_surface_controls();
    int texture=qlcg_material_texture(controls,edit->material);
    UiRect texture_row={box.x+8*u,box.y+MATERIAL_EDITOR_HEADER*u,box.w-16*u,24*u};
    build_text(ui,(UiRect){texture_row.x+5*u,texture_row.y,73*u,texture_row.h},11,true,false,
        tr("build.control.texture"),tk_of(ui,QL_INK));
    UiRect choice={texture_row.x+82*u,texture_row.y,texture_row.w-82*u,texture_row.h};
    if(build_button(ui,choice,NULL,BI_NONE,edit->texture_picker)) edit->texture_picker=!edit->texture_picker;
    uint32_t choice_ink=tk_of(ui,edit->texture_picker?QL_ON_PRIMARY:QL_INK);
    QlcgSavedMaterial sample=texture_sample(texture);
    sample.texture_depth=controls.texture_depth;
    material_swatch(ui,(UiRect){choice.x+3*u,choice.y+3*u,18*u,18*u},sample,edit->rgb);
    build_text(ui,(UiRect){choice.x+26*u,choice.y,choice.w-48*u,choice.h},11,true,false,texture_label(texture),choice_ink);
    build_icon(ui,edit->texture_picker?BI_UP:BI_DOWN,choice.x+choice.w-16*u,choice.y+6*u,12*u,choice_ink);
    bool changed=false;
    int first=texture==QLCG_MATERIAL_TEXTURE_NONE?1:0;
    for(int i=first;i<QLCG_MCTL_COUNT;i++) {
        float y=MATERIAL_EDITOR_HEADER+MATERIAL_TEXTURE_ROW+(i-first)*MATERIAL_CONTROL_ROW;
        UiRect row={box.x+8*u,box.y+y*u,box.w-16*u,23*u};
        uint8_t *control=i==0?&controls.texture_depth:&controls.value[i];
        float level=*control;
        float value_x=row.x+row.w-value_width;
        build_slider(ui,(UiRect){row.x+82*u,row.y,value_x-row.x-82*u,row.h},i+4,&level,0,QLCG_MATERIAL_CONTROL_MAX);
        unsigned value=(unsigned)lroundf(level);
        if(value!=*control) {*control=(uint8_t)value;changed=true;}
        char percent[8];
        snprintf(percent,sizeof(percent),"%u%%",(value*100+QLCG_MATERIAL_CONTROL_MAX/2)/QLCG_MATERIAL_CONTROL_MAX);
        build_text(ui,(UiRect){row.x+5*u,row.y,75*u,row.h},11,true,false,tr(labels[i]),tk_of(ui,QL_INK));
        build_text(ui,(UiRect){value_x,row.y,value_width,row.h},10,false,true,percent,tk_of(ui,QL_INK));
    }
    if(changed) build_surface_adjust(controls);
    UiRect save={box.x+8*u,box.y+box.h-30*u,box.w-16*u,24*u};
    if(build_button(ui,save,tr("build.saveMaterial"),BI_NONE,true)) build_surface_save_material();
}

void build_surface_draw(UiContext *ui,const BuildSurfaceHud *floating) {
    if (floating->unit<=0) return;
    BuildSurface *edit=&build.surface;
    int shown_picker=edit->picker;
    UiRect box=floating->panel;
    float u=floating->unit;
    UiRect mat={box.x+21*u,box.y+28*u,44*u,box.h-(floating->entrance?86:56)*u};
    UiRect color={mat.x+58*u,mat.y,mat.w,mat.h};
    int quick=floating->quick,mat_row=0,color_row=0,mats[6];
    QlcgSurfaceFinish finish=edit->draft.slots[edit->source];
    bool faction_dye=(finish&QLCG_DYE_FACTION)!=0;
    if(faction_dye) edit->rgb=qlcg_surface_dye_rgb(finish,build.faction->main_color,build.faction->trim_color);
    for (int i=0;i<quick;i++) {
        mats[i]=materials[i];
        if (mats[i]==edit->material) mat_row=i+1;
        if (!faction_dye && colors[i]==edit->rgb) color_row=i+1;
    }
    if (!mat_row) {mats[quick-1]=edit->material;mat_row=quick;}
    UiRect m=strip_cell(mat,u,mat_row),c=strip_cell(color,u,color_row);

    uint32_t ink=tk_of(ui,QL_PRIMARY_UI);
    elbow(ui,m.x+m.w+2*u,m.y+m.h*.5f,c.x-2*u,c.y+c.h*.5f,fmaxf(1.4f,2*u),ink);
    if (floating->connected) {
        bool left=floating->x<box.x+box.w*.5f;
        UiRect edge=left?m:c;
        if (floating->x<box.x || floating->x>=box.x+box.w) {
            float start=left?edge.x-2*u:edge.x+edge.w+2*u;
            elbow(ui,start,edge.y+edge.h*.5f,floating->x,floating->y,fmaxf(1.4f,2*u),ink);
            ui_draw_rect(ui,floating->x-3*u,floating->y-3*u,6*u,6*u,ink);
        }
    }
    UiRect head={box.x,box.y,box.w,24*u};
    build_panel(ui,head,QL_SURFACE);
    build_text(ui,(UiRect){box.x+6*u,box.y,box.w*.49f-6*u,head.h},11,true,false,
        qlcg_lot_model(edit->model)->name,tk_of(ui,QL_INK));
    UiRect step={box.x+box.w*.49f,box.y+1*u,17*u,head.h-2*u};
    if (build_button(ui,step,NULL,BI_LEFT,false)) build_surface_step(-1);
    build_text(ui,(UiRect){step.x+step.w,box.y,box.w*.51f-2*step.w,head.h},11,true,true,
        build_material_label(edit->source),tk_of(ui,QL_PRIMARY_TEXT));
    step.x=box.x+box.w-step.w;
    if (build_button(ui,step,NULL,BI_RIGHT,false)) build_surface_step(1);

    UiRect strips[]={mat,color};
    for (int i=0;i<2;i++) {
        UiRect strip=strips[i],plus=strip_cell(strip,u,0);
        build_panel(ui,strip,QL_SURFACE);
        build_text(ui,(UiRect){strip.x,strip.y,strip.w,21*u},11,true,true,
            tr(i?"build.colorLabel":"build.materialLabel"),tk_of(ui,QL_INK));
        int picker=i?SURFACE_COLOR:SURFACE_MATERIAL;
        if (build_button(ui,plus,"+",BI_NONE,edit->picker==picker)) {
            edit->picker=edit->picker==picker?SURFACE_CLOSED:picker;
            edit->texture_picker=false;
            if (edit->picker) edit->restore_color=i!=0;
        }
        if (i && !color_row && edit->picker!=SURFACE_COLOR) {
            QlColor rgb=ql_rgb(edit->rgb);
            ui_draw_rect(ui,plus.x+1,plus.y+1,plus.w-2,plus.h-2,ui_rgb_hex(edit->rgb,255));
            build_text(ui,plus,16,true,true,"+",ql_luminance(rgb)>.36f?ui_rgb_hex(0x241d1e,255):ui_rgb_hex(0xfff6ee,255));
        }
        for (int slot=0;slot<quick;slot++) {
            UiRect cell=strip_cell(strip,u,slot+1);
            if (i) {
                ui_draw_rect(ui,cell.x,cell.y,cell.w,cell.h,ui_rgb_hex(colors[slot],255));
                ui_draw_border(ui,cell.x,cell.y,cell.w,cell.h,1,tk_of(ui,QL_LINE));
            } else {
                int material=mats[slot];
                QlcgSavedMaterial sample=builtin_sample(material);
                bool current=slot+1==mat_row;
                if(current) {
                    QlcgMaterialControls controls=build_surface_controls();
                    sample.controls=qlcg_material_pack(controls);
                    sample.texture_depth=controls.texture_depth;
                }
                material_swatch(ui,cell,sample,current?edit->rgb:qlcg_building_material_rgb(material));
            }
            if (build_hit(ui,cell)) {
                ui_draw_border(ui,cell.x,cell.y,cell.w,cell.h,1,tk_of(ui,QL_PRIMARY_UI));
                if (ui->mouse_clicked) {build_surface_stage(mats[slot],colors[slot],i==1);ui_pointer_consume(ui);}
            }
        }
        selected_cell(ui,i?c:m,u);
    }

    UiRect button={box.x,box.y+box.h-24*u,(box.w-6*u)*.5f,24*u};
    if (floating->entrance) {
        const QlcgSettlementPart *door=build_surface_selected();
        bool current=door && door->primary_entrance;
        UiRect entry={box.x,button.y-30*u,box.w,24*u};
        if (build_button(ui,entry,tr("build.primaryEntrance"),current?BI_CHECK:BI_NONE,current) && door)
            build_set_primary_entrance(edit->part);
    }
    if (build_button(ui,button,tr("build.restoreSurface"),BI_NONE,false)) build_surface_commit(true);
    button.x+=button.w+6*u;
    if (build_button(ui,button,tr("build.applySurface"),BI_NONE,true)) build_surface_commit(false);
    if (floating->picker.w>0 && edit->picker==shown_picker && shown_picker) {
        UiRect picker=floating->picker;
        build_panel(ui,picker,QL_SURFACE);
        ui_draw_rect(ui,picker.x,picker.y,picker.w,3*u,ink);
        if (edit->picker==SURFACE_COLOR) color_picker(ui,picker,u);
        else {
            if(edit->texture_picker) texture_picker(ui,picker,u);
            else material_picker(ui,picker,u);
            material_editor(ui,floating->editor,u,floating->material_value_width);
        }
    }
}
