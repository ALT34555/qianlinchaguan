#include "world_road_internal.h"
#include "world_civ_internal.h"
#include "world_lot.h"

/* 暂存路网变更并保留旧边号 */
static bool copy_block(void **dst,const void *src,int count,size_t size) {
    if(!count) {*dst=NULL;return true;}
    *dst=malloc((size_t)count*size);
    if(*dst) memcpy(*dst,src,(size_t)count*size);
    return *dst!=NULL;
}
static bool stage_graph(MacroWorld *w,const RoadNetwork *old) {
    w->roads=NULL;
    RoadNetwork *n=qlcg_road_network(w);
    if(!n || !old) return n!=NULL;
    n->revision=old->revision;n->nodes_used=n->node_cap=old->nodes_used;
    n->edges_used=n->edge_cap=old->edges_used;n->points_used=n->point_cap=old->points_used;
    n->node_slots=old->node_slots;memcpy(n->owned,old->owned,sizeof(n->owned));
    return copy_block((void**)&n->nodes,old->nodes,n->nodes_used,sizeof(*n->nodes)) &&
           copy_block((void**)&n->edges,old->edges,n->edges_used,sizeof(*n->edges)) &&
           copy_block((void**)&n->points,old->points,n->points_used,sizeof(*n->points)) &&
           copy_block((void**)&n->node_table,old->node_table,n->node_slots,sizeof(*n->node_table));
}
static int split(MacroWorld *w,int id,RoadPoint p,int piece,int owner) {
    RoadNetwork *n=w->roads;RoadEdge old=n->edges[id];
    int at=qlcg_road_node(w,p,ROAD_JUNCTION,owner);
    if(at<0 || old.a==at || old.b==at) return at;
    RoadPoint shape[ROAD_CONTROLS];
    for(int i=0;i<old.count;i++) shape[i]=n->points[old.first+i];
    RoadPoint join=n->nodes[at].p;
    int left=piece,right=piece;
    if(left && hypot(qlcg_road_dx(w,join.x,shape[left-1].x),join.z-shape[left-1].z)<.24) left--;
    if(right<old.count && hypot(qlcg_road_dx(w,join.x,shape[right].x),join.z-shape[right].z)<.24) right++;
    int first=qlcg_road_link(w,old.a,at,shape,left,old.faction,old.tier,old.style,old.origin);
    int second=qlcg_road_link(w,at,old.b,shape+right,old.count-right,old.faction,old.tier,old.style,old.origin);
    if(first<0 || second<0) return -1;
    RoadEdge *a=n->edges+first,*b=n->edges+second;
    double ratio=a->length/(a->length+(double)b->length);
    a->materials=(uint32_t)llround(old.materials*ratio);b->materials=old.materials-a->materials;
    a->energy=(uint32_t)llround(old.energy*ratio);b->energy=old.energy-a->energy;
    a->draft_price=(uint32_t)llround(old.draft_price*ratio);b->draft_price=old.draft_price-a->draft_price;
    n->edges[id].retired=true;
    return at;
}
static int split_hit(MacroWorld *w,RoadLeg hit,RoadPoint snap,int owner) {
    const RoadEdge e=w->roads->edges[hit.edge];
    if(hit.start<.5f) return e.a;
    if(e.length-hit.start<.5f) return e.b;
    double dist=hit.start;
    for(int j=0;j<=e.count;j++) {
        RoadPoint a=qlcg_road_point(w->roads,&e,j),b=qlcg_road_point(w->roads,&e,j+1);
        dist-=hypot(qlcg_road_dx(w,a.x,b.x),b.z-a.z);
        if(dist<=.01 || j==e.count) return split(w,hit.edge,snap,j,owner);
    }
    return -1;
}
static int anchor(MacroWorld *w,RoadPoint p,double radius,int owner) {
    int existing=qlcg_road_find_node(w,p);
    if(existing>=0) return existing;
    RoadLeg hit;RoadPoint snap;
    if(qlcg_road_nearest(w,p,(float)radius,&hit)>=0 && qlcg_road_pose(w,&hit,0,&snap,NULL))
        return split_hit(w,hit,snap,owner);
    /* 隧洞出口端可能尚无地表边 */
    int closest=-1;
    for(int i=0;w->roads && i<w->roads->nodes_used;i++) {
        const RoadNode *n=w->roads->nodes+i;if(n->kind!=ROAD_PASS && n->kind!=ROAD_MINE) continue;
        double d=hypot(qlcg_road_dx(w,p.x,n->p.x),p.z-n->p.z);
        if(d<=radius) {radius=d;closest=i;}
    }
    return closest>=0?closest:qlcg_road_node(w,p,ROAD_JUNCTION,owner);
}
int qlcg_road_portal(MacroWorld *w,RoadPoint p,int owner) {
    RoadLeg hit;RoadPoint snap;
    int end=qlcg_road_node(w,p,ROAD_PASS,owner);
    if(end<0 || qlcg_road_nearest(w,p,CHUNK_SIZE,&hit)<0 || !qlcg_road_pose(w,&hit,0,&snap,NULL) ||
       !qlcg_road_land_line(w,p,snap,true)) return end;
    int approach=split_hit(w,hit,snap,owner);
    if(approach>=0 && end!=approach) {
        RoadNetwork *n=w->roads;
        for(int i=n->nodes[end].first;i>=0;) {
            const RoadEdge *e=n->edges+i;bool reverse=e->b==end;i=e->next[reverse];
            if(!e->retired && (reverse?e->a:e->b)==approach) return end;
        }
        qlcg_road_link(w,approach,end,NULL,0,owner,0,2,ROAD_NATURAL);
    }
    return end;
}
typedef struct {double t;RoadPoint p;int edge,piece;} Crossing;
static int crossing_order(const void *a,const void *b) {
    double x=((const Crossing*)a)->t,y=((const Crossing*)b)->t;return (x>y)-(x<y);
}
static bool crossings(const MacroWorld *w,RoadPoint a,RoadPoint b,Crossing **found,int *count,int *cap) {
    RoadNetwork *n=w->roads;
    double dx=qlcg_road_dx(w,a.x,b.x),dz=b.z-a.z;
    for(int i=0;i<n->edges_used;i++) {
        const RoadEdge *e=n->edges+i;if(e->tunnel || e->retired) continue;
        RoadPoint p=n->nodes[e->a].p;
        for(int j=0;j<=e->count;j++) {
            RoadPoint q=qlcg_road_point(n,e,j+1);
            double sx=qlcg_road_dx(w,p.x,q.x),sz=q.z-p.z,det=dx*sz-dz*sx;
            if(fabs(det)>.00001) {
                double x=qlcg_road_dx(w,a.x,p.x),z=p.z-a.z;
                double t=(x*sz-z*sx)/det,u=(x*dz-z*dx)/det;
                if(t>1.e-8 && t<1-1.e-8 && u>=0 && u<=1) {
                    if(!qlcg_road_reserve((void**)found,cap,*count+1,sizeof(**found))) return false;
                    (*found)[(*count)++]=(Crossing){t,qlcg_road_canonical(w,(RoadPoint){a.x+t*dx,a.z+t*dz}),i,j};
                }
            }
            p=q;
        }
    }
    if(*count>1) qsort(*found,(size_t)*count,sizeof(**found),crossing_order);
    return true;
}
/* 遍历路肩覆盖的相邻区块 */
static double point_segment(double x,double z,RoadPoint a,double dx,double dz) {
    double len=dx*dx+dz*dz;
    double t=len?fmax(0.,fmin(1.,((x-a.x)*dx+(z-a.z)*dz)/len)):0.;
    return hypot(x-a.x-t*dx,z-a.z-t*dz);
}
static bool touches_rect(RoadPoint a,RoadPoint b,QlcgParcel rect,double r) {
    double l=rect.x,n=rect.z,dx=b.x-a.x,dz=b.z-a.z,t0=0,t1=1;
    double origin[]={a.x,a.z},delta[]={dx,dz},low[]={l,n},high[]={l+rect.width,n+rect.depth};
    bool hits=true;
    for(int k=0;k<2;k++) {
        if(delta[k]==0) {if(origin[k]<low[k] || origin[k]>high[k]) hits=false;continue;}
        double u=(low[k]-origin[k])/delta[k],v=(high[k]-origin[k])/delta[k];
        t0=fmax(t0,fmin(u,v));t1=fmin(t1,fmax(u,v));
    }
    if(hits && t1>=t0) return true;
    for(int i=0;i<2;i++) {
        RoadPoint p=i?b:a;
        if(hypot(fmax(0.,fmax(l-p.x,p.x-high[0])),fmax(0.,fmax(n-p.z,p.z-high[1])))<r) return true;
        for(int j=0;j<2;j++) if(point_segment(l+rect.width*i,n+rect.depth*j,a,dx,dz)<r) return true;
    }
    return false;
}
typedef struct { const MacroWorld *world;QlcgParcel parcel;bool blocked; } RoadParcelCheck;
static void check_built_segment(const RoadSegment *segment,void *context) {
    RoadParcelCheck *check=context;
    const RoadEdge *edge=check->world->roads->edges+segment->edge;
    if(check->blocked || edge->origin==ROAD_NATURAL) return;
    RoadPoint a=segment->a,b=segment->b;
    double x=check->parcel.x+check->parcel.width*.5;
    double start=x+qlcg_road_dx(check->world,x,a.x);
    b.x=start+qlcg_road_dx(check->world,a.x,b.x);a.x=start;
    check->blocked=touches_rect(a,b,check->parcel,qlcg_road_width(edge->tier)*.5);
}
bool qlcg_road_built_parcel_clear(const MacroWorld *w,int x,int z,int width,int depth) {
    RoadParcelCheck check={w,{x,z,width,depth},false};
    qlcg_road_visit_rect(w,x,z,(double)x+width,(double)z+depth,check_built_segment,&check);
    return !check.blocked;
}
static bool crosses_parcel(const MacroWorld *w,RoadPoint a,RoadPoint b,int cx,int cz,double shoulder) {
    const QlcgLot *lot=qlcg_lot_at(w,cx,cz);
    if(!lot) return qlcg_civ_farm_chunk_type(w,cx,cz)!=0;
    if(lot->parcel_count) {
        for(unsigned i=0;i<lot->parcel_count;i++)
            if(touches_rect(a,b,qlcg_parcel_world(lot->parcels[i],cx,cz),shoulder)) return true;
    } else if(lot->type==LOT_CUSTOM || lot->type==LOT_PRESET || qlcg_chunk_is_farm(lot->type)) {
        return touches_rect(a,b,qlcg_parcel_world(qlcg_lot_footprint(lot),cx,cz),shoulder);
    }
    return false;
}
static bool permitted_line(const MacroWorld *w,const TerritoryFaction *f,RoadPoint a,RoadPoint b,int tier,bool check_plots) {
    b.x=a.x+qlcg_road_dx(w,a.x,b.x);
    double dx=b.x-a.x,dz=b.z-a.z;
    int x=(int)floor(a.x/32),z=(int)floor(a.z/32),end_x=(int)floor(b.x/32),end_z=(int)floor(b.z/32);
    int sx=(dx>0)-(dx<0),sz=(dz>0)-(dz<0);
    double tx=sx?((x+(sx>0))*32.-a.x)/dx:INFINITY,tz=sz?((z+(sz>0))*32.-a.z)/dz:INFINITY;
    for(;;) {
        for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) {
            int cx=x+i,cz=z+j;
            double shoulder=qlcg_road_width(tier)*.5;
            if(!touches_rect(a,b,(QlcgParcel){cx*32,cz*32,32,32},shoulder)) continue;
            QlcgCivTerritory t;
            if(f && (!qlcg_civ_territory_at(w,cx,cz,&t) || t.owner!=w || t.faction!=f)) return false;
            if(check_plots && crosses_parcel(w,a,b,cx,cz,shoulder)) return false;
        }
        if(x==end_x && z==end_z) return true;
        double next_x=x==end_x?INFINITY:tx,next_z=z==end_z?INFINITY:tz;
        if(next_x<=next_z) {x+=sx;tx+=32./fabs(dx);}
        if(next_z<=next_x) {z+=sz;tz+=32./fabs(dz);}
    }
}
bool qlcg_road_plan_line(const MacroWorld *w,const TerritoryFaction *f,RoadPoint a,RoadPoint b,int tier) {
    return w && f && (unsigned)tier<=1 && qlcg_road_in_world(w,qlcg_road_canonical(w,a)) &&
        qlcg_road_in_world(w,qlcg_road_canonical(w,b)) && permitted_line(w,f,a,b,tier,true) && qlcg_road_land_line(w,a,b,true);
}
typedef struct {
    int tier,style,owner,from,used,materials,energy,changes;
    const TerritoryFaction *territory;
    double length,credit;
    uint32_t prior_materials,prior_energy,prior_draft_price;
    RoadPoint via[ROAD_CONTROLS];
} Stroke;

