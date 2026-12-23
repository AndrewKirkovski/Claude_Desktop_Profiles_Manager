/* Normalized geometry, straight-alpha BGRA output. All random choices use an explicit seed. */
#include "app.h"
#include <math.h>
#include <string.h>
#include "parameters.inc"
#define TAU 6.283185307179586
#define V(x) v[D_##x]
#define P(x) (V(x)*.01)
static double clip(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static double fract(double x) { return x-floor(x); }
static double length2(double x,double y) { return sqrt(x*x+y*y); }
static DWORD mix(DWORD a,DWORD b,double f)
{
    DWORD t=(DWORD)(clip(f)*256), s=256-t;
    return ((((a&0xff00ff)*s+(b&0xff00ff)*t)>>8)&0xff00ff) |
        ((((a&0xff00)*s+(b&0xff00)*t)>>8)&0xff00);
}
static DWORD over(DWORD under,DWORD color,double f)
{
    double a=clip(f), out=a+(under>>24)/255.*(1-a);
    if (!a) return under;
    return ((DWORD)(255*out+.5)<<24)|mix(under,color,a/out);
}
static DWORD hue(double h, double s)
{
    double x=fract(h)*6;
    int r=(int)(255*(1-s+s*clip(fabs(x-3)-1)));
    int g=(int)(255*(1-s+s*clip(2-fabs(x-2))));
    int b=(int)(255*(1-s+s*clip(2-fabs(x-4))));
    return (DWORD)RGB(b,g,r);
}
static double box(double x,double y,double rx,double ry,double radius)
{
    double a=fabs(x)-rx+radius,b=fabs(y)-ry+radius;
    return length2(max(a,0.),max(b,0.))+min(max(a,b),0.)-radius;
}
static double shape(int type,double x,double y,double r)
{
    double a=fabs(x), b=fabs(y);
    switch(type) {
    case 0: return box(x,y,.5,.5,r*.5);
    case 1: return (pow(pow(a,4)+pow(b,4),.25)-.5);
    case 2: return length2(x,y)-.5;
    case 3: return max(a*.866+b*.5,b)-.433;
    case 4: return max(max(a,b),(a+b)*.707)-.5;
    case 5: return (a+b-.5)*.707;
    case 6: return max(max(a-.43,-y-.47+.24*a),y-.5+.82*a+a*a);
    default: return 1.;
    }
}
typedef struct {
    const int *v;
    const DWORD *source,*image;
    const BYTE *mask;
    int size;
    double aa,rot,scale,cs,sn,px,py,mx,my;
} Scene;
static double coverage(const Scene *s,double d) {return clip(.5-d/s->aa);}
static DWORD canvas(const Scene *s,double x,double y,double d)
{
    const int *v=s->v;
    double t=x*s->cs+y*s->sn+.5, light=0;
    double u=x*s->px+y*s->py,w=y*s->px-x*s->py;
    double p=P(PITCH),a=fract(u/p)-.5,b=fract(w/p)-.5;
    DWORD c;
    if (V(SHAPE)==7) return 0;
    if (V(FILL)==0) t=0;
    if (V(FILL)==2) t=length2(x,y)*1.8;
    if (V(FILL)==3) t=fract(atan2(y,x)/TAU-V(ANGLE)/360.);
    c=mix(V(BASE),V(END),t);
    if (s->size*p>=2.2 || V(PATTERN)==4) {
        switch(V(PATTERN)){
        case 1: light=coverage(s,(fabs(a)-.22)*p); break;
        case 2: light=coverage(s,(length2(a,b)-.225)*p); break;
        case 3: light=coverage(s,(min(fabs(a),fabs(b))-.065)*p); break;
        case 4: light=coverage(s,u); break;
        case 5: light=((int)floor(u/p)+(int)floor(w/p))&1; break;
        }
    }
    c=mix(c,V(END),light*P(ALPHA));
    c=mix(c,0,P(SHADE)*clip(1+7*d)*.8);
    c=mix(c,y+x<0?0xffffff:0,P(BEVEL)*clip(1+18*d)*.65);
    c=mix(c,0xffffff,P(GLASS)*clip(.5-(y+.06+x*.22)/s->aa)*(.2-y*.38));
    if(V(BORDER)) c=mix(c,V(EDGE),coverage(s,-d-P(BORDER)));
    return over(0,c,coverage(s,d));
}
/* The original silhouette comes directly from the installed app when available.
   Other styles use a ray field so even small sizes can be rendered independently. */
static double symbol(const Scene *s,double x,double y,DWORD *ink)
{
    const int *v=s->v;
    double radius=length2(x,y), r=radius/s->scale;
    double turn,idx,delta,along,across,tip,width,d,cap,inside;
    int n=V(RAYS),ray;
    if (r>1.28) return 1;
    turn=fract(atan2(y,x)/TAU-s->rot-P(TWIST)*r/3.6);
    idx=floor(turn*n+.5);
    ray=(int)idx%n;
    delta=(turn-idx/n)*TAU;
    along=r*cos(delta);
    across=r*sin(delta);
    tip=1.-P(VARIATION)*(1.-P(MORPH))*(.5+.5*sin(ray*53.2+1.3))-(ray%2)*P(PULSE)*.76;
    width=(.11+P(WEIGHT)*2.1)/n;
    cap=min(width,tip*.4)*P(ROUND);
    d=box(along-tip*.5,across,tip*.5,width,cap);
    d=min(d,r-.155);
    if(V(STYLE)==0 && s->source) {
        int ix=(int)((r*cos(turn*TAU)*.41+.5)*128),iy=(int)((r*sin(turn*TAU)*.41+.5)*128);
        inside=0;
        if(ix>=0 && ix<128 && iy>=0 && iy<128) {
            DWORD c=s->source[iy*128+ix];
            inside=clip(((double)(c&255)-135)/112.)*((c>>24)/255.);
        }
        d=(.5-inside)*s->aa/s->scale;
    }
    if(V(GAP)) d=max(d,P(GAP)-r);
    if(V(CENTER)==1) d=max(d,P(HUB)-r);
    if(V(SECTORS)>1) d=max(d,(P(SPACE)*.5-fabs(fract((turn-V(PHASE)/360.)*V(SECTORS))-.5))*TAU*r/V(SECTORS));
    if(V(STYLE)==2) d=fabs(d)-max(.024,s->aa*.65/s->scale);
    *ink=(DWORD)V(INK);
    if(V(STYLE)==3 && ((ray/V(GROUP))&1)) *ink=(DWORD)V(INK2);
    if(V(STYLE)==4) *ink=mix(V(INK),V(INK2),.5+(x*s->cs+y*s->sn)/s->scale*.5);
    if(V(RAINBOW)) *ink=hue((V(HUE)+V(RANGE)*(double)ray/n)/360.,P(SAT));
    return d*s->scale;
}
static DWORD stamp(const Scene *s,DWORD c,double x,double y,double size,int mode,double opacity,BOOL cut)
{
    const int *v=s->v;
    int i=(int)((x/size+.5)*ART_SIDE),j=(int)((y/size+.5)*ART_SIDE);
    int k;
    double a;
    DWORD rgb;
    if (i<0||j<0||i>=ART_SIDE||j>=ART_SIDE||mode==2) return c;
    k=j*ART_SIDE+i;
    if(mode==1 && s->image) {
        DWORD pixel=s->image[k];
        a=(pixel>>24)/255.;
        if(!a) return c;
        rgb=RGB((BYTE)((pixel&255)/a),(BYTE)(((pixel>>8)&255)/a),(BYTE)(((pixel>>16)&255)/a));
    } else { a=s->mask ? s->mask[k]/255. : 0; rgb=(DWORD)V(LABEL); }
    return cut ? ((c&0xffffff)|((DWORD)((c>>24)*(1.-a*opacity))<<24)) : over(c,rgb,a*opacity);
}
static DWORD sample(const Scene *s,double x,double y)
{
    const int *v=s->v;
    static const int grids[]={0,12,16,20,24,32,48,64};
    int grid=grids[V(PIXEL)],m=V(MARK),i;
    double edge=shape(V(SHAPE),x,y,P(RADIUS)), u=x-P(X),w=y-P(Y);
    double q=x*s->mx+y*s->my,extent=P(EXTENT),opacity=P(STRENGTH);
    DWORD c=0,ink=0,other;
    double d,a;
    if(m==10) c=over(c,V(ACCENT),opacity*coverage(s,shape(V(SHAPE),x-(P(MX)-.5)*.36,y-(P(MY)-.5)*.36,P(RADIUS))));
    if(V(GLOW)) c=over(c,V(BASE),P(GLOW)*clip(1.-fabs(edge)*9));
    {
        DWORD bg=canvas(s,x,y,edge);
        c=over(c,bg,(bg>>24)/255.);
    }
    if(m==5) c=over(c,V(ACCENT),opacity*coverage(s,q-P(BALANCE)+.5)*coverage(s,edge));
    if(m==6) c=stamp(s,c,x,y,extent,V(MATERIAL),.42*opacity,FALSE);
    if(grid) {u=(floor(u*grid)+.5)/grid; w=(floor(w*grid)+.5)/grid;}
    if(V(SHADOW)) c=over(c,0,P(SHADOW)*.6*clip(.5-symbol(s,u-.018,w-.043,&other)/.08));
    for(i=V(ECHO);i>0;--i) {
        double f=coverage(s,symbol(s,u-i*P(DX),w-i*P(DY),&other));
        c=over(c,other,f*P(FADE)/i);
    }
    for(i=V(DEPTH);i>0;i-=2)
        c=over(c,V(STROKE),coverage(s,symbol(s,u-i*.006,w-i*.009,&other)));
    d=symbol(s,u,w,&ink);
    if(V(OUTLINE)) c=over(c,V(STROKE),coverage(s,d-P(OUTLINE)));
    a=coverage(s,d);
    if(V(STYLE)==5) c=(c&0xffffff)|((DWORD)((c>>24)*(1-a))<<24);
    else c=over(c,ink,a);
    if(V(CENTER)>=2 || m==8) {
        double radius=m==8 ? extent*.5 : P(HUB)*s->scale;
        c=over(c,V(ACCENT),coverage(s,length2(u,w)-radius));
        c=stamp(s,c,u,w,radius*1.7,m==8?V(MATERIAL):V(CENTER)-2,opacity,FALSE);
    }
    if(m==1) {
        static const int styles[]={0,2,0,5};
        double radius=extent*.5;
        double bx=x-(min(1.-radius,max(radius,P(MX)))-.5);
        double by=y-(min(1.-radius,max(radius,P(MY)))-.5);
        double bd=extent*shape(styles[V(BADGE)],bx/extent,by/extent,V(BADGE)==0?.46:0.);
        if(V(RIM)) c=over(c,V(EDGE),coverage(s,bd)*opacity);
        c=over(c,V(ACCENT),coverage(s,bd+P(RIM))*opacity);
        if(s->size*extent>=7) c=stamp(s,c,bx,by,extent*.72,V(MATERIAL),opacity*coverage(s,bd+P(RIM)),FALSE);
    } else if(m>=2 && m<=4) {
        double dist=m==2?fabs(q-.34)-extent*.24:m==3?fabs(x+.5-P(MX))-extent*.18:.5-y-extent*.4;
        c=over(c,V(ACCENT),opacity*coverage(s,max(edge,dist)));
    } else if(m==7) c=stamp(s,c,x,y,extent,V(MATERIAL),opacity,TRUE);
    else if(m==9 && fract(atan2(y,x)/TAU-V(TILT)/360.)*360<V(ARC))
        c=over(c,V(ACCENT),opacity*coverage(s,fabs(length2(x,y)-.445)-max(.018,P(RIM))));
    return c;
}

BOOL Design_Valid(const Design *d)
{
    int i;
    for(i=0;i<D_COUNT;i++) if(d->v[i]<g_spec[i].low || d->v[i]>g_spec[i].high) return FALSE;
    return TRUE;
}
void Design_Render(const Design *design,int size,DWORD *pixels,const DWORD *source,const DWORD *image,const BYTE *mask)
{
    Scene s={0};
    const int *v=design->v;
    int x,y,sub=size<=32?3:size<=96?2:1;
    s.size=size; s.v=v; s.source=source; s.image=image; s.mask=mask;
    s.rot=V(TURN)/360.; s.scale=P(SIZE)*.5;
    s.aa=1./(size*sub);
    s.cs=cos(V(ANGLE)*TAU/360); s.sn=sin(V(ANGLE)*TAU/360);
    s.px=cos(V(SLOPE)*TAU/360); s.py=sin(V(SLOPE)*TAU/360);
    s.mx=cos(V(TILT)*TAU/360); s.my=sin(V(TILT)*TAU/360);
    for(y=0;y<size;y++) for(x=0;x<size;x++) {
        unsigned int r=0,g=0,b=0,a=0;
        int i,j;
        for(i=0;i<sub;i++) for(j=0;j<sub;j++) {
            DWORD c=sample(&s,(x+(i+.5)/sub)/size-.5,(y+(j+.5)/sub)/size-.5);
            DWORD alpha=c>>24;
            r+=((c>>16)&255)*alpha; g+=((c>>8)&255)*alpha; b+=(c&255)*alpha; a+=alpha;
        }
        pixels[y*size+x]=a ? ((a/(DWORD)(sub*sub))<<24)|((r/a)<<16)|((g/a)<<8)|(b/a):0;
    }
}

static DWORD nextValue(DWORD *state)
{
    *state = *state*1664525u+1013904223u;
    return *state;
}
static void derive(Design *out,const Design *base, DWORD seed,BOOL preset)
{
    int i;
    int *v=out->v;
    DWORD state=seed*0x85ebca6bu;
    int family=(int)(seed%12);
    double h=preset ? fract(.615+seed*.381966) : (nextValue(&state)>>8)/16777216.;
    for(i=0;i<D_COUNT;i++) {
        const Parameter *p=&g_spec[i];
        v[i]=p->initial;
        if(!preset && (nextValue(&state)>>29)==0 && p->kind!=PARAM_LETTER)
            v[i]=p->low+(int)((nextValue(&state)>>5)%(DWORD)(p->high-p->low+1));
    }
    V(BASE)=(int)mix(hue(h,.84),0,.22);
    V(END)=(int)mix(hue(h+.14,.9),0,.52);
    V(ACCENT)=(int)mix(hue(h+.5,.89),0,.2);
    V(INK2)=(int)hue(h+.39,.58);
    V(INK)=0xffffff;
    V(LABEL)=0xffffff;
    V(SHAPE)=preset ? (int)((seed+seed/12)%7) : (int)(nextValue(&state)>>29)%7;
    V(FILL)=1+(int)(seed%3);
    V(STYLE)=1; V(SIZE)=V(SHAPE)==5?60:74;
    V(X)=V(Y)=0; V(RAYS)=8+(int)(seed%8);
    V(ANGLE)=(int)((seed*37)%360);
    V(WEIGHT)=48; V(VARIATION)=26;
    if(!preset) {
        V(ECHO)=V(PIXEL)=V(SHADOW)=V(MARK)=V(RAINBOW)=0;
        V(GAP)=V(DEPTH)=V(CENTER)=V(TWIST)=V(OUTLINE)=0;
        V(BORDER)=min(V(BORDER),4); V(SECTORS)=1; V(PULSE)=0;
        V(PATTERN)=(int)((nextValue(&state)>>12)%6);
    }
    switch(family) {
    case 0: V(STYLE)=0; V(GLASS)=48; break;
    case 1: V(TWIST)=55; V(STYLE)=3; break;
    case 2: V(MARK)=9; V(SIZE)=60; V(SHAPE)=2; break;
    case 3: V(MARK)=1; V(MX)=V(MY)=82; V(EXTENT)=37; break;
    case 4: V(MARK)=5; V(TILT)=130; V(STYLE)=0; break;
    case 5: V(STYLE)=4; V(CENTER)=1; V(PULSE)=35; break;
    case 6: V(STYLE)=2; V(SHAPE)=1; V(WEIGHT)=73; break;
    case 7: V(ECHO)=2; V(DX)=V(DY)=4; V(FADE)=54; V(SIZE)=66; break;
    case 8: V(BASE)=0x1a1930; V(FILL)=0; V(RAINBOW)=1; V(SAT)=68; V(GAP)=19; break;
    case 9: V(MARK)=8; V(EXTENT)=41; V(RAYS)=16; break;
    case 10: V(MARK)=2; V(DEPTH)=5; V(SHADOW)=64; break;
    case 11: V(MARK)=10; V(SHAPE)=7; V(INK)=V(BASE); V(STYLE)=3; V(TWIST)=-35; break;
    }
    if(!preset) {
        /* Retain authored details in some variants instead of resetting every effect. */
        for(i=0;i<D_COUNT;i++) if((nextValue(&state)>>29)<2) v[i]=base->v[i];
    }
    out->locks=base->locks;
    for(i=0;i<D_COUNT;i++) if((base->locks>>i)&1 || i==D_LETTER) v[i]=base->v[i];
}
void Design_Default(Design *d)
{
    int i;
    d->locks=0;
    for(i=0;i<D_COUNT;i++) d->v[i]=g_spec[i].initial;
}
void Design_Variant(Design *out,const Design *base,DWORD seed,BOOL preset)
{
    Design tmp;
    derive(&tmp,base,seed,preset);
    *out=tmp;
}

/* Compare visible pixels at taskbar scale, including silhouettes on both backgrounds. */
static double distance24(const DWORD *a,const DWORD *b)
{
    double sum=0;
    int i,channel;
    for(i=0;i<576;i++) {
        int aa=(int)(a[i]>>24),ba=(int)(b[i]>>24);
        for(channel=0;channel<24;channel+=8) {
            int diff=((int)((a[i]>>channel)&255)*aa-(int)((b[i]>>channel)&255)*ba)/255;
            int light=diff+ba-aa;
            sum+=diff*diff+light*light;
        }
    }
    return sqrt(sum/(576.*6.))/255.;
}

int Design_Rank(const Design *base,DWORD seed,const DWORD *source,const DWORD *image,const BYTE *mask,
                const DWORD *others,int count,Design *results,int *scores)
{
    enum { POOL=72 };
    typedef struct { Design recipe; DWORD pix[576]; double nearest,spread; } Trial;
    Trial *pool=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Trial)*POOL);
    int i,j,n;
    DWORD original[576];
    if(!pool) return 0;
    Design_Render(base,24,original,source,image,mask);
    for(i=0;i<POOL;i++) {
        Trial *t=pool+i;
        Design_Variant(&t->recipe,base,seed+(DWORD)i,FALSE);
        Design_Render(&t->recipe,24,t->pix,source,image,mask);
        t->nearest=1;
        t->spread=distance24(t->pix,original);
        for(j=0;j<count;j++) {
            double dist=distance24(t->pix,others+576*j);
            t->nearest=min(t->nearest,dist);
        }
        if(!count) t->nearest=t->spread;
    }
    for(n=0;n<12;n++) {
        double best=-1;
        int idx=-1;
        for(i=0;i<POOL;i++){
            double quality=pool[i].nearest*.62+pool[i].spread*.38;
            if(pool[i].spread>.003 && quality>best) {best=quality;idx=i;}
        }
        if(idx<0) break;
        results[n]=pool[idx].recipe;
        scores[n]=(int)(pool[idx].nearest*100+.5);
        for(i=0;i<POOL;i++){
            double diff=distance24(pool[i].pix,pool[idx].pix);
            pool[i].spread=min(pool[i].spread,diff);
        }
    }
    HeapFree(GetProcessHeap(),0,pool);
    for(i=1;i<n;i++) for(j=i;j>0&&scores[j]>scores[j-1];j--) {
        Design d=results[j]; int score=scores[j];
        results[j]=results[j-1]; results[j-1]=d;
        scores[j]=scores[j-1]; scores[j-1]=score;
    }
    return n;
}
