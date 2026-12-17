#define PF_DEEP_COLOR_AWARE 1
#include "AEConfig.h"
#include "AE_Effect.h"
#include "AE_EffectCB.h"
#include "Param_Utils.h"
#include "PluginConfig.h"
#include "Core.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <new>
namespace {
static_assert(GF_VERSION==PF_VERSION(0,3,0,PF_Stage_DEVELOP,1));
static_assert(GF_OUT_FLAGS==(PF_OutFlag_DEEP_COLOR_AWARE|PF_OutFlag_NON_PARAM_VARY));
static_assert(GF_OUT_FLAGS2==(PF_OutFlag2_SUPPORTS_SMART_RENDER|PF_OutFlag2_FLOAT_COLOR_AWARE|PF_OutFlag2_SUPPORTS_THREADED_RENDERING|PF_OutFlag2_REVEALS_ZERO_ALPHA));
enum Id { INPUT, GRID,COLS,ROWS,GAP,CENTER,AREA_W,AREA_H,GRID_END,
 FLOW,MODE,FOCUS,STRENGTH,SEED,DENSITY,SCALE,SPEED,PHASE,LOOP,PERIOD,FLOW_END,
 PALETTE,BLUE,RED,WHITE,CYAN,PAL_END,DRIVE,TRANSPARENT_BG,
 LAYERS,MAP_LAYER,CHANNEL,INFLUENCE,COLOR_MIX,ATLAS_LAYER,LAYERS_END,
 INPUT_GROUP,SOURCE,THRESHOLD,INVERT,BLEND,PREVIEW,INPUT_END,COUNT };
PF_Err setup(PF_InData* in_data,PF_OutData* out_data){
    PF_ParamDef def;
#define RESET() std::memset(&def,0,sizeof(def))
#define NUM(label,lo,hi,init,id) do{RESET();PF_ADD_FLOAT_SLIDERX(label,lo,hi,lo,hi,init,PF_Precision_HUNDREDTHS,0,0,id);}while(0)
    RESET();PF_ADD_TOPIC("矩阵布局",GRID);
    RESET();PF_ADD_SLIDER("列数",12,80,12,80,40,COLS);
    RESET();PF_ADD_SLIDER("行数",18,120,18,120,60,ROWS);
    NUM("格内留白 (%)",0,70,13,GAP);
    RESET();PF_ADD_POINT("矩阵中心",50,42.5,0,CENTER);
    NUM("可用宽度 (%)",1,200,91.2,AREA_W);
    NUM("可用高度 (%)",1,200,79.5,AREA_H);
    RESET();PF_END_TOPIC(GRID_END);
    RESET();PF_ADD_TOPIC("流场与运动",FLOW);
    RESET();PF_ADD_POPUP("模式",5,1,"自由流动|吸引|扩散|旋涡|扫过",MODE);
    RESET();PF_ADD_POINT("流场中心",50,50,0,FOCUS);
    NUM("作用强度",0,3,1,STRENGTH);
    RESET();PF_ADD_SLIDER("随机种子",0,999,0,999,3,SEED);
    NUM("图案密度 (%)",0,100,51,DENSITY);
    NUM("团块大小",.25,4,1,SCALE);
    NUM("流速",0,3,1,SPEED);
    NUM("演化偏移 (秒)",-100,100,0,PHASE);
    RESET();PF_ADD_CHECKBOX("往返循环","",0,0,LOOP);
    NUM("循环周期 (秒)",.1,60,5,PERIOD);
    RESET();PF_END_TOPIC(FLOW_END);
    RESET();PF_ADD_TOPIC("符号配色",PALETTE);
    RESET();PF_ADD_COLOR("圆环",18,98,255,BLUE);
    RESET();PF_ADD_COLOR("条纹",255,65,44,RED);
    RESET();PF_ADD_COLOR("方块",241,246,255,WHITE);
    RESET();PF_ADD_COLOR("小叉",72,236,255,CYAN);
    RESET();PF_END_TOPIC(PAL_END);
    NUM("音频驱动",0,1,0,DRIVE);
    RESET();PF_ADD_CHECKBOX("透明背景","",0,0,TRANSPARENT_BG);
    RESET();PF_ADD_TOPIC("图层驱动",LAYERS);
    RESET();PF_ADD_LAYER("驱动图层",PF_LayerDefault_NONE,MAP_LAYER);
    RESET();PF_ADD_POPUP("采样通道",3,1,"Alpha|亮度|仅颜色",CHANNEL);
    NUM("分布影响 (%)",0,100,100,INFLUENCE);
    NUM("颜色混合 (%)",0,100,0,COLOR_MIX);
    RESET();PF_ADD_LAYER("符号图集 2×2",PF_LayerDefault_NONE,ATLAS_LAYER);
    RESET();PF_END_TOPIC(LAYERS_END);
    RESET();PF_ADD_TOPIC("输入与明暗分段",INPUT_GROUP);
    RESET();PF_ADD_POPUP("驱动来源",5,1,"自动（外部或内置）|当前图层|内置流场|混合（当前与内置）|外部图层分段",SOURCE);
    NUM("亮度阈值 (%)",0,100,20,THRESHOLD);
    RESET();PF_ADD_CHECKBOX("亮度反转","",0,0,INVERT);
    NUM("混合时输入占比 (%)",0,100,50,BLEND);
    RESET();PF_ADD_CHECKBOX("输入预览","",0,0,PREVIEW);
    RESET();PF_END_TOPIC(INPUT_END);
    out_data->num_params=COUNT;
    return PF_Err_NONE;
}
// AE can return only the non-empty subrectangle, even for a full request.
// Coordinates are normalized against the reference layer, never the cropped buffer.
struct Source {
    const PF_EffectWorld* world=nullptr;
    int width=0,height=0;
    bool atlas=false;
    template<class P,int Max>
    static gf::RGBA sample(const void* context,float u,float v){
        const auto& src=*static_cast<const Source*>(context);
        const auto w=src.world;
        if(!w||!w->data||src.width<1||src.height<1)return {};
        const float x=u*src.width-.5f, y=v*src.height-.5f;
        const int ix=int(std::floor(x)),iy=int(std::floor(y));
        const float tx=x-ix,ty=y-iy;
        auto bound=[&](int i,int n,float pos){
            if(!src.atlas||n<2)return std::clamp(i,0,n-1);
            return pos<.5f?std::clamp(i,0,n/2-1):std::clamp(i,n/2,n-1);
        };
        gf::RGBA out{};
        for(int j=0;j<2;++j){
            const int py=bound(iy+j,src.height,v)-w->origin_y;
            if(py<0||py>=w->height)continue;
            const auto row=reinterpret_cast<const P*>(reinterpret_cast<const char*>(w->data)+std::ptrdiff_t(py)*w->rowbytes);
            for(int i=0;i<2;++i){
                const int px=bound(ix+i,src.width,u)-w->origin_x;
                if(px<0||px>=w->width)continue;
                const auto& p=row[px];
                const float k=(i?tx:1-tx)*(j?ty:1-ty)/Max;
                out.r+=p.red*k;out.g+=p.green*k;out.b+=p.blue*k;out.a+=p.alpha*k;
            }
        }
        return out;
    }
    gf::Image image(int depth)const{
        if(width<=0||height<=0)return {};
        if(depth==32)return {this,sample<PF_PixelFloat,1>};
        if(depth==16)return {this,sample<PF_Pixel16,PF_MAX_CHAN16>};
        return {this,sample<PF_Pixel8,255>};
    }
};

struct Snapshot{
    Source map,atlas;
    int mapId=MAP_LAYER;
    bool preview=false;
    gf::Settings s;
    int w,h;
    float dx,dy;
    double time;
};
Snapshot snapshot(PF_InData* in_data, PF_ParamDef** p){
    Snapshot b{};
    b.w=in_data->width;b.h=in_data->height;
    b.time=double(in_data->current_time)/in_data->time_scale;
    b.dx=float(in_data->downsample_x.den)/in_data->downsample_x.num;
    b.dy=float(in_data->downsample_y.den)/in_data->downsample_y.num;
    auto& s=b.s;
    auto val=[&](int i){return float(p[i]->u.fs_d.value);};
    s.channel=p[CHANNEL]->u.pd.value;
    s.influence=val(INFLUENCE)/100;s.colorMix=val(COLOR_MIX)/100;
    const int source=p[SOURCE]->u.pd.value;
    if(source==2||source==4)b.mapId=INPUT;
    if(source==3)b.mapId=-1;
    s.bands=(source==2||source==4||source==5);
    s.threshold=val(THRESHOLD)/100;
    s.invert=p[INVERT]->u.bd.value;
    if(s.bands)s.influence=source==4?val(BLEND)/100:1.f;
    b.preview=p[PREVIEW]->u.bd.value;
    s.cols=p[COLS]->u.sd.value;s.rows=p[ROWS]->u.sd.value;s.seed=p[SEED]->u.sd.value;
    s.mode=p[MODE]->u.pd.value;
    s.gap=val(GAP)/100;s.areaW=val(AREA_W)/100;s.areaH=val(AREA_H)/100;
    s.layoutX=p[CENTER]->u.td.x_value/65536.f*b.dx/b.w;
    s.layoutY=p[CENTER]->u.td.y_value/65536.f*b.dy/b.h;
    s.cx=p[FOCUS]->u.td.x_value/65536.f*b.dx/b.w;
    s.cy=p[FOCUS]->u.td.y_value/65536.f*b.dy/b.h;
    s.strength=val(STRENGTH);s.density=val(DENSITY)/100;s.scale=val(SCALE);
    s.speed=val(SPEED);s.phase=val(PHASE);s.loop=p[LOOP]->u.bd.value;s.period=val(PERIOD);
    s.drive=val(DRIVE);s.transparent=p[TRANSPARENT_BG]->u.bd.value;
    for(int j=0;j<4;j++){
        auto c=p[BLUE+j]->u.cd.value;
        s.colors[j][0]=c.red/255.f;s.colors[j][1]=c.green/255.f;s.colors[j][2]=c.blue/255.f;
    }
    return b;
}
PF_Err pre(PF_InData* in_data,PF_PreRenderExtra* ex){
    PF_ParamDef defs[COUNT]={};PF_ParamDef* p[COUNT]={};
    // Copy values immediately. No handles or layer streams are retained.
    for(int i=1;i<COUNT;i++){
        if(i==INPUT_GROUP||i==INPUT_END||i==GRID||i==GRID_END||i==FLOW||i==FLOW_END||i==PALETTE||i==PAL_END||i==LAYERS||i==LAYERS_END||i==MAP_LAYER||i==ATLAS_LAYER)continue;
        PF_ParamDef param{};
        PF_Err e=PF_CHECKOUT_PARAM(in_data,i,in_data->current_time,in_data->time_step,in_data->time_scale,&param);
        if(e)return e;
        defs[i]=param;p[i]=&defs[i];
        e=PF_CHECKIN_PARAM(in_data,&param);if(e)return e;
    }
    auto state=snapshot(in_data,p);
    for(int id:{state.mapId,int(ATLAS_LAYER)}){
        if(id<0)continue;
        PF_RenderRequest req=ex->input->output_request;
        req.rect={0,0,30000,30000};
        if(id==INPUT){
            req.rect.right=A_long(std::ceil(state.w/state.dx));
            req.rect.bottom=A_long(std::ceil(state.h/state.dy));
        }
        req.channel_mask=PF_ChannelMask_ARGB;
        PF_CheckoutResult result{};
        auto e=ex->cb->checkout_layer(in_data->effect_ref,id,id,&req,in_data->current_time,
            in_data->time_step,in_data->time_scale,&result);
        if(e)return e;
        auto& src=id==ATLAS_LAYER?state.atlas:state.map;
        src.width=int(std::ceil(result.ref_width/state.dx));
        src.height=int(std::ceil(result.ref_height/state.dy));
        src.atlas=id==ATLAS_LAYER;
    }
    auto b=new Snapshot(state);
    auto o=ex->output;
    o->pre_render_data=b;
    o->delete_pre_render_data_func=[](void* ptr){delete static_cast<Snapshot*>(ptr);};
    PF_LRect bounds{0,0,A_long(std::ceil(b->w/double(b->dx))),A_long(std::ceil(b->h/double(b->dy)))};
    o->max_result_rect=bounds;
    auto r=ex->input->output_request.rect;
    r.left=std::max(r.left,bounds.left);r.top=std::max(r.top,bounds.top);
    r.right=std::min(r.right,bounds.right);r.bottom=std::min(r.bottom,bounds.bottom);
    o->result_rect=(r.right>r.left&&r.bottom>r.top)?r:PF_LRect{};
    return PF_Err_NONE;
}
template<class Pixel,int Max>
PF_Err paint(PF_InData* in_data,PF_EffectWorld* out,const Snapshot& b,bool smart){
    if(!out||!out->width||!out->height)return PF_Err_NONE;
    if(!out->data)return PF_Err_INTERNAL_STRUCT_DAMAGED;
    gf::Frame frame(b.s,b.w,b.h,b.time);
    const int ox=smart?out->origin_x:0,oy=smart?out->origin_y:0;
    auto convert=[](float c){if constexpr(Max==1)return c;else return int(std::clamp(c,0.f,1.f)*Max+.5f);};
    for(int y=0;y<out->height;y++){
        if(!(y%64)){PF_Err e=PF_ABORT(in_data);if(e)return e;}
        auto row=reinterpret_cast<Pixel*>(reinterpret_cast<char*>(out->data)+std::ptrdiff_t(y)*out->rowbytes);
        for(int x=0;x<out->width;x++){
            const float px=(ox+x+.5f)*b.dx, py=(oy+y+.5f)*b.dy;
            auto v=b.preview&&b.s.map.sample
                ? b.s.map.sample(b.s.map.context,px/b.w,py/b.h)
                : frame.pixel(px,py,std::max(b.dx,b.dy));
            row[x].red=convert(v.r);row[x].green=convert(v.g);
            row[x].blue=convert(v.b);row[x].alpha=convert(v.a);
        }
    }
    return PF_Err_NONE;
}
PF_Err render(PF_InData* in_data,PF_EffectWorld* out,const Snapshot& b,int depth,bool smart){
    if(depth==32)return paint<PF_PixelFloat,1>(in_data,out,b,smart);
    if(depth==16)return paint<PF_Pixel16,PF_MAX_CHAN16>(in_data,out,b,smart);
    return paint<PF_Pixel8,255>(in_data,out,b,smart);
}
}
extern "C" __attribute__((visibility("default"))) PF_Err EffectMain(PF_Cmd cmd,PF_InData* in_data,PF_OutData* out_data,PF_ParamDef* params[],PF_LayerDef* output,void* extra){
    try{
        switch(cmd){
        case PF_Cmd_ABOUT:std::snprintf(out_data->return_msg,sizeof(out_data->return_msg),"GlyphFlow 0.3.0 / 符号流场");break;
        case PF_Cmd_GLOBAL_SETUP:out_data->my_version=GF_VERSION;out_data->out_flags=GF_OUT_FLAGS;out_data->out_flags2=GF_OUT_FLAGS2;break;
        case PF_Cmd_PARAMS_SETUP:return setup(in_data,out_data);
        case PF_Cmd_SMART_PRE_RENDER:return pre(in_data,static_cast<PF_PreRenderExtra*>(extra));
        case PF_Cmd_SMART_RENDER:{
            auto ex=static_cast<PF_SmartRenderExtra*>(extra);
            auto b=static_cast<const Snapshot*>(ex->input->pre_render_data);
            if(!b)return PF_Err_INTERNAL_STRUCT_DAMAGED;
            Snapshot state=*b;
            for(int id:{state.mapId,int(ATLAS_LAYER)}){
                if(id<0)continue;
                auto& src=id==ATLAS_LAYER?state.atlas:state.map;
                if(!src.width||!src.height)continue;
                PF_EffectWorld* layer=nullptr;
                auto err=ex->cb->checkout_layer_pixels(in_data->effect_ref,id,&layer);
                if(err)return err;
                src.world=layer;
            }
            state.s.map=state.map.image(ex->input->bitdepth);
            state.s.atlas=state.atlas.image(ex->input->bitdepth);
            PF_EffectWorld* dest=nullptr;
            PF_Err e=ex->cb->checkout_output(in_data->effect_ref,&dest);
            if(e)return e;
            return render(in_data,dest,state,ex->input->bitdepth,true);
        }
        case PF_Cmd_RENDER:{
            auto b=snapshot(in_data,params);
            const int depth=PF_WORLD_IS_DEEP(output)?16:8;
            PF_ParamDef sources[2]{};
            PF_Err err=PF_Err_NONE;
            int count=0;
            if(b.mapId==INPUT){
                auto& w=params[INPUT]->u.ld;
                b.map={&w,int(w.width),int(w.height),false};
            }
            for(int id:{MAP_LAYER,ATLAS_LAYER}){
                if(id==MAP_LAYER&&b.mapId!=MAP_LAYER)continue;
                auto& def=sources[count];
                err=PF_CHECKOUT_PARAM(in_data,id,in_data->current_time,in_data->time_step,in_data->time_scale,&def);
                if(err)break;
                ++count;
                auto& w=def.u.ld;
                auto& src=id==MAP_LAYER?b.map:b.atlas;
                src={&w,int(w.width),int(w.height),id==ATLAS_LAYER};
            }
            b.s.map=b.map.image(depth);b.s.atlas=b.atlas.image(depth);
            if(!err)err=render(in_data,output,b,depth,false);
            while(count>0){--count;PF_CHECKIN_PARAM(in_data,&sources[count]);}
            return err;
        }
        default:break;
        }
        return PF_Err_NONE;
    }catch(const std::bad_alloc&){return PF_Err_OUT_OF_MEMORY;}
    catch(...){return PF_Err_INTERNAL_STRUCT_DAMAGED;}
}
