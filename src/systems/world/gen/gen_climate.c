/* 球面气候、两季热输送与粗网格降水 */
#include "gen_climate.h"
#include "core/math_util.h"
#include "systems/world/world_infinite.h"
#include <stdlib.h>
#include <math.h>

static const double PI = 3.14159265358979323846;
static double gauss(double v, double m, double s) { double z=(v-m)/s; return exp(-z*z); }

void qlcg_gen_climate_wind(const WorldCreatorOptions *o, double lat_rad,
                           double *east, double *south) {
    double lat=qlcg_clampd(lat_rad,-PI/2,PI/2),deg=fabs(lat)*180/PI;
    double zonal=o->prograde?1.0:-1.0,scale=fmax(.25,cos(lat));
    int mode=o->monsoon_direction;
    if (mode>=0 && mode<360) {
        double mrad=mode*PI/180,monsoon=gauss(deg,18,13)*.6;
        double e=(-gauss(deg,12,15)+gauss(deg,48,14)-.8*gauss(deg,80,9))*zonal;
        double s=(lat>0?1:-1)*(.35*gauss(deg,18,15)-.22*gauss(deg,45,15)+.25*gauss(deg,72,12));
        *east=e/scale+monsoon*cos(mrad); *south=s+monsoon*sin(mrad);
        return;
    }
    if (mode==MONSOON_EASTERLY || mode==MONSOON_WESTERLY) {
        *east=mode==MONSOON_EASTERLY?-1.0:1.0; *south=0;
        return;
    }
    if (mode==MONSOON_POLAR_CYCLONE || mode==MONSOON_EQUATOR_CYCLONE) {
        double turn=mode==MONSOON_POLAR_CYCLONE?1.0:-1.0;
        double spiral=sin(lat)*cos(lat)*turn;
        *east=spiral/scale; *south=-.45*spiral;
        return;
    }
    double belt=sin(6*fabs(lat)),reverse=mode==MONSOON_REVERSED?-1.0:1.0;
    *east=-belt*zonal/scale*reverse;
    *south=(lat>0?1:-1)*.45*belt*reverse;
}

static int index_at(int cols, int rows, int x, int y) {
    if(rows==cols) return (y<0?0:y>=rows?rows-1:y)*cols+(x<0?0:x>=cols?cols-1:x);
    y=(y%(rows*2)+rows*2)%(rows*2);
    if (y>=rows) { y=rows*2-y-1; x+=cols/2; }
    return y*cols+(x%cols+cols)%cols;
}

static double sample4(const float *v, int i00, int i10, int i01, int i11, double tx, double ty) {
    return qlcg_mixd(qlcg_mixd(v[i00], v[i10], tx), qlcg_mixd(v[i01], v[i11], tx), ty);
}

static double read_at(int cols, int rows, const float *v, double x, double y) {
    int ix=(int)floor(x), iy=(int)floor(y);
    double tx=x-ix, ty=y-iy;
    return qlcg_mixd(qlcg_mixd(v[index_at(cols,rows,ix,iy)],v[index_at(cols,rows,ix+1,iy)],tx),
               qlcg_mixd(v[index_at(cols,rows,ix,iy+1)],v[index_at(cols,rows,ix+1,iy+1)],tx),ty);
}

typedef struct {
    float *memory, *temperature, *rainfall, *evaporation, *moisture;
    float *wind_e, *wind_s, *shadow, *heat, *season_amp, *monsoon_amp;
} ClimateField;

/* 黄赤交角对季节振幅的倍率 */
static double tilt_amp_scale(const WorldCreatorOptions *o) {
    double deg = o ? o->axial_tilt_deg : 23.5;
    deg = qlcg_clampd(deg, 0.0, 60.0);
    if (deg < 1e-6) return 0.0;
    return sin(deg * PI / 180.0) / sin(23.5 * PI / 180.0);
}