static bool plan_charge(Stroke *s,RoadEdge *e) {
    if(s->changes++==0) {
        e->materials+=s->prior_materials;e->energy+=s->prior_energy;e->draft_price+=s->prior_draft_price;
    }
    if(!s->tier) return true;
    s->length+=e->length;
    double price=ceil(fmax(0.,s->length-s->credit)/16.);
    if(price>QLCG_CIV_RESOURCE_MAX) return false;
    uint32_t extra=(uint32_t)((int)price-s->materials);
    e->materials+=extra;e->draft_price+=extra;s->materials=(int)price;
    return true;
}
static bool same_controls(const MacroWorld *w,const RoadEdge *e,const Stroke *s,bool reverse) {
    if(e->count!=s->used) return false;
    for(int j=0;j<s->used;j++) {
        RoadPoint p=w->roads->points[e->first+(reverse?e->count-1-j:j)];
        if(hypot(qlcg_road_dx(w,p.x,s->via[j].x),p.z-s->via[j].z)>.20) return false;
    }
    return true;
}
static bool join(MacroWorld *w,Stroke *s,int to) {
    if(to<0 || s->from<0) return false;
    if(s->from==to) return !s->used;
    for(int i=w->roads->nodes[s->from].first;i>=0;) {
        RoadEdge *e=w->roads->edges+i;bool rev=e->b==s->from;
        if(!e->retired && !e->tunnel && (rev?e->a:e->b)==to && same_controls(w,e,s,rev)) {
            if(s->territory) {
                if((e->faction>=0 && e->faction!=s->owner) || e->tier>s->tier) return false;
                if(e->tier!=s->tier || e->style!=s->style) {
                    if(!plan_charge(s,e)) return false;
                    e->tier=(uint8_t)s->tier;e->style=(uint8_t)s->style;e->origin=ROAD_BUILT;e->faction=s->owner;
                    qlcg_road_invalidate(w);
                }
                s->from=to;s->used=0;return true;
            }
            if(s->owner>=0) return false;
            e->tier=(uint8_t)s->tier;e->style=(uint8_t)s->style;e->origin=ROAD_TEST;
            qlcg_road_invalidate(w);s->from=to;s->used=0;return true;
        }
        i=e->next[rev];
    }
    int id=qlcg_road_link(w,s->from,to,s->via,s->used,s->owner,s->tier,s->style,s->owner<0?ROAD_TEST:ROAD_BUILT);
    if(id<0) return false;
    if(s->owner>=0) {
        if(!plan_charge(s,w->roads->edges+id)) return false;
        if(!s->territory) w->roads->edges[id].draft_price=0;
    }
    s->from=to;s->used=0;return true;
}
static bool draw(MacroWorld *w,const RoadPoint *points,int count,Stroke *s) {
    s->from=anchor(w,points[0],3,s->owner);
    if(s->from<0) return false;
    RoadPoint a=w->roads->nodes[s->from].p;
    Crossing *hits=NULL;int cap=0;bool ok=true;
    for(int j=1;j<count && ok;j++) {
        RoadPoint b=qlcg_road_canonical(w,points[j]);
        int end=j==count-1?anchor(w,b,3,s->owner):qlcg_road_find_node(w,b);
        if(j==count-1 && end<0) {ok=false;break;}
        if(end>=0) b=w->roads->nodes[end].p;
        if(!permitted_line(w,s->territory,a,b,s->tier,true) || !qlcg_road_land_line(w,a,b,true)) {ok=false;break;}
        int used=0;
        ok=crossings(w,a,b,&hits,&used,&cap);
        for(int k=0;ok && k<used;k++) {
            Crossing h=hits[k];
            int node=w->roads->edges[h.edge].retired?anchor(w,h.p,.35,s->owner):split(w,h.edge,h.p,h.piece,s->owner);
            ok=join(w,s,node);
        }
        if(ok && end>=0) ok=join(w,s,end);
        else if(ok) s->via[s->used++]=b;
        a=b;
    }
    free(hits);return ok;
}
static bool apply(MacroWorld *w,const RoadPoint *p,int count,int tier,int style,const TerritoryFaction *f) {
    if(!w || !p || count<2 || count>ROAD_CONTROLS || (unsigned)tier>3 || (unsigned)style>3) return false;
    for(int i=0;i<count;i++) if(!qlcg_road_in_world(w,qlcg_road_canonical(w,p[i]))) return false;
    CivHousehold *h=f?qlcg_civ_household_mut(w,f):NULL;
    if(f && (!h || !qlcg_civ_player_is_leader(w,f))) return false;
    if(f) {
        QlcgCivTerritory land;
        if(!qlcg_civ_territory_at(w,(int)floor(p[0].x/CHUNK_SIZE),(int)floor(p[0].z/CHUNK_SIZE),&land) || land.faction!=f) return false;
    }
    RoadNetwork *old=w->roads;
    Stroke s={.tier=tier,.style=style,.owner=f?f->id:-1};
    bool ok=stage_graph(w,old) && draw(w,p,count,&s);
    if(ok && h) {
        ok=s.materials>0 && h->materials>=s.materials && h->energy>=s.energy;
        if(ok) {h->materials-=s.materials;h->energy-=s.energy;w->civ_economy->revision++;}
    }
    if(!ok) {qlcg_road_free(w);w->roads=old;return false;}
    RoadNetwork *next=w->roads;int previous=old?old->edges_used:0;
    for(int i=0;i<previous;i++) if(old->edges[i].retired!=next->edges[i].retired || old->edges[i].tier!=next->edges[i].tier ||
        old->edges[i].style!=next->edges[i].style) qlcg_road_changed(w,i);
    for(int i=previous;i<next->edges_used;i++) if(!next->edges[i].retired) qlcg_road_changed(w,i);
    w->roads=old;qlcg_road_free(w);w->roads=next;
    return true;
}
bool qlcg_road_plan_prepare(MacroWorld *w,const TerritoryFaction *f,const RoadPlanOp *ops,int count,RoadNetwork **result,int *materials) {
    if(!result || !materials) return false;
    *result=NULL;*materials=0;
    if(!w || !f || !ops || count<=0 || !qlcg_civ_player_is_leader(w,f)) return false;
    RoadNetwork *old=w->roads;
    bool ok=stage_graph(w,old);
    int total=0;
    for(int i=0;ok && i<count;i++) {
        const RoadPlanOp *op=ops+i;
        RoadEdge replaced={0};
        if(!op->count || op->reshape) {
            if((unsigned)op->remove_id>=(unsigned)w->roads->edges_used) {ok=false;break;}
            RoadEdge *e=w->roads->edges+op->remove_id;
            if(e->retired || e->tunnel || e->tier>1 || (e->faction>=0 && e->faction!=f->id)) {ok=false;break;}
            for(int j=0;ok && j<=e->count;j++)
                ok=permitted_line(w,f,qlcg_road_point(w->roads,e,j),qlcg_road_point(w->roads,e,j+1),e->tier,false);
            if(ok) {replaced=*e;e->retired=true;qlcg_road_invalidate(w);}
            if(!ok || !op->count) continue;
        }
        if(!op->points || op->count<2 || op->count>ROAD_CONTROLS || (unsigned)op->tier>1 || (unsigned)op->style>3) {ok=false;break;}
        for(int j=0;j<op->count && ok;j++) {
            RoadPoint p=qlcg_road_canonical(w,op->points[j]);
            ok=qlcg_road_in_world(w,p) && permitted_line(w,f,p,p,op->tier,true);
        }
        Stroke s={.tier=op->tier,.style=op->style,.owner=f->id,.territory=f,.credit=replaced.length,
            .prior_materials=replaced.materials,.prior_energy=replaced.energy,.prior_draft_price=replaced.draft_price};
        ok=ok && draw(w,op->points,op->count,&s) && s.changes && s.materials<=QLCG_CIV_RESOURCE_MAX-total;
        if(ok) total+=s.materials;
    }
    RoadNetwork *staged=w->roads;w->roads=old;
    if(!ok) {qlcg_road_dispose(staged);return false;}
    total=0;
    for(int i=0;i<staged->edges_used;i++) {
        if(!staged->edges[i].retired) total+=(int)staged->edges[i].draft_price;
        staged->edges[i].draft_price=0;
    }
    *result=staged;*materials=total;return true;
}
void qlcg_road_plan_install(MacroWorld *w,RoadNetwork *next) {
    RoadNetwork *old=w->roads;w->roads=next;
    for(int i=0;i<next->edges_used;i++) {
        const RoadEdge *e=next->edges+i;
        if(!old || i>=old->edges_used || e->retired!=old->edges[i].retired ||
           e->tier!=old->edges[i].tier || e->style!=old->edges[i].style) qlcg_road_changed(w,i);
    }
    qlcg_road_dispose(old);
}
bool qlcg_road_edit(MacroWorld *w,const RoadPoint *p,int count,int tier,int style) {
    return w && w->opt.play_mode==PLAY_MODE_LEISURE && apply(w,p,count,tier,style,NULL);
}
bool qlcg_road_build(MacroWorld *w,const RoadPoint *p,int count,const TerritoryFaction *f,int style) {
    return f && apply(w,p,count,1,style,f);
}