static int thermal(int cols, int rows, const WorldCreatorOptions *o, const float *land,
                   const float *peaks, const float *fraction, ClimateField *f) {
    int n=cols*rows;
    float *mem=calloc((size_t)n*10,sizeof(float));
    int *up=malloc((size_t)n*4*sizeof(int));
    double amp_scale=tilt_amp_scale(o);
    if (!mem||!up) { free(mem); free(up); return 0; }
    float *base=mem,*amplitude=base+n,*air=amplitude+n,*next=air+n;
    float *weights=next+n,*passage=weights+n*4;
    for (int y=0;y<rows;y++) {
        double lat=PI/2-(y+.5)*PI/rows;
        float row_temp=(float)(o->pole_temp+(o->equator_temp-o->pole_temp)*pow(cos(lat),1.4));
        double row_season=pow(fabs(sin(lat)),.7);
        for (int x=0;x<cols;x++) {
            int i=y*cols+x;
            if(o->map_mode==WORLD_MAP_INFINITE) {
                base[i]=qlcg_infinite_climate_base(o,x,y,cols,rows);
                amplitude[i]=(float)((4+8*fraction[i])*amp_scale*qlcg_infinite_climate_weight(x,y,cols,rows));
            } else {
                base[i]=row_temp;
                amplitude[i]=(float)((5+12*(double)fraction[i])*row_season*amp_scale);
            }
        }
    }
    for (int phase=-1;phase<=1;phase+=2) {
        for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
            int i=y*cols+x,k=i*4,hemisphere=y<rows/2?1:-1,winter=phase*hemisphere<0;
            double dx=qlcg_clampd(f->wind_e[i]*(winter?.3:.8),-1.3,1.3);
            double dy=qlcg_clampd(f->wind_s[i]*.3+hemisphere*(winter?.95:-.35),-1.3,1.3);
            double sx=x-dx,sy=y-dy,tx=sx-floor(sx),ty=sy-floor(sy);
            int ix=(int)floor(sx),iy=(int)floor(sy);
            up[k]=index_at(cols,rows,ix,iy); up[k+1]=index_at(cols,rows,ix+1,iy);
            up[k+2]=index_at(cols,rows,ix,iy+1); up[k+3]=index_at(cols,rows,ix+1,iy+1);
            weights[k]=(float)((1-tx)*(1-ty)); weights[k+1]=(float)(tx*(1-ty));
            weights[k+2]=(float)((1-tx)*ty); weights[k+3]=(float)(tx*ty);
            double barrier=0;
            for (int d=0;d<4;d++) barrier+=fmax(0,fmax(peaks[i],peaks[up[k+d]])-fmin(land[i],land[up[k+d]]))*(double)weights[k+d];
            passage[i]=(float)exp(-barrier/(winter?650:1300));
            air[i]=base[i]+phase*hemisphere*amplitude[i];
        }
        for (int pass=0;pass<16;pass++) {
            for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
                int i=y*cols+x,k=i*4,hemisphere=y<rows/2?1:-1;
                double local=base[i]+(double)phase*hemisphere*amplitude[i],source=0;
                for (int d=0;d<4;d++) source+=(double)air[up[k+d]]*weights[k+d];
                next[i]=(float)(local+(source-local)*(.7*fraction[i]*passage[i]));
            }
            float *tmp=air; air=next; next=tmp;
        }
        for (int i=0;i<n;i++) f->heat[i]=(float)(f->heat[i]+((double)air[i]-base[i])*.5);
    }
    for (int i=0;i<n;i++) f->heat[i]=(float)qlcg_clampd(f->heat[i],-6,6);
    for (int i=0;i<n;i++) f->season_amp[i]=amplitude[i];
    free(mem); free(up); return 1;
}

static int climate_base(int cols, int rows, const WorldCreatorOptions *o, const float *height,
                        const float *peaks, const float *fraction, ClimateField *f) {
    int n=cols*rows;
    f->memory=calloc((size_t)n*10,sizeof(float));
    float *mem=calloc((size_t)n*14,sizeof(float));
    int *up=malloc((size_t)n*4*sizeof(int));
    if (!f->memory||!mem||!up) { free(f->memory); free(mem); free(up); f->memory=NULL; return 0; }
    f->temperature=f->memory; f->rainfall=f->temperature+n;
    f->evaporation=f->rainfall+n; f->moisture=f->evaporation+n;
    f->wind_e=f->moisture+n; f->wind_s=f->wind_e+n; f->shadow=f->wind_s+n; f->heat=f->shadow+n;
    f->season_amp=f->heat+n; f->monsoon_amp=f->season_amp+n;
    float *land=mem,*barrier=land+n,*grad_e=barrier+n,*grad_s=grad_e+n;
    float *lift=grad_s+n,*lee=lift+n,*vapor=lee+n,*next=vapor+n,*weights=next+n,*frac=weights+4*n;
    for (int y=0;y<rows;y++) {
        double lat=PI/2-(y+.5)*PI/rows;
        double row_temp=o->pole_temp+(o->equator_temp-o->pole_temp)*pow(cos(lat),1.4);
        for (int x=0;x<cols;x++) {
            int i=y*cols+x;
            if(o->map_mode==WORLD_MAP_INFINITE)
                f->temperature[i]=qlcg_infinite_climate_base(o,x,y,cols,rows)-fmaxf(0,height[i])*.0065f*qlcg_infinite_climate_weight(x,y,cols,rows);
            else
                f->temperature[i]=(float)(row_temp-fmax(0,height[i])*.0065);
            land[i]=fmaxf(0,height[i]);
            barrier[i]=peaks?(float)(land[i]+((double)peaks[i]-land[i])*.65):land[i];
            frac[i]=fraction?fraction[i]:(height[i]>0?1.0f:0.0f);
        }
    }
    for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
        int i=y*cols+x;
        grad_e[i]=(float)((read_at(cols,rows,land,x+1,y)-read_at(cols,rows,land,x-1,y))*.5);
        grad_s[i]=(float)((read_at(cols,rows,land,x,y+1)-read_at(cols,rows,land,x,y-1))*.5);
    }
    double amp_scale=tilt_amp_scale(o);
    for (int y=0;y<rows;y++) {
        double lat=PI/2-(y+.5)*PI/rows,deg=fabs(lat)*180/PI;
        double ax,ay;
        qlcg_gen_climate_wind(o,lat,&ax,&ay);
        double speed=hypot(ax,ay);
        if (!speed) speed=1;
        double monsoon=gauss(deg,18,13)*.6;
        for (int x=0;x<cols;x++) {
            int i=y*cols+x;
            double ahead=0,behind=0;
            for (int k=1;k<=3;k++) {
                ahead=fmax(ahead,read_at(cols,rows,barrier,x+ax*k,y+ay*k)-land[i]);
                behind=fmax(behind,read_at(cols,rows,barrier,x-ax*k,y-ay*k)-land[i]);
            }
            double blocked=qlcg_smooth01d((ahead-150)/650),shadow=qlcg_smooth01d(behind/650);
            double tx=-grad_s[i],ty=grad_e[i],tl=hypot(tx,ty);
            if (!tl) tl=1;
            double sign=ax*tx+ay*ty>=0?1:-1;
            f->wind_e[i]=(float)(ax*(1-.6*blocked)+tx/tl*sign*.7*blocked*speed);
            f->wind_s[i]=(float)(ay*(1-.6*blocked)+ty/tl*sign*.7*blocked*speed);
            double land_frac=fraction?fraction[i]:(height[i]>0?1.0:0.0);
            f->monsoon_amp[i]=(float)qlcg_clampd(monsoon*(.45+.35*blocked+.20*land_frac)*
                                            (1-.35*shadow)*amp_scale,0,1);
            double v=ax*grad_e[i]+ay*grad_s[i];
            lift[i]=(float)(fmax(0,v)*(1+.8*blocked)/1700);
            lee[i]=(float)(fmax(0,-v)*(.5+1.2*shadow)/1700); f->shadow[i]=(float)shadow;
        }
    }
    if (!thermal(cols,rows,o,land,peaks?peaks:land,frac,f)) { free(mem); free(up); free(f->memory); f->memory=NULL; return 0; }
    float *ocean_vapor=grad_e;
    for (int i=0;i<n;i++) {
        double weight=o->map_mode==WORLD_MAP_INFINITE?qlcg_infinite_climate_weight(i%cols,i/cols,cols,rows):1;
        f->temperature[i]=(float)((double)f->temperature[i]+f->heat[i]*weight);
        f->evaporation[i]=(float)qlcg_clampd(650+(f->temperature[i]-5.0)*28,80,1900);
        if (height[i]<=0) ocean_vapor[i]=(float)(.65+.35*qlcg_clampd((f->temperature[i]+15.0)/45,0,1));
    }
    for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
        int i=y*cols+x,k=i*4;
        double sx=x-(double)f->wind_e[i],sy=y-(double)f->wind_s[i],tx=sx-floor(sx),ty=sy-floor(sy);
        int ix=(int)floor(sx),iy=(int)floor(sy);
        up[k]=index_at(cols,rows,ix,iy); up[k+1]=index_at(cols,rows,ix+1,iy);
        up[k+2]=index_at(cols,rows,ix,iy+1); up[k+3]=index_at(cols,rows,ix+1,iy+1);
        weights[k]=(float)((1-tx)*(1-ty)); weights[k+1]=(float)(tx*(1-ty));
        weights[k+2]=(float)((1-tx)*ty); weights[k+3]=(float)(tx*ty);
        vapor[i]=height[i]<=0?1.0f:0.0f;
    }
    int passes=(int)qlcg_clampd(cols/4,24,96); double decay=exp(-.005*128/cols);
    double row_base[128];
    for (int y=0;y<rows;y++) {
        double deg=fabs(PI/2-(y+.5)*PI/rows)*180/PI;
        row_base[y]=.05*128/cols*(.5+.65*gauss(deg,0,16)+.4*gauss(deg,50,13)-.3*gauss(deg,28,9));
    }
    for (int pass=0;pass<passes;pass++) {
        for (int y=0;y<rows;y++) {
            double base=row_base[y];
            for (int x=0;x<cols;x++) {
                int i=y*cols+x,k=i*4;
                double source=0; for (int d=0;d<4;d++) source+=(double)vapor[up[k+d]]*weights[k+d];
                double rate=source*qlcg_clampd(base+(double)lift[i]-lee[i],0,.75);
                f->rainfall[i]=(float)(f->rainfall[i]+rate);
                if (height[i]<=0) next[i]=ocean_vapor[i];
                else {
                    double recycled=fmax(0,source-rate)*decay+.03*qlcg_clampd(f->evaporation[i]/1200.0,0,1)*qlcg_clampd(source*.8+.2,.2,1);
                    next[i]=(float)qlcg_clampd(recycled-.06*f->shadow[i],0,1);
                }
            }
        }
        float *tmp=vapor; vapor=next; next=tmp;
    }
    for (int y=0;y<rows;y++) {
        double deg=fabs(PI/2-(y+.5)*PI/rows)*180/PI;
        double g22=.35+.8*gauss(deg,22,22);
        for (int x=0;x<cols;x++) {
            int i=y*cols+x;
            double conv=.08*qlcg_clampd(f->evaporation[i]/1200.0,0,1)*qlcg_clampd(vapor[i]*1.5,.35,1)*g22;
            f->rainfall[i]=(float)((f->rainfall[i]/(double)passes+conv)*18000*(cols/128.0)*o->precipitation);
        }
    }
    free(mem); free(up); return 1;
}

void qlcg_gen_climate(MacroWorld *w) {
    if (!w) return;
    int cols=w->columns,rows=w->rows,n=w->cell_count,c=cols>128?128:cols;
    int coarse_rows=qlcg_world_flat(w)?c:c/2;
    ClimateField f={0};
    float *mem=NULL,*coarse=NULL,*peaks=NULL,*fraction=NULL;
    if (cols>128) {
        int cn=c*coarse_rows;
        mem=calloc((size_t)cn*3+rows,sizeof(float));
        if (!mem) return;
        coarse=mem; peaks=coarse+cn; fraction=peaks+cn; float *row_cos=fraction+cn;
        for (int y=0;y<rows;y++) row_cos[y]=(float)cos(PI/2-(y+.5)*PI/rows);
        for (int y=0;y<coarse_rows;y++) for (int x=0;x<c;x++) {
            double sum=0,weight=0,land_weight=0,peak=0;
            for (int sy=y*rows/coarse_rows;sy<(y+1)*rows/coarse_rows;sy++) {
                double a=row_cos[sy];
                for (int sx=x*cols/c;sx<(x+1)*cols/c;sx++) {
                    double v=w->height[sy*cols+sx]; sum+=v*a; weight+=a;
                    if (v>0) land_weight+=a; peak=fmax(peak,v);
                }
            }
            int i=y*c+x; coarse[i]=(float)(sum/weight); peaks[i]=(float)peak; fraction[i]=(float)(land_weight/weight);
        }
    }
    if (!climate_base(c,coarse_rows,&w->opt,coarse?coarse:w->height,peaks,fraction,&f)) { free(mem); return; }
    int cn=c*coarse_rows;
    double *wind_speed=coarse?malloc((size_t)cn*sizeof(*wind_speed)):NULL;
    if (wind_speed) for (int i=0;i<cn;i++) {
        double speed=hypot(f.wind_e[i],f.wind_s[i]);
        wind_speed[i]=speed?speed:1;
    }
    w->season_amp=(float*)calloc((size_t)n,sizeof(float));
    w->monsoon_amp=(float*)calloc((size_t)n,sizeof(float));
    double scale=cols/(double)c;
    for (int y=0;y<rows;y++) {
        double lat=PI/2-(y+.5)*PI/rows;
        double base=w->opt.pole_temp+(w->opt.equator_temp-w->opt.pole_temp)*pow(cos(lat),1.4);
        double sy=(y+.5)/scale-.5;
        int iy=(int)floor(sy),ny=(int)floor(sy+.5);
        double ty=sy-iy;
        for (int x=0;x<cols;x++) {
            int i=y*cols+x;
            if (cols<=128) {
                w->rainfall[i]=f.rainfall[i]; w->temperature[i]=f.temperature[i]; w->evaporation[i]=f.evaporation[i];
                if (w->season_amp) w->season_amp[i]=f.season_amp[i];
                if (w->monsoon_amp) w->monsoon_amp[i]=f.monsoon_amp[i];
            } else {
                double sx=(x+.5)/scale-.5;
                int ix=(int)floor(sx),nx=(int)floor(sx+.5);
                double tx=sx-ix;
                int i00=index_at(c,coarse_rows,ix,iy),i10=index_at(c,coarse_rows,ix+1,iy);
                int i01=index_at(c,coarse_rows,ix,iy+1),i11=index_at(c,coarse_rows,ix+1,iy+1);
                int near=index_at(c,coarse_rows,nx,ny);
                double we=f.wind_e[near],ws=f.wind_s[near];
                double speed=wind_speed?wind_speed[near]:hypot(we,ws); if (!speed) speed=1;
                double east=fmax(0,w->height[index_at(cols,rows,x+2,y)])-fmax(0,w->height[index_at(cols,rows,x-2,y)]);
                double south=fmax(0,w->height[index_at(cols,rows,x,y+2)])-fmax(0,w->height[index_at(cols,rows,x,y-2)]);
                double slope=(we*east+ws*south)*.25/speed;
                double fine=qlcg_clampd(1+slope/220*(slope>0?1.25:1.15*(.5+.5*f.shadow[near])),.2,3);
                w->rainfall[i]=(float)(sample4(f.rainfall,i00,i10,i01,i11,tx,ty)*fine);
                w->temperature[i]=(float)(base-fmax(0,w->height[i])*.0065+sample4(f.heat,i00,i10,i01,i11,tx,ty));
                w->evaporation[i]=(float)qlcg_clampd(650+(w->temperature[i]-5.0)*28,80,1900);
                if (w->season_amp) w->season_amp[i]=(float)sample4(f.season_amp,i00,i10,i01,i11,tx,ty);
                if (w->monsoon_amp) w->monsoon_amp[i]=(float)sample4(f.monsoon_amp,i00,i10,i01,i11,tx,ty);
            }
        }
    }
    double total=0,area=0;
    for (int i=0;i<n;i++) { total+=(double)w->rainfall[i]*w->areas[i]; area+=w->areas[i]; }
    double mean=total/area,factor=mean>0?985.5*w->opt.precipitation/mean:0;
    for (int i=0;i<n;i++) {
        w->rainfall[i]=(float)(w->rainfall[i]*factor);
        w->moisture[i]=(float)(qlcg_clampd(w->rainfall[i]/fmax(150,w->evaporation[i]),0,2)/2);
    }
    free(wind_speed); free(f.memory); free(mem);
}
